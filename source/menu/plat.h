/* M27: schermo, tasti e audio su kernel Rockchip 3.0.36, senza Android. */
#pragma once
#include <stdint.h>
#define PW 600
#define PH 1024
#define CW 1024
#define CH 600
enum { K_UP, K_DOWN, K_LEFT, K_RIGHT, K_A, K_B, K_X, K_Y, K_L1, K_R1, K_L2, K_R2, K_SELECT, K_START, K_VOLDN, K_VOLUP, K_MENU, K_COUNT };
int plat_open(void);
void plat_close(void);
void plat_retake(void);
uint32_t *plat_page(int *stride);	/* pagina nascosta, orientamento del pannello */
void plat_flip(void);			/* mostra la pagina e aspetta il quadro */
int plat_rot(void);
void plat_bright(int pct);		/* 0 = ripristina il valore di Android */
void plat_rot_toggle(void);
uint32_t plat_stick(void);		/* direzioni premute solo con la levetta sinistra */
int m27_pcm_delay(void);		/* campioni ancora da suonare, -1 se non si sa */
extern int m27_pcm_periods;		/* riserva audio in blocchi da 512 */
uint32_t plat_poll(void);		/* tasti premuti, un bit per tasto */
int plat_wait_key(int ms);		/* prossimo tasto premuto (con ripetizione), -1 se scade */
int m27_pcm_start(int rate);
void m27_pcm_write(const int16_t *lr, int frames);
void m27_pcm_stop(void);
double plat_now(void);
extern volatile int plat_quit;
/* disegno su tela orizzontale CW x CH */
extern uint32_t canvas[CH][CW];
void c_rect(int x, int y, int w, int h, uint32_t c);
void c_text(int x, int y, const char *s, uint32_t c);
void c_show(void);
#define RGB(r, g, b) (0xff000000u | (uint32_t)(b) << 16 | (uint32_t)(g) << 8 | (uint32_t)(r))
