/* Parte comune: memoria condivisa, driver Mali, quadro sullo schermo.
 * M27: carica un emulatore libretro per Android e lo fa disegnare dal driver Mali, senza Android in esecuzione.
 * uso: m27_host EMULATORE FD_MEMORIA FD_COMANDI FD_RISPOSTE    (lo avvia m27_dc)
 * Si collega solo a libc, libm e libdl della console: dichiarazioni scritte qui per non usare le intestazioni di glibc. */
#include "../menu/libretro.h"
#include "../menu/remote.h"
typedef void *P; typedef int I; typedef unsigned U; typedef float F; typedef unsigned char u8;
extern int printf(const char *, ...), vprintf(const char *, __builtin_va_list), fflush(void *), atoi(const char *), snprintf(char *, U, const char *, ...);
extern int read(int, void *, U), write(int, const void *, U), rename(const char *, const char *), unlink(const char *), fsync(int), fileno(void *);
extern void *mmap(void *, U, int, int, int, long), *malloc(U), *calloc(U, U), *memset(void *, int, U), *memcpy(void *, const void *, U);
extern void free(void *), _exit(int); extern char *strdup(const char *), *strstr(const char *, const char *), *getenv(const char *);
extern int strcmp(const char *, const char *); extern U strlen(const char *);
extern void *fopen(const char *, const char *); extern U fread(void *, U, U, void *), fwrite(const void *, U, U, void *); extern int fclose(void *), fseek(void *, long, int); extern long ftell(void *);
struct ts { long s, n; }; extern int clock_gettime(int, struct ts *);
extern void *dlopen(const char *, int), *dlsym(void *, const char *); extern const char *dlerror(void);
#define PW 600
#define PH 1024
#define BASE "/data/local/m27"

static struct Rem *r;
static P core, libe, libg;
static void say(const char *f, ...) { __builtin_va_list a; __builtin_va_start(a, f); printf("host: "); vprintf(f, a); printf("\n"); fflush(NULL); __builtin_va_end(a); }

static double now(void) { struct ts t; clock_gettime(1, &t); return t.s * 1000. + t.n / 1e6; }

/* ---- EGL e GLES ---- */
static P (*GetDisplay)(P), (*GetProc)(const char *), (*CreateWindow)(P, P, P, const I *), (*CreateContext)(P, P, P, const I *);
static I (*Initialize)(P, I *, I *), (*ChooseConfig)(P, const I *, P *, I, I *), (*MakeCurrent)(P, P, P, P), (*Swap)(P, P), (*EGLError)(void);
static const char *(*GetString)(U); static U (*CreateShader)(U), (*CreateProgram)(void), (*GetError)(void), (*CheckFB)(U);
static void (*ShaderSource)(U, I, const char *const *, const I *), (*CompileShader)(U), (*GetShaderiv)(U, U, I *), (*AttachShader)(U, U), (*LinkProgram)(U), (*GetProgramiv)(U, U, I *), (*UseProgram)(U), (*BindAttrib)(U, U, const char *);
static I (*GetUniform)(U, const char *); static void (*Uniform1i)(I, I), (*Viewport)(I, I, I, I), (*ClearColor)(F, F, F, F), (*Clear)(U), (*Enable)(U), (*Disable)(U), (*ColorMask)(u8, u8, u8, u8);
static void (*AttribPtr)(U, I, U, u8, I, const void *), (*EnableAttrib)(U), (*DisableAttrib)(U), (*DrawArrays)(U, I, I), (*GenTex)(I, U *), (*BindTex)(U, U), (*ActiveTex)(U), (*TexImage)(U, I, I, I, I, I, U, U, const void *), (*TexParam)(U, U, I);
static void (*GenFB)(I, U *), (*BindFB)(U, U), (*FBTex)(U, U, U, U, I), (*GenRB)(I, U *), (*BindRB)(U, U), (*RBStorage)(U, U, I, I), (*FBRB)(U, U, U, U), (*BindBuffer)(U, U), (*PixelStore)(U, I);
static void (*GetInt)(U, I *), (*GetFloat)(U, F *), (*GetAttrib)(U, U, I *), (*GetAttribP)(U, U, const void **); static u8 (*IsEnabled)(U); static void (*GetBool)(U, u8 *);
static P dpy, srf, ctx;
static U prog, fbo, ftex, otex, vtex;
static int fw, fh, osd_seen, vol_seen, hw;
static struct retro_hw_render_callback cb;
static struct retro_system_av_info av;

static int gl_load(void)
{
	const char *fe = getenv("M27_FINTO_EGL"), *fg = getenv("M27_FINTO_GL");	/* solo per le prove al PC */
	libe = dlopen(fe ? fe : "libEGL.so", 0);
	libg = libe ? dlopen(fg ? fg : "libGLESv2.so", 0) : NULL;
	if (!libg) { say("%s", dlerror()); return 0; }
	static const struct { void *p; const char *n; } f[] = {
		{&GetDisplay, "eglGetDisplay"}, {&GetProc, "eglGetProcAddress"}, {&CreateWindow, "eglCreateWindowSurface"}, {&CreateContext, "eglCreateContext"}, {&Initialize, "eglInitialize"},
		{&ChooseConfig, "eglChooseConfig"}, {&MakeCurrent, "eglMakeCurrent"}, {&Swap, "eglSwapBuffers"}, {&EGLError, "eglGetError"},
		{&GetString, "glGetString"}, {&CreateShader, "glCreateShader"}, {&CreateProgram, "glCreateProgram"}, {&GetError, "glGetError"}, {&CheckFB, "glCheckFramebufferStatus"},
		{&ShaderSource, "glShaderSource"}, {&CompileShader, "glCompileShader"}, {&GetShaderiv, "glGetShaderiv"}, {&AttachShader, "glAttachShader"}, {&LinkProgram, "glLinkProgram"}, {&GetProgramiv, "glGetProgramiv"},
		{&UseProgram, "glUseProgram"}, {&BindAttrib, "glBindAttribLocation"}, {&GetUniform, "glGetUniformLocation"}, {&Uniform1i, "glUniform1i"}, {&Viewport, "glViewport"}, {&ClearColor, "glClearColor"},
		{&Clear, "glClear"}, {&Enable, "glEnable"}, {&Disable, "glDisable"}, {&ColorMask, "glColorMask"}, {&AttribPtr, "glVertexAttribPointer"}, {&EnableAttrib, "glEnableVertexAttribArray"}, {&DisableAttrib, "glDisableVertexAttribArray"},
		{&DrawArrays, "glDrawArrays"}, {&GenTex, "glGenTextures"}, {&BindTex, "glBindTexture"}, {&ActiveTex, "glActiveTexture"}, {&TexImage, "glTexImage2D"}, {&TexParam, "glTexParameteri"},
		{&GenFB, "glGenFramebuffers"}, {&BindFB, "glBindFramebuffer"}, {&FBTex, "glFramebufferTexture2D"}, {&GenRB, "glGenRenderbuffers"}, {&BindRB, "glBindRenderbuffer"}, {&RBStorage, "glRenderbufferStorage"},
		{&FBRB, "glFramebufferRenderbuffer"}, {&BindBuffer, "glBindBuffer"}, {&PixelStore, "glPixelStorei"},
		{&GetInt, "glGetIntegerv"}, {&GetFloat, "glGetFloatv"}, {&GetAttrib, "glGetVertexAttribiv"}, {&GetAttribP, "glGetVertexAttribPointerv"}, {&IsEnabled, "glIsEnabled"}, {&GetBool, "glGetBooleanv"},
	};
	for (U i = 0; i < sizeof f / sizeof *f; i++) {
		P s = dlsym(libe, f[i].n);
		if (!s) s = dlsym(libg, f[i].n);
		if (!s) { say("manca %s", f[i].n); return 0; }
		*(P *)f[i].p = s;
	}
	return 1;
}
static retro_proc_address_t proc(const char *n) { P s = dlsym(libg, n); return (retro_proc_address_t)(s ? s : GetProc(n)); }
static uintptr_t get_fb(void) { return fbo; }

static U shader(U type, const char *src)
{
	I ok = 0;
	U s = CreateShader(type);
	ShaderSource(s, 1, &src, NULL); CompileShader(s); GetShaderiv(s, 0x8B81, &ok);
	if (!ok) say("shader non valido");
	return s;
}
static U texture(int w, int h)
{
	U t;
	GenTex(1, &t); BindTex(0xDE1, t);
	TexParam(0xDE1, 0x2801, 0x2601); TexParam(0xDE1, 0x2800, 0x2601); TexParam(0xDE1, 0x2802, 0x812F); TexParam(0xDE1, 0x2803, 0x812F);
	TexImage(0xDE1, 0, 0x1908, w, h, 0, 0x1908, 0x1401, NULL);
	return t;
}
static int gl_open(void)
{
	P ui = dlopen("libui.so", 0), cfg = NULL, win;
	P (*mk)(void) = ui ? (P (*)(void))dlsym(ui, "android_createDisplaySurface") : NULL;
	I n = 0, ok = 0, a = 0, b = 0;
	if (getenv("M27_FINTO_EGL")) mk = NULL;
	else if (!mk) { say("libui: %s", ui ? "manca android_createDisplaySurface" : dlerror()); return 0; }
	dpy = GetDisplay(NULL);
	if (!dpy || !Initialize(dpy, &a, &b)) { say("eglInitialize: %x", EGLError()); return 0; }
	I want[] = {0x3024, 8, 0x3023, 8, 0x3022, 8, 0x3040, 4, 0x3033, 4, 0x3038};
	if (!ChooseConfig(dpy, want, &cfg, 1, &n) || !n) { say("eglChooseConfig: %x", EGLError()); return 0; }
	win = mk ? mk() : (P)1;
	if (!win) { say("finestra non disponibile"); return 0; }
	srf = CreateWindow(dpy, cfg, win, NULL);
	I ca[] = {0x3098, 2, 0x3038};
	ctx = CreateContext(dpy, cfg, NULL, ca);
	if (!srf || !ctx || !MakeCurrent(dpy, srf, srf, ctx)) { say("superficie o contesto: %x", EGLError()); return 0; }
	prog = CreateProgram();
	AttachShader(prog, shader(0x8B31, "attribute vec2 p,t;varying vec2 v;void main(){gl_Position=vec4(p,0.,1.);v=t;}"));
	AttachShader(prog, shader(0x8B30, "precision mediump float;uniform sampler2D s;varying vec2 v;void main(){gl_FragColor=vec4(texture2D(s,v).rgb,1.);}"));
	BindAttrib(prog, 0, "p"); BindAttrib(prog, 1, "t");
	LinkProgram(prog); GetProgramiv(prog, 0x8B82, &ok);
	if (!ok) { say("programma grafico non valido"); return 0; }
	fw = av.geometry.max_width; fh = av.geometry.max_height;
	if (fw < 640) fw = 640;
	if (fh < 480) fh = 480;
	otex = texture(REM_OW, REM_OH);
	vtex = texture(340, 56);
	ftex = texture(fw, fh);
	GenFB(1, &fbo); BindFB(0x8D40, fbo);
	FBTex(0x8D40, 0x8CE0, 0xDE1, ftex, 0);
	if (cb.depth) {
		U rb;
		GenRB(1, &rb); BindRB(0x8D41, rb);
		RBStorage(0x8D41, cb.stencil ? 0x88F0 : 0x81A5, fw, fh);	/* 24+8 bit, oppure 16 */
		FBRB(0x8D40, 0x8D00, 0x8D41, rb);
		if (cb.stencil) FBRB(0x8D40, 0x8D20, 0x8D41, rb);
	}
	U st = CheckFB(0x8D40);
	say("%s, %s, quadro %dx%d, stato %x", GetString(0x1F01), GetString(0x1F02), fw, fh, st);
	return st == 0x8CD5;
}
static void quad(U tex, F x0, F y0, F x1, F y1, F u, F v0, F v1)	/* coordinate della vista orizzontale, -1..1 */
{
	F s = r->rot == 270 ? -1 : 1;
	F q[16] = {s * y0, -s * x0, 0, v0, s * y0, -s * x1, u, v0, s * y1, -s * x0, 0, v1, s * y1, -s * x1, u, v1};
	BindTex(0xDE1, tex);
	AttribPtr(0, 2, 0x1406, 0, 16, q); AttribPtr(1, 2, 0x1406, 0, 16, q + 2);
	DrawArrays(5, 0, 4);
}
/* I moduli N64 ricordano cosa hanno impostato e non lo ripetono: chi disegna in mezzo deve rimettere tutto com'era. */
static int keep;
static const unsigned short caps[] = {0x0BE2, 0x0B71, 0x0B44, 0x0C11, 0x0B90, 0x8037};	/* blend depth cull scissor stencil offset */
static struct { I align, prog, unit, tex, buf, view[4], mask[4], on[6], a[8][5]; const void *p[8]; F clear[4]; } sv;
static void gl_save(void)
{
	static const U q[5] = {0x8622, 0x8623, 0x8625, 0x886A, 0x8624};	/* attivo, componenti, tipo, normalizzato, passo */
	GetInt(0x0CF5, &sv.align); GetInt(0x8B8D, &sv.prog); GetInt(0x84E0, &sv.unit); GetInt(0x8894, &sv.buf); GetInt(0x0BA2, sv.view); GetFloat(0x0C22, sv.clear);
	u8 m[16] = {0};
	GetBool(0x0C23, m);
	for (int i = 0; i < 4; i++) sv.mask[i] = m[i];
	ActiveTex(0x84C0); GetInt(0x8069, &sv.tex);
	for (int i = 0; i < 6; i++) sv.on[i] = IsEnabled(caps[i]);
	for (int i = 0; i < 8; i++) { for (int k = 0; k < 5; k++) GetAttrib(i, q[k], &sv.a[i][k]); GetAttribP(i, 0x8645, &sv.p[i]); }
}
static void gl_restore(void)
{
	PixelStore(0x0CF5, sv.align ? sv.align : 4); BindTex(0xDE1, sv.tex); ActiveTex(sv.unit); UseProgram(sv.prog); BindBuffer(0x8892, sv.buf);
	Viewport(sv.view[0], sv.view[1], sv.view[2], sv.view[3]); ClearColor(sv.clear[0], sv.clear[1], sv.clear[2], sv.clear[3]);
	ColorMask(sv.mask[0], sv.mask[1], sv.mask[2], sv.mask[3]);
	for (int i = 0; i < 6; i++) if (sv.on[i]) Enable(caps[i]); else Disable(caps[i]);
	for (int i = 0; i < 8; i++) {
		if (sv.p[i] || i < 2) AttribPtr(i, sv.a[i][1] ? sv.a[i][1] : 4, sv.a[i][2] ? sv.a[i][2] : 0x1406, sv.a[i][3], sv.a[i][4], sv.p[i]);
		if (sv.a[i][0]) EnableAttrib(i); else DisableAttrib(i);
	}
}
static void video(const void *data, unsigned w, unsigned h, size_t pitch)
{
	(void)pitch;
	if (data != RETRO_HW_FRAME_BUFFER_VALID || !srf || !w || !h) return;
	F a = r->aspect == 1 ? 4.f / 3 : r->aspect == 2 ? 1024.f / 600 : r->geo > 0 ? r->geo : (F)w / h, ax = 600 * a / 1024, ay = 1;
	if (ax > 1) { ay = 1 / ax; ax = 1; }
	if (keep) gl_save();
	BindFB(0x8D40, 0);
	for (int i = 0; i < 6; i++) Disable(caps[i]);
	ColorMask(1, 1, 1, 1);
	Viewport(0, 0, PW, PH);
	ClearColor(0, 0, 0, 1);
	Clear(0x4000);
	UseProgram(prog);
	BindBuffer(0x8892, 0);
	ActiveTex(0x84C0);
	Uniform1i(GetUniform(prog, "s"), 0);
	for (int i = 2; i < 8; i++) DisableAttrib(i);
	EnableAttrib(0); EnableAttrib(1);
	F v = (F)h / fh;
	quad(ftex, -ax, -ay, ax, ay, (F)w / fw, cb.bottom_left_origin ? 0 : v, cb.bottom_left_origin ? v : 0);
	if (r->osd_on) {
		if (osd_seen != r->osd_serial) {
			osd_seen = r->osd_serial;
			BindTex(0xDE1, otex); PixelStore(0x0CF5, 4);
			TexImage(0xDE1, 0, 0x1908, REM_OW, REM_OH, 0, 0x1908, 0x1401, r->osd);
		}
		quad(otex, -1, 1 - REM_OH / 300.f, -1 + REM_OW / 512.f, 1, 1, 1, 0);
	}
	if (r->vol_on) {
		if (vol_seen != r->vol_serial) {
			vol_seen = r->vol_serial;
			BindTex(0xDE1, vtex); PixelStore(0x0CF5, 4);
			TexImage(0xDE1, 0, 0x1908, 340, 56, 0, 0x1908, 0x1401, r->vol);
		}
		quad(vtex, -340 / 1024.f, -1 + 26 / 300.f, 340 / 1024.f, -1 + 82 / 300.f, 1, 1, 0);
	}
	double t = now();
	Swap(dpy, srf);
	r->t_swap += (F)(now() - t);
	r->frames++;
	BindFB(0x8D40, fbo);
	if (keep) gl_restore();
}

/* Prove senza ricompilare: righe "opzione=valore" in opzioni_3d.txt */
static const char *user(const char *k)
{
	static char b[2000];
	static int n = -1;
	if (n < 0) { P f = fopen(BASE "/opzioni_3d.txt", "rb"); n = f ? fread(b, 1, sizeof b - 1, f) : 0; if (f) fclose(f); }
	U l = strlen(k);
	for (const char *p = strstr(b, k); p; p = strstr(p + 1, k)) {
		if ((p != b && p[-1] != '\n') || p[l] != '=') continue;
		U m = 0;
		p += l + 1;
		while (p[m] && p[m] != '\n' && p[m] != '\r') m++;
		char *d = calloc(m + 1, 1);
		memcpy(d, p, m);
		say("opzione %s = %s", k, d);
		return d;
	}
	return NULL;
}
