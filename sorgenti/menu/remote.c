/* M27: le funzioni di un emulatore libretro, girate a m27_host. Cosi' play.c resta uguale per tutti. */
#include "libretro.h"
#include "plat.h"
#include "ui.h"
#include "remote.h"
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#ifndef CORE
#error CORE: file dell'emulatore (o cartella dei moduli)
#endif
#ifndef HOST
#define HOST "m27_host"
#endif
static struct Rem *r;
static pid_t pid;
static int to = -1, from = -1, dead;
static char governor[40], maxfreq[40];
static retro_input_poll_t inpoll;
static retro_input_state_t instate;
static retro_audio_sample_batch_t batch;
static retro_environment_t env;
int rem_clock(void) { return !strcmp(CORE, "psp"); }
int rem_dead(void) { return dead; }

static void text1(const char *p, char *b, int n, int wr)
{
	FILE *f = fopen(p, wr ? "w" : "r");
	if (!f) return;
	if (wr) fputs(b, f); else if (fgets(b, n, f)) b[strcspn(b, "\n")] = 0;
	fclose(f);
}
#define CPU "/sys/devices/system/cpu/cpu0/cpufreq/"
#define GOV CPU "scaling_governor"
#define MAXF CPU "scaling_max_freq"
/* Il produttore tiene 1200 MHz e sale a 1416 nei giochi PSP: stesso valore, non oltre. */
static void fast(int on)
{
	char b[200] = "";
	if (on) {
		text1(GOV, governor, sizeof governor, 0); text1(MAXF, maxfreq, sizeof maxfreq, 0);
		text1(MAXF, "1416000", 0, 1); text1(GOV, "performance", 0, 1);
		usleep(50000);
		text1(CPU "scaling_available_frequencies", b, sizeof b, 0);
		fprintf(stderr, "processore: %s, massimo %s kHz; possibili %s\n", governor, maxfreq, b);
		text1(CPU "scaling_cur_freq", b, sizeof b, 0);
		fprintf(stderr, "processore ora a %s kHz\n", b);
	} else {
		if (maxfreq[0]) text1(MAXF, maxfreq, 0, 1);
		if (governor[0]) text1(GOV, governor, 0, 1);
	}
}

static int cmd(char c, int ms)
{
	struct pollfd p = {.fd = from, .events = POLLIN};
	char a;
	if (dead || !r) return 0;
	r->ok = 0;
	if (write(to, &c, 1) != 1 || poll(&p, 1, ms) <= 0 || read(from, &a, 1) != 1) {
		int s = 0;
		dead = 1;
		kill(pid, SIGKILL);
		waitpid(pid, &s, 0);
		if (WIFSIGNALED(s) && WTERMSIG(s) != SIGKILL) fprintf(stderr, HOST ": segnale %d durante il comando %c\n", WTERMSIG(s), c);
		else if (WIFEXITED(s)) fprintf(stderr, HOST ": uscito con %d durante il comando %c\n", WEXITSTATUS(s), c);
		else fprintf(stderr, HOST ": non risponde al comando %c\n", c);
		return 0;
	}
	return r->ok;
}
static int spawn(void)
{
	int a[2], b[2], m = open("/dev/m27_shm", O_RDWR | O_CREAT | O_TRUNC, 0600);
	if (m < 0 || ftruncate(m, sizeof *r) || pipe(a) || pipe(b)) { perror("m27_shm"); return -1; }
	unlink("/dev/m27_shm");
	r = mmap(NULL, sizeof *r, PROT_READ | PROT_WRITE, MAP_SHARED, m, 0);
	if (r == MAP_FAILED) { r = NULL; return -1; }
	r->size = sizeof *r;
	pid = fork();
	if (!pid) {
		char x[3][12];
		int f[3] = {m, a[0], b[1]};
		close(a[1]); close(b[0]);
		for (int i = 0; i < 3; i++) snprintf(x[i], sizeof x[i], "%d", f[i]);
		setenv("LD_LIBRARY_PATH", BASE "/" CORE, 1);
		execl(BASE "/" HOST, BASE "/" HOST, BASE "/" CORE, x[0], x[1], x[2], (char *)NULL);
		perror(HOST);
		_exit(127);
	}
	close(a[0]); close(b[1]); close(m);
	fcntl(a[1], F_SETFD, FD_CLOEXEC); fcntl(b[0], F_SETFD, FD_CLOEXEC);
	to = a[1]; from = b[0];
	return 0;
}

void retro_set_environment(retro_environment_t e) { env = e; }
void retro_set_video_refresh(retro_video_refresh_t v) { (void)v; }
void retro_set_audio_sample(retro_audio_sample_t s) { (void)s; }
void retro_set_audio_sample_batch(retro_audio_sample_batch_t b) { batch = b; }
void retro_set_input_poll(retro_input_poll_t p) { inpoll = p; }
void retro_set_input_state(retro_input_state_t s) { instate = s; }
void retro_set_controller_port_device(unsigned a, unsigned b) { (void)a; (void)b; }
void retro_init(void) {}
void retro_deinit(void) {}
unsigned retro_api_version(void) { return RETRO_API_VERSION; }
void retro_get_system_info(struct retro_system_info *i)
{
	memset(i, 0, sizeof *i);
	i->library_name = r ? r->name : CORE;
	i->library_version = r ? r->version : "";
	i->valid_extensions = "zip";		/* il file va passato cosi' com'e' */
	i->need_fullpath = true;
}
static char game[1024];
bool retro_load_game(const struct retro_game_info *g)
{
	if (g->path != game) snprintf(game, sizeof game, "%s", g->path);
	if (spawn() < 0) return false;
	fast(1);
	mkdir(BASE "/bios/dc", 0755);
	snprintf(r->path, sizeof r->path, "%s", g->path);
	r->rot = plat_rot(); r->aspect = cfg.aspect;
	int ok = cmd('I', 60000);
	if (!ok) fast(0);
	return ok;
}
void retro_get_system_av_info(struct retro_system_av_info *i)
{
	memset(i, 0, sizeof *i);
	i->geometry.aspect_ratio = r->geo;
	i->timing.fps = r->fps; i->timing.sample_rate = r->rate;
}
void retro_run(void)
{
	int k = 0;
	inpoll();
	for (int i = 0; i < 16; i++) if (instate(0, RETRO_DEVICE_JOYPAD, 0, i)) k |= 1 << i;
	uint32_t s = plat_stick();	/* la levetta va passata come levetta, non come croce */
	r->lx = (s >> K_RIGHT & 1) * 32767 - (s >> K_LEFT & 1) * 32767;
	r->ly = (s >> K_DOWN & 1) * 32767 - (s >> K_UP & 1) * 32767;
	k &= ~((s & 15) << RETRO_DEVICE_ID_JOYPAD_UP);
	r->keys = k;
	r->rot = plat_rot(); r->aspect = cfg.aspect; r->osd_on = cfg.fps;
	r->na = 0;
	if (cmd('R', 20000) && r->na > 0) batch(r->audio, r->na);
	else if (dead) env(RETRO_ENVIRONMENT_SHUTDOWN, NULL);
}
void rem_stats(double dt, int frames, long long samples)
{
	char f[40] = "";
	static int seen;
	text1(CPU "scaling_cur_freq", f, sizeof f, 0);
	fprintf(stderr, "velocita' %.0f%%  quadri %.1f/s mostrati %.1f/s  emulatore %.1f ms, schermo %.1f ms  %s kHz\n",
		samples / dt / 441, frames / dt, (r->frames - seen) / dt, r->t_run / (frames ? frames : 1), r->t_swap / (frames ? frames : 1), f);
	seen = r->frames;
	r->t_run = r->t_swap = 0;
}
void rem_volume(const uint32_t *p) { if (r) { r->vol_on = p != NULL; if (p) { memcpy((void *)r->vol, p, sizeof r->vol); r->vol_serial++; } } }
void rem_osd(const uint32_t *p) { if (r) { memcpy((void *)r->osd, p, sizeof r->osd); r->osd_serial++; } }
int rem_state(int save, const char *path)
{
	snprintf(r->path, sizeof r->path, "%s", path);
	return cmd(save ? 'S' : 'L', 30000);
}
void retro_unload_game(void)
{
	int s;
	if (!dead) cmd('Q', 10000);
	if (!dead) {
		for (int i = 0; i < 50 && waitpid(pid, &s, WNOHANG) == 0; i++) usleep(20000);
		kill(pid, SIGKILL);
		waitpid(pid, &s, 0);
	}
	fprintf(stderr, HOST ": %d quadri mostrati, %d campioni persi\n", r->frames, r->drops);
	fast(0);
}
void retro_reset(void)
{
	if (cmd('X', 20000) || dead) return;
	/* l'emulatore non sa riavviare il gioco: si chiude e si riapre */
	struct Rem *o = r;
	struct retro_game_info g = {.path = game};
	retro_unload_game();
	close(to); close(from); dead = 0; r = NULL;
	if (!retro_load_game(&g)) { dead = 1; if (!r) r = o; env(RETRO_ENVIRONMENT_SHUTDOWN, NULL); return; }
	if (r != o) { memcpy(r->osd, o->osd, sizeof r->osd); r->osd_serial = 1; munmap(o, sizeof *o); }
}
size_t retro_serialize_size(void) { return 0; }
bool retro_serialize(void *d, size_t n) { (void)d; (void)n; return false; }
bool retro_unserialize(const void *d, size_t n) { (void)d; (void)n; return false; }
void *retro_get_memory_data(unsigned i) { (void)i; return NULL; }
size_t retro_get_memory_size(unsigned i) { (void)i; return 0; }
unsigned retro_get_region(void) { return 0; }
void retro_cheat_reset(void) {}
void retro_cheat_set(unsigned a, bool b, const char *c) { (void)a; (void)b; (void)c; }
