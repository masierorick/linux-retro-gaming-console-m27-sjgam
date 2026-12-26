#define _GNU_SOURCE
/* M27: interfaccia grafica con copertine. */
#include "ui.h"
#include <ctype.h>
#include <dirent.h>
#include <math.h>
#include <pthread.h>
#include <linux/input.h>
#include <sys/ioctl.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <sys/wait.h>
#include <unistd.h>
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_MAX_DIMENSIONS 3000
#include "stb_image.h"


__asm__(".section .rodata\n.balign 4\n.globl f_cjk\nf_cjk:\n.incbin \"cjk.ttf\"\n.previous\n");
extern const unsigned char f_cjk[];
__asm__(".section .rodata\n.balign 4\n.globl arcnames\narcnames:\n.incbin \"nomi.txt\"\n.byte 0\n.globl titles\ntitles:\n.incbin \"titoli.txt\"\n.byte 0\n.previous\n");
extern const char arcnames[], titles[];
__asm__(".section .rodata\n.balign 4\n.globl logo1\n.globl logo1e\nlogo1:\n.incbin \"../logo/l1.png\"\nlogo1e:\n.previous\n");
extern const unsigned char logo1[], logo1e[];
__asm__(".section .rodata\n.balign 4\n.globl logo2\n.globl logo2e\nlogo2:\n.incbin \"../logo/l2.png\"\nlogo2e:\n.previous\n");
extern const unsigned char logo2[], logo2e[];
__asm__(".section .rodata\n.balign 4\n.globl logo3\n.globl logo3e\nlogo3:\n.incbin \"../logo/l3.png\"\nlogo3e:\n.previous\n");
extern const unsigned char logo3[], logo3e[];
__asm__(".section .rodata\n.balign 4\n.globl logo4\n.globl logo4e\nlogo4:\n.incbin \"../logo/l4.png\"\nlogo4e:\n.previous\n");
extern const unsigned char logo4[], logo4e[];
__asm__(".section .rodata\n.balign 4\n.globl logo5\n.globl logo5e\nlogo5:\n.incbin \"../logo/l5.png\"\nlogo5e:\n.previous\n");
extern const unsigned char logo5[], logo5e[];
__asm__(".section .rodata\n.balign 4\n.globl logo6\n.globl logo6e\nlogo6:\n.incbin \"../logo/l6.png\"\nlogo6e:\n.previous\n");
extern const unsigned char logo6[], logo6e[];


static const char *roms = "/mnt/external_sd/roms";
typedef struct { const char *title, *maker, *dir, *exe, *ext; uint32_t col; } Sys;
static const Sys sys[] = {
	{"", "", "", "", "", RGB(214, 150, 40)},
	{"", "", "ALL GAMES", "", "", RGB(60, 110, 90)},
	{"NES", "Nintendo", "nes", "nes", "nes zip unf", RGB(196, 52, 52)},
	{"Famicom", "Nintendo", "FC", "nes", "nes zip unf", RGB(170, 40, 70)},
	{"NES - Hack", NULL, "nesh", "nes", "nes zip unf", RGB(180, 80, 50)},
	{"Super Nintendo", "Nintendo", "snes", "snes", "sfc smc zip", RGB(116, 84, 190)},
	{"Super Famicom", "Nintendo", "sfc", "snes", "sfc smc zip", RGB(60, 120, 170)},
	{"Mega Drive", "Sega", "megadrive", "md", "md smd bin gen zip", RGB(40, 90, 190)},
	{"Genesis", "Sega", "genesis", "md", "md smd bin gen zip", RGB(50, 70, 150)},
	{"Genesis - Hack", NULL, "GENH", "md", "md smd bin gen zip", RGB(70, 60, 140)},
	{"Master System", "Sega", "MASTERSYSTEM", "md", "sms zip", RGB(190, 50, 60)},
	{"Game Gear", "Sega", "gamegear", "md", "gg zip", RGB(30, 130, 150)},
	{"Game Boy", "Nintendo", "gb", "gb", "gb zip", RGB(110, 135, 50)},
	{"Game Boy Color", "Nintendo", "gbc", "gb", "gbc gb zip", RGB(150, 60, 160)},
	{"Game Boy Advance", "Nintendo", "gba", "gba", "gba zip", RGB(80, 70, 180)},
	{"GBA - Hack", NULL, "GBAH", "gba", "gba zip", RGB(100, 60, 150)},
	{"Arcade", "Sala giochi", "arcade", "fba m03 neo", "zip", RGB(190, 50, 90)},
	{"CPS-1", "Arcade", "cps1", "fba m03 neo", "zip", RGB(40, 90, 180)},
	{"CPS-2", "Arcade", "cps2", "fba m03 neo", "zip", RGB(50, 80, 190)},
	{"CPS-3", "Arcade", "cps3", "fba m03 neo", "zip", RGB(180, 50, 50)},
	{"FB Neo", "Arcade", "fbneo", "fba m03 neo", "zip", RGB(40, 80, 170)},
	{"MAME", "Arcade", "mame", "m03 fba neo", "zip", RGB(40, 110, 190)},
	{"PlayStation", "Sony", "psx", "psx", "chd pbp cue iso img", RGB(90, 90, 110)},
	{"Nintendo 64", "Nintendo", "n64", "n64", "n64 z64 v64", RGB(180, 90, 50)},	/* @: si apre con l'app Android */
	{"PSP", "Sony", "psp", "psp", "cso iso pbp", RGB(170, 60, 130)},
	{"Dreamcast", "Sega", "DREAMCAST", "dc", "chd cdi gdi cue", RGB(180, 60, 50)},
	{"PC Engine", "NEC", "pcengine", "pce", "pce zip", RGB(190, 60, 120)},
	{"PC Engine CD", "NEC", "PCENGINECD", "pce", "pce cue chd zip", RGB(190, 60, 60)},
	{"Neo Geo Pocket", "SNK", "NGP", "ngp", "ngp ngc zip", RGB(60, 100, 180)},
	{"Neo Geo Pocket Color", "SNK", "ngpc", "ngp", "ngc ngp zip", RGB(200, 110, 50)},
	{"WonderSwan", "Bandai", "WONDERSWAN", "ws", "ws wsc zip", RGB(190, 100, 50)},
	{"WonderSwan Color", "Bandai", "WONDERSWANCOLOR", "ws", "wsc ws zip", RGB(180, 60, 130)},
	{"Atari 2600", "Atari", "atari2600", "a26", "a26 bin zip", RGB(50, 140, 110)},
	{"Atari 5200", "Atari", "atari5200", "a52", "a52 bin zip", RGB(180, 60, 50)},
	{"Atari 7800", "Atari", "atari7800", "a78", "a78 bin zip", RGB(190, 100, 50)},
	{"Atari Lynx", "Atari", "atarilynx", "lynx", "lnx lyx zip", RGB(200, 110, 60)},
	{"MS-DOS", "PC", "DOS", "dos", "zip dosz", RGB(50, 140, 120)},
	{"", "", "", "", "", RGB(90, 104, 130)},
};
#define NSYS (int)(sizeof sys / sizeof *sys)
#define SETTINGS (NSYS - 1)
#define ALL 1		/* tutti i giochi; i sistemi veri vanno da ALL + 1 a SETTINGS - 1 */
#define FOOT 46		/* fascia in fondo al riquadro con il numero di giochi */
static const char *title(int s) { return s == 0 ? tr(T_RECENT) : s == ALL ? tr(T_ALL) : s == SETTINGS ? tr(T_SETTINGS) : sys[s].title; }
static const char *maker(int s) { return s == 0 ? tr(T_RESUME_SUB) : s == ALL ? tr(T_ALL_SUB) : s == SETTINGS ? tr(T_SETTINGS_SUB) : sys[s].maker ? sys[s].maker : tr(T_HACK); }

/* ---------- forme ---------- */
static void background(uint32_t c)
{
	static uint32_t cur;
	static float r = 20, g = 24, b = 34;
	(void)cur;
	r += ((c & 255) - r) * .22f; g += ((c >> 8 & 255) - g) * .22f; b += ((c >> 16 & 255) - b) * .22f;
	for (int y = 0; y < CH; y++) {
		float t = (float)y / CH, k = .42f * (1 - t) + .06f * t;
		uint32_t p = RGB((int)(r * k + 10), (int)(g * k + 11), (int)(b * k + 16));
		for (int x = 0; x < CW; x++) canvas[y][x] = p;
	}
}

/* ---------- immagini: un thread le carica, la grafica non aspetta mai ---------- */
typedef struct { uint32_t *p; int w, h; } Img;
static Img img_load(const char *path, int mw, int mh, float rad)
{
	Img o = {0};
	int w, h, n;
	uint8_t *s = stbi_load(path, &w, &h, &n, 4);
	if (!s) return o;
	float k = fminf((float)mw / w, (float)mh / h);
	if (k > 2.5f) k = 2.5f;
	o.w = fmaxf(1, w * k); o.h = fmaxf(1, h * k);
	if (!(o.p = malloc((size_t)o.w * o.h * 4))) { stbi_image_free(s); o.w = 0; return o; }
	for (int y = 0; y < o.h; y++) {
		int y0 = (long)y * h / o.h, y1 = (long)(y + 1) * h / o.h;
		if (y1 <= y0) y1 = y0 + 1;
		for (int x = 0; x < o.w; x++) {
			int x0 = (long)x * w / o.w, x1 = (long)(x + 1) * w / o.w;
			if (x1 <= x0) x1 = x0 + 1;
			unsigned r = 0, g = 0, b = 0, a = 0, c = (x1 - x0) * (y1 - y0);
			for (int j = y0; j < y1; j++)
				for (int i = x0; i < x1; i++) {
					uint8_t *q = s + 4 * ((size_t)j * w + i);
					r += q[0] * q[3]; g += q[1] * q[3]; b += q[2] * q[3]; a += q[3];
				}
			unsigned al = (unsigned)(a / c * corner(x, y, o.w, o.h, rad));
			if (!a) a = 1;
			o.p[y * o.w + x] = al << 24 | b / a << 16 | g / a << 8 | r / a;
		}
	}
	stbi_image_free(s);
	return o;
}
static void blit(const Img *m, int x, int y, int dim)
{
	for (int j = 0; j < m->h; j++) {
		if (y + j < 0 || y + j >= CH) continue;
		uint32_t *d = canvas[y + j] + x;
		const uint32_t *s = m->p + j * m->w;
		int i = x < 0 ? -x : 0, e = x + m->w > CW ? CW - x : m->w;
		for (; i < e; i++) {
			unsigned a = s[i] >> 24;
			if (!a) continue;
			uint32_t c = s[i] | 0xff000000u;
			if (dim) c = (c >> 1 & 0x7f7f7f) | 0xff000000u;
			d[i] = a >= 254 ? c : mix(d[i], c, a);
		}
	}
}

#define NCACHE 72
#define NWANT 40
typedef struct { char key[420]; Img im; int state, used; } Ent;	/* 1 in corso, 2 pronta, 3 assente */
static Ent cache[NCACHE];
static struct { char key[420]; int w, h; } want[NWANT];
static int nwant, tick, fresh;
static volatile int playing;	/* durante un gioco non si legge la microSD per contare */
static int counts[NSYS], counted[NSYS];	/* counted: 1 letto dal file della volta prima, 2 contato adesso */
#define COUNTS BASE "/conteggi.txt"
static pthread_mutex_t mx = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t cv = PTHREAD_COND_INITIALIZER;

static int has_ext(const char *f, const char *ext)
{
	const char *e = strrchr(f, '.');
	if (!e || f[0] == '.') return 0;
	size_t n = strlen(++e);
	for (const char *p = ext; *p; ) {
		size_t l = strcspn(p, " ");
		if (l == n && !strncasecmp(p, e, n)) return 1;
		p += l + (p[l] == ' ');
	}
	return 0;
}

static int arcade(int s) { return strstr(sys[s].exe, "fba") != NULL; }
/* nel mucchio degli arcade: archivi di sistema, non giochi */
static int bios(int s, const char *f) { return arcade(s) && (!strcmp(f, "neogeo.zip") || !strcmp(f, "pgm.zip")); }
/* cerca k in un elenco ordinato "nome<TAB>titolo"; "" se manca */
static const char *lookup(const char *list, const char *k)
{
	static char o[200];
	size_t lo = 0, hi = strlen(list);
	while (lo < hi) {
		size_t m = (lo + hi) / 2;
		while (m > lo && list[m - 1] != '\n') m--;
		const char *l = list + m, *t = strchr(l, '\t'), *e = strchr(l, '\n');
		int c = strncmp(k, l, t - l);
		if (!c) c = (unsigned char)k[t - l];
		if (!c) { snprintf(o, sizeof o, "%.*s", (int)(e - t - 1), t + 1); return o; }
		if (c < 0) hi = m; else lo = e + 1 - list;
	}
	return "";
}
static const char *arcname(const char *k) { return lookup(arcnames, k); }	/* nome vero di una rom arcade */

/* Nomi scritti in cinese, giapponese o coreano: prima la tabella titoli.txt, poi en_US di gamelist.xml sulla microSD. */
static int asian(const char *f)
{
	for (const unsigned char *p = (const unsigned char *)f; *p; p++)
		if (*p >= 0xe3 && *p <= 0xed && (p[1] & 0xc0) == 0x80 && (p[2] & 0xc0) == 0x80) return 1;
	return 0;
}
static void unxml(char *s)
{
	static const char *const e[] = {"&amp;", "&apos;", "&quot;", "&lt;", "&gt;", "&#39;"};
	char *o = s;
	while (*s) {
		int i = 0;
		if (*s == '&') while (i < 6 && strncmp(s, e[i], strlen(e[i]))) i++; else i = 6;
		if (i < 6) { *o++ = "&'\"<>'"[i]; s += strlen(e[i]); } else *o++ = *s++;
	}
	*o = 0;
}
static int tag(const char *a, const char *end, const char *name, char *o, size_t n)
{
	char t[32];
	int k = snprintf(t, sizeof t, "<%s>", name);
	const char *p = memmem(a, end - a, t, k), *q;
	if (!p || !(q = memchr(p + k, '<', end - p - k)) || (size_t)(q - p - k) >= n) return 0;
	memcpy(o, p + k, q - p - k);
	o[q - p - k] = 0;
	unxml(o);
	return 1;
}
static char *glist;		/* gamelist.xml dell'ultimo sistema che ne ha avuto bisogno */
static size_t glen;
static int gsys = -1;
static void glist_free(void) { free(glist); glist = NULL; glen = 0; gsys = -1; }
static int gamelist(int s, const char *file, char *o, size_t n)
{
	char p[500];
	if (gsys != s) {
		glist_free();
		gsys = s;
		snprintf(p, sizeof p, "%s/%s/gamelist.xml", roms, sys[s].dir);
		FILE *f = fopen(p, "rb");
		if (f) {
			fseek(f, 0, SEEK_END);
			long l = ftell(f);
			rewind(f);
			if (l > 0 && l < 16 << 20 && (glist = malloc(l + 1))) { glen = fread(glist, 1, l, f); glist[glen] = 0; }
			fclose(f);
		}
	}
	const char *a = glist, *e = glist + glen, *z;
	while (a && a < e && (a = memmem(a, e - a, "<game>", 6)) && (z = memmem(a, e - a, "</game>", 7))) {
		if (tag(a, z, "path", p, sizeof p) && !strcmp(strrchr(p, '/') ? strrchr(p, '/') + 1 : p, file)) {
			if (!tag(a, z, "en_US", p, sizeof p)) return 0;
			char *t = p;
			while (isdigit((unsigned char)*t)) t++;		/* davanti c'e' il numero del gioco */
			if (*t != ' ') t = p;
			while (*t == ' ') t++;
			if (!*t || asian(t)) return 0;
			snprintf(o, n, "%s", t);
			return 1;
		}
		a = z;
	}
	return 0;
}
static void english(int s, const char *file, char *n, size_t len)	/* n: nome senza estensione, sostituito se c'e' il titolo */
{
	char k[340];
	if (!asian(n)) return;
	snprintf(k, sizeof k, "%s/%s", sys[s].dir, n);
	const char *t = lookup(titles, k);
	if (*t) snprintf(n, len, "%s", t);
	else gamelist(s, file, n, len);
}
static void count_games(int s)
{
	char p[500];
	struct dirent *e;
	int n = 0;
	snprintf(p, sizeof p, "%s/%s", roms, sys[s].dir);
	DIR *d = opendir(p);
	while (d && (e = readdir(d))) n += has_ext(e->d_name, sys[s].ext) && !bios(s, e->d_name);
	if (d) closedir(d);
	counts[s] = n;
	counted[s] = 2;
}
static void counts_load(void)
{
	char l[100], *t;
	FILE *f = fopen(COUNTS, "r");
	while (f && fgets(l, sizeof l, f))
		if ((t = strchr(l, '\t'))) {
			*t = 0;
			for (int i = ALL + 1; i < SETTINGS; i++) if (!strcmp(l, sys[i].dir)) { counts[i] = atoi(t + 1); counted[i] = 1; }
		}
	if (f) fclose(f);
}
static void counts_save(void)
{
	FILE *f = fopen(COUNTS, "w");
	if (!f) return;
	for (int i = ALL + 1; i < SETTINGS; i++) fprintf(f, "%s\t%d\n", sys[i].dir, counts[i]);
	fclose(f);
}
/* numero da mostrare nel riquadro; -1 se non ancora noto */
static int howmany(int s)
{
	int n = 0;
	if (s != ALL) return counted[s] ? counts[s] : -1;
	for (int i = ALL + 1; i < SETTINGS; i++) { if (!counted[i]) return -1; n += counts[i]; }
	return n;
}
/* Icona a tutto riquadro: cerca il disegno vero (ignora margini, ombre, aloni e puntini isolati), lo ingrandisce
 * in proporzione e centra quello, non l'immagine. Se arriva ai bordi copre tutto il riquadro. */
static int same(const uint8_t *a, const uint8_t *b, int t)
{
	return abs(a[0] - b[0]) < t && abs(a[1] - b[1]) < t && abs(a[2] - b[2]) < t;
}
/* primo e ultimo elemento con abbastanza disegno */
static void span(const int *c, int n, int min, int *a, int *b)
{
	*a = 0; *b = n;
	while (*a < n && c[*a] < min) ++*a;
	while (*b > *a && c[*b - 1] < min) --*b;
	if (*b - *a < 8) { *a = 0; *b = n; }
}
/* Icone originali: quadrato sfumato in verticale, periferica nella meta' alta e spazio vuoto sotto per il nome.
 * Ricava il colore di ogni riga dai bordi sinistro e destro; torna 0 se l'immagine non e' fatta cosi'. */
static int gradient(const uint8_t *s, int w, int h, uint8_t (*row)[4])
{
	int good = 0, last = -1, seen = 0;
	for (int y = 0; y < h; y++) {
		const uint8_t *p = s + 4 * (size_t)y * w;
		int a = 0, b = w - 1;
		while (a < w && p[a * 4 + 3] < 250) a++;
		while (b > a && p[b * 4 + 3] < 250) b--;
		row[y][3] = 0;
		if (b - a < w / 2) continue;
		a += 2; b -= 2;
		seen++;
		if (!same(p + a * 4, p + b * 4, 16)) continue;
		if (last >= 0 && y - last < 4 && !same(p + a * 4, row[last], 16)) continue;
		for (int q = 0; q < 3; q++) row[y][q] = (p[a * 4 + q] + p[b * 4 + q]) / 2;
		row[y][3] = 255;
		last = y; good++;
	}
	if (seen < h * 9 / 10 || good < seen * 9 / 10) return 0;
	for (int y = 1; y < h; y++) if (!row[y][3]) memcpy(row[y], row[y - 1], 4);
	for (int y = h - 2; y >= 0; y--) if (!row[y][3]) memcpy(row[y], row[y + 1], 4);
	return 1;
}
static Img icon_fill(const char *path, int cw, int ch)
{
	Img o = {0};
	int w, h, n, x0 = 0, y0 = 0, x1, y1;
	uint8_t *s = stbi_load(path, &w, &h, &n, 4);
	if (!s) return o;
#define PX(x, y) (s + 4 * ((size_t)(y) * w + (x)))
	uint8_t *k4[4] = {PX(0, 0), PX(w - 1, 0), PX(0, h - 1), PX(w - 1, h - 1)}, bg[4];
	int clear = 0, plain = 0;			/* angoli trasparenti; fondo di un solo colore */
	memcpy(bg, k4[0], 4);
	for (int i = 0; i < 4; i++) clear += k4[i][3] < 100;
	clear = clear >= 2;
	for (int i = 0; i < 4 && !clear && !plain; i++) {
		int m = 0;
		for (int j = 0; j < 4; j++) m += same(k4[i], k4[j], 20);
		if (m >= 3) { plain = 1; memcpy(bg, k4[i], 4); }
	}
	x1 = w; y1 = h;
	uint8_t (*row)[4] = malloc((size_t)h * 4);
	int grad = row && gradient(s, w, h, row);
	float full = 1;					/* quanta parte del rettangolo e' disegnata */
	if (grad || clear || plain) {
		int *cx = calloc(w, sizeof(int)), *cy = calloc(h, sizeof(int));
		size_t tot = 0;
		if (cx && cy) {
			for (int y = 0; y < h; y++)
				for (int x = 0; x < w; x++) {
					const uint8_t *q = PX(x, y);
					if (grad ? q[3] >= 250 && !same(row[y], q, 48) : q[3] >= 100 && (clear || !same(bg, q, 36))) { cx[x]++; cy[y]++; tot++; }
				}
			span(cx, w, 2 + h / 60, &x0, &x1);
			span(cy, h, 2 + w / 60, &y0, &y1);
			full = (float)tot / ((float)(x1 - x0) * (y1 - y0));
		}
		free(cx); free(cy);
	}
	int iw = x1 - x0, ih = y1 - y0;
	float kc = fmaxf((float)cw / iw, (float)ch / ih), kf = fminf((float)cw / iw, (float)ch / ih), k = kf;
	int opaque = !clear && bg[3] > 200, trimmed = plain || (clear && full < .86f);
	if (grad) k = fminf(cw * .88f / iw, (ch - FOOT) * .86f / ih);
	else if (kf / kc > .70f && !trimmed) k = kc;		/* al massimo il 30% fuori, e solo se il disegno e' un rettangolo pieno */
	else if (trimmed) k = fminf(cw * .92f / iw, (ch - FOOT) * .9f / ih);		/* sagoma: tutta visibile, quasi a filo */
	unsigned c[3] = {bg[0], bg[1], bg[2]};
	if (opaque && !trimmed) {			/* colore medio del bordo */
		unsigned long t[3] = {0}, m = 0;
		for (int x = 0; x < w; x++) for (int e = 0; e < 2; e++, m++) for (int q = 0; q < 3; q++) t[q] += PX(x, e ? h - 1 : 0)[q];
		for (int y = 0; y < h; y++) for (int e = 0; e < 2; e++, m++) for (int q = 0; q < 3; q++) t[q] += PX(e ? w - 1 : 0, y)[q];
		for (int q = 0; q < 3; q++) c[q] = t[q] / m;
	}
	uint32_t fill = opaque ? RGB(c[0], c[1], c[2]) : 0;
	if (!(o.p = malloc((size_t)cw * ch * 4))) { free(row); stbi_image_free(s); return o; }
	o.w = cw; o.h = ch;
	float ox = cw / 2.f - (x0 + x1) / 2.f * k, oy = (k == kc ? ch : ch - FOOT) / 2.f - (y0 + y1) / 2.f * k;
	/* fuori dal quadrato originale continua il colore della riga: lo sfondo copre tutto il riquadro */
	int sub = k < .5f ? 4 : k < 1 ? 3 : 2;		/* campioni per lato, con interpolazione: niente scalettature */
	for (int y = 0; y < ch; y++)
		for (int x = 0; x < cw; x++) {
			float r = 0, g = 0, b = 0, a = 0;
			for (int j = 0; j < sub; j++)
				for (int i = 0; i < sub; i++) {
					float fx = (x + (i + .5f) / sub - ox) / k - .5f, fy = (y + (j + .5f) / sub - oy) / k - .5f;
					if (grad) {
						const uint8_t *v = row[(int)fmaxf(0, fminf(fy + .5f, h - 1))];
						c[0] = v[0]; c[1] = v[1]; c[2] = v[2]; fill = 1;
					}
					if (fx < -.5f || fy < -.5f || fx > w - .5f || fy > h - .5f) {
						if (fill) { r += c[0] * 255; g += c[1] * 255; b += c[2] * 255; a += 255; }
						continue;
					}
					fx = fmaxf(0, fminf(fx, w - 1)); fy = fmaxf(0, fminf(fy, h - 1));
					int xx = (int)fx, yy = (int)fy, xn = xx + 1 < w ? xx + 1 : xx, yn = yy + 1 < h ? yy + 1 : yy;
					float u = fx - xx, v = fy - yy;
					const uint8_t *q[4] = {PX(xx, yy), PX(xn, yy), PX(xx, yn), PX(xn, yn)};
					float wt[4] = {(1 - u) * (1 - v), u * (1 - v), (1 - u) * v, u * v};
					for (int z = 0; z < 4; z++) {
						float al = q[z][3] * wt[z];
						r += q[z][0] * al; g += q[z][1] * al; b += q[z][2] * al; a += al;
						if (fill) { float m = (255 - q[z][3]) * wt[z]; r += c[0] * m; g += c[1] * m; b += c[2] * m; a += m; }
					}
				}
			unsigned al = (unsigned)(a / (sub * sub) * corner(x, y, cw, ch, 18) + .5f);
			if (a < 1) a = 1;
			o.p[y * cw + x] = al << 24 | (uint32_t)(b / a) << 16 | (uint32_t)(g / a) << 8 | (uint32_t)(r / a);
		}
	free(row);
	stbi_image_free(s);
	return o;
}
/* icona del menu originale: iroms/<SISTEMA>/icon.png, accanto alla cartella roms */
static Img home_icon(int s, int w, int h)
{
	static const char *const pat[] = {"iroms/%s/icon.png", "iroms_M30/%s/icon.png", "iroms/%s/icon-.png"};
	Img m = {0};
	char up[32], f[64], p[600];
	snprintf(up, sizeof up, "%s", sys[s].dir);
	for (char *c = up; *c; c++) *c = toupper((unsigned char)*c);
	for (int i = 0; i < 3 && !m.p; i++) {
		snprintf(f, sizeof f, pat[i], up);
		snprintf(p, sizeof p, "%s/../%s", roms, f);
		m = icon_fill(p, w, h);
	}
	return m;
}
/* scheda di un sistema: tre copertine sovrapposte */
static Img home_card(int s, int w, int h)
{
	Img o = {calloc((size_t)w * h, 4), w, h};
	char p[500], pick[3][300] = {"", "", ""};
	struct dirent *e;
	int n = 0;
	if (!o.p) { o.w = o.h = 0; return o; }
	snprintf(p, sizeof p, "%s/%s/images", roms, sys[s].dir);
	DIR *d = opendir(p);
	while (d && n < 90 && (e = readdir(d)))
		if (has_ext(e->d_name, "png jpg")) {
			static const int first[3] = {1, 0, 2};	/* con poche immagini si parte dal centro */
			if (n < 3) snprintf(pick[first[n]], sizeof pick[0], "%s", e->d_name);
			else if (n % 30 == 7) snprintf(pick[n / 30], sizeof pick[0], "%s", e->d_name);
			n++;
		}
	if (d) closedir(d);
	if (!pick[2][0]) memcpy(pick[2], pick[0], sizeof pick[0]);	/* due sole: simmetrica lo stesso */
	static const int order[3] = {0, 2, 1};
	for (int k = 0; k < 3; k++) {
		int i = order[k], big = i == 1;
		if (!pick[i][0]) continue;
		snprintf(p, sizeof p, "%s/%s/images/%s", roms, sys[s].dir, pick[i]);
		Img m = img_load(p, big ? w * 56 / 100 : w * 42 / 100, big ? h : h * 78 / 100, 8);
		int x0 = i == 0 ? 0 : i == 2 ? w - m.w : (w - m.w) / 2, y0 = (h - m.h) / 2;
		for (int y = 0; y < m.h; y++)
			for (int x = 0; x < m.w; x++) {
				uint32_t c = m.p[y * m.w + x], *q = &o.p[(y0 + y) * w + x0 + x];
				if (c >> 24 > 127) *q = big ? c | 0xff000000u : (((c & 0xfefefe) >> 1) + ((c & 0xfcfcfc) >> 2)) | 0xff000000u;
			}
		free(m.p);
	}
	return o;
}

static void *loader(void *arg)
{
	(void)arg;
	pthread_mutex_lock(&mx);
	for (;;) {
		int w = -1, slot = -1;
		for (int i = 0; i < nwant && w < 0; i++) {
			int f = 0;
			for (int j = 0; j < NCACHE; j++) if (cache[j].state && !strcmp(cache[j].key, want[i].key)) f = 1;
			if (!f) w = i;
		}
		if (w < 0) {	/* niente immagini da caricare: conta i giochi, un sistema alla volta */
			int s = ALL + 1;
			while (s < SETTINGS && counted[s] == 2) s++;
			if (playing || s == SETTINGS) { pthread_cond_wait(&cv, &mx); continue; }
			pthread_mutex_unlock(&mx);
			count_games(s);
			pthread_mutex_lock(&mx);
			fresh = 1;
			for (s = ALL + 1; s < SETTINGS && counted[s] == 2; s++) ;
			if (s == SETTINGS) counts_save();
			continue;
		}
		for (int j = 0; j < NCACHE; j++) if (slot < 0 || cache[j].used < cache[slot].used) slot = j;
		Ent *e = &cache[slot];
		uint32_t *oldp = e->im.p;
		int ww = want[w].w, hh = want[w].h;
		snprintf(e->key, sizeof e->key, "%s", want[w].key);
		e->state = 1; e->im = (Img){0}; e->used = tick;
		pthread_mutex_unlock(&mx);
		free(oldp);
		int s, mode;
		const char *path = strchr(e->key, '|') + 1;
		Img m = {0};
		if (sscanf(path, "home:%d:%d", &s, &mode) == 2) {
			if (!mode) m = home_icon(s, ww, hh);
			if (!m.p && s != ALL) m = home_card(s, ww - 36, hh - 36 - FOOT);
		} else m = img_load(path, ww, hh, 8);
		pthread_mutex_lock(&mx);
		e->im = m;
		e->state = m.p ? 2 : 3;
		fresh = 1;
	}
	return NULL;
}
static void want_begin(void) { pthread_mutex_lock(&mx); nwant = 0; tick++; }
static void want_end(void) { pthread_cond_signal(&cv); pthread_mutex_unlock(&mx); }
/* da usare tra want_begin e want_end; ritorna lo stato */
static int get(const char *path, int w, int h, Img *o)
{
	char k[420];
	snprintf(k, sizeof k, "%dx%d|%s", w, h, path);
	for (int j = 0; j < NCACHE; j++)
		if (cache[j].state && !strcmp(cache[j].key, k)) { cache[j].used = tick; *o = cache[j].im; return cache[j].state; }
	if (nwant < NWANT) { strcpy(want[nwant].key, k); want[nwant].w = w; want[nwant++].h = h; }
	return 0;
}

/* ---------- elenco giochi ---------- */
typedef struct { char *file, *name; int s; char *cover; } Game;	/* cover: NULL da cercare, "" assente */
static Game *games;
static int ngames;
typedef struct { char *norm, *file; } Pic;
static Pic *pics;
static int npics;

static void norm(const char *f, char *o, size_t n, int strict)
{
	size_t k = 0;
	const char *dot = strrchr(f, '.');
	for (const char *p = f; *p && p != dot && k + 1 < n; p++) {
		if (!strict && (*p == '(' || *p == '[') && k) break;
		if (strict || (*p & 0x80) || isalnum((unsigned char)*p)) o[k++] = tolower((unsigned char)*p);
	}
	o[k] = 0;
}
static int cmpg(const void *a, const void *b) { return strcasecmp(((Game *)a)->name, ((Game *)b)->name); }
static int cmpp(const void *a, const void *b) { return strcmp(((Pic *)a)->norm, ((Pic *)b)->norm); }

static char piced[NSYS];
static void clear_games(void)
{
	for (int i = 0; i < ngames; i++) { free(games[i].file); free(games[i].name); free(games[i].cover); }
	for (int i = 0; i < npics; i++) { free(pics[i].norm); free(pics[i].file); }
	ngames = npics = 0;
	memset(piced, 0, sizeof piced);
}
static void add_game(int s, const char *file)
{
	if (!(ngames & 255)) games = realloc(games, (ngames + 256) * sizeof *games);
	char n[300];
	snprintf(n, sizeof n, "%s", file);
	char *e = strrchr(n, '.');
	if (e) *e = 0;
	if (arcade(s) && *arcname(n)) snprintf(n, sizeof n, "%s", arcname(n));
	english(s, file, n, sizeof n);
	games[ngames++] = (Game){strdup(file), strdup(n), s, NULL};
}
static void add_pic(const char *n, const char *f)
{
	if (!*n) return;
	if (!(npics & 255)) pics = realloc(pics, (npics + 256) * sizeof *pics);
	pics[npics++] = (Pic){strdup(n), strdup(f)};
}

/* Le copertine di un sistema; con tutti i giochi insieme ogni nome porta davanti il numero del sistema. */
static void load_pics(int s)
{
	char p[400], n[300], n2[300];
	struct dirent *e;
	piced[s] = 1;
	snprintf(p, sizeof p, "%s/%s/images", roms, sys[s].dir);
	DIR *d = opendir(p);
	if (!d) return;
	int k = snprintf(n, sizeof n, "%d|", s);
	strcpy(n2, n);
	while ((e = readdir(d)))
		if (has_ext(e->d_name, "png jpg")) {
			norm(e->d_name, n + k, sizeof n - k, 1);
			norm(e->d_name, n2 + k, sizeof n2 - k, 0);
			if (n[k]) add_pic(n, e->d_name);
			if (n2[k] && strcmp(n, n2)) add_pic(n2, e->d_name);
		}
	closedir(d);
	qsort(pics, npics, sizeof *pics, cmpp);
}
static void count_recent(void)
{
	int c, n = 0;
	FILE *f = fopen(BASE "/recenti.txt", "r");
	while (f && (c = fgetc(f)) != EOF) n += c == '\n';
	if (f) fclose(f);
	counts[0] = n; counted[0] = 2;
}

static void load_games(int s)
{
	char p[400];
	struct dirent *e;
	DIR *d;
	clear_games();
	if (!s) {	/* ultimi giocati: "indice sistema<TAB>file" */
		FILE *f = fopen(BASE "/recenti.txt", "r");
		while (f && fgets(p, sizeof p, f)) {
			char *t = strchr(p, '\t');
			if (!t) continue;
			*t++ = 0;
			t[strcspn(t, "\n")] = 0;
			for (int i = 1; i < SETTINGS; i++) if (!strcmp(p, sys[i].dir)) add_game(i, t);
		}
		glist_free();
		if (f) fclose(f);
		counts[0] = ngames; counted[0] = 2;
		return;
	}
	for (int i = s == ALL ? ALL + 1 : s; i < (s == ALL ? SETTINGS : s + 1); i++) {
		int from = ngames;
		snprintf(p, sizeof p, "%s/%s", roms, sys[i].dir);
		if (!(d = opendir(p))) continue;
		while ((e = readdir(d))) if (has_ext(e->d_name, sys[i].ext) && !bios(i, e->d_name)) add_game(i, e->d_name);
		closedir(d);
		counts[i] = ngames - from;
		counted[i] = 2;
	}
	glist_free();
	qsort(games, ngames, sizeof *games, cmpg);
	if (s == ALL) return;		/* le copertine si cercano sistema per sistema, quando servono */
	counts[s] = ngames;
	counted[s] = 2;
	load_pics(s);
}

static int hs, gs, inside;		/* sistema, gioco, schermata: 0 sistemi, 1 giochi, 2 impostazioni */
static const char *cover(Game *g)
{
	if (g->cover) return g->cover;
	char n[300], p[700];
	const char *f = NULL;
	if (hs && !piced[g->s]) load_pics(g->s);
	if (hs) for (int k = 1; k >= 0 && !f; k--) {
		int z = snprintf(n, sizeof n, "%d|", g->s);
		norm(g->file, n + z, sizeof n - z, k);
		Pic key = {n, NULL}, *r = bsearch(&key, pics, npics, sizeof *pics, cmpp);
		if (r) f = r->file;
	} else {	/* ultimi giocati: solo il nome identico */
		snprintf(n, sizeof n, "%.290s", g->file);	/* il titolo degli arcade e' diverso dal file */
		char *dot = strrchr(n, '.');
		snprintf(dot ? dot : n + strlen(n), 5, ".png");
		f = n;
	}
	if (f) snprintf(p, sizeof p, "%s/%s/images/%s", roms, sys[g->s].dir, f);
	return g->cover = strdup(f && strlen(p) < 400 ? p : "");
}

static void remember(const Game *g)
{
	char old[24][400], l[400];
	int n = 0;
	FILE *f = fopen(BASE "/recenti.txt", "r");
	snprintf(l, sizeof l, "%s\t%s\n", sys[g->s].dir, g->file);
	while (f && n < 23 && fgets(old[n], sizeof old[0], f)) if (strcmp(old[n], l)) n++;
	if (f) fclose(f);
	if (!(f = fopen(BASE "/recenti.tmp", "w"))) return;
	fputs(l, f);
	for (int i = 0; i < n; i++) fputs(old[i], f);
	if (!fclose(f)) rename(BASE "/recenti.tmp", BASE "/recenti.txt");
}

/* ---------- schermate ---------- */
static int battery(void)
{
	static int v = -2;
	static double next;
	if (plat_now() < next) return v;
	next = plat_now() + 20;
	v = -1;
	DIR *d = opendir("/sys/class/power_supply");
	struct dirent *e;
	char p[300];
	while (d && (e = readdir(d))) {
		snprintf(p, sizeof p, "/sys/class/power_supply/%s/capacity", e->d_name);
		FILE *f = fopen(p, "r");
		if (f) { if (fscanf(f, "%d", &v) != 1) v = -1; fclose(f); }
	}
	if (d) closedir(d);
	return v;
}
static void topbar(const char *l, const char *r)
{
	char t[16];
	int b = battery(), x = CW - 28;
	text(28, 18, l, 30, WHITE, 640);
	if (b >= 0) {
		snprintf(t, sizeof t, "%d%%", b);
		x -= 40;
		rrect(x, 24, 36, 18, 4, GREY, 255);
		rrect(x + 2, 26, 32, 14, 3, RGB(24, 28, 38), 255);
		rrect(x + 4, 28, 28 * (b > 100 ? 100 : b) / 100 + 1, 10, 2, b < 20 ? RGB(220, 60, 50) : RGB(90, 200, 110), 255);
		rrect(x + 36, 29, 3, 8, 1, GREY, 255);
		x -= ui_width(t, 22) + 8;
		text(x, 21, t, 22, GREY, 0);
		x -= 24;
	}
	text(x - ui_width(r, 22), 21, r, 22, GREY, 0);
}
/* copertina finta con il titolo, per i giochi che non ne hanno */
static void blank(int cx, int cy, int w, int h, const Game *g, int wait)
{
	int x = cx - w / 2, y = cy - h / 2, yy = y + 22;
	rrect(x, y, w, h, 8, shade(sys[g->s].col, wait ? .35f : .62f), 255);
	if (wait) return;
	const char *s = g->name;
	for (int l = 0; l < 5 && *s && yy + 26 < y + h; l++, yy += 25) {	/* a capo per parole */
		char t[200];
		const char *p = s, *brk = NULL;
		float ww = 0;
		while (*p) {
			const char *q = p;
			ww += ui_advance(utf8(&q), 20);
			if (ww > w - 20) break;
			p = q;
			if (*p == ' ' || !*p) brk = p;
		}
		const char *e = brk ? brk : p;
		if (e == s) break;
		snprintf(t, sizeof t, "%.*s", (int)(e - s), s);
		centered(cx, yy, t, 20, WHITE, w - 12);
		for (s = e; *s == ' '; s++) ;
	}
}

#define listview cfg.view
static float hx, gy;

static int approach(float *v, float t)
{
	float d = t - *v;
	if (fabsf(d) < .004f) { *v = t; return 0; }
	*v += d * .32f;
	return 1;
}

__asm__(".section .rodata\n.balign 4\n.globl bg1\n.globl bg2\n.globl bg3\n.globl bg4\nbg1:\n.incbin \"../backgrounds/sfondo1.jpg\"\nbg2:\n.incbin \"../backgrounds/sfondo2.jpg\"\nbg3:\n.incbin \"../backgrounds/sfondo3.jpg\"\nbg4:\n.previous\n");
extern const unsigned char bg1[], bg2[], bg3[], bg4[];
/* Sfondo della home: immagine a tutto schermo, piu' scura dove ci sono le scritte. Ritorna 0 se va usato il colore. */
static int home_bg(uint32_t tint)
{
	static uint32_t pic[CH][CW];
	static int cur = -1, ok;
	if (cfg.bg == 3) return 0;
	if (cur != cfg.bg) {
		const unsigned char *const b[4] = {bg1, bg2, bg3, bg4};
		int w, h, n;
		uint8_t *s = cfg.bg < 3 ? stbi_load_from_memory(b[cfg.bg], b[cfg.bg + 1] - b[cfg.bg], &w, &h, &n, 3) : stbi_load(BASE "/sfondo.jpg", &w, &h, &n, 3);
		if (!s && cfg.bg == 4) s = stbi_load(BASE "/sfondo.png", &w, &h, &n, 3);
		cur = cfg.bg;
		ok = s != NULL;
		if (ok) {
			float k = fminf((float)w / CW, (float)h / CH), ox = (w - CW * k) / 2, oy = (h - CH * k) / 2;	/* copre tutto, tagliando l'eccesso */
			int q = k > 1 ? (int)ceilf(k) : 1;
			if (q > 6) q = 6;
			for (int y = 0; y < CH; y++) {
				float d = y < 88 ? .5f + .4f * y / 88 : y > 392 ? .9f - .42f * fminf(1, (y - 392) / 60.f) : .9f;
				if (cfg.bg == 2) d = fminf(1, d + .28f);
				for (int x = 0; x < CW; x++) {
					int c[3] = {0};
					for (int j = 0; j < q; j++) for (int i = 0; i < q; i++) {
						int sx = ox + (x + (i + .5f) / q) * k, sy = oy + (y + (j + .5f) / q) * k;
						const uint8_t *p = s + 3 * ((size_t)(sy < h ? sy : h - 1) * w + (sx < w ? sx : w - 1));
						c[0] += p[0]; c[1] += p[1]; c[2] += p[2];
					}
					pic[y][x] = RGB((int)(c[0] * d / (q * q)), (int)(c[1] * d / (q * q)), (int)(c[2] * d / (q * q)));
				}
			}
			stbi_image_free(s);
		}
	}
	(void)tint;
	if (ok) memcpy(canvas, pic, sizeof canvas);
	return ok;
}
static void draw_logo(void)
{
	static const unsigned char *const a[] = {logo1, logo2, logo3, logo4, logo5, logo6}, *const b[] = {logo1e, logo2e, logo3e, logo4e, logo5e, logo6e};
	static uint8_t *im;
	static int w, h, cur = -1;
	if (cur != cfg.logo) { int n; stbi_image_free(im); cur = cfg.logo; im = stbi_load_from_memory(a[cur], b[cur] - a[cur], &w, &h, &n, 4); }
	if (!im || w > CW) return;
	for (int y = 0; y < h; y++)
		for (int x = 0; x < w; x++) {
			const uint8_t *q = im + 4 * (y * w + x);
			if (q[3]) canvas[y + 2][x] = mix(canvas[y + 2][x], RGB(q[0], q[1], q[2]), q[3]);
		}
}
static int direct;	/* console avviata senza Android: START non lo apre, serve la voce -5 */
static int draw_home(void)
{
	char t[160];
	int anim = approach(&hx, hs), cw = 390, ch = 304, gap = 420;
	if (!home_bg(sys[hs].col)) background(sys[hs].col);
	topbar("", "");
	draw_logo();
	want_begin();
	for (int o = 0; o < 7; o++) {	/* prima quella scelta, poi le vicine */
		int i = hs + (o & 1 ? (o + 1) / 2 : -(o / 2));
		if (i < 0 || i >= NSYS) continue;
		int cx = CW / 2 + (int)((i - hx) * gap), x = cx - cw / 2, y = 88, on = i == hs;
		Img m;
		char k[32];
		int real = i && i != SETTINGS, st = 3;
		snprintf(k, sizeof k, "home:%d:%d", i, cfg.cards);
		if (real) st = get(k, cw, ch, &m);
		if (x > CW || x + cw < 0) continue;
		if (on) rrect(x - 6, y - 6, cw + 12, ch + 12, 23, ACCENT, 255);
		rrect(x, y, cw, ch, 18, shade(sys[i].col, on ? .8f : .4f), 255);
		if (st == 2) blit(&m, cx - m.w / 2, y + (m.h == ch ? 0 : (ch - FOOT - m.h) / 2), !on);
		if (i == ALL && st == 3)	/* manca l'icona: griglia di riquadri colorati */
			for (int n = 0; n < 8; n++) rrect(cx - 142 + n % 4 * 74, y + 54 + n / 4 * 78, 62, 66, 10, shade(sys[2 + n * 4].col, on ? 1.2f : .6f), 255);
		if (i == SETTINGS) {	/* ingranaggio */
			int gy0 = y + ch / 2;
			uint32_t gc = on ? WHITE : mix(shade(sys[i].col, .4f), WHITE, 120);
			for (int n = 0; n < 8; n++) rrect(cx + (int)(62 * cosf(n * .7854f)) - 15, gy0 + (int)(62 * sinf(n * .7854f)) - 15, 30, 30, 8, gc, 255);
			rrect(cx - 58, gy0 - 58, 116, 116, 58, gc, 255);
			rrect(cx - 26, gy0 - 26, 52, 52, 26, shade(sys[i].col, on ? .8f : .4f), 255);
		}
		if (!i) {	/* orologio: disco e lancette */
			rrect(cx - 70, y + 59, 140, 140, 70, WHITE, on ? 255 : 120);
			rrect(cx - 58, y + 71, 116, 116, 58, shade(sys[0].col, on ? .8f : .4f), 255);
			rrect(cx - 5, y + 86, 10, 48, 5, WHITE, on ? 255 : 120);
			rrect(cx - 5, y + 125, 42, 10, 5, WHITE, on ? 255 : 120);
		}
		int num = i == SETTINGS ? -1 : howmany(i);
		if (num >= 0) {	/* fascia con il numero di giochi */
			for (int b = ch - FOOT; b < ch; b++)
				for (int a = 0; a < cw; a++)
					if (x + a >= 0 && x + a < CW) {
						uint32_t *d = &canvas[y + b][x + a];
						*d = mix(*d, RGB(10, 12, 20), (int)((on ? 200 : 215) * corner(a, b, cw, ch, 18)));
					}
			snprintf(t, sizeof t, "%d %s", num, tr(T_GAMES));
			if (cx > -cw / 2 && cx < CW + cw / 2) text(cx - ui_width(t, 27) / 2, y + ch - FOOT + 5, t, 27, on ? WHITE : GREY, 0);
		}
	}
	want_end();
	centered(CW / 2, 412, title(hs), 46, WHITE, 900);
	snprintf(t, sizeof t, "%s", maker(hs));
	centered(CW / 2, 466, t, 24, GREY, 900);
	int w = NSYS * 18;
	for (int i = 0; i < NSYS; i++) rrect(CW / 2 - w / 2 + i * 18 + 4, 514, i == hs ? 12 : 8, 8, 4, i == hs ? WHITE : GREY, i == hs ? 255 : 110);
	int l = snprintf(t, sizeof t, "A|%s|SELECT|%s", tr(T_OPEN), tr(T_SETTINGS));
	if (!direct) snprintf(t + l, sizeof t - l, "|START|%s", tr(T_ANDROID));
	footer(t);
	return anim;
}

#define COLS 5
#define TW 176
#define TH 196
static int draw_games(void)
{
	char t[64];
	int anim, i;
	background(sys[hs].col);
	if (ngames && (hs == ALL || !hs)) snprintf(t, sizeof t, "%s  \xe2\x80\xa2  %d / %d", title(games[gs].s), gs + 1, ngames);
	else snprintf(t, sizeof t, "%d / %d", ngames ? gs + 1 : 0, ngames);
	want_begin();
	if (!ngames) {
		centered(CW / 2, 270, tr(hs ? T_EMPTY : T_EMPTYREC), 28, GREY, 900);
		anim = 0;
	} else if (listview) {
		anim = approach(&gy, gs);
		Img m;
		const char *c = cover(&games[gs]);
		int st = *c ? get(c, 380, 400, &m) : 3;
		if (st == 2) blit(&m, 806 - m.w / 2, 290 - m.h / 2, 0);
		else blank(806, 290, 280, 340, &games[gs], st != 3);
		for (i = (int)gy - 6; i <= (int)gy + 7; i++) {
			int y = 270 + (int)((i - gy) * 46);
			if (i < 0 || i >= ngames || y < 66 || y > 506) continue;
			if (i == gs) rrect(20, y - 4, 566, 44, 12, WHITE, 255);
			text(38, y + 3, games[i].name, 26, i == gs ? RGB(18, 22, 32) : RGB(215, 220, 230), 530);
		}
	} else {
		int row = gs / COLS, rows = (ngames + COLS - 1) / COLS, px = 200, py = 214;
		float tgt = row - .55f;
		if (tgt > rows - 2) tgt = rows - 2;
		if (tgt < 0) tgt = 0;
		anim = approach(&gy, tgt);
		int r0 = (int)gy;
		for (int pass = 0; pass < 2; pass++)
			for (int r = r0 - (pass != 0); r <= r0 + 2 + (pass != 0); r++)
				for (int c = 0; c < COLS; c++) {
					i = r * COLS + c;
					if (r < 0 || i >= ngames) continue;
					int cx = 112 + c * px, cy = 172 + (int)((r - gy) * py);
					Img m;
					const char *f = cover(&games[i]);
					int st = *f ? get(f, TW, TH, &m) : 3;
					if (pass || cy < -110 || cy > CH + 110) continue;	/* seconda passata: solo precarico */
					if (i == gs) {
						int w = st == 2 ? m.w : TW - 20, h = st == 2 ? m.h : TH;
						rrect(cx - w / 2 - 6, cy - h / 2 - 6, w + 12, h + 12, 13, WHITE, 255);
					}
					if (st == 2) blit(&m, cx - m.w / 2, cy - m.h / 2, 0);
					else blank(cx, cy, TW - 20, TH, &games[i], st != 3);
				}
		/* fascia inferiore e superiore sopra le copertine */
	}
	want_end();
	for (int y = 0; y < 62; y++) for (int x = 0; x < CW; x++) canvas[y][x] = mix(canvas[y][x], shade(sys[hs].col, .3f), 235);
	topbar(title(hs), t);
	if (ngames && !listview) {
		for (int y = 506; y < CH; y++) for (int x = 0; x < CW; x++) canvas[y][x] = mix(canvas[y][x], RGB(12, 14, 20), 235);
		centered(CW / 2, 513, games[gs].name, 28, WHITE, 980);
	}
	char ft[200];
	snprintf(ft, sizeof ft, "A|%s|B|%s|X|%s|L1/R1|%s|L2/R2|%s", tr(T_PLAY), tr(T_BACK), tr(listview ? T_COVERS : T_LIST), tr(T_PAGE), tr(T_LETTER));
	footer(ft);
	return anim;
}
static void splash(const char *a, const char *b)
{
	for (int y = 0; y < CH; y++) for (int x = 0; x < CW; x++) canvas[y][x] = mix(canvas[y][x], RGB(8, 10, 14), 200);
	centered(CW / 2, 250, a, 40, WHITE, 960);
	centered(CW / 2, 308, b, 24, GREY, 960);
	c_show();
}

/* Giochi 3D: li aprono le app originali. Il menu lascia scritto cosa aprire ed esce con 10; al resto pensa m27_linux.sh. */
static int exitcode;
static void play_android(const Game *g)
{
	static const struct { const char *exe, *comp, *pkg, *mark; } app[] = {
		{"@psp", "com.emu/org.ppsspp.ppsspp.PpssppActivity", "com.emu", "PpssppActivity"},
	};
	for (unsigned i = 0; i < sizeof app / sizeof *app; i++) {
		if (strcmp(app[i].exe, sys[g->s].exe)) continue;
		FILE *f = fopen(BASE "/android.txt", "w");
		if (!f) return;
		fprintf(f, "%s\n%s\n%s\n%s/%s/%s\n", app[i].comp, app[i].pkg, app[i].mark, roms, sys[g->s].dir, g->file);
		if (fclose(f)) return;
		if ((f = fopen(BASE "/posizione.txt", "w"))) { fprintf(f, "%s\n%s\n", hs ? sys[hs].dir : "", g->file); fclose(f); }
		remember(g);
		splash(tr(T_DROID), tr(T_DROID_SUB));
		exitcode = 10;
		plat_quit = 1;
		return;
	}
}
/* Al ritorno da Android riapre l'elenco sul gioco appena usato. */
static void resume(void)
{
	char d[100], n[400];
	FILE *f = fopen(BASE "/posizione.txt", "r");
	if (!f) return;
	int ok = fgets(d, sizeof d, f) && fgets(n, sizeof n, f);
	fclose(f);
	unlink(BASE "/posizione.txt");
	if (!ok) return;
	d[strcspn(d, "\n")] = n[strcspn(n, "\n")] = 0;
	for (int i = 0; i < SETTINGS; i++) {
		if (strcmp(d, sys[i].dir)) continue;
		hs = i; hx = i;
		splash(tr(T_LOADING), title(hs));
		load_games(hs);
		for (gs = 0; gs < ngames && strcmp(games[gs].file, n); gs++) ;
		if (gs == ngames) gs = 0;
		gy = listview ? gs : gs / COLS;
		inside = 1;
		return;
	}
}

static void play(void)
{
	Game g = games[gs];
	if (sys[g.s].exe[0] == '@') { play_android(&g); return; }
	char exe[200], rom[700], e1[16] = "", e2[16] = "", e3[16] = "";
	sscanf(sys[g.s].exe, "%15s %15s %15s", e1, e2, e3);	/* gli altri provano se il primo non riconosce il gioco */
	snprintf(exe, sizeof exe, BASE "/m27_%s", e1);
	snprintf(rom, sizeof rom, "%s/%s/%s", roms, sys[g.s].dir, g.file);
	cfg_save();
	splash(g.name, tr(T_HINT));
	remember(&g);
	pthread_mutex_lock(&mx);
	nwant = 0;
	playing = 1;
	pthread_mutex_unlock(&mx);
	fprintf(stderr, "avvio %s\n", rom);
	plat_close();
	pid_t p = fork();
	if (!p) {
		execl(exe, exe, rom, *e2 ? e2 : NULL, *e3 ? e3 : NULL, (char *)NULL);
		perror(exe);
		_exit(127);
	}
	int st = 0;
	while (waitpid(p, &st, 0) < 0 && !plat_quit) ;
	playing = 0;
	if (WIFSIGNALED(st)) fprintf(stderr, "emulatore chiuso dal segnale %d\n", WTERMSIG(st));
	if (plat_open() < 0) exit(1);
	cfg_load();	/* il gioco puo' averle cambiate */
	plat_bright(cfg.bright);
	if (!hs) { load_games(0); gs = 0; }
	else count_recent();
}

/* ---------- impostazioni ---------- */
static const signed char opts[] = {O_LANG, O_ASPECT, O_FILTER, O_BRIGHT, O_LED, O_VOLUME, O_VIEW, O_CARDS, O_FPS, O_BG, O_LOGO, O_ROT, -1, -2, -3, -4, -5};
#define NOPT ((int)sizeof opts - !direct)
static int so, armed, infopage;
static const char *note;

static void draw_info(void)
{
	char l[8][120] = {""}, k[80] = "?";
	int n = 0;
	struct statvfs v;
	FILE *f = fopen("/proc/sys/kernel/osrelease", "r");
	if (f) { if (fgets(k, sizeof k, f)) k[strcspn(k, "\n")] = 0; fclose(f); }
	snprintf(l[n++], 120, "Linux Retro Gaming Console 3.1");
	snprintf(l[n++], 120, "Kernel %s", k);
	snprintf(l[n++], 120, "1024 x 600, RK3188");
	if (!statvfs("/data", &v)) snprintf(l[n++], 120, "/data: %lu MB", (unsigned long)((unsigned long long)v.f_bavail * v.f_frsize >> 20));
	if (!statvfs(roms, &v)) snprintf(l[n++], 120, "microSD: %lu MB", (unsigned long)((unsigned long long)v.f_bavail * v.f_frsize >> 20));
	snprintf(l[n++], 120, "FCEUmm, Snes9x 2005, Genesis Plus GX, Gambatte, gpSP");
	snprintf(l[n++], 120, "FB Alpha 2012, FBNeo, MAME 2003-Plus, PCSX ReARMed, Flycast, Mupen64Plus, PPSSPP");
	snprintf(l[n++], 120, "Beetle PCE Fast, Beetle WonderSwan, RACE, Handy, DOSBox, Stella, ProSystem, a5200");
	for (int i = 0; i < n; i++) text(134, 100 + i * 46, l[i], 24, i ? RGB(215, 220, 230) : WHITE, 780);
}
static void draw_settings(void)
{
	char t[160];
	background(sys[SETTINGS].col);
	topbar(tr(infopage ? T_INFO : T_SETTINGS), "");
	if (infopage) draw_info();
	else {
		int top = so < 9 ? 0 : NOPT - 9;
		if (so >= 5 && so < 9) top = so - 5 < NOPT - 9 ? so - 5 : NOPT - 9;
		for (int i = top; i < top + 9; i++) {
			int o = opts[i], y = 68 + (i - top) * 47;
			if (o >= 0) row(y, opt_label(o), opt_value(o, 0), opt_bar(o), i == so);
			else row(y, tr(o == -1 ? T_CLEAR : o == -2 ? T_INFO : o == -3 ? T_REBOOT : o == -4 ? T_POWER : T_OPENDROID), NULL, -1, i == so);
		}
		if (note) centered(CW / 2, 504, note, 24, ACCENT, 900);
	}
	if (infopage) snprintf(t, sizeof t, "B|%s", tr(T_BACK));
	else if (opts[so] >= 0) snprintf(t, sizeof t, "\xe2\x80\xb9 \xe2\x80\xba|%s|B|%s", tr(T_CHANGE), tr(T_BACK));
	else snprintf(t, sizeof t, "A|%s|B|%s", tr(T_SELECT), tr(T_BACK));
	footer(t);
}
static void key_settings(int k)
{
	int o = opts[so];
	if (infopage) { if (k == K_B || k == K_A) infopage = 0; return; }
	note = NULL;
	if (k != K_A) armed = 0;
	switch (k) {
	case K_B: case K_SELECT: cfg_save(); inside = 0; break;
	case K_UP: so = (so + NOPT - 1) % NOPT; break;
	case K_DOWN: so = (so + 1) % NOPT; break;
	case K_LEFT: if (o >= 0) opt_value(o, -1); break;
	case K_RIGHT: if (o >= 0) opt_value(o, 1); break;
	case K_A:
		if (o >= 0) opt_value(o, 1);
		else if (o == -2) infopage = 1;
		else if (!armed) { armed = 1; note = tr(T_CONFIRM); }
		else if (o == -1) { armed = 0; unlink(BASE "/recenti.txt"); count_recent(); note = tr(T_DONE); }
		else if (o == -5) plat_quit = 1;
		else {
			cfg_save();
			c_rect(0, 0, CW, CH, RGB(0, 0, 0));
			c_show();
			plat_close();
			sync();
			execl("/system/bin/reboot", "reboot", o == -4 ? "-p" : NULL, (char *)NULL);
			exit(1);
		}
		break;
	}
}

static int letter(const char *s) { int c = tolower((unsigned char)*s); return isalpha(c) ? c : c & 0x80 ? 0x80 : '0'; }

static void key(int k)
{
	int page = listview ? 10 : COLS * 2;
	if (!inside) {
		switch (k) {
		case K_LEFT: case K_L1: hs = (hs + NSYS - 1) % NSYS; break;
		case K_RIGHT: case K_R1: hs = (hs + 1) % NSYS; break;
		case K_A:
			if (hs == SETTINGS) { inside = 2; break; }
			splash(tr(T_LOADING), title(hs));
			load_games(hs);
			gs = 0; gy = 0; inside = 1;
			break;
		case K_Y: plat_rot_toggle(); break;
		case K_SELECT: inside = 2; break;
		case K_START: if (!direct) plat_quit = 1; break;
		}
		return;
	}
	if (inside == 2) { key_settings(k); return; }
	if (k == K_B) { inside = 0; return; }
	if (k == K_X) { listview ^= 1; gy = listview ? gs : gs / COLS; return; }
	if (!ngames) return;
	int n = gs;
	switch (k) {
	case K_A: play(); return;
	case K_UP: n -= listview ? 1 : COLS; if (n < 0) n = listview ? ngames - 1 : gs; break;
	case K_DOWN: n += listview ? 1 : COLS; if (n >= ngames) n = listview ? 0 : gs / COLS < (ngames - 1) / COLS ? ngames - 1 : gs; break;
	case K_LEFT: n -= listview ? page : 1; break;
	case K_RIGHT: n += listview ? page : 1; break;
	case K_L1: n -= page; break;
	case K_R1: n += page; break;
	case K_R2: while (n + 1 < ngames && letter(games[n].name) == letter(games[gs].name)) n++; break;
	case K_L2:
		while (n > 0 && letter(games[n - 1].name) == letter(games[gs].name)) n--;
		if (n == gs && n > 0) for (n--; n > 0 && letter(games[n - 1].name) == letter(games[n].name); n--) ;
		break;
	}
	gs = n < 0 ? 0 : n >= ngames ? ngames - 1 : n;
	/* salti lunghi: niente scorrimento infinito */
	float tgt = listview ? gs : gs / COLS;
	if (fabsf(gy - tgt) > 14) gy = tgt + (gy > tgt ? 6 : -6);
}

/* m27_menu --select MILLISECONDI: esce con 0 se SELECT viene tenuto premuto (scelta di Android all'accensione) */
static int select_held(int ms)
{
	uint8_t k[KEY_MAX / 8 + 1];
	int f = open("/dev/input/event0", O_RDONLY | O_CLOEXEC);
	if (f < 0) return 0;
	for (int n = 0; ms > 0; ms -= 20) {
		memset(k, 0, sizeof k);
		if (ioctl(f, EVIOCGKEY(sizeof k), k) < 0) return 0;
		n = k[296 / 8] >> 296 % 8 & 1 ? n + 1 : 0;
		if (n == 5) return 1;
		usleep(20000);
	}
	return 0;
}

int main(int c, char **a)
{
	pthread_t th;
	int anim = 1, settle = 0;
	if (c > 2 && !strcmp(a[1], "--select")) return !select_held(atoi(a[2]));
	direct = getenv("M27_DIRETTO") != NULL;
	if (c > 1) roms = a[1];
	setvbuf(stderr, NULL, _IOLBF, 0);
	if (ui_init(f_cjk) < 0) return 1;
	cfg_load();
	if (plat_open() < 0) return 1;
	plat_bright(cfg.bright);
	leds(-1);
	counts_load();
	count_recent();
	pthread_create(&th, NULL, loader, NULL);
	hs = ALL + 1; hx = hs;
	resume();
	while (!plat_quit) {
		int k = plat_wait_key(anim ? 0 : 60);
		pthread_mutex_lock(&mx);
		int f = fresh;
		fresh = 0;
		pthread_mutex_unlock(&mx);
		static double vol;
		if (k == K_VOLUP || k == K_VOLDN) { opt_value(O_VOLUME, k == K_VOLUP ? 1 : -1); cfg_save(); vol = plat_now() + 1.6; f = 1; }
		else if (k >= 0) { key(k); settle = 14; }
		if (vol && plat_now() > vol) { vol = 0; f = 1; }
		if (plat_quit) break;
		if (k < 0 && !anim && !f) continue;
		if (inside == 2) { draw_settings(); anim = 0; }
		else anim = inside ? draw_games() : draw_home();
		if (vol) volume_box((CW - VOL_W) / 2, 14);
		if (settle > 0) { settle--; anim = 1; }	/* completa la sfumatura dello sfondo */
		c_show();
	}
	cfg_save();
	if (exitcode) { plat_close(); return exitcode; }	/* il messaggio resta finche' parte Android */
	c_rect(0, 0, CW, CH, RGB(0, 0, 0));
	c_show();
	plat_bright(0);
	plat_close();
	return 0;
}
