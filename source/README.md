# Building

*Versione italiana: [README.it.md](README.it.md)*

On 64-bit Ubuntu/Debian:

```bash
sudo apt install git make perl gcc g++ gcc-9-arm-linux-gnueabi
pip install ziglang            # add --break-system-packages if asked
./compila_menu.sh              # menu + programs for N64, PSP, Dreamcast
./compila_emulatori.sh         # every emulator; or: ./compila_emulatori.sh nes snes
```

The results go in `output/`. To use them, copy them to `../2_linux/console/`.

| Folder | Contents |
|---|---|
| `menu/` | `gui.c` menu, `ui.c` texts and settings, `plat.c` screen/buttons/audio, `play.c` runs a libretro emulator, `remote.c` version for the 3D emulators |
| `gpu/` | programs linked to the Android libraries (bionic): they use the Mali graphics with Android stopped |
| `adb_module/` | kernel module that enables ADB over USB |
| `tools/` | compilers: zig targeting musl, ARM Cortex-A9, fully static |

## ADB module

You need the `bbelos/rk3188-kernel` sources (commit `b5bfa861`) with the configuration `adb_module/config-3.0.36-m27`, gcc-9 and the kernel version set to exactly `3.0.36+`:

```bash
make ARCH=arm CROSS_COMPILE=arm-linux-gnueabi- M=/path/to/adb_module modules
```

With gcc-9, first copy `adb_module/compiler-gcc9.h` into the kernel's `include/linux/`. The prebuilt module is in `1_unlock/microsd/` and works only with the stock kernel `3.0.36+ #1857`.
