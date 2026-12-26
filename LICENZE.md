# Licenze – console handheld SJGAM M27

**🇮🇹 Italiano** · [🇬🇧 English](LICENSES.en.md)

Il codice originale (menu, script, programmi per la grafica Mali) è sotto licenza **MIT**. Il modulo `m27_adb` è **GPL-2.0**, come il kernel da cui deriva.

I programmi in `2_linux/console/` contengono emulatori di altri autori. **Alcuni vietano l'uso commerciale: non vendere questo pacchetto, né console con questo pacchetto installato.**

| Programma | Emulatore | Licenza |
|---|---|---|
| `m27_nes` | FCEUmm | GPL-2.0 |
| `m27_snes` | Snes9x 2005 | **non commerciale** |
| `m27_md` | Genesis Plus GX | **non commerciale** |
| `m27_gb` | Gambatte | GPL-2.0 |
| `m27_gba` | gpSP | GPL-2.0 |
| `m27_fba` | FB Alpha 2012 | **non commerciale** |
| `m27_neo` | FinalBurn Neo | **non commerciale** |
| `m27_m03` | MAME 2003-Plus | **non commerciale** |
| `m27_psx` | PCSX ReARMed | GPL-2.0 |
| `m27_pce` | Beetle PCE Fast | GPL-2.0 |
| `m27_ws` | Beetle WonderSwan | GPL-2.0 |
| `m27_ngp` | RACE | GPL-2.0 |
| `m27_lynx` | Handy | zlib |
| `m27_a26` | Stella 2014 | GPL-2.0 |
| `m27_a52` | a5200 | GPL-2.0 |
| `m27_a78` | ProSystem | GPL-2.0 |
| `m27_dos` | DOSBox Pure | GPL-2.0 |

I testi completi sono in `licenses/`. Versione esatta e indirizzo dei sorgenti di ogni emulatore sono in `source/emulatori.txt`; `source/compila_emulatori.sh` li scarica e li ricompila. Nessun emulatore è stato modificato.

Non sono inclusi, ma presi durante l'installazione:

- **PPSSPP 1.17.1** (GPL-2.0+), scaricato da ppsspp.org. Sorgenti: https://github.com/hrydgard/ppsspp/tree/v1.17.1
- **Mupen64Plus** (GPL-2.0) e SDL2 (zlib), copiati dalla console di chi installa. I file `.ini` e `.conf` in `console/n64` vengono da Mupen64Plus AE.

Altri componenti: Open Sans (`latin.ttf`, SIL OFL 1.1), WenQuanYi Zen Hei (`cjk.ttf`, GPL-2.0 con eccezione per i font), stb_image e stb_truetype (dominio pubblico/MIT), puff di Mark Adler (zlib), `libretro.h` (MIT). I sorgenti del kernel RK3188 sono in https://github.com/bbelos/rk3188-kernel (commit `b5bfa861`).

## Licenza MIT in italiano

Traduzione di cortesia, senza valore legale: fa fede il testo inglese in [LICENSE](LICENSE).

> Copyright (c) 2026 Linux Retro Gaming Console contributors
>
> È concesso gratuitamente, a chiunque ottenga una copia di questo software e dei file di documentazione associati (il "Software"), il permesso di trattare il Software senza restrizioni, compresi senza limitazione i diritti di usare, copiare, modificare, unire, pubblicare, distribuire, concedere in sublicenza e/o vendere copie del Software, e di permettere di fare altrettanto a chi riceve il Software, alle seguenti condizioni:
>
> L'avviso di copyright qui sopra e questo avviso di permesso devono essere inclusi in tutte le copie o parti sostanziali del Software.
>
> IL SOFTWARE È FORNITO "COSÌ COM'È", SENZA GARANZIE DI ALCUN TIPO, ESPLICITE O IMPLICITE, COMPRESE TRA L'ALTRO LE GARANZIE DI COMMERCIABILITÀ, DI IDONEITÀ A UN FINE PARTICOLARE E DI NON VIOLAZIONE DI DIRITTI ALTRUI. IN NESSUN CASO GLI AUTORI O I TITOLARI DEL COPYRIGHT SARANNO RESPONSABILI PER RECLAMI, DANNI O ALTRE RESPONSABILITÀ, DERIVANTI DA CONTRATTO, ILLECITO O ALTRO, CAUSATI DAL SOFTWARE, DAL SUO USO O DA ALTRE OPERAZIONI CON IL SOFTWARE, O AD ESSI COLLEGATI.

Questa licenza vale solo per il codice originale del progetto. Emulatori, font e altre parti di terzi mantengono le proprie licenze, i cui testi in `licenses/` sono nella lingua originale.
