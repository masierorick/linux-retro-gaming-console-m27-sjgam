# Building

*Versione italiana: [LEGGIMI.md](LEGGIMI.md)*

On 64-bit Ubuntu/Debian:

```bash
sudo apt install git make perl gcc g++ gcc-9-arm-linux-gnueabi
pip install ziglang            # add --break-system-packages if asked
./compila_menu.sh              # menu + programs for N64, PSP, Dreamcast
./compila_emulatori.sh         # every emulator; or: ./compila_emulatori.sh nes snes
```

The results go in `uscita/`. To use them, copy them to `../2_linux/console/`.

| Folder | Contents |
|---|---|
| `menu/` | `gui.c` menu, `ui.c` texts and settings, `plat.c` screen/buttons/audio, `play.c` runs a libretro emulator, `remote.c` version for the 3D emulators |
| `gpu/` | programs linked to the Android libraries (bionic): they use the Mali graphics with Android stopped |
| `modulo_adb/` | kernel module that enables ADB over USB |
| `strumenti/` | compilers: zig targeting musl, ARM Cortex-A9, fully static |

## ADB module

You need the `bbelos/rk3188-kernel` sources (commit `b5bfa861`) with the configuration `modulo_adb/config-3.0.36-m27`, gcc-9 and the kernel version set to exactly `3.0.36+`:

```bash
make ARCH=arm CROSS_COMPILE=arm-linux-gnueabi- M=/path/to/modulo_adb modules
```

With gcc-9, first copy `modulo_adb/compiler-gcc9.h` into the kernel's `include/linux/`. The prebuilt module is in `1_sblocco/microsd/` and works only with the stock kernel `3.0.36+ #1857`.
