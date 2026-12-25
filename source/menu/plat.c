#include "plat.h"
#include "font.h"
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <linux/fb.h>
#include <linux/input.h>
#include <poll.h>
#include <signal.h>
#include <sound/asound.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>

#define ROTFILE "/data/local/m27/rotazione"
#define RK_SET_OVERLAY 0x5018
#define RK_CONFIG_DONE 0x4628
struct rk_win_config { int rel[4], acq[16], wait_fs; uint8_t fence_begin; int ret; };

uint32_t canvas[CH][CW];
volatile int plat_quit;
static int fb = -1, in = -1, pcm = -1, page, rot = 90, stride, oldpath = -1;
static struct fb_var_screeninfo v;
static uint8_t *mem;
static size_t memlen;
static uint32_t keys;
static const short codes[K_COUNT] = {103, 108, 105, 106, 290, 289, 291, 288, 294, 293, 292, 295, 296, 297, 11, 12, 27};

double plat_now(void)
{
	struct timespec t;
	clock_gettime(CLOCK_MONOTONIC, &t);
	return t.tv_sec + t.tv_nsec / 1e9;
}

static int put(const char *path, const char *val)
{
	int f = open(path, O_WRONLY), r;
	if (f < 0) return -1;
	r = write(f, val, strlen(val)) < 0 ? -1 : 0;
	close(f);
	return r;
}

static void on_signal(int n) { (void)n; plat_quit = 1; }

static int commit(void)
{
	struct rk_win_config c;
	memset(&c, 0, sizeof c);
	c.wait_fs = 1;
	return ioctl(fb, RK_CONFIG_DONE, &c);
}

int plat_open(void)
{
	struct fb_fix_screeninfo fx;
	int one = 1, dark = 0;
	FILE *f;

	signal(SIGINT, on_signal);
	signal(SIGTERM, on_signal);
	signal(SIGHUP, SIG_IGN);
	signal(SIGPIPE, SIG_IGN);
	if ((f = fopen(ROTFILE, "r"))) {
		if (fscanf(f, "%d", &rot) != 1 || rot != 270) rot = 90;
		fclose(f);
	}
	put("/sys/power/wake_lock", "m27_linux");
	/* riaccende lo schermo solo se spento, per non farlo lampeggiare tra menu e giochi */
	DIR *d = opendir("/sys/class/backlight");
	struct dirent *e;
	char p[300], b[16];
	if (!getenv("M27_ACCESO")) {
		put("/sys/power/state", "on");
		usleep(700000);
		setenv("M27_ACCESO", "1", 1);
	}
	while (d && (e = readdir(d))) {
		if (e->d_name[0] == '.') continue;
		snprintf(p, sizeof p, "/sys/class/backlight/%s/brightness", e->d_name);
		if ((f = fopen(p, "r"))) {
			dark = fgets(b, sizeof b, f) && atoi(b) < 40;
			fclose(f);
		}
		if (dark) put(p, "180");
	}
	if (d) closedir(d);

	fb = open("/dev/graphics/fb0", O_RDWR | O_CLOEXEC);
	in = open("/dev/input/event0", O_RDONLY | O_NONBLOCK | O_CLOEXEC);
	if (fb < 0 || in < 0 || ioctl(fb, FBIOGET_VSCREENINFO, &v) < 0) {
		fprintf(stderr, "schermo o tasti: %s\n", strerror(errno));
		return -1;
	}
	if (v.xres != PW || v.yres != PH) {
		fprintf(stderr, "schermo inatteso %ux%u\n", v.xres, v.yres);
		return -1;
	}
	v.xres_virtual = (PW + 31) & ~31;
	v.yres_virtual = PH * 2;
	v.xoffset = v.yoffset = 0;
	v.bits_per_pixel = 32;
	v.nonstd = 2;
	v.grayscale = 0;
	v.activate = FB_ACTIVATE_NOW | FB_ACTIVATE_FORCE;
	if (ioctl(fb, FBIOPUT_VSCREENINFO, &v) < 0 || ioctl(fb, FBIOGET_FSCREENINFO, &fx) < 0) {
		fprintf(stderr, "formato schermo: %s\n", strerror(errno));
		return -1;
	}
	stride = fx.line_length / 4;
	memlen = (size_t)fx.line_length * PH * 2;
	if (stride < PW || fx.smem_len < memlen ||
	    (mem = mmap(NULL, memlen, PROT_READ | PROT_WRITE, MAP_SHARED, fb, 0)) == MAP_FAILED) {
		fprintf(stderr, "memoria schermo: %s\n", strerror(errno));
		mem = NULL;
		return -1;
	}
	memset(mem, 0, memlen);
	ioctl(fb, RK_SET_OVERLAY, &one);
	page = 1;
	ioctl(fb, FBIOPAN_DISPLAY, &v);
	commit();
	return 0;
}

/* Riprende lo schermo dopo che ci ha disegnato il driver Mali, che cambia formato e pagina. */
void plat_retake(void)
{
	int one = 1;
	v.yoffset = 0;
	v.activate = FB_ACTIVATE_NOW | FB_ACTIVATE_FORCE;
	ioctl(fb, FBIOPUT_VSCREENINFO, &v);
	memset(mem, 0, memlen);
	ioctl(fb, RK_SET_OVERLAY, &one);
	page = 1;
	ioctl(fb, FBIOPAN_DISPLAY, &v);
	commit();
}

void plat_close(void)
{
	m27_pcm_stop();
	if (mem) munmap(mem, memlen);
	mem = NULL;
	if (fb >= 0) close(fb);
	if (in >= 0) close(in);
	fb = in = -1;
}

void plat_bright(int pct)
{
	static char saved[16];
	char p[300], b[16];
	struct dirent *e;
	DIR *d = opendir("/sys/class/backlight");
	while (d && (e = readdir(d))) {
		if (e->d_name[0] == '.') continue;
		snprintf(p, sizeof p, "/sys/class/backlight/%s/brightness", e->d_name);
		FILE *f = fopen(p, "r");
		if (f) {
			if (!saved[0] && !fgets(saved, sizeof saved, f)) saved[0] = 0;
			fclose(f);
		}
		snprintf(b, sizeof b, "%d", pct * 255 / 100);
		if (pct || saved[0]) put(p, pct ? b : saved);
	}
	if (d) closedir(d);
}

int plat_rot(void) { return rot; }

void plat_rot_toggle(void)
{
	FILE *f;
	rot = rot == 90 ? 270 : 90;
	if ((f = fopen(ROTFILE, "w"))) {
		fprintf(f, "%d\n", rot);
		fclose(f);
	}
}

uint32_t *plat_page(int *s)
{
	*s = stride;
	return (uint32_t *)mem + (size_t)stride * PH * page;
}

void plat_flip(void)
{
	v.yoffset = page * PH;
	v.activate = FB_ACTIVATE_VBL;
	ioctl(fb, FBIOPAN_DISPLAY, &v);
	if (commit() < 0) usleep(16000);
	page ^= 1;
}

/* La levetta sinistra arriva come assi ABS_X/ABS_Y (0 / 0x80 / 0xff) e in certe modalita' come tasti 17/31/30/32.
 * Vale come la croce, ma va tenuta separata: rilasciarla non annulla la croce ancora premuta.
 * La destra manda gli stessi codici di A/B/X/Y. */
static const short stick[4] = {17, 31, 30, 32};	/* su, giu, sinistra, destra */

static uint32_t lever, axis;
uint32_t plat_stick(void) { return (lever | axis) & ~keys; }
uint32_t plat_poll(void)
{
	struct input_event e;
	while (read(in, &e, sizeof e) == (ssize_t)sizeof e) {
		if (e.type == EV_ABS && (e.code == ABS_X || e.code == ABS_Y)) {
			int lo = e.code == ABS_X ? K_LEFT : K_UP, hi = e.code == ABS_X ? K_RIGHT : K_DOWN;
			axis &= ~(1u << lo | 1u << hi);
			if (e.value < 0x40) axis |= 1u << lo;
			if (e.value > 0xc0) axis |= 1u << hi;
			continue;
		}
		if (e.type != EV_KEY || e.value == 2) continue;
		for (int i = 0; i < K_COUNT; i++)
			if (codes[i] == e.code)
				keys = e.value ? keys | 1u << i : keys & ~(1u << i);
		for (int i = 0; i < 4; i++)
			if (stick[i] == e.code)
				lever = e.value ? lever | 1u << i : lever & ~(1u << i);
	}
	return keys | lever | axis;
}

#define REPEAT (0xfu | 1u << K_VOLUP | 1u << K_VOLDN)
int plat_wait_key(int ms)
{
	static uint32_t prev;
	static double next;
	double end = plat_now() + ms / 1000.0;
	for (;;) {
		uint32_t k = plat_poll(), n = k & ~prev;
		prev = k;
		if (plat_quit) return -1;
		if (n) {
			next = plat_now() + 0.35;
			return __builtin_ctz(n);
		}
		if ((k & REPEAT) && plat_now() >= next) {	/* ripetizione della croce e del volume */
			next = plat_now() + 0.06;
			return __builtin_ctz(k & REPEAT);
		}
		if (plat_now() >= end) return -1;
		struct pollfd p = {.fd = in, .events = POLLIN};
		poll(&p, 1, 15);
	}
}

/* ---- audio ---- */
static int path(int index)
{
	int f = open("/dev/snd/controlC0", O_RDWR | O_CLOEXEC), old = -1;
	struct snd_ctl_elem_value a;
	if (f < 0) return -1;
	memset(&a, 0, sizeof a);
	a.id.iface = SNDRV_CTL_ELEM_IFACE_MIXER;
	strcpy((char *)a.id.name, "Playback Path");
	if (ioctl(f, SNDRV_CTL_IOCTL_ELEM_READ, &a) == 0) old = a.value.enumerated.item[0];
	if (old != index) {
		a.value.enumerated.item[0] = index;
		ioctl(f, SNDRV_CTL_IOCTL_ELEM_WRITE, &a);
	}
	close(f);
	return old;
}

static void fix(struct snd_pcm_hw_params *p, int n, unsigned x)
{
	struct snd_interval *i = &p->intervals[n - SNDRV_PCM_HW_PARAM_FIRST_INTERVAL];
	i->min = i->max = x;
	i->integer = 1;
}

int m27_pcm_periods = 6;
int m27_pcm_start(int rate)
{
	struct snd_pcm_hw_params p;
	struct snd_pcm_sw_params s;

	if ((pcm = open("/dev/snd/pcmC0D0p", O_RDWR | O_NONBLOCK | O_CLOEXEC)) < 0) return -1;
	fcntl(pcm, F_SETFL, fcntl(pcm, F_GETFL) & ~O_NONBLOCK);
	memset(&p, 0, sizeof p);
	for (int i = 0; i <= SNDRV_PCM_HW_PARAM_LAST_MASK; i++) p.masks[i].bits[0] = p.masks[i].bits[1] = ~0u;
	for (int i = 0; i <= SNDRV_PCM_HW_PARAM_LAST_INTERVAL - SNDRV_PCM_HW_PARAM_FIRST_INTERVAL; i++)
		p.intervals[i].max = ~0u;
	memset(p.masks, 0, 2 * sizeof p.masks[0]);	/* accesso e formato */
	p.masks[SNDRV_PCM_HW_PARAM_ACCESS].bits[0] = 1u << SNDRV_PCM_ACCESS_RW_INTERLEAVED;
	p.masks[SNDRV_PCM_HW_PARAM_FORMAT].bits[0] = 1u << SNDRV_PCM_FORMAT_S16_LE;
	fix(&p, SNDRV_PCM_HW_PARAM_CHANNELS, 2);
	fix(&p, SNDRV_PCM_HW_PARAM_RATE, rate);
	fix(&p, SNDRV_PCM_HW_PARAM_PERIOD_SIZE, 512);
	fix(&p, SNDRV_PCM_HW_PARAM_PERIODS, m27_pcm_periods);
	p.rmask = ~0u;
	memset(&s, 0, sizeof s);
	s.period_step = 1;
	s.avail_min = 512;
	unsigned long size = m27_pcm_periods * 512;
	s.start_threshold = size * 2 / 3;
	s.stop_threshold = s.boundary = size;
	while (s.boundary * 2 <= 0x7fffffffUL - size) s.boundary *= 2;
	if (ioctl(pcm, SNDRV_PCM_IOCTL_HW_PARAMS, &p) < 0 || ioctl(pcm, SNDRV_PCM_IOCTL_SW_PARAMS, &s) < 0 ||
	    ioctl(pcm, SNDRV_PCM_IOCTL_PREPARE) < 0) {
		fprintf(stderr, "audio, %d blocchi: %s\n", m27_pcm_periods, strerror(errno));
		close(pcm);
		pcm = -1;
		if (m27_pcm_periods <= 6) return -1;
		m27_pcm_periods = 6;		/* il driver non accetta una riserva cosi' grande */
		return m27_pcm_start(rate);
	}
	oldpath = path(2);	/* SPK */
	return 0;
}

int m27_pcm_delay(void)
{
	long d = 0;
	return pcm < 0 || ioctl(pcm, SNDRV_PCM_IOCTL_DELAY, &d) < 0 || d < 0 ? -1 : (int)d;
}
void m27_pcm_write(const int16_t *b, int n)
{
	struct snd_xferi x = {.buf = (void *)b, .frames = n};
	if (pcm < 0) {		/* senza audio mantiene comunque il ritmo */
		usleep(n * 1000000LL / 44100);
		return;
	}
	if (ioctl(pcm, SNDRV_PCM_IOCTL_WRITEI_FRAMES, &x) < 0 && errno == EPIPE) {
		ioctl(pcm, SNDRV_PCM_IOCTL_PREPARE);
		ioctl(pcm, SNDRV_PCM_IOCTL_WRITEI_FRAMES, &x);
	}
}

void m27_pcm_stop(void)
{
	if (pcm < 0) return;
	ioctl(pcm, SNDRV_PCM_IOCTL_DROP);
	close(pcm);
	pcm = -1;
	if (oldpath >= 0) path(oldpath);
}

/* ---- tela ---- */
void c_rect(int x, int y, int w, int h, uint32_t c)
{
	for (int j = y < 0 ? 0 : y; j < y + h && j < CH; j++)
		for (int i = x < 0 ? 0 : x; i < x + w && i < CW; i++) canvas[j][i] = c;
}

void c_text(int x, int y, const char *s, uint32_t c)
{
	for (; *s && x + FW <= CW; s++) {
		unsigned char ch = *s;
		if ((ch & 0xc0) == 0x80) continue;	/* seguito UTF-8 */
		int k = ch >= 32 && ch < 127 ? ch - 32 : '?' - 32;
		for (int j = 0; j < FH && y + j < CH; j++)
			for (int i = 0; i < FW; i++)
				if (font[k][j] >> (15 - i) & 1) canvas[y + j][x + i] = c;
		x += FW;
	}
}

void c_show(void)
{
	int s;
	uint32_t *p = plat_page(&s);
	for (int by = 0; by < CH; by += 8)
		for (int bx = 0; bx < CW; bx += 8)
			for (int x = bx; x < bx + 8; x++) {
				uint32_t *d = rot == 90 ? p + x * s + (CH - 1 - by) : p + (CW - 1 - x) * s + by;
				for (int k = 0; k < 8; k++) d[rot == 90 ? -k : k] = canvas[by + k][x];
			}
	plat_flip();
}
