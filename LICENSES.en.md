# Licences – SJGAM M27 handheld console

[🇮🇹 Italiano](LICENZE.md) · **🇬🇧 English**

The original code (menu, scripts, programs for the Mali graphics) is under the **MIT** licence. The `m27_adb` module is **GPL-2.0**, like the kernel it derives from.

The programs in `2_linux/console/` contain emulators by other authors. **Some of them forbid commercial use: do not sell this package, nor consoles with this package installed.**

| Program | Emulator | Licence |
|---|---|---|
| `m27_nes` | FCEUmm | GPL-2.0 |
| `m27_snes` | Snes9x 2005 | **non-commercial** |
| `m27_md` | Genesis Plus GX | **non-commercial** |
| `m27_gb` | Gambatte | GPL-2.0 |
| `m27_gba` | gpSP | GPL-2.0 |
| `m27_fba` | FB Alpha 2012 | **non-commercial** |
| `m27_neo` | FinalBurn Neo | **non-commercial** |
| `m27_m03` | MAME 2003-Plus | **non-commercial** |
| `m27_psx` | PCSX ReARMed | GPL-2.0 |
| `m27_pce` | Beetle PCE Fast | GPL-2.0 |
| `m27_ws` | Beetle WonderSwan | GPL-2.0 |
| `m27_ngp` | RACE | GPL-2.0 |
| `m27_lynx` | Handy | zlib |
| `m27_a26` | Stella 2014 | GPL-2.0 |
| `m27_a52` | a5200 | GPL-2.0 |
| `m27_a78` | ProSystem | GPL-2.0 |
| `m27_dos` | DOSBox Pure | GPL-2.0 |

The full texts are in `licenze/`. The exact version and source address of each emulator are in `sorgenti/emulatori.txt`; `sorgenti/compila_emulatori.sh` downloads and rebuilds them. No emulator has been modified.

Not included, but obtained during installation:

- **PPSSPP 1.17.1** (GPL-2.0+), downloaded from ppsspp.org. Sources: https://github.com/hrydgard/ppsspp/tree/v1.17.1
- **Mupen64Plus** (GPL-2.0) and SDL2 (zlib), copied from the console of whoever installs. The `.ini` and `.conf` files in `console/n64` come from Mupen64Plus AE.

Other components: Open Sans (`latin.ttf`, SIL OFL 1.1), WenQuanYi Zen Hei (`cjk.ttf`, GPL-2.0 with font exception), stb_image and stb_truetype (public domain/MIT), puff by Mark Adler (zlib), `libretro.h` (MIT). The RK3188 kernel sources are at https://github.com/bbelos/rk3188-kernel (commit `b5bfa861`).

## MIT licence

The full text is in [LICENSE](LICENSE). It covers only the original code of this project: emulators, fonts and other third-party parts keep their own licences.
