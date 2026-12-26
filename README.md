![Linux Retro Gaming Console](docs/logo.png)

# Linux Retro Gaming Console for the SJGAM M27 handheld console

> **For the SJGAM M27 handheld only** (Rockchip RK3188, 1024×600 screen, Android 4.4). Not for other consoles, including other SJGAM models.

It turns the **SJGAM M27** handheld into a Linux game console: it boots straight into a graphical menu, without starting Android, and uses the games already on the microSD. It also enables root ADB over USB.

[🇮🇹 Italiano](README.it.md) · **🇬🇧 English**

![The SJGAM M27 running Linux Retro Gaming Console](docs/photos/home.jpg)

| | |
|---|---|
| ![Game list on the console](docs/photos/list.jpg) | ![Covers on the console](docs/photos/covers.jpg) |

*Photos of a real SJGAM M27. The games and covers shown are on the microSD sold with the console: they are not included in this project.*

| | |
|---|---|
| ![Home](docs/screenshots/en/home.png) | ![Covers](docs/screenshots/en/covers.png) |
| ![List](docs/screenshots/en/list.png) | ![Settings](docs/screenshots/en/settings.png) |

*Menu screens rendered on a PC from the same code that runs on the console. Games and covers are made up: they are not included.*

- Full-screen 1024×600 menu in 5 languages, with covers, recently played games, backgrounds and settings
- Joystick lights on or off from the settings
- A menu inside every game (hold START): save, load, restart, quit
- NES, SNES, Mega Drive, Master System, Game Gear, Game Boy/Color/Advance, PlayStation, Nintendo 64, PSP, PC Engine and CD, Neo Geo Pocket, WonderSwan, Atari 2600/5200/7800/Lynx, MS-DOS, arcade (CPS-1/2/3, FBNeo, MAME)
- 3D graphics on the Mali-400 chip even with Android stopped
- Android stays installed and can always be opened again

## Installation

➡️ **[Full guide](docs/GUIDE.en.md)**

In short: back up the console → add one file to `/system` → ADB → `installa.sh` → `avvio_diretto.sh attiva`.

## Before you start

- It works **only** on the SJGAM M27 handheld, **RK3188** chip, Android 4.4, stock kernel **3.0.36+ #1857**. The scripts check this and stop if they find anything else.
- It has been tested on **a single console**. Changing the system can make it unusable: make the backup, and proceed at your own risk.
- Once installed, ADB gives **root access without confirmation** to anyone who plugs in a USB cable.
- **ROMs and BIOS files are not included**: please do not ask for them here.

## What is missing

- **Dreamcast**: the front end is here (`m27_dc`), the emulator is not. The factory one is a vendor file, altered so that it cannot be used elsewhere, and it is neither distributed nor modified here. If you have your own Flycast libretro core for ARMv7, OpenGL ES 2.0 and Android 4.4, save it as `2_linux/downloads/flycast.so` before installing.
- **Nintendo DS**.

## Contents

| Folder | Contents |
|---|---|
| `1_unlock/` | unlock: backup, change to `/system`, ADB files for the microSD |
| `2_linux/` | prebuilt menu and emulators, installation, direct boot, updates, file check |
| `source/` | all the source code and the scripts to rebuild it |
| `docs/` | guides in Italian and English, screenshots, photos |
| `licenses/` | licence texts of the emulators |

## Licence and thanks

Original code MIT, ADB module GPL-2.0. Some emulators **forbid commercial use**: see [LICENSES.en.md](LICENSES.en.md).

Thanks to the authors of the emulators and of libretro, to [bbelos/rk3188-kernel](https://github.com/bbelos/rk3188-kernel) for the kernel sources and to [Sjgam-m27-Unclock](https://github.com/wisittheunknow-sys/Sjgam-m27-Unclock) for the study of the console, including Loader mode.
