/* M27: memoria condivisa tra il programma Linux (m27_xxx) e quello che usa il driver Mali (m27_host).
 * Un byte sul tubo e' un comando; m27_host risponde con un byte quando ha finito.
 *   I carica path   R un quadro   S/L salva/carica stato in path   X riavvia   Q esci */
#pragma once
#define REM_AUDIO 16384		/* campioni stereo */
#define REM_OW 72
#define REM_OH 30
struct Rem {
	int size;			/* controllo: sizeof(struct Rem) */
	int keys;			/* un bit per tasto RetroPad */
	int lx, ly;			/* levetta sinistra, -32767..32767 */
	float t_run, t_swap;		/* ms spesi nell'emulatore e nel passaggio allo schermo, si azzerano leggendoli */
	int rot, aspect;		/* 90/270; impostazione formato */
	int ok, frames, drops;		/* esito; quadri mostrati; campioni audio persi */
	int osd_on, osd_serial;
	int vol_on, vol_serial;		/* riquadro del volume */
	unsigned vol[56 * 340];
	float geo;			/* proporzioni dichiarate dal gioco */
	float fps, rate;
	int na;
	short audio[REM_AUDIO * 2];
	unsigned osd[REM_OH * REM_OW];
	char path[1024], name[64], version[64];
};
