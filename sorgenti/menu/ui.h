/* M27: testo, forme, lingue e impostazioni, comuni a menu ed emulatori. */
#pragma once
#include "plat.h"
#define BASE "/data/local/m27"
#define WHITE RGB(255, 255, 255)
#define GREY RGB(165, 172, 188)
#define ACCENT RGB(255, 200, 70)
int ui_init(const unsigned char *extra_font);
float ui_width(const char *s, int px);
float ui_advance(int cp, int px);
int utf8(const char **s);
float text(float x, int y, const char *s, int px, uint32_t c, float maxw);
void centered(int cx, int y, const char *s, int px, uint32_t c, float maxw);
uint32_t shade(uint32_t c, float k);
float corner(int i, int j, int w, int h, float r);
void rrect(int x, int y, int w, int h, int r, uint32_t c, int alpha);
void veil(int y0, int y1, uint32_t c, int alpha);
void footer(const char *s);
static inline uint32_t mix(uint32_t d, uint32_t s, unsigned a)
{
	a += a >> 7;
	uint32_t rb = (d & 0xff00ff) + ((((s & 0xff00ff) - (d & 0xff00ff)) * a) >> 8);
	uint32_t g = (d & 0xff00) + ((((s & 0xff00) - (d & 0xff00)) * a) >> 8);
	return 0xff000000u | (rb & 0xff00ff) | (g & 0xff00);
}

typedef struct { int lang, aspect, filter, bright, volume, view, cards, fps, logo, bg; } Cfg;
extern Cfg cfg;
void cfg_load(void);
void cfg_save(void);

enum { NLANG = 5 };
enum { T_LANG, T_RECENT, T_RESUME_SUB, T_HACK, T_SETTINGS, T_SETTINGS_SUB, T_GAMES, T_OPEN, T_BACK, T_ANDROID, T_PLAY, T_LIST,
	T_COVERS, T_PAGE, T_LETTER, T_CHANGE, T_EMPTY, T_EMPTYREC, T_LOADING, T_HINT, T_ASPECT, T_ASP0, T_ASP1, T_ASP2, T_ASP3,
	T_FILTER, T_FIL0, T_FIL1, T_FIL2, T_BRIGHT, T_VOLUME, T_VIEW, T_CARDS, T_ICONS, T_FPS, T_ON, T_OFF, T_ROT, T_NORMAL, T_FLIPPED,
	T_CLEAR, T_DONE, T_INFO, T_REBOOT, T_CONTINUE, T_SAVE, T_LOAD, T_RESET, T_QUIT, T_PAUSE, T_SAVED, T_LOADED, T_FAILED,
	T_BADROM, T_BADZIP, T_UNSUP, T_ANYKEY, T_SELECT, T_CONFIRM, T_LOGO, T_LOGO1, T_LOGO2, T_LOGO3, T_LOGO4, T_LOGO5, T_LOGO6, T_ALL, T_ALL_SUB, T_DROID, T_DROID_SUB, T_BG, T_BG1, T_BG2, T_BG3, T_BG4, T_BG5, T_POWER, T_OPENDROID, T_LEDS, T_COUNT };
const char *tr(int id);

/* Righe di impostazioni comuni: ritorna testo del valore; dir = -1/0/+1 lo cambia. */
enum { O_LANG, O_ASPECT, O_FILTER, O_BRIGHT, O_VOLUME, O_VIEW, O_CARDS, O_FPS, O_ROT, O_LOGO, O_BG, O_LED };
int leds(int on);		/* luci intorno alle levette: 0/1 le imposta, -1 applica l'ultima scelta */
const char *opt_label(int o);
const char *opt_value(int o, int dir);
int opt_bar(int o);	/* percentuale per le barre, -1 se non e' una barra */
#define VOL_W 340
#define VOL_H 56
void volume_box(int x, int y);	/* altoparlante, barra e percentuale */
int own_bg(void);		/* 1 se c'e' un'immagine dell'utente: sfondo.jpg o sfondo.png */
void row(int y, const char *label, const char *value, int bar, int on);
