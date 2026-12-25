/* M27: esegue un emulatore libretro per Android (Flycast).  uso: m27_host EMULATORE FD_MEMORIA FD_COMANDI FD_RISPOSTE */
#include "host_gl.h"

/* ---- libretro ---- */
static struct { char *k, *v; } vars[256];
static int nvars;
static const char *const force[][2] = {	/* Mali-400: conta la velocita' */
	{"reicast_threaded_rendering", "enabled"}, {"reicast_internal_resolution", "640x480"}, {"reicast_alpha_sorting", "per-strip (fast, least accurate)"},
	{"reicast_anisotropic_filtering", "off"}, {"reicast_digital_triggers", "enabled"}, {"reicast_gdrom_fast_loading", "enabled"}, {"reicast_enable_dsp", "disabled"}, {"reicast_mipmapping", "disabled"}, {"reicast_fog", "enabled"},
	{"reicast_volume_modifier_enable", "disabled"}, {"reicast_enable_rttb", "disabled"}, {"reicast_auto_skip_frame", "more"}, {"reicast_boot_to_bios", "disabled"},
	{"reicast_language", "Italian"}, {"reicast_per_content_vmus", "disabled"}, {"reicast_texupscale", "1"},
};
static void add_vars(const struct retro_variable *v)
{
	for (; v && v->key && v->value; v++) {
		const char *p = strstr(v->value, "; ");
		if (!p || nvars == 256) continue;
		p += 2;
		U n = 0;
		while (p[n] && p[n] != '|') n++;
		char *d = calloc(n + 1, 1);
		memcpy(d, p, n);
		if (getenv("M27_OPZIONI")) printf("%s: %s\n", v->key, p);
		for (U f = 0; f < sizeof force / sizeof *force; f++)
			if (!strcmp(force[f][0], v->key)) { if (strstr(p, force[f][1])) d = strdup(force[f][1]); else say("%s non accetta %s", v->key, force[f][1]); }
		const char *o = user(v->key);
		if (o) d = (char *)o;
		int i = 0;
		while (i < nvars && strcmp(vars[i].k, v->key)) i++;
		if (i == nvars) vars[nvars++].k = strdup(v->key);
		vars[i].v = d;
	}
}
static void logger(enum retro_log_level l, const char *f, ...)
{
	__builtin_va_list a;
	if (l < RETRO_LOG_WARN && !getenv("M27_LOG")) return;
	__builtin_va_start(a, f); vprintf(f, a); __builtin_va_end(a);
	fflush(NULL);
}
static bool env(unsigned c, void *d)
{
	switch (c) {
	case RETRO_ENVIRONMENT_SET_HW_RENDER: {
		struct retro_hw_render_callback *h = d;
		say("grafica richiesta: tipo %d versione %u.%u", h->context_type, h->version_major, h->version_minor);
		if (h->context_type != RETRO_HW_CONTEXT_OPENGLES2) return false;
		h->get_current_framebuffer = get_fb; h->get_proc_address = proc;
		cb = *h; hw = 1;
		return true;
	}
	case RETRO_ENVIRONMENT_GET_PREFERRED_HW_RENDER: *(unsigned *)d = RETRO_HW_CONTEXT_OPENGLES2; return true;
	case RETRO_ENVIRONMENT_SET_PIXEL_FORMAT:
	case RETRO_ENVIRONMENT_SET_INPUT_DESCRIPTORS:
	case RETRO_ENVIRONMENT_SET_CONTROLLER_INFO:
	case RETRO_ENVIRONMENT_SET_PERFORMANCE_LEVEL:
	case RETRO_ENVIRONMENT_SET_SUPPORT_NO_GAME: return true;
	case RETRO_ENVIRONMENT_SET_VARIABLES: add_vars(d); return true;
	case RETRO_ENVIRONMENT_GET_VARIABLE: {
		struct retro_variable *v = d;
		v->value = NULL;
		for (int i = 0; i < nvars; i++) if (!strcmp(vars[i].k, v->key)) v->value = vars[i].v;
		return v->value != NULL;
	}
	case RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE: *(bool *)d = false; return true;
	case RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY: *(const char **)d = BASE "/bios"; return true;
	case RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY: *(const char **)d = BASE "/salvataggi"; return true;
	case RETRO_ENVIRONMENT_GET_CAN_DUPE: *(bool *)d = true; return true;
	case RETRO_ENVIRONMENT_GET_LANGUAGE: *(unsigned *)d = RETRO_LANGUAGE_ENGLISH; return true;
	case RETRO_ENVIRONMENT_GET_LOG_INTERFACE: ((struct retro_log_callback *)d)->log = logger; return true;
	case RETRO_ENVIRONMENT_SET_MESSAGE: say("messaggio: %s", ((struct retro_message *)d)->msg); return true;
	case RETRO_ENVIRONMENT_SET_GEOMETRY: av.geometry.aspect_ratio = ((struct retro_game_geometry *)d)->aspect_ratio; r->geo = av.geometry.aspect_ratio; return true;
	case RETRO_ENVIRONMENT_SET_SYSTEM_AV_INFO: av.timing = ((struct retro_system_av_info *)d)->timing; r->geo = ((struct retro_system_av_info *)d)->geometry.aspect_ratio; r->fps = av.timing.fps; r->rate = av.timing.sample_rate; return true;
	}
	return false;
}
static size_t audioN(const int16_t *d, size_t n)
{
	size_t k = r->na + n > REM_AUDIO ? (size_t)(REM_AUDIO - r->na) : n;
	memcpy(r->audio + r->na * 2, d, k * 4);
	r->na += k; r->drops += n - k;
	return n;
}
static void audio1(int16_t a, int16_t b) { int16_t d[2] = {a, b}; audioN(d, 1); }
static void inpoll(void) {}
static int16_t instate(unsigned port, unsigned dev, unsigned idx, unsigned id)
{
	(void)idx;
	if (!port && (dev & 0xff) == RETRO_DEVICE_ANALOG && idx == RETRO_DEVICE_INDEX_ANALOG_LEFT) return id == RETRO_DEVICE_ID_ANALOG_X ? r->lx : r->ly;
	if (port || (dev & 0xff) != RETRO_DEVICE_JOYPAD || id > 15) return 0;
	return r->keys >> id & 1;
}

static bool (*c_load)(const struct retro_game_info *), (*c_ser)(void *, size_t), (*c_unser)(const void *, size_t);
static size_t (*c_size)(void);
static void (*c_run)(void), (*c_reset)(void), (*c_unload)(void), (*c_deinit)(void), (*c_init)(void), (*c_av)(struct retro_system_av_info *), (*c_info)(struct retro_system_info *);
static void (*c_env)(retro_environment_t), (*c_video)(retro_video_refresh_t), (*c_a1)(retro_audio_sample_t), (*c_an)(retro_audio_sample_batch_t), (*c_poll)(retro_input_poll_t), (*c_state)(retro_input_state_t), (*c_port)(unsigned, unsigned);

static int start(void)
{
	static const struct { void *p; const char *n; } f[] = {
		{&c_load, "retro_load_game"}, {&c_ser, "retro_serialize"}, {&c_unser, "retro_unserialize"}, {&c_size, "retro_serialize_size"}, {&c_run, "retro_run"}, {&c_reset, "retro_reset"},
		{&c_unload, "retro_unload_game"}, {&c_deinit, "retro_deinit"}, {&c_init, "retro_init"}, {&c_av, "retro_get_system_av_info"}, {&c_info, "retro_get_system_info"}, {&c_env, "retro_set_environment"},
		{&c_video, "retro_set_video_refresh"}, {&c_a1, "retro_set_audio_sample"}, {&c_an, "retro_set_audio_sample_batch"}, {&c_poll, "retro_set_input_poll"}, {&c_state, "retro_set_input_state"}, {&c_port, "retro_set_controller_port_device"},
	};
	struct retro_system_info si;
	struct retro_game_info g;
	memset(&si, 0, sizeof si); memset(&g, 0, sizeof g);
	for (U i = 0; i < sizeof f / sizeof *f; i++) if (!(*(P *)f[i].p = dlsym(core, f[i].n))) { say("manca %s", f[i].n); return 0; }
	if (!gl_load()) return 0;
	c_env(env); c_info(&si);
	snprintf(r->name, sizeof r->name, "%s", si.library_name); snprintf(r->version, sizeof r->version, "%s", si.library_version);
	c_video(video); c_a1(audio1); c_an(audioN); c_poll(inpoll); c_state(instate);
	c_init();
	g.path = strdup(r->path);
	if (!c_load(&g)) { say("%s non apre %s", r->name, g.path); return 0; }
	if (!hw) { say("l'emulatore non ha chiesto la grafica 3D"); return 0; }
	memset(&av, 0, sizeof av);
	c_av(&av);
	r->geo = av.geometry.aspect_ratio; r->fps = av.timing.fps; r->rate = av.timing.sample_rate;
	c_port(0, RETRO_DEVICE_JOYPAD);
	if (!gl_open()) return 0;
	cb.context_reset();
	return 1;
}
static int state(int save)
{
	char t[1100];
	void *b, *f;
	int ok = 0;
	if (save) {
		U n = c_size();
		snprintf(t, sizeof t, "%s.tmp", r->path);
		if (!n || !(b = malloc(n))) return 0;
		if (c_ser(b, n) && (f = fopen(t, "wb"))) {
			ok = fwrite(b, 1, n, f) == n && !fflush(f) && !fsync(fileno(f));
			ok = !fclose(f) && ok && !rename(t, r->path);
			if (!ok) unlink(t);
		}
		free(b);
	} else if ((f = fopen(r->path, "rb"))) {
		fseek(f, 0, 2);
		long n = ftell(f);
		fseek(f, 0, 0);
		if (n > 0 && (b = malloc(n))) { ok = fread(b, 1, n, f) == (U)n && c_unser(b, n); free(b); }
		fclose(f);
	}
	return ok;
}
int main(int c, char **a)
{
	char k;
	if (c < 5) return 2;
	int in = atoi(a[3]), out = atoi(a[4]);
	r = mmap(NULL, sizeof *r, 3, 1, atoi(a[2]), 0);
	if (r == (void *)-1 || r->size != sizeof *r) { say("memoria condivisa non valida"); return 3; }
	core = dlopen(a[1], 0);
	if (!core) { say("%s", dlerror()); return 4; }
	while (read(in, &k, 1) == 1) {
		int ok = 1;
		switch (k) {
		case 'I': ok = start(); break;
		case 'R': { double t = now(); c_run(); r->t_run += (F)(now() - t); break; }
		case 'S': ok = state(1); break;
		case 'L': ok = state(0); break;
		case 'X': c_reset(); break;
		case 'Q': c_unload(); r->ok = 1; if (write(out, &k, 1)) ; fflush(NULL); _exit(0);
		}
		r->ok = ok;
		if (write(out, &k, 1) != 1) break;
	}
	_exit(0);
}
