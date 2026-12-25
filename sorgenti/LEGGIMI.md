# Compilare

*English version: [README.en.md](README.en.md)*

Su Ubuntu/Debian a 64 bit:

```bash
sudo apt install git make perl gcc g++ gcc-9-arm-linux-gnueabi
pip install ziglang            # se richiesto aggiungi --break-system-packages
./compila_menu.sh              # menu + programmi per N64, PSP, Dreamcast
./compila_emulatori.sh         # tutti gli emulatori; oppure: ./compila_emulatori.sh nes snes
```

I risultati vanno in `uscita/`. Per usarli copiali in `../2_linux/console/`.

| Cartella | Contenuto |
|---|---|
| `menu/` | `gui.c` menu, `ui.c` testi e impostazioni, `plat.c` schermo/tasti/audio, `play.c` avvia un emulatore libretro, `remote.c` versione per gli emulatori 3D |
| `gpu/` | programmi collegati alle librerie Android (bionic): usano la grafica Mali con Android fermo |
| `modulo_adb/` | modulo del kernel che attiva ADB via USB |
| `strumenti/` | compilatori: zig verso musl, ARM Cortex-A9, tutto statico |

## Modulo ADB

Serve il kernel `bbelos/rk3188-kernel` (commit `b5bfa861`) con la configurazione `modulo_adb/config-3.0.36-m27`, gcc-9 e la versione del kernel impostata esattamente a `3.0.36+`:

```bash
make ARCH=arm CROSS_COMPILE=arm-linux-gnueabi- M=/percorso/modulo_adb modules
```

Con gcc-9 copia prima `modulo_adb/compiler-gcc9.h` in `include/linux/` del kernel. Il modulo già pronto è in `1_sblocco/microsd/` e funziona solo con il kernel di fabbrica `3.0.36+ #1857`.
