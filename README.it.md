![Linux Retro Gaming Console](docs/logo.png)

# Linux Retro Gaming Console per la console portatile (handheld) SJGAM M27

> **Solo per la handheld SJGAM M27** (chip Rockchip RK3188, schermo 1024×600, Android 4.4). Non è adatto ad altre console, nemmeno ad altri modelli SJGAM.
>
> **For the SJGAM M27 handheld only.** English version: [README.md](README.md)

Trasforma la handheld **SJGAM M27** in una console di gioco Linux: si accende direttamente in un menu grafico, senza avviare Android, e usa i giochi già presenti sulla microSD. Attiva anche ADB root via USB.

**🇮🇹 Italiano** · [🇬🇧 English](README.md)

![La SJGAM M27 con Linux Retro Gaming Console](docs/photos/home.jpg)

| | |
|---|---|
| ![Elenco dei giochi sulla console](docs/photos/list.jpg) | ![Copertine sulla console](docs/photos/covers.jpg) |

*Foto di una vera SJGAM M27. Giochi e copertine che si vedono sono sulla microSD venduta con la console: non sono inclusi in questo progetto.*

| | |
|---|---|
| ![Home](docs/screenshots/home.png) | ![Copertine](docs/screenshots/copertine.png) |
| ![Elenco](docs/screenshots/elenco.png) | ![Impostazioni](docs/screenshots/impostazioni.png) |

*Schermate del menu generate al PC con lo stesso codice della console. Giochi e copertine sono inventati: non sono inclusi.*

- Menu a schermo intero 1024×600 in 5 lingue, con copertine, giochi recenti, sfondi e impostazioni
- Luci dei joystick accese o spente dalle impostazioni
- Un menu dentro ogni gioco (tieni premuto START): salva, carica, riavvia, esci
- NES, SNES, Mega Drive, Master System, Game Gear, Game Boy/Color/Advance, PlayStation, Nintendo 64, PSP, PC Engine e CD, Neo Geo Pocket, WonderSwan, Atari 2600/5200/7800/Lynx, MS-DOS, arcade (CPS-1/2/3, FBNeo, MAME)
- Grafica 3D sul chip Mali-400 anche con Android fermo
- Android resta installato e si può sempre riaprire

## Come si installa

➡️ **[Guida completa](docs/GUIDA.md)**

In breve: backup della console → aggiunta di un file a `/system` → ADB → `installa.sh` → `avvio_diretto.sh attiva`.

## Prima di iniziare

- Funziona **solo** con la handheld SJGAM M27, chip **RK3188**, Android 4.4, kernel di fabbrica **3.0.36+ #1857**. Gli script controllano e si fermano se trovano altro.
- È stato provato su **una sola console**. Modificare il sistema può renderla inutilizzabile: fai il backup, lo fai a tuo rischio.
- Dopo l'installazione ADB dà accesso **root senza chiedere conferma** a chiunque colleghi un cavo USB.
- **ROM e BIOS non sono inclusi** e non vanno chiesti qui.

## Cosa non c'è

- **Dreamcast**: il programma c'è (`m27_dc`), l'emulatore no. Quello di fabbrica è un file del produttore, alterato perché non si possa usare altrove, e non viene distribuito né modificato qui. Chi ha un proprio core libretro Flycast per ARMv7, OpenGL ES 2.0 e Android 4.4 può metterlo in `2_linux/downloads/flycast.so` prima di installare.
- **Nintendo DS**.

## Contenuto

| Cartella | Contenuto |
|---|---|
| `1_unlock/` | backup, modifica di `/system`, file ADB per la microSD |
| `2_linux/` | menu ed emulatori già compilati, installazione, avvio diretto, aggiornamento, controllo dei file |
| `source/` | tutto il codice e gli script per ricompilarlo |
| `docs/` | guide in italiano e inglese, schermate, foto |
| `licenses/` | testi delle licenze degli emulatori |

## Licenza e ringraziamenti

Codice originale MIT, modulo ADB GPL-2.0. Alcuni emulatori **vietano l'uso commerciale**: vedi [LICENZE.md](LICENZE.md).

Grazie agli autori degli emulatori e di libretro, a [bbelos/rk3188-kernel](https://github.com/bbelos/rk3188-kernel) per i sorgenti del kernel e a [Sjgam-m27-Unclock](https://github.com/wisittheunknow-sys/Sjgam-m27-Unclock) per lo studio della console, compresa la modalità Loader.
