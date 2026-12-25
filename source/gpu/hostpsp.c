/* M27: PSP con PPSSPP ufficiale 1.17.1, senza Android.
 * uso: m27_hostpsp CARTELLA FD_MEMORIA FD_COMANDI FD_RISPOSTE    (lo avvia m27_psp)
 * PPSSPP si aspetta Java: gli si da' una tabella finta che sa solo passare stringhe. Le funzioni vere si chiamano per nome. */
#include "host_gl.h"
#define API __attribute__((visibility("default")))
extern int raise(int), usleep(U), access(const char *, int);
static P lib;
static const char *dir;
static int fd_in, fd_out, finish, ingame, zero_fb;

/* ---- finto Java ---- */
struct arr { int n; int *d; };
static int blank[64];
static struct arr text_px = {64, blank};		/* scritte dell'interfaccia: un quadratino trasparente 8x8 */
static long zero(void) { return 0; }
static P something(void) { return &text_px; }
static P same(P e, P o) { return o; }
static P str_new(P e, const char *s) { return strdup(s ? s : ""); }
static const char *str_get(P e, const char *s, u8 *copy) { if (copy) *copy = 0; return s ? s : ""; }
static int str_len(P e, const char *s) { return s ? strlen(s) : 0; }
static int arr_len(P e, struct arr *a) { return a->n; }
static P arr_get(P e, struct arr *a, u8 *copy) { if (copy) *copy = 0; return a->d; }
static int measure(void) { return 8 << 16 | 8; }
static int version(void) { return 0x10006; }
static void command(P e, P obj, P method, __builtin_va_list a)	/* postCommand(nome, parametro) */
{
	const char *c = __builtin_va_arg(a, const char *), *p = __builtin_va_arg(a, const char *);
	if (!c) return;
	if (!strcmp(c, "finish")) finish = 1;
	if (!strcmp(c, "uistate") && p) {		/* il gioco e' finito o e' stato rifiutato: si torna al nostro menu, non al suo */
		if (!strcmp(p, "ingame")) ingame = 1; else if (!strcmp(p, "exception")) finish = 1; else if (!strcmp(p, "menu") && ingame) finish = 1;
	}
	if (!strcmp(c, "toast") || !strcmp(c, "finish") || getenv("M27_LOG")) say("ppsspp chiede: %s %s", c, p ? p : "");
}
static P jni[240], *penv = jni, vmf[8], *pvm = vmf;
static int vm_env(P vm, P *e) { *e = &penv; return 0; }
static void java(void)
{
	for (int i = 0; i < 240; i++) jni[i] = zero;
	static const short some[] = {6, 10, 27, 28, 29, 30, 31, 33, 34, 35, 36, 94, 113, 114, 115, 116, 144, 145};
	for (U i = 0; i < sizeof some / sizeof *some; i++) jni[some[i]] = something;
	jni[4] = version; jni[21] = same; jni[25] = same; jni[62] = command;
	jni[129] = jni[130] = jni[131] = measure;
	jni[167] = str_new; jni[168] = str_len; jni[169] = str_get; jni[171] = arr_len; jni[187] = jni[189] = arr_get;
	for (int i = 0; i < 8; i++) vmf[i] = zero;
	vmf[4] = vmf[6] = vmf[7] = vm_env;
}

API int __android_log_print(int pr, const char *tag, const char *f, ...)
{
	if (pr == 6 && !strcmp(f, "[%s] %s")) {		/* gioco rovinato o non valido: inutile aspettare */
		__builtin_va_list b;
		__builtin_va_start(b, f);
		(void)__builtin_va_arg(b, const char *);
		if (strstr(__builtin_va_arg(b, const char *), "bootGame error")) finish = 1;
		__builtin_va_end(b);
	}
	if (pr < 6 && !getenv("M27_LOG")) return 0;
	__builtin_va_list a;
	__builtin_va_start(a, f); printf("%s: ", tag ? tag : ""); vprintf(f, a); printf("\n"); fflush(NULL); __builtin_va_end(a);
	return 0;
}
API void __android_log_assert(const char *c, const char *tag, const char *f, ...)
{
	__builtin_va_list a;
	printf("arresto di ppsspp (%s): ", c ? c : "");
	if (f) { __builtin_va_start(a, f); vprintf(f, a); __builtin_va_end(a); }
	printf("\n"); fflush(NULL); _exit(9);
}
/* l'audio si prende dove nasce (filo dell'emulatore) e si consegna a ogni quadro (filo della grafica) */
#define RING 16384
static short ring[RING][2];
static volatile U rw, rr;
API void _ZN15StereoResampler11PushSamplesEPKij(P self, const int *in, U n)
{
	U w = rw;
	if (w - rr + n > RING) return;
	for (U i = 0; i < n; i++, w++)
		for (int q = 0; q < 2; q++) { int v = in[i * 2 + q]; ring[w % RING][q] = v > 32767 ? 32767 : v < -32768 ? -32768 : v; }
	__sync_synchronize();
	rw = w;
}
/* lo schermo per PPSSPP e' il quadro 0: qui e' il nostro */
API void glBindFramebuffer(U t, U f) { if (!f) zero_fb++; BindFB(t, f ? f : fbo); }

/* ---- PPSSPP ---- */
#define J(n) "Java_org_ppsspp_ppsspp_" n
static void (*Render)(P, P), (*Buttons)(U, U), (*Stick)(int, F, F), (*Shutdown)(P, P);
static u8 (*Inited)(void);
static P sym(const char *n) { P s = dlsym(lib, n); if (!s) say("manca %s", n); return s; }

#define SW 480
#define SH 272
static void frame(void)
{
	static const struct { unsigned char pad; unsigned short psp; } map[] = {
		{RETRO_DEVICE_ID_JOYPAD_B, 0x4000}, {RETRO_DEVICE_ID_JOYPAD_A, 0x2000}, {RETRO_DEVICE_ID_JOYPAD_Y, 0x8000}, {RETRO_DEVICE_ID_JOYPAD_X, 0x1000},
		{RETRO_DEVICE_ID_JOYPAD_SELECT, 1}, {RETRO_DEVICE_ID_JOYPAD_START, 8}, {RETRO_DEVICE_ID_JOYPAD_UP, 0x10}, {RETRO_DEVICE_ID_JOYPAD_RIGHT, 0x20},
		{RETRO_DEVICE_ID_JOYPAD_DOWN, 0x40}, {RETRO_DEVICE_ID_JOYPAD_LEFT, 0x80}, {RETRO_DEVICE_ID_JOYPAD_L, 0x100}, {RETRO_DEVICE_ID_JOYPAD_R, 0x200},
		{RETRO_DEVICE_ID_JOYPAD_L2, 0x100}, {RETRO_DEVICE_ID_JOYPAD_R2, 0x200},
	};
	static U was;
	static int wx, wy;
	U k = 0;
	for (U i = 0; i < sizeof map / sizeof *map; i++) if (r->keys >> map[i].pad & 1) k |= map[i].psp;
	if (Inited()) {
		if (k != was) Buttons(k & ~was, was & ~k);
		if (r->lx != wx || r->ly != wy) Stick(0, r->lx / 32767.f, -r->ly / 32767.f);
		was = k; wx = r->lx; wy = r->ly;
	}
	Render(&penv, NULL);
	video(RETRO_HW_FRAME_BUFFER_VALID, SW, SH, 0);
	U w = rw, n = 0;
	__sync_synchronize();
	for (; rr != w && n < REM_AUDIO; rr++, n++) { r->audio[n * 2] = ring[rr % RING][0]; r->audio[n * 2 + 1] = ring[rr % RING][1]; }
	r->na = n;
}

/* std::string e std::function della libc++ dell'NDK, costruite a mano */
struct str { U cap, size; const char *p; };
struct path { struct str s; int type; U pad[4]; };
static volatile int st_done, st_res;
static P f_clone(P t) { return t; }
static void f_none(void) {}
static void f_call(P t, int *res, P msg, P *ud) { if (getenv("M27_LOG")) say("stato: esito %d", *res); st_res = *res; st_done = 1; }
static P f_vt[] = {f_none, f_none, f_clone, f_none, f_none, f_none, f_call, zero, zero}, f_obj[] = {f_vt};
struct fun { U buf[4]; P f; U pad[3]; };
static int state(int save)
{
	static void (*f[2])(const struct path *, int, struct fun *, P);
	static struct path p;
	static struct fun fn;
	if (!f[0]) {
		f[0] = sym("_ZN9SaveState4LoadERK4PathiNSt6__ndk18functionIFvNS_6StatusERKNS3_12basic_stringIcNS3_11char_traitsIcEENS3_9allocatorIcEEEEPvEEESE_");
		f[1] = sym("_ZN9SaveState4SaveERK4PathiNSt6__ndk18functionIFvNS_6StatusERKNS3_12basic_stringIcNS3_11char_traitsIcEENS3_9allocatorIcEEEEPvEEESE_");
	}
	if (getenv("M27_LOG")) say("stato: %d %d %d", !!f[0], !!f[1], Inited());
	if (!f[0] || !f[1] || !Inited()) return 0;
	if (!save && access(r->path, 4)) return 0;
	U n = strlen(r->path);
	char *c = malloc(n + 32);
	memcpy(c, r->path, n + 1);
	p.s.cap = (n + 32) & ~15u | 1; p.s.size = n; p.s.p = c; p.type = 1;	/* NATIVE */
	memset(&fn, 0, sizeof fn);
	fn.f = f_obj;
	st_done = 0;
	f[save](&p, -1, &fn, NULL);
	for (double t = now(); !st_done && now() - t < 12000;) { r->na = 0; frame(); }	/* si salva mentre l'emulatore gira */
	r->na = 0;
	return st_done && st_res != 0;
}
static int start(void)
{
	char p[1200], conf[300], apk[300], cache[300];
	int (*onload)(P, P);
	void (*reg)(P, P), (*init)(P, P, P, int, P, P, P, P, P, P, P, P, P, int, P), (*back)(P, P, int, int, int), (*disp)(P, P, int, int, int, F);
	u8 (*dinit)(P, P);
	if (!gl_load()) return 0;
	snprintf(p, sizeof p, "%s/libppsspp_jni.so", dir);
	if (!(lib = dlopen(p, 0))) { say("%s", dlerror()); return 0; }
	java();
	if (!(onload = sym("JNI_OnLoad")) || !(reg = sym(J("NativeActivity_registerCallbacks"))) || !(init = sym(J("NativeApp_init"))) || !(back = sym(J("NativeApp_backbufferResize"))) ||
	    !(disp = sym(J("NativeApp_setDisplayParameters"))) || !(dinit = sym(J("NativeRenderer_displayInit"))) || !(Render = sym(J("NativeRenderer_displayRender"))) ||
	    !(Shutdown = sym(J("NativeApp_shutdown"))) || !(Buttons = sym("_Z19__CtrlUpdateButtonsjj")) || !(Stick = sym("_Z17__CtrlSetAnalogXYiff")) ||
	    !(Inited = sym("_Z12PSP_IsInitedv"))) return 0;
	onload(&pvm, NULL);
	reg(&penv, &text_px);
	r->geo = 480 / 272.f; r->fps = 60; r->rate = 44100;
	snprintf(r->name, sizeof r->name, "PPSSPP"); snprintf(r->version, sizeof r->version, "1.17.1");
	av.geometry.max_width = 640; av.geometry.max_height = 480;
	cb.depth = cb.stencil = 1; cb.bottom_left_origin = 1; keep = 1;
	if (!gl_open()) return 0;
	disp(&penv, NULL, SW, SH, 240, 60);
	back(&penv, NULL, SW, SH, 1);
	snprintf(apk, sizeof apk, "%s/assets.apk", dir); snprintf(cache, sizeof cache, "%s/cache", dir);
	int n = snprintf(p, sizeof p, "\"--appendconfig=%s/m27.ini\" \"", dir);
	for (const char *s = r->path; *s && n < (int)sizeof p - 3; s++) { if (*s == '"' || *s == '\\') p[n++] = '\\'; p[n++] = *s; }
	p[n++] = '"'; p[n] = 0;
	init(&penv, NULL, "SJGAM:M27", 0, "it_IT", apk, (P)dir, (P)dir, (P)dir, (P)dir, "", cache, p, 19, "rk30sdk");
	if (!dinit(&penv, NULL)) { say("PPSSPP non apre la grafica"); return 0; }
	for (double t = now(); !Inited(); ) {	/* il gioco e' caricato quando l'emulatore e' partito */
		if (now() - t > 45000 || finish) { say("%s", finish ? "PPSSPP si e' chiuso" : "il gioco non parte"); return 0; }
		Render(&penv, NULL);
	}
	return 1;
}
int main(int c, char **a)
{
	char k;
	if (c < 5) return 2;
	dir = a[1];
	fd_in = atoi(a[3]); fd_out = atoi(a[4]);
	r = mmap(NULL, sizeof *r, 3, 1, atoi(a[2]), 0);
	if (r == (void *)-1 || r->size != sizeof *r) { say("memoria condivisa non valida"); return 3; }
	while (read(fd_in, &k, 1) == 1) {
		int ok = 1;
		switch (k) {
		case 'I': ok = start(); break;
		case 'R': { double t = now(); frame(); r->t_run += (F)(now() - t); if (finish) goto fine; break; }
		case 'S': ok = state(1); break;
		case 'L': ok = state(0); break;
		case 'X': ok = 0; break;
		case 'Q': Shutdown(&penv, NULL); r->ok = 1; if (write(fd_out, &k, 1)) ; fflush(NULL); _exit(0);
		}
		r->ok = ok;
		if (write(fd_out, &k, 1) != 1 || (k == 'I' && !ok)) break;
	}
fine:
	if (finish) say("il gioco e' terminato");
	if (getenv("M27_LOG")) say("schermo di ppsspp usato %d volte", zero_fb);
	fflush(NULL);
	_exit(0);
}
