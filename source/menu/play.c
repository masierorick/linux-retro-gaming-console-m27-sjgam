/* M27: mini frontend libretro, un eseguibile per emulatore.  uso: m27_xxx ROM [emulatore di riserva] */
#include "libretro.h"
#include "ui.h"
#include "puff.h"
#include <math.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#ifdef REMOTE		/* emulatore in m27_host, che disegna da solo con il driver Mali */
int rem_state(int save, const char *path);
int rem_dead(void);
void rem_stats(double dt, int frames, long long samples);
void rem_osd(const uint32_t *p);
void rem_volume(const uint32_t *p);
#endif
#define OUTRATE 44100
#define MAXW 1024
#define MAXH 1024

static enum retro_pixel_format fmt = RETRO_PIXEL_FORMAT_0RGB1555;
static struct retro_system_av_info av;
static uint32_t frame[2][MAXW * MAXH];
static int fw[2], fh[2], ready = -1, writing, stop, shown, frames, total, gain = 2048, redraw = 2;
static char fpstext[16];
static float aspect;
static pthread_mutex_t mx = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t cv = PTHREAD_COND_INITIALIZER;
static uint32_t keys;
static uint32_t lut[65536];
static char name[256];

static void logger(enum retro_log_level l, const char *f, ...)
{
	va_list a;
	if (l < (getenv("M27_LOG") ? RETRO_LOG_DEBUG : RETRO_LOG_WARN)) return;
	va_start(a, f);
	vfprintf(stderr, f, a);
	va_end(a);
}

static void make_lut(void)
{
	for (int i = 0; i < 65536; i++) {
		int r, g, b;
		if (fmt == RETRO_PIXEL_FORMAT_RGB565) {
			r = i >> 11 & 31; g = i >> 5 & 63; b = i & 31;
			g = g << 2 | g >> 4;
		} else {
			r = i >> 10 & 31; g = i >> 5 & 31; b = i & 31;
			g = g << 3 | g >> 2;
		}
		lut[i] = RGB(r << 3 | r >> 2, g, b << 3 | b >> 2);
	}
}

/* Opzioni degli emulatori: vale la prima della lista (il valore predefinito), salvo quelle scelte qui. */
static struct { char *k, *v; } vars[512];
static int nvars, rotation;
static const char *const force[][2] = {
	{"mame2003-plus_skip_disclaimer", "enabled"}, {"mame2003-plus_skip_warnings", "enabled"},
	{"a5200_bios", "internal"}, {"dosbox_pure_latency", "default"},
	{"pcsx_rearmed_show_bios_bootlogo", "disabled"},
};
static void add_vars(const struct retro_variable *v)
{
	for (; v && v->key && v->value; v++) {
		const char *p = strstr(v->value, "; ");
		int i = 0;
		if (!p) continue;
		p += 2;
		while (i < nvars && strcmp(vars[i].k, v->key)) i++;
		if (i == nvars) { if (nvars == 512) return; vars[nvars++].k = strdup(v->key); }
		vars[i].v = strndup(p, strcspn(p, "|"));	/* il valore vecchio puo' essere ancora in uso */
		for (unsigned f = 0; f < sizeof force / sizeof *force; f++) if (!strcmp(force[f][0], v->key)) vars[i].v = strdup(force[f][1]);
	}
}
static bool env(unsigned cmd, void *d)
{
	switch (cmd) {
	case RETRO_ENVIRONMENT_SET_PIXEL_FORMAT:
		fmt = *(enum retro_pixel_format *)d;
		make_lut();
		return true;
	case RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY: *(const char **)d = BASE "/bios"; return true;
	case RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY: *(const char **)d = BASE "/salvataggi"; return true;
	case RETRO_ENVIRONMENT_GET_LANGUAGE: *(unsigned *)d = RETRO_LANGUAGE_ENGLISH; return true;
	case RETRO_ENVIRONMENT_SHUTDOWN: plat_quit = 1; return true;
	case RETRO_ENVIRONMENT_GET_CAN_DUPE: *(bool *)d = true; return true;
	case RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE: *(bool *)d = false; return true;
	case RETRO_ENVIRONMENT_GET_LOG_INTERFACE: ((struct retro_log_callback *)d)->log = logger; return true;
	case RETRO_ENVIRONMENT_SET_GEOMETRY: av.geometry = *(struct retro_game_geometry *)d; aspect = av.geometry.aspect_ratio; return true;
	case RETRO_ENVIRONMENT_SET_SYSTEM_AV_INFO: av = *(struct retro_system_av_info *)d; aspect = av.geometry.aspect_ratio; return true;
	case RETRO_ENVIRONMENT_SET_VARIABLES: add_vars(d); return true;
	case RETRO_ENVIRONMENT_GET_VARIABLE: {
		struct retro_variable *v = d;
		v->value = NULL;
		for (int i = 0; i < nvars; i++) if (!strcmp(vars[i].k, v->key)) v->value = vars[i].v;
		return v->value != NULL;
	}
	case RETRO_ENVIRONMENT_SET_ROTATION: rotation = *(unsigned *)d & 3; return true;
	case RETRO_ENVIRONMENT_SET_INPUT_DESCRIPTORS:
	case RETRO_ENVIRONMENT_SET_CONTROLLER_INFO:
	case RETRO_ENVIRONMENT_SET_PERFORMANCE_LEVEL:
	case RETRO_ENVIRONMENT_SET_SUPPORT_NO_GAME: return true;
	}
	return false;
}

static void video(const void *data, unsigned w, unsigned h, size_t pitch)
{
	if (!data || !w || !h || w > MAXW || h > MAXH) return;
	int n = writing;
	if (getenv("M27_LOG")) { static int z; if (!(z++ % 60)) fprintf(stderr, "video %ux%u passo %zu fmt %d primo %08x\n", w, h, pitch, fmt, *(const uint32_t *)data); }
	unsigned W = rotation & 1 ? h : w, H = rotation & 1 ? w : h;
	for (unsigned y = 0; y < h; y++) {
		const uint8_t *l = (const uint8_t *)data + y * pitch;
		const uint32_t *s4 = (const uint32_t *)l;
		const uint16_t *s2 = (const uint16_t *)l;
		uint32_t *o = frame[n] + y * w;
		int st = 1;
		switch (rotation) {	/* quarti di giro in senso antiorario */
		case 1: o = frame[n] + (H - 1) * W + y; st = -(int)W; break;
		case 2: o = frame[n] + (h - 1 - y) * w + w - 1; st = -1; break;
		case 3: o = frame[n] + W - 1 - y; st = W; break;
		}
		if (fmt == RETRO_PIXEL_FORMAT_XRGB8888) for (unsigned x = 0; x < w; x++, o += st) *o = RGB(s4[x] >> 16 & 255, s4[x] >> 8 & 255, s4[x] & 255);
		else if (st == 1) for (unsigned x = 0; x < w; x++) o[x] = lut[s2[x]];
		else for (unsigned x = 0; x < w; x++, o += st) *o = lut[s2[x]];
	}
	w = W; h = H;
	/* consegna il quadro solo se il thread video ha finito col precedente: altrimenti lo salta */
	pthread_mutex_lock(&mx);
	if (ready < 0) {
		fw[n] = w; fh[n] = h;
		ready = n;
		writing = !n;
		pthread_cond_signal(&cv);
	}
	pthread_mutex_unlock(&mx);
}

/* Contatore FPS: disegnato in una striscia e copiato nell'angolo, gia' ruotato. */
#define OW 72
#define OH 30
static uint32_t osd[OH][OW];
static void osd_make(void)
{
	for (int y = 0; y < OH; y++) for (int x = 0; x < OW; x++) canvas[y][x] = RGB(0, 0, 0);
	text(6, 1, fpstext, 24, ACCENT, 0);
	for (int y = 0; y < OH; y++) memcpy(osd[y], canvas[y], sizeof osd[0]);
#ifdef REMOTE
	rem_osd(osd[0]);
#endif
}

/* Livello del volume, mostrato per un attimo quando si premono i tasti. */
#define VX ((CW - VOL_W) / 2)
#define VY (CH - VOL_H - 26)
static uint32_t volpic[VOL_H][VOL_W];
static volatile int volon;
static double voluntil;
static void vol_show(void)
{
	c_rect(0, 0, VOL_W, VOL_H, RGB(16, 18, 28));
	volume_box(0, 0);
	for (int y = 0; y < VOL_H; y++) memcpy(volpic[y], canvas[y], sizeof volpic[0]);
	volon = 1;
	voluntil = plat_now() + 1.6;
#ifdef REMOTE
	rem_volume(volpic[0]);
#endif
}

/* Colonna sx del gioco portata all'altezza finale, nel verso del pannello. */
static void column(uint32_t *o, const uint32_t *s, int w, int h, int sx, int oh, int rev)
{
	static short y0[CH], fy[CH];
	static int key;
	int soft = cfg.filter == 1, k = h << 13 | oh << 2 | cfg.filter;
	if (k != key) {
		for (int i = 0; i < oh; i++) {
			if (soft) {
				int q = (int)(((i + .5f) * h / oh - .5f) * 256);
				if (q < 0) q = 0;
				y0[i] = q >> 8; fy[i] = q & 255;
				if (y0[i] >= h - 1) { y0[i] = h - 1; fy[i] = 0; }
			} else {
				int q = (int)((long)i * h * 256 / oh);
				y0[i] = q >> 8; fy[i] = (q & 255) > 150;	/* riga scura delle linee CRT */
			}
		}
		key = k;
	}
	const uint32_t *c = s + sx;
	for (int i = 0; i < oh; i++) {
		uint32_t p = c[y0[i] * w];
		if (soft) { if (fy[i]) p = mix(p, c[(y0[i] + 1) * w], fy[i]); }
		else if (cfg.filter == 2 && fy[i]) p = (p >> 1 & 0x7f7f7f) | 0xff000000u;
		o[rev ? oh - 1 - i : i] = p;
	}
}

/* Ingrandisce e ruota: le righe del pannello sono le colonne del gioco. */
static void present(const uint32_t *s, int w, int h)
{
	static int oldw[2], turn;
	static uint32_t col[2][PW], line[PW];
	float a = cfg.aspect == 1 ? 4.f / 3 : cfg.aspect == 2 ? (float)CW / CH : aspect > 0 ? aspect : (float)w / h;
	if (rotation & 1) {	/* giochi verticali: a schermo intero si deformerebbero, restano nelle loro proporzioni */
		if (cfg.aspect == 2) a = aspect > 0 ? aspect : .75f;
		if (a > 1) a = 1 / a;
	}
	int oh = CH, ow = (int)(CH * a + .5f), stride, last = -9;
	uint32_t *p = plat_page(&stride);

	if (ow > CW) { ow = CW; oh = (int)(CW / a + .5f); }
	if (cfg.aspect == 3) {
		int z = CH / h < CW / w ? CH / h : CW / w;
		if (z >= 1) { ow = w * z; oh = h * z; }
	}
	int ox = (CW - ow) / 2, oy = (CH - oh) / 2, key = ow << 13 | oh << 2 | cfg.fps;
	if (redraw > 0) { oldw[turn] = 0; redraw--; }
	if (oldw[turn] != key) {	/* bordi: puliti solo se cambia la misura, per ciascuna pagina */
		memset(p, 0, (size_t)stride * PH * 4);
		oldw[turn] = key;
	}
	turn ^= 1;
	int r90 = plat_rot() == 90, py = r90 ? CH - oy - oh : oy, soft = cfg.filter == 1;
	for (int i = 0; i < ow; i++) {
		uint32_t *d = p + (size_t)(r90 ? ox + i : CW - 1 - (ox + i)) * stride + py;
		if (soft) {
			int q = (int)(((i + .5f) * w / ow - .5f) * 256);
			if (q < 0) q = 0;
			int sx = q >> 8, f = q & 255;
			if (sx >= w - 1) { sx = w - 1; f = 0; }
			if (sx != last) {
				if (sx == last + 1) memcpy(col[0], col[1], oh * 4);
				else column(col[0], s, w, h, sx, oh, r90);
				column(col[1], s, w, h, sx + 1 < w ? sx + 1 : sx, oh, r90);
				last = sx;
			}
			for (int k = 0; k < oh; k++) line[k] = mix(col[0][k], col[1][k], f);
			memcpy(d, line, oh * 4);
		} else {
			int sx = i * w / ow;
			if (sx != last) { column(line, s, w, h, sx, oh, r90); last = sx; }
			memcpy(d, line, oh * 4);
		}
	}
	if (cfg.fps && fpstext[0])
		for (int x = 0; x < OW; x++) {
			uint32_t *d = p + (size_t)(r90 ? CW - OW + x : OW - 1 - x) * stride;
			for (int y = 0; y < OH; y++) d[r90 ? CH - 1 - y : y] = osd[y][x];
		}
	if (volon)
		for (int x = 0; x < VOL_W; x++) {
			uint32_t *d = p + (size_t)(r90 ? VX + x : CW - 1 - VX - x) * stride;
			for (int y = 0; y < VOL_H; y++) d[r90 ? CH - 1 - VY - y : VY + y] = volpic[y][x];
		}
	plat_flip();
}

static void *video_thread(void *arg)
{
	(void)arg;
	pthread_mutex_lock(&mx);
	while (!stop) {
		if (ready < 0) { pthread_cond_wait(&cv, &mx); continue; }
		int n = ready;
		pthread_mutex_unlock(&mx);
		present(frame[n], fw[n], fh[n]);
		shown++;
		pthread_mutex_lock(&mx);
		ready = -1;
	}
	pthread_mutex_unlock(&mx);
	return NULL;
}

/* ---- audio: interpolazione lineare verso 44100 Hz; la scrittura bloccante da' il ritmo ---- */
static double pos, step;
static int16_t prev[2], out[2048][2];
static int outn;

static int sounded;
#ifdef REMOTE
int rem_clock(void);	/* l'emulatore tiene il tempo da solo (PSP) */
#define SELF rem_clock()
#else
#define SELF 0
#endif
#ifdef REMOTE
/* Se il gioco va piu' piano del dovuto l'audio verrebbe a pezzi. Qui si allunga ripetendo tratti brevi, scelti dove
 * la forma d'onda combacia e sfumati tra loro: il suono resta continuo e con la stessa altezza. */
enum { SEG = 1536, OVER = 384, FIND = 512, NEED = SEG + OVER + FIND };
static int16_t fifo[NEED * 3][2], tail[OVER][2];
static int nf, have;
static float tempo = 1;
static long long heard;
static void stretch(const int16_t (*b)[2], int n)
{
	int16_t o[SEG][2];
	heard += n;
	memcpy(fifo[nf], b, n * 4);
	nf += n;
	while (nf >= NEED) {
		int best = 0, d = m27_pcm_delay(), size = m27_pcm_periods * 512;
		float want = d < 0 ? 1 : d / (size * .66f), top_ = 1;
		if (rem_clock()) { want = d < size * .45f ? d / (size * .45f) : d > size * .52f ? 1 + (d / (float)size - .52f) * .5f : 1; top_ = 1.12f; }	/* non deve mai aspettare l'audio */
		tempo += ((want > top_ ? top_ : want < .4f ? .4f : want) - tempo) * .3f;
		if (tempo > .985f && tempo < 1.008f) tempo = 1;
		if (have && tempo != 1) {
			float top = -1e30f;
			for (int k = 0; k < FIND; k += 4) {
				float c = 0, e = 1;
				for (int i = 0; i < OVER; i += 4) {
					float x = fifo[k + i][0] + fifo[k + i][1], y = tail[i][0] + tail[i][1];
					c += x * y; e += x * x;
				}
				c = c * fabsf(c) / e;
				if (c > top) { top = c; best = k; }
			}
		}
		for (int i = 0; i < SEG; i++)
			for (int q = 0; q < 2; q++)
				o[i][q] = have && i < OVER ? (tail[i][q] * (OVER - i) + fifo[best + i][q] * i) / OVER : fifo[best + i][q];
		memcpy(tail, fifo[best + SEG], sizeof tail);
		have = 1;
		int go = tempo == 1 ? best + SEG : (int)(SEG * tempo);
		nf -= go;
		memmove(fifo, fifo[go], nf * 4);
		m27_pcm_write(o[0], SEG);
	}
}
#endif
static void push(int16_t l, int16_t r)
{
	sounded = 1;
	while (pos < 1) {
		int f = (int)(pos * 256);
		out[outn][0] = (prev[0] + ((l - prev[0]) * f >> 8)) * gain >> 12;
		out[outn][1] = (prev[1] + ((r - prev[1]) * f >> 8)) * gain >> 12;
		if (++outn == 256) {
#ifdef REMOTE
			stretch(out, outn);
#else
			m27_pcm_write(out[0], outn);
#endif
			outn = 0;
		}
		pos += step;
	}
	pos -= 1;
	prev[0] = l; prev[1] = r;
}
static void audio1(int16_t l, int16_t r) { push(l, r); }
static size_t audioN(const int16_t *d, size_t n) { for (size_t i = 0; i < n; i++) push(d[2 * i], d[2 * i + 1]); return n; }

static int polled;	/* il quadro in corso ha letto i tasti? ha mandato audio? */
static void inpoll(void) { keys = plat_poll(); polled = 1; }
static int16_t instate(unsigned port, unsigned dev, unsigned idx, unsigned id)
{
	static const signed char m[16] = {K_B, K_Y, K_SELECT, K_START, K_UP, K_DOWN, K_LEFT, K_RIGHT,
		K_A, K_X, K_L1, K_R1, K_L2, K_R2, -1, -1};
	(void)idx;
	if (!port && dev == RETRO_DEVICE_JOYPAD && (id == 14 || id == 15))	/* L3 e R3: SELECT + X e SELECT + Y (tastiera a schermo in DOS) */
		return keys >> K_SELECT & keys >> (id == 14 ? K_X : K_Y) & 1;
	if (port || dev != RETRO_DEVICE_JOYPAD || id > 15 || m[id] < 0) return 0;
	return keys >> m[id] & 1;
}

/* ---- file ---- */
static void *slurp(const char *p, size_t *n)
{
	FILE *f = fopen(p, "rb");
	void *b = NULL;
	long l;
	if (!f) return NULL;
	fseek(f, 0, SEEK_END);
	l = ftell(f);
	rewind(f);
	if (l > 0 && (b = malloc(l + 4)) && fread(b, 1, l, f) != (size_t)l) { free(b); b = NULL; }
	*n = l;
	fclose(f);
	return b;
}
static int spit(const char *p, const void *b, size_t n)
{
	char t[600];
	snprintf(t, sizeof t, "%s.tmp", p);
	FILE *f = fopen(t, "wb");
	if (!f) return -1;
	int ok = fwrite(b, 1, n, f) == n;
	fflush(f);
	fsync(fileno(f));
	if (fclose(f) || !ok) { unlink(t); return -1; }
	return rename(t, p);
}
static unsigned u16(const uint8_t *p) { return p[0] | p[1] << 8; }
static unsigned u32(const uint8_t *p) { return u16(p) | u16(p + 2) << 16; }

static uint32_t crc(const uint8_t *p, size_t n)
{
	static uint32_t t[256];
	uint32_t c = ~0u;
	if (!t[1]) for (int i = 0; i < 256; i++) { uint32_t x = i; for (int k = 0; k < 8; k++) x = x & 1 ? x >> 1 ^ 0xedb88320u : x >> 1; t[i] = x; }
	while (n--) c = t[(c ^ *p++) & 255] ^ c >> 8;
	return ~c;
}

/* Estrae dal .zip il file piu' grande e ne verifica il CRC. */
static uint8_t *unzip(const uint8_t *z, size_t n, size_t *on, char *inner, size_t in_n)
{
	size_t e = n < 22 ? 0 : n - 22, best = 0;
	unsigned bs = 0;
	while (e && u32(z + e) != 0x06054b50) e--;
	if (n < 22 || u32(z + e) != 0x06054b50) return NULL;
	unsigned cnt = u16(z + e + 10);
	size_t c = u32(z + e + 16);
	for (unsigned i = 0; i < cnt && c + 46 <= n && u32(z + c) == 0x02014b50; i++) {
		if (u32(z + c + 24) > bs) { bs = u32(z + c + 24); best = c; }
		c += 46 + u16(z + c + 28) + u16(z + c + 30) + u16(z + c + 32);
	}
	if (!bs || bs > 64u << 20) return NULL;
	size_t l = u32(z + best + 42), nl = u16(z + best + 28);
	if (l + 30 > n || best + 46 + nl > n) return NULL;
	size_t d = l + 30 + u16(z + l + 26) + u16(z + l + 28);
	unsigned long cl = u32(z + best + 20), ol = bs;
	if (d + cl > n) return NULL;
	uint8_t *o = malloc(bs + 4);
	if (!o) return NULL;
	if (u16(z + best + 10) == 0 && cl == bs) memcpy(o, z + d, bs);
	else if (u16(z + best + 10) != 8 || puff(o, &ol, z + d, &cl) || ol != bs) { free(o); return NULL; }
	if (crc(o, bs) != u32(z + best + 16)) { fprintf(stderr, "CRC errato\n"); free(o); return NULL; }
	snprintf(inner, in_n, "%.*s", (int)nl, z + best + 46);
	*on = bs;
	return o;
}

static void fail(int id)
{
	fprintf(stderr, "ERRORE: %s\n", tr(id));
	c_rect(0, 0, CW, CH, RGB(44, 16, 20));
	centered(CW / 2, 210, tr(id), 34, WHITE, 960);
	centered(CW / 2, 268, name, 24, GREY, 960);
	centered(CW / 2, 380, tr(T_ANYKEY), 24, ACCENT, 960);
	c_show();
	while (!plat_quit && plat_wait_key(500) < 0) ;
	plat_close();
	exit(1);
}

static int state(int save)
{
	char p[600];
	size_t n = retro_serialize_size(), m = 0;
	snprintf(p, sizeof p, BASE "/salvataggi/%s.stato", name);
	int ok = 0;
#ifdef REMOTE
	fprintf(stderr, "%s stato: %s\n", save ? "salva" : "carica", (ok = rem_state(save, p)) ? "ok" : "FALLITO");
	return ok;
#endif
	if (save) {
		void *b = calloc(1, n ? n : 1);
		ok = n && b && retro_serialize(b, n) && spit(p, b, n) == 0;
		free(b);
	} else {
		void *b = slurp(p, &m);
		ok = b && retro_unserialize(b, m);
		free(b);
	}
	fprintf(stderr, "%s stato: %s\n", save ? "salva" : "carica", ok ? "ok" : "FALLITO");
	return ok;
}

static void set_gain(void) { gain = cfg.volume ? 82 + cfg.volume * cfg.volume * 4014 / 10000 : 0; }	/* 4096 = pieno; ogni 5% si deve sentire */

/* Aspetta che il thread video sia fermo, poi lo schermo e' libero per il menu. */
static void video_idle(void)
{
	for (;;) {
		pthread_mutex_lock(&mx);
		int r = ready;
		pthread_mutex_unlock(&mx);
		if (r < 0) return;
		usleep(2000);
	}
}

/* Menu di pausa; ritorna 1 per uscire dal gioco. */
static int pause_menu(void)
{
	static const signed char it[] = {-1, -2, -3, O_ASPECT, O_FILTER, O_VOLUME, O_BRIGHT, O_FPS, -4, -5};
	static const short lab[] = {0, T_CONTINUE, T_SAVE, T_LOAD, T_RESET, T_QUIT};
	static uint32_t back[CH][CW];
	const int n = sizeof it;
	int sel = 0, out = -1, last = !writing, w = fw[last], h = fh[last];
	const char *note = NULL;
	char ft[120];

	video_idle();
	m27_pcm_stop();
#ifdef REMOTE
	plat_retake();
#endif
	for (int y = 0; y < CH; y++)
		for (int x = 0; x < CW; x++)
			back[y][x] = w && h ? mix(frame[last][y * h / CH * w + x * w / CW], RGB(12, 14, 22), 232) : RGB(12, 14, 22);
	while (plat_poll() && !plat_quit) usleep(10000);	/* attende il rilascio */
	while (plat_wait_key(0) >= 0) ;
	while (out < 0 && !plat_quit) {
		memcpy(canvas, back, sizeof canvas);
		text(110, 16, tr(T_PAUSE), 34, WHITE, 0);
		float tw = ui_width(name, 22);
		text(914 - (tw > 560 ? 560 : tw), 24, name, 22, GREY, 560);
		for (int i = 0; i < n; i++)
			row(66 + i * 45, it[i] < 0 ? tr(lab[-it[i]]) : opt_label(it[i]), it[i] < 0 ? NULL : opt_value(it[i], 0),
			    it[i] < 0 ? -1 : opt_bar(it[i]), i == sel);
		if (note) centered(CW / 2, 520, note, 24, ACCENT, 900);
		snprintf(ft, sizeof ft, "A|%s|B|%s", tr(T_SELECT), tr(T_CONTINUE));
		footer(ft);
		c_show();
		int k;
		while ((k = plat_wait_key(500)) < 0 && !plat_quit) ;
		note = NULL;
		int o = it[sel];
		switch (k) {
		case K_UP: sel = (sel + n - 1) % n; break;
		case K_DOWN: sel = (sel + 1) % n; break;
		case K_LEFT: if (o >= 0) opt_value(o, -1); break;
		case K_RIGHT: if (o >= 0) opt_value(o, 1); break;
		case K_B: case K_START: out = 0; break;
		case K_A:
			if (o >= 0) opt_value(o, 1);
			else if (o == -1) out = 0;
			else if (o == -2) note = tr(state(1) ? T_SAVED : T_FAILED);
			else if (o == -3) { if (state(0)) out = 0; else note = tr(T_FAILED); }
			else if (o == -4) { retro_reset(); out = 0; }
			else out = 1;
			break;
		}
	}
	cfg_save();
	set_gain();
	while (plat_poll() && !plat_quit) usleep(10000);
	redraw = 2;
	outn = 0;
	if (out != 1) m27_pcm_start(OUTRATE);
	return out == 1;
}

int main(int c, char **a)
{
	struct retro_system_info si;
	struct retro_game_info g = {0};
	char srm[600], inner[256] = "", full[900];
	pthread_t th;
	size_t n = 0;

	if (c < 2) return fprintf(stderr, "uso: %s ROM\n", a[0]), 2;
	setvbuf(stderr, NULL, _IOLBF, 0);
#ifdef REMOTE
	m27_pcm_periods = 12;
#endif
	const char *b = strrchr(a[1], '/');
	snprintf(name, sizeof name, "%s", b ? b + 1 : a[1]);
	mkdir(BASE "/salvataggi", 0755);
	mkdir(BASE "/bios", 0755);
	if (ui_init(NULL) < 0) return 1;
	cfg_load();
	set_gain();
	if (plat_open() < 0) return 1;
	make_lut();

	uint8_t *rom = NULL, magic[4] = {0};
	FILE *mf = fopen(a[1], "rb");
	if (!mf || fread(magic, 1, 4, mf) != 4) fail(T_BADROM);
	fclose(mf);
	memset(&si, 0, sizeof si);
	retro_get_system_info(&si);
	/* arcade e DOS vogliono lo zip intero; PS1 legge il disco dal file: niente copia in memoria */
	int zip = !memcmp(magic, "PK\3\4", 4), raw = si.block_extract || (si.valid_extensions && strstr(si.valid_extensions, "zip"));
	snprintf(full, sizeof full, "%s", a[1]);
	if (!(si.need_fullpath && (raw || !zip)) && !(rom = slurp(a[1], &n))) fail(T_BADROM);
	if (zip && !raw) {
		uint8_t *u = unzip(rom, n, &n, inner, sizeof inner);
		free(rom);
		if (!(rom = u)) fail(T_BADZIP);
		b = strrchr(inner, '/');
		snprintf(full, sizeof full, BASE "/tmp_%s", b ? b + 1 : inner);
	}
	retro_set_environment(env);
	retro_set_video_refresh(video);
	retro_set_audio_sample(audio1);
	retro_set_audio_sample_batch(audioN);
	retro_set_input_poll(inpoll);
	retro_set_input_state(instate);
	retro_init();
	g.path = full;
	g.data = rom;
	g.size = n;
	int tmp = 0;
	if (si.need_fullpath && inner[0]) tmp = spit(full, rom, n) == 0;
	if (!retro_load_game(&g)) {
#ifdef REMOTE
		plat_retake();
#endif
		if (tmp) unlink(full);
		for (int i = 2; i < c; i++) {	/* prova con gli emulatori di riserva, saltando quelli non installati */
			char next[200];
			snprintf(next, sizeof next, BASE "/m27_%s", a[i]);
			if (access(next, X_OK)) continue;
			fprintf(stderr, "%s non riconosce %s: provo %s\n", si.library_name, name, a[i]);
			plat_close();
			execv(next, (char *[]){next, a[1], a[i + 1], i + 1 < c ? a[i + 2] : NULL, NULL});
			plat_open();
		}
		fail(T_UNSUP);
	}
	retro_get_system_av_info(&av);
	aspect = av.geometry.aspect_ratio;
	step = av.timing.sample_rate / OUTRATE;
	retro_set_controller_port_device(0, RETRO_DEVICE_JOYPAD);
	fprintf(stderr, "%s %s: %s  %.2f fps  %.0f Hz\n", si.library_name, si.library_version, name, av.timing.fps, av.timing.sample_rate);

	snprintf(srm, sizeof srm, BASE "/salvataggi/%s.srm", name);
	size_t sn = retro_get_memory_size(RETRO_MEMORY_SAVE_RAM), m = 0;
	uint8_t *sr = retro_get_memory_data(RETRO_MEMORY_SAVE_RAM), *old = slurp(srm, &m);
	if (old && sr && sn) memcpy(sr, old, m < sn ? m : sn);
	free(old);
	uint32_t scrc = sr && sn ? crc(sr, sn) : 0;

	m27_pcm_start(OUTRATE);
	pthread_create(&th, NULL, video_thread, NULL);
	double mark = plat_now(), fmark = mark, hold = 0;
	uint32_t was = 0;
	while (!plat_quit) {
		polled = sounded = 0;
		retro_run();
		if (!polled) keys = plat_poll();	/* schermate ferme: si deve poter uscire lo stesso */
		if (!sounded && !SELF) usleep(12000);		/* senza audio nessuno da' il ritmo */
		frames++;
		uint32_t dn = keys & ~was;
		was = keys;
		if (keys >> K_SELECT & 1) {
			if (dn >> K_R1 & 1) state(1);
			if (dn >> K_L1 & 1) state(0);
		}
		static double vrep;	/* tasto del volume tenuto premuto: si ripete */
		uint32_t vk = dn;
		if (dn & (1u << K_VOLUP | 1u << K_VOLDN)) vrep = plat_now() + .35;
		else if ((keys & (1u << K_VOLUP | 1u << K_VOLDN)) && plat_now() >= vrep) { vrep = plat_now() + .08; vk = keys; }
		if (vk >> K_VOLUP & 1) { opt_value(O_VOLUME, 1); set_gain(); vol_show(); }
		if (vk >> K_VOLDN & 1) { opt_value(O_VOLUME, -1); set_gain(); vol_show(); }
		if (volon && plat_now() > voluntil) {
			volon = 0;
			redraw = 2;
#ifdef REMOTE
			rem_volume(NULL);
#endif
		}
		total++;
		if (plat_now() - fmark >= 1) {
			double f = total / (plat_now() - fmark);
			total = 0;
			fmark = plat_now();
			if (cfg.fps) { snprintf(fpstext, sizeof fpstext, "%.0f", f); osd_make(); }
		}
		if (!(keys >> K_START & 1)) hold = 0;
		else if (!hold) hold = plat_now();
		/* pausa: START tenuto premuto, SELECT + START oppure tasto MENU */
		if ((hold && plat_now() - hold > 1) || (keys >> K_SELECT & keys >> K_START & 1) || (dn >> K_MENU & 1)) {
			hold = 0;
			if (pause_menu()) break;
			was = keys = 0;
			mark = fmark = plat_now();
			frames = shown = total = 0;
		}
		if (plat_now() - mark >= 10) {
			double dt = plat_now() - mark;
#ifdef REMOTE
			rem_stats(dt, frames, heard);
			heard = 0;
#else
			fprintf(stderr, "emulati %.1f/s mostrati %.1f/s\n", frames / dt, shown / dt);
#endif
			frames = shown = 0;
			mark = plat_now();
			if (sr && sn && crc(sr, sn) != scrc) { scrc = crc(sr, sn); spit(srm, sr, sn); }
		}
	}
	
	pthread_mutex_lock(&mx);
	stop = 1;
	pthread_cond_signal(&cv);
	pthread_mutex_unlock(&mx);
	pthread_join(th, NULL);
	if (sr && sn && crc(sr, sn) != scrc) spit(srm, sr, sn);
	retro_unload_game();
	retro_deinit();
	if (tmp) unlink(full);
	cfg_save();
#ifdef REMOTE
	if (rem_dead()) { plat_quit = 0; plat_retake(); fail(T_FAILED); }
#endif
	plat_close();
	return 0;
}
