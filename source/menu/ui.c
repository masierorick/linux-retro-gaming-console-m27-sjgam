/* M27: testo, forme, lingue e impostazioni. */
#include "ui.h"
#include <unistd.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#include "stb_truetype.h"

__asm__(".section .rodata\n.balign 4\n.globl f_latin\nf_latin:\n.incbin \"latin.ttf\"\n.previous\n");
extern const unsigned char f_latin[];

typedef struct { int cp, px, w, h, x, y; float adv; uint8_t *b; } Glyph;
static Glyph gl[8192];
static stbtt_fontinfo font[2];

int utf8(const char **s)
{
	const unsigned char *p = (const unsigned char *)*s;
	int c = *p++, n = c >= 0xf0 ? 3 : c >= 0xe0 ? 2 : c >= 0xc0 ? 1 : 0;
	if (n) {
		c &= 0x3f >> n;
		while (n-- && (*p & 0xc0) == 0x80) c = c << 6 | (*p++ & 0x3f);
	} else if (c >= 0x80) c = '?';
	*s = (const char *)p;
	return c;
}

static Glyph *glyph(int cp, int px)
{
	unsigned h = (cp * 31u + px * 2654435761u) & 8191;
	for (int i = 0; i < 8; i++) {
		Glyph *g = &gl[(h + i) & 8191];
		if (g->px == px && g->cp == cp) return g;
		if (g->px && i < 7) continue;
		free(g->b);
		int f = 0, id = stbtt_FindGlyphIndex(&font[0], cp), adv, lsb;
		if (!id && font[1].data && (id = stbtt_FindGlyphIndex(&font[1], cp))) f = 1;
		if (!id) id = stbtt_FindGlyphIndex(&font[0], '?');
		float s = stbtt_ScaleForPixelHeight(&font[f], px);
		stbtt_GetGlyphHMetrics(&font[f], id, &adv, &lsb);
		*g = (Glyph){.cp = cp, .px = px, .adv = adv * s};
		g->b = stbtt_GetGlyphBitmap(&font[f], s, s, id, &g->w, &g->h, &g->x, &g->y);
		return g;
	}
	return NULL;
}


int ui_init(const unsigned char *extra)
{
	if (!stbtt_InitFont(&font[0], f_latin, 0)) return -1;
	if (extra && !stbtt_InitFont(&font[1], extra, 0)) font[1].data = NULL;
	return 0;
}
float ui_advance(int cp, int px) { return glyph(cp, px)->adv; }

float ui_width(const char *s, int px)
{
	float w = 0;
	while (*s) w += glyph(utf8(&s), px)->adv;
	return w;
}

/* scrive entro maxw, con i puntini se non ci sta; ritorna la larghezza */
float text(float x, int y, const char *s, int px, uint32_t c, float maxw)
{
	float x0 = x, end = x + maxw;
	int cut = maxw > 0 && ui_width(s, px) > maxw;
	if (cut) end -= glyph(0x2026, px)->adv;
	int base = y + (int)(px * .78f);
	while (*s) {
		int cp = utf8(&s);
		Glyph *g = glyph(cp, px);
		if (cut && x + g->adv > end) {
			if (cp == 0x2026 && !*s) break;
			s = "\xe2\x80\xa6";
			end = 1e9;
			continue;
		}
		for (int j = 0; g->b && j < g->h; j++) {
			int yy = base + g->y + j, xx = (int)x + g->x;
			if (yy < 0 || yy >= CH) continue;
			for (int i = 0; i < g->w; i++) {
				unsigned a = g->b[j * g->w + i];
				if (a && xx + i >= 0 && xx + i < CW) canvas[yy][xx + i] = mix(canvas[yy][xx + i], c, a);
			}
		}
		x += g->adv;
	}
	return x - x0;
}
void centered(int cx, int y, const char *s, int px, uint32_t c, float maxw)
{
	float w = ui_width(s, px);
	if (w > maxw) w = maxw;
	text(cx - w / 2, y, s, px, c, maxw);
}

uint32_t shade(uint32_t c, float k)
{
	int r = (c & 255) * k, g = (c >> 8 & 255) * k, b = (c >> 16 & 255) * k;
	return RGB(r > 255 ? 255 : r, g > 255 ? 255 : g, b > 255 ? 255 : b);
}
float corner(int i, int j, int w, int h, float r)
{
	float x = i + .5f, y = j + .5f, dx = x < r ? r - x : x > w - r ? x - (w - r) : 0, dy = y < r ? r - y : y > h - r ? y - (h - r) : 0;
	if (dx <= 0 || dy <= 0) return 1;
	float d = r + .5f - sqrtf(dx * dx + dy * dy);
	return d < 0 ? 0 : d > 1 ? 1 : d;
}
void rrect(int x, int y, int w, int h, int r, uint32_t c, int alpha)
{
	for (int j = 0; j < h; j++) {
		int yy = y + j;
		if (yy < 0 || yy >= CH) continue;
		int edge = j < r || j >= h - r;
		for (int i = x < 0 ? -x : 0; i < w && x + i < CW; i++) {
			int a = edge && (i < r || i >= w - r) ? (int)(alpha * corner(i, j, w, h, r)) : alpha;
			uint32_t *d = &canvas[yy][x + i];
			*d = a >= 255 ? c : mix(*d, c, a);
		}
	}
}
void veil(int y0, int y1, uint32_t c, int a)
{
	for (int y = y0; y < y1; y++) for (int x = 0; x < CW; x++) canvas[y][x] = mix(canvas[y][x], c, a);
}
void footer(const char *s)
{
	char b[200], *p = b, *k, *v;
	float x = 28;
	snprintf(b, sizeof b, "%s", s);
	while ((k = strsep(&p, "|")) && (v = strsep(&p, "|"))) {
		float w = ui_width(k, 19) + 18;
		if (w < 28) w = 28;
		rrect(x, CH - 42, w, 28, 14, RGB(235, 238, 245), 255);
		text(x + (w - ui_width(k, 19)) / 2, CH - 39, k, 19, RGB(20, 24, 34), 0);
		x += w + 8;
		x += text(x, CH - 40, v, 20, GREY, 0) + 26;
	}
}

/* ---------- lingue ---------- */
static const char *const strs[T_COUNT][NLANG] = {
	{"Italiano", "English", "Español", "Français", "Deutsch"},
	{"Ultimi giocati", "Recently played", "Jugados recientemente", "Joués récemment", "Zuletzt gespielt"},
	{"Riprendi da dove eri", "Pick up where you left off", "Sigue donde lo dejaste", "Reprenez où vous étiez", "Dort weiterspielen, wo du warst"},
	{"Versioni modificate", "Modified versions", "Versiones modificadas", "Versions modifiées", "Modifizierte Versionen"},
	{"Impostazioni", "Settings", "Ajustes", "Réglages", "Einstellungen"},
	{"Lingua, immagine, audio", "Language, picture, sound", "Idioma, imagen, sonido", "Langue, image, son", "Sprache, Bild, Ton"},
	{"giochi", "games", "juegos", "jeux", "Spiele"},
	{"Apri", "Open", "Abrir", "Ouvrir", "Öffnen"},
	{"Indietro", "Back", "Atrás", "Retour", "Zurück"},
	{"Torna ad Android", "Back to Android", "Volver a Android", "Retour à Android", "Zurück zu Android"},
	{"Gioca", "Play", "Jugar", "Jouer", "Spielen"},
	{"Elenco", "List", "Lista", "Liste", "Liste"},
	{"Copertine", "Covers", "Carátulas", "Jaquettes", "Cover"},
	{"Pagina", "Page", "Página", "Page", "Seite"},
	{"Lettera", "Letter", "Letra", "Lettre", "Buchstabe"},
	{"Cambia", "Change", "Cambiar", "Changer", "Ändern"},
	{"Nessun gioco in questa cartella", "No games in this folder", "No hay juegos en esta carpeta", "Aucun jeu dans ce dossier", "Keine Spiele in diesem Ordner"},
	{"Qui compariranno i giochi avviati", "Games you start will appear here", "Aquí aparecerán los juegos iniciados", "Les jeux lancés apparaîtront ici", "Gestartete Spiele erscheinen hier"},
	{"Caricamento", "Loading", "Cargando", "Chargement", "Wird geladen"},
	{"Tieni premuto START per il menu e per uscire", "Hold START for the menu and to quit", "Mantén pulsado START para el menú y salir", "Maintenez START pour le menu et quitter", "START gedrückt halten: Menü und Beenden"},
	{"Formato immagine", "Picture size", "Formato de imagen", "Format d'image", "Bildformat"},
	{"Originale", "Original", "Original", "Original", "Original"},
	{"4:3", "4:3", "4:3", "4:3", "4:3"},
	{"Schermo intero", "Full screen", "Pantalla completa", "Plein écran", "Vollbild"},
	{"Pixel interi", "Whole pixels", "Píxeles enteros", "Pixels entiers", "Ganze Pixel"},
	{"Filtro immagine", "Picture filter", "Filtro de imagen", "Filtre d'image", "Bildfilter"},
	{"Nitido", "Sharp", "Nítido", "Net", "Scharf"},
	{"Morbido", "Smooth", "Suave", "Doux", "Weich"},
	{"Linee CRT", "CRT lines", "Líneas CRT", "Lignes CRT", "CRT-Linien"},
	{"Luminosità", "Brightness", "Brillo", "Luminosité", "Helligkeit"},
	{"Volume", "Volume", "Volumen", "Volume", "Lautstärke"},
	{"Vista dei giochi", "Game view", "Vista de juegos", "Affichage des jeux", "Spieleansicht"},
	{"Schede dei sistemi", "System cards", "Tarjetas de sistemas", "Cartes des systèmes", "Systemkarten"},
	{"Icone", "Icons", "Iconos", "Icônes", "Symbole"},
	{"Mostra FPS", "Show FPS", "Mostrar FPS", "Afficher les FPS", "FPS anzeigen"},
	{"Sì", "On", "Sí", "Oui", "Ein"},
	{"No", "Off", "No", "Non", "Aus"},
	{"Rotazione schermo", "Screen rotation", "Rotación de pantalla", "Rotation de l'écran", "Bildschirmdrehung"},
	{"Normale", "Normal", "Normal", "Normale", "Normal"},
	{"Capovolta", "Flipped", "Invertida", "Inversée", "Umgedreht"},
	{"Svuota ultimi giocati", "Clear recently played", "Vaciar jugados recientemente", "Vider les jeux récents", "Zuletzt gespielt leeren"},
	{"Fatto", "Done", "Hecho", "Fait", "Fertig"},
	{"Informazioni", "About", "Información", "Informations", "Informationen"},
	{"Riavvia la console", "Restart the console", "Reiniciar la consola", "Redémarrer la console", "Konsole neu starten"},
	{"Riprendi", "Resume", "Continuar", "Reprendre", "Fortsetzen"},
	{"Salva stato", "Save state", "Guardar estado", "Sauvegarder l'état", "Spielstand sichern"},
	{"Carica stato", "Load state", "Cargar estado", "Charger l'état", "Spielstand laden"},
	{"Riavvia il gioco", "Restart the game", "Reiniciar el juego", "Redémarrer le jeu", "Spiel neu starten"},
	{"Esci dal gioco", "Quit the game", "Salir del juego", "Quitter le jeu", "Spiel beenden"},
	{"Pausa", "Paused", "Pausa", "Pause", "Pause"},
	{"Stato salvato", "State saved", "Estado guardado", "État sauvegardé", "Spielstand gesichert"},
	{"Stato caricato", "State loaded", "Estado cargado", "État chargé", "Spielstand geladen"},
	{"Operazione non riuscita", "It didn't work", "No se pudo completar", "Échec de l'opération", "Fehlgeschlagen"},
	{"Il file del gioco non è leggibile", "The game file can't be read", "No se puede leer el archivo del juego", "Le fichier du jeu est illisible", "Die Spieldatei ist nicht lesbar"},
	{"L'archivio ZIP è danneggiato", "The ZIP file is damaged", "El archivo ZIP está dañado", "L'archive ZIP est endommagée", "Die ZIP-Datei ist beschädigt"},
	{"L'emulatore non riconosce questo gioco", "The emulator doesn't recognise this game", "El emulador no reconoce este juego", "L'émulateur ne reconnaît pas ce jeu", "Der Emulator erkennt dieses Spiel nicht"},
	{"Premi un tasto", "Press any button", "Pulsa un botón", "Appuyez sur un bouton", "Taste drücken"},
	{"Scegli", "Select", "Elegir", "Choisir", "Auswählen"},
	{"Premi di nuovo A per confermare", "Press A again to confirm", "Pulsa A otra vez para confirmar", "Appuyez encore sur A pour confirmer", "Zum Bestätigen erneut A drücken"},
	{"Scritta della home", "Home logo", "Logotipo de inicio", "Logo de l'accueil", "Logo der Startseite"},
	{"Sala giochi", "Arcade", "Recreativa", "Arcade", "Spielhalle"},
	{"Neon", "Neon", "Neón", "Néon", "Neon"},
	{"Anni 80", "Eighties", "Años 80", "Années 80", "80er"},
	{"Terminale", "Terminal", "Terminal", "Terminal", "Terminal"},
	{"Cartuccia", "Cartridge", "Cartucho", "Cartouche", "Modul"},
	{"Moderno", "Modern", "Moderno", "Moderne", "Modern"},
	{"Tutti i giochi", "All games", "Todos los juegos", "Tous les jeux", "Alle Spiele"},
	{"Tutte le console insieme", "Every system together", "Todas las consolas juntas", "Toutes les consoles réunies", "Alle Konsolen zusammen"},
	{"Questo gioco si apre in Android: attendi", "This game opens in Android: please wait", "Este juego se abre en Android: espera", "Ce jeu s'ouvre dans Android : patientez", "Dieses Spiel öffnet in Android: bitte warten"},
	{"Per tornare qui tieni premuti SELECT + START", "To come back here, hold SELECT + START", "Para volver aquí, mantén SELECT + START", "Pour revenir ici, maintenez SELECT + START", "Zurück hierher: SELECT + START halten"},
	{"Sfondo della home", "Home background", "Fondo de inicio", "Fond de l'accueil", "Hintergrund der Startseite"},
	{"Tramonto anni 80", "Eighties sunset", "Atardecer años 80", "Coucher de soleil 80", "80er-Sonnenuntergang"},
	{"Spazio", "Space", "Espacio", "Espace", "Weltraum"},
	{"Sala giochi", "Arcade", "Recreativa", "Arcade", "Spielhalle"},
	{"Colore della console", "System colour", "Color de la consola", "Couleur de la console", "Farbe der Konsole"},
	{"Immagine mia", "My picture", "Mi imagen", "Mon image", "Eigenes Bild"},
	{"Spegni la console", "Power off", "Apagar la consola", "Éteindre la console", "Konsole ausschalten"},
	{"Apri Android", "Open Android", "Abrir Android", "Ouvrir Android", "Android öffnen"},
	{"Luci dei joystick", "Joystick lights", "Luces de los joysticks", "Lumières des joysticks", "Joystick-Beleuchtung"},
};
const char *tr(int id) { return strs[id][cfg.lang]; }

#ifndef LEDS
#define LEDS "/sys/class/gpio/gpio169/value"
#endif
/* ---------- impostazioni ---------- */
Cfg cfg = {.bright = 70, .volume = 70, .logo = 2, .aspect = 2};
static const struct { const char *k; int *v, max; } keys[] = {
	{"lingua", &cfg.lang, NLANG - 1}, {"immagine", &cfg.aspect, 3}, {"filtro", &cfg.filter, 2}, {"luminosita", &cfg.bright, 100},
	{"volume", &cfg.volume, 100}, {"vista", &cfg.view, 1}, {"schede", &cfg.cards, 1}, {"fps", &cfg.fps, 1}, {"scritta", &cfg.logo, 5}, {"sfondo", &cfg.bg, 4},
};
void cfg_load(void)
{
	char l[100], k[40];
	int v;
	FILE *f = fopen(BASE "/config.txt", "r");
	while (f && fgets(l, sizeof l, f))
		if (sscanf(l, "%39[^=]=%d", k, &v) == 2)
			for (unsigned i = 0; i < sizeof keys / sizeof *keys; i++)
				if (!strcmp(k, keys[i].k) && v >= 0 && v <= keys[i].max) *keys[i].v = v;
	if (f) fclose(f);
	if (cfg.bright < 10) cfg.bright = 10;
}
void cfg_save(void)
{
	FILE *f = fopen(BASE "/config.tmp", "w");
	if (!f) return;
	for (unsigned i = 0; i < sizeof keys / sizeof *keys; i++) fprintf(f, "%s=%d\n", keys[i].k, *keys[i].v);
	if (!fclose(f)) rename(BASE "/config.tmp", BASE "/config.txt");
}
/* Le luci sono sul GPIO0_B1, che il kernel esporta gia' come gpio169: 1 accese. La scelta sta in un file suo. */
int leds(int on)
{
	static int cur = -1;
	int c;
	FILE *f;
	if (cur < 0) {
		cur = 1;
		if ((f = fopen(BASE "/led", "r"))) { if ((c = fgetc(f)) == '0') cur = 0; fclose(f); }
	}
	if (on >= 0 && on != cur) {
		cur = on;
		if ((f = fopen(BASE "/led", "w"))) { fprintf(f, "%d\n", cur); fclose(f); }
	}
	if ((f = fopen(LEDS, "w"))) { fprintf(f, "%d\n", cur); fclose(f); }
	return cur;
}
static int turn(int *v, int n, int dir) { return *v = (*v + dir + n) % n; }
const char *opt_label(int o)
{
	static const short l[] = {-1, T_ASPECT, T_FILTER, T_BRIGHT, T_VOLUME, T_VIEW, T_CARDS, T_FPS, T_ROT, T_LOGO, T_BG, T_LEDS};
	return o == O_LANG ? "Lingua / Language" : tr(l[o]);
}
const char *opt_value(int o, int dir)
{
	static char t[16];
	int *p = o == O_BRIGHT ? &cfg.bright : &cfg.volume, lo = o == O_BRIGHT ? 10 : 0;
	switch (o) {
	case O_LANG: turn(&cfg.lang, NLANG, dir); return tr(T_LANG);
	case O_ASPECT: return tr(T_ASP0 + turn(&cfg.aspect, 4, dir));
	case O_FILTER: return tr(T_FIL0 + turn(&cfg.filter, 3, dir));
	case O_VIEW: return tr(turn(&cfg.view, 2, dir) ? T_LIST : T_COVERS);
	case O_CARDS: return tr(turn(&cfg.cards, 2, dir) ? T_COVERS : T_ICONS);
	case O_BG:
		turn(&cfg.bg, 5, dir);
		if (cfg.bg == 4 && !own_bg()) cfg.bg = dir < 0 ? 3 : 0;
		return tr(T_BG1 + cfg.bg);
	case O_LOGO: return tr(T_LOGO1 + turn(&cfg.logo, 6, dir));
	case O_FPS: return tr(turn(&cfg.fps, 2, dir) ? T_ON : T_OFF);
	case O_LED: return tr(leds(dir ? !leds(-1) : -1) ? T_ON : T_OFF);
	case O_ROT: if (dir) plat_rot_toggle(); return tr(plat_rot() == 90 ? T_NORMAL : T_FLIPPED);
	default:
		*p += dir * (o == O_VOLUME ? 5 : 10);
		if (*p < lo) *p = lo;
		if (*p > 100) *p = 100;
		if (o == O_BRIGHT && dir) plat_bright(cfg.bright);
		snprintf(t, sizeof t, "%d%%", *p);
		return t;
	}
}
int own_bg(void) { return !access(BASE "/sfondo.jpg", R_OK) || !access(BASE "/sfondo.png", R_OK); }
void volume_box(int x, int y)
{
	char t[8];
	uint32_t c = cfg.volume ? WHITE : RGB(255, 110, 100);
	rrect(x, y, VOL_W, VOL_H, 16, RGB(16, 18, 28), 255);
	rrect(x + 18, y + 21, 9, 14, 2, c, 255);			/* altoparlante */
	for (int i = 0; i < 12; i++) rrect(x + 26 + i, y + 22 - i, 1, 12 + 2 * i, 0, c, 255);
	if (cfg.volume)
		for (int k = 0; k < 1 + (cfg.volume > 35) + (cfg.volume > 70); k++)
			for (int i = -40; i <= 40; i += 2) rrect(x + 36 + (int)((10 + k * 7) * cosf(i * .0175f)), y + 27 + (int)((10 + k * 7) * sinf(i * .0175f)), 3, 3, 1, c, 255);
	else for (int i = 0; i < 14; i++) { rrect(x + 44 + i, y + 21 + i, 3, 3, 1, c, 255); rrect(x + 44 + i, y + 34 - i, 3, 3, 1, c, 255); }
	rrect(x + 78, y + 23, 180, 10, 5, RGB(62, 68, 86), 255);
	if (cfg.volume) rrect(x + 78, y + 23, 180 * cfg.volume / 100, 10, 5, ACCENT, 255);
	snprintf(t, sizeof t, "%d%%", cfg.volume);
	text(x + VOL_W - 14 - ui_width(t, 24), y + 15, t, 24, WHITE, 0);
}
int opt_bar(int o) { return o == O_BRIGHT ? cfg.bright : o == O_VOLUME ? cfg.volume : -1; }

void row(int y, const char *label, const char *value, int bar, int on)
{
	uint32_t c = on ? RGB(18, 22, 32) : RGB(215, 220, 230);
	if (on) rrect(110, y, 804, 44, 12, WHITE, 255);
	text(134, y + 6, label, 26, c, 400);
	if (!value) return;
	if (bar >= 0) {
		rrect(560, y + 18, 220, 8, 4, on ? RGB(200, 205, 215) : RGB(70, 76, 90), 255);
		rrect(560, y + 18, 220 * bar / 100 + 1, 8, 4, on ? RGB(30, 110, 200) : GREY, 255);
	}
	float w = ui_width(value, 26);
	text(870 - w, y + 6, value, 26, c, 0);
	if (on) {
		text(880, y + 6, "\xe2\x80\xba", 26, c, 0);
		text((bar >= 0 ? 556 : 870 - w) - 20, y + 6, "\xe2\x80\xb9", 26, c, 0);
	}
}
