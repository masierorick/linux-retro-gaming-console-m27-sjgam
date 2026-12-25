/* M27: Nintendo 64 con i moduli Mupen64Plus dell'app originale, senza Android.
 * uso: m27_host64 CARTELLA FD_MEMORIA FD_COMANDI FD_RISPOSTE    (lo avvia m27_n64)
 * Finestra, audio e comandi sono qui; i tre moduli m27n64_*.so girano le chiamate. L'emulatore gira dentro EXECUTE e a ogni
 * aggiornamento dello schermo (60 al secondo) si ferma in frame() ad aspettare il comando successivo. */
#include "host_gl.h"
extern int setenv(const char *, const char *, int);
enum { ROM_OPEN = 1, ROM_CLOSE, EXECUTE = 5, STOP, STATE_LOAD = 10, STATE_SAVE, STATE_SET = 17, RESET = 19 };
enum { SPEED_LIMITER = 5, LOADED = 10, SAVED = 11 };
static I (*Startup)(I, const char *, const char *, P, P, P, P), (*Attach)(I, P), (*Do)(I, I, P), (*Override)(P), (*Open)(const char *, P *), (*Set)(P, const char *, I, const void *);
static int fd_in, fd_out, started, wait_state, waited, state_ok, quitting, rate = 32000;
static P real_gfx;
#define API __attribute__((visibility("default")))

/* SDL originale vorrebbe Android: questi nomi hanno la precedenza sui suoi */
#define SDL0(n) API int n(void) { return 0; }
SDL0(SDL_Init) SDL0(SDL_InitSubSystem) SDL0(SDL_WasInit) SDL0(SDL_NumJoysticks) SDL0(SDL_JoystickOpen) SDL0(SDL_ShowCursor) SDL0(SDL_UpdateWindowSurface)
API void SDL_Quit(void) {} API void SDL_QuitSubSystem(U a) {} API void SDL_SetEventFilter(P a, P b) {} API int SDL_GetEventFilter(P *a, P *b) { return 0; } API void SDL_PumpEvents(void) {} API int SDL_PushEvent(P e) { return 1; }
/* gln64 dell'app apre la finestra e scambia i quadri con SDL, non con il core */
API P SDL_CreateWindow(const char *t, int x, int y, int w, int h, U f) { return ctx || gl_open() ? (P)1 : NULL; }
API P SDL_GetWindowSurface(P w)		/* serve solo che esista: una superficie in memoria fatta da SDL */
{
	static P s;
	P (*f)(U, int, int, int, U, U, U, U) = dlsym(dlopen("libSDL2.so", 0), "SDL_CreateRGBSurface");
	if (!s && f) s = f(0, 640, 480, 16, 0xF800, 0x7E0, 0x1F, 0);
	return s;
}
API void SDL_GL_SwapWindow(P w) { video(RETRO_HW_FRAME_BUFFER_VALID, 640, 480, 0); }
API int SDL_GetDesktopDisplayMode(int i, U *m) { m[0] = 0x16762004; m[1] = 640; m[2] = 480; m[3] = 60; m[4] = 0; return 0; }
API void SDL_GetWindowSize(P w, int *x, int *y) { if (x) *x = 640; if (y) *y = 480; }
API void SDL_GetWindowPosition(P w, int *x, int *y) { if (x) *x = 0; if (y) *y = 0; }
API U SDL_GetWindowFlags(P w) { return 6; }
API void SDL_SetWindowSize(P w, int x, int y) {} API void SDL_SetWindowIcon(P w, P s) {} API void SDL_DestroyWindow(P w) {} API void SDL_GL_DeleteContext(P c) {}
API U SDL_GetMouseState(int *x, int *y) { return 0; }
API int SDL_SetHint(const char *a, const char *b) { return 1; }

static void debug(P x, I level, const char *m) { (void)x; if (level <= 2 || getenv("M27_LOG")) say("mupen %d: %s", level, m); }
static void changed(P x, I param, I v) { (void)x; if (param == wait_state) { state_ok = v; wait_state = -1; } }

static void answer(int ok) { char k = 'k'; r->ok = ok; if (write(fd_out, &k, 1) != 1) _exit(0); }
/* chiamata a ogni VI */
API void m27_frame(void)
{
	char k;
	static double t0;
	if (quitting) return;
	if (wait_state > 0 && ++waited < 60) return;		/* lo stato si salva o carica solo mentre l'emulatore gira */
	if (wait_state) { answer(wait_state < 0 && state_ok); wait_state = 0; }
	else { if (started) r->t_run += (F)(now() - t0); started = 1; answer(1); }
	for (;;) {
		if (read(fd_in, &k, 1) != 1) _exit(0);
		switch (k) {
		case 'R': t0 = now(); return;
		case 'S': case 'L':
			wait_state = k == 'S' ? SAVED : LOADED; waited = state_ok = 0;
			if (Do(k == 'S' ? STATE_SAVE : STATE_LOAD, k == 'S', r->path)) { wait_state = 0; answer(0); break; }
			return;
		case 'X': answer(Do(RESET, 0, NULL) == 0); break;
		case 'Q': quitting = 1; Do(STOP, 0, NULL); return;
		default: answer(0);
		}
	}
}
API int m27_window(void) { return ctx != NULL; }
API int __android_log_print(int pr, const char *tag, const char *f, ...)
{
	if (pr < 5 && !getenv("M27_LOG")) return 0;
	__builtin_va_list a;
	__builtin_va_start(a, f); printf("%s: ", tag ? tag : ""); vprintf(f, a); printf("\n"); fflush(NULL); __builtin_va_end(a);
	return 0;
}
API P m27_real(const char *n) { return dlsym(real_gfx, n); }
API void m27_rate(int hz) { if (hz > 3000 && hz < 100000) rate = hz; }
API void m27_audio(const U *w, int n)		/* parole a 32 bit: sinistra in alto, destra in basso */
{
	static int pos, pl, pr;
	for (int i = 0; i < n; i++) {
		int l = (short)(w[i] >> 16), q = (short)w[i];
		while (pos < 44100) {
			if (r->na < REM_AUDIO) {
				r->audio[r->na * 2] = pl + (int)((long long)(l - pl) * pos / 44100);
				r->audio[r->na * 2 + 1] = pr + (int)((long long)(q - pr) * pos / 44100);
				r->na++;
			} else r->drops++;
			pos += rate;
		}
		pos -= 44100; pl = l; pr = q;
	}
}
/* R2 tenuto premuto trasforma A B X Y nei tasti C; X e Y da soli sono C su e C sinistra */
API U m27_keys(void)
{
#define K(id) (r->keys >> id & 1)
	U v = 0, c = K(RETRO_DEVICE_ID_JOYPAD_R2), a = K(RETRO_DEVICE_ID_JOYPAD_A), b = K(RETRO_DEVICE_ID_JOYPAD_B), x = K(RETRO_DEVICE_ID_JOYPAD_X), y = K(RETRO_DEVICE_ID_JOYPAD_Y);
	v |= K(RETRO_DEVICE_ID_JOYPAD_RIGHT) << 0 | K(RETRO_DEVICE_ID_JOYPAD_LEFT) << 1 | K(RETRO_DEVICE_ID_JOYPAD_DOWN) << 2 | K(RETRO_DEVICE_ID_JOYPAD_UP) << 3;
	v |= K(RETRO_DEVICE_ID_JOYPAD_START) << 4 | K(RETRO_DEVICE_ID_JOYPAD_L2) << 5 | (!c && b) << 6 | (!c && a) << 7;
	v |= (c && a) << 8 | y << 9 | (c && b) << 10 | x << 11 | K(RETRO_DEVICE_ID_JOYPAD_R) << 12 | K(RETRO_DEVICE_ID_JOYPAD_L) << 13;
	int d = r->lx && r->ly ? 60 : 80, ax = r->lx > 0 ? d : r->lx < 0 ? -d : 0, ay = r->ly > 0 ? -d : r->ly < 0 ? d : 0;
	return v | (U)(ax & 255) << 16 | (U)(ay & 255) << 24;
}

/* ---- finestra ---- */
static I v0(void) { return 0; }
static I v_modes(I *s, I *n) { s[0] = 640; s[1] = 480; *n = 1; return 0; }
static I v_mode(I w, I h, I b, I m, I f) { say("quadro richiesto %dx%d", w, h); if (ctx) return 0; return gl_open() ? 0 : 9; }
static P v_proc(const char *n) { return (P)proc(n); }
static I v_set(I a, I b) { return 0; }
static I v_get(I a, I *b) { *b = a == 3 ? 16 : 8; return 0; }
static I v_swap(void) { video(RETRO_HW_FRAME_BUFFER_VALID, 640, 480, 0); return 0; }
static I v_title(const char *s) { return 0; }
static I v_size(I w, I h) { return 0; }
static U v_fb(void) { return fbo; }
static struct { U n; P f[12]; } ext = {12, {v0, v0, v_modes, v_mode, v_proc, v_set, v_get, v_swap, v_title, v0, v_size, v_fb}};

static P plugin(const char *dir, const char *n) { char p[300]; snprintf(p, sizeof p, "%s/%s", dir, n); P h = dlopen(p, 0); if (!h) say("%s", dlerror()); return h; }
static int start(const char *dir)
{
	static const struct { void *p; const char *n; } f[] = {{&Startup, "CoreStartup"}, {&Attach, "CoreAttachPlugin"}, {&Do, "CoreDoCommand"}, {&Override, "CoreOverrideVidExt"}, {&Open, "ConfigOpenSection"}, {&Set, "ConfigSetParameter"}};
	const char *name[4] = {"m27n64_gfx.so", "m27n64_audio.so", "m27n64_input.so", "libmupen64plus-rsp-hle.so"}, *v = user("n64_video");
	static const I type[4] = {2, 3, 4, 1};
	char g[100];
	I e, two = 2, zero = 0, one = 1;
	P cfg, h, rom, p[4];
	if (!gl_load()) return 0;
	core = plugin(dir, "libmupen64plus-core.so");
	snprintf(g, sizeof g, "libmupen64plus-video-%s.so", v ? v : "gln64");
	if (!core || !(real_gfx = plugin(dir, g))) return 0;
	for (U i = 0; i < sizeof f / sizeof *f; i++) if (!(*(P *)f[i].p = dlsym(core, f[i].n))) { say("manca %s", f[i].n); return 0; }
	for (int i = 0; i < 4; i++) if (!(p[i] = plugin(dir, name[i]))) return 0;
	if ((e = Startup(0x20001, dir, dir, NULL, debug, NULL, changed))) { say("CoreStartup %d", e); return 0; }
	if (Open("Core", &cfg)) return 0;
	Set(cfg, "R4300Emulator", 1, &two); Set(cfg, "OnScreenDisplay", 3, &zero); Set(cfg, "AutoStateSlotIncrement", 3, &zero);
	Set(cfg, "SaveStatePath", 4, BASE "/salvataggi/"); Set(cfg, "SaveSRAMPath", 4, BASE "/salvataggi/"); Set(cfg, "SharedDataPath", 4, dir);
	(void)one;
	if ((e = Override(&ext))) { say("CoreOverrideVidExt %d", e); return 0; }
	if (!(h = fopen(r->path, "rb"))) { say("non leggo %s", r->path); return 0; }
	fseek(h, 0, 2);
	long n = ftell(h);
	fseek(h, 0, 0);
	if (n < 4096 || !(rom = malloc(n)) || fread(rom, 1, n, h) != (U)n) { say("file troppo corto o illeggibile"); return 0; }
	fclose(h);
	if ((e = Do(ROM_OPEN, n, rom))) { say("la ROM non e' valida (%d)", e); return 0; }
	unsigned char *id = rom;
	int pal = strstr("DFIPSUXYZ", (char[]){id[id[0] == 0x37 ? 0x3f : id[0] == 0x40 ? 0x3d : 0x3e] | 0x80 * !id[id[0] == 0x37 ? 0x3f : id[0] == 0x40 ? 0x3d : 0x3e], 0}) != NULL;
	free(rom);
	for (int i = 0; i < 4; i++) {	/* prima di collegarlo ogni modulo va avviato */
		I (*boot)(P, P, P) = dlsym(p[i], "PluginStartup");
		if (!boot || (e = boot(core, NULL, debug))) { say("%s non si avvia", name[i]); return 0; }
	}
	for (int i = 0; i < 4; i++) if ((e = Attach(type[i], p[i]))) { say("modulo %s: errore %d", name[i], e); return 0; }
	Do(STATE_SET, SPEED_LIMITER, &zero);
	snprintf(r->name, sizeof r->name, "Mupen64Plus %s", v ? v : "gln64"); snprintf(r->version, sizeof r->version, "2.5");
	r->geo = 4.f / 3; r->fps = pal ? 50 : 60; r->rate = 44100;
	av.geometry.max_width = 640; av.geometry.max_height = 480;
	cb.depth = 1; cb.bottom_left_origin = 1; keep = 1;
	return 1;
}
int main(int c, char **a)
{
	char k;
	if (c < 5) return 2;
	fd_in = atoi(a[3]); fd_out = atoi(a[4]);
	r = mmap(NULL, sizeof *r, 3, 1, atoi(a[2]), 0);
	if (r == (void *)-1 || r->size != sizeof *r) { say("memoria condivisa non valida"); return 3; }
	if (read(fd_in, &k, 1) != 1 || k != 'I') return 4;
	if (!start(a[1])) { answer(0); fflush(NULL); _exit(5); }
	I e = Do(EXECUTE, 0, NULL);
	if (!quitting) { say("emulazione finita da sola (%d)", e); if (!started) answer(0); fflush(NULL); _exit(6); }
	Do(ROM_CLOSE, 0, NULL);
	answer(1);
	fflush(NULL);
	_exit(0);
}
