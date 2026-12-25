# Guide: ADB and Linux on the SJGAM M27 handheld console

> **This guide is only for the SJGAM M27 handheld** with Rockchip RK3188, Android 4.4 and stock kernel 3.0.36+ #1857. Do not follow it on other consoles, including other SJGAM models: you could brick them.

*Versione italiana: [GUIDA.md](GUIDA.md)*

You need a Linux PC (commands are for Ubuntu/Debian), a **USB data cable** (not a charge-only one), a charged battery and a microSD reader. File names and script messages are in Italian: the ones that matter are explained here and [listed at the end](#script-messages).

## 0. Prepare the PC

```bash
sudo apt install rkdeveloptool e2fsprogs adb python3 curl git
git clone https://github.com/masierorick/linux-retrogame-console-m27-sjgam
cd linux-retrogame-console-m27-sjgam
```

## 1. Back up

Put the console in **Loader** mode:

1. Power it off.
2. Hold **VOL−** and connect it to the PC with the USB cable.
3. Power it on while still holding VOL−.

The screen may stay black. Check from the PC:

```bash
sudo rkdeveloptool ld
```

You should see a line with `Vid=0x2207,Pid=0x310b` and `Loader`.

- Nothing listed: try another cable or USB port and repeat.
- An Android robot on the screen: you are in recovery. Power off and repeat the sequence.
- `Maskrom` listed: do not go on, power off and repeat.

Copy the console's contents (read-only):

```bash
cd 1_sblocco
sudo python3 m27_dump.py --system
```

This creates a folder named `m27_dump_DATE_TIME`. **Copy it somewhere safe right away**: it is your only way back.

## 2. Add the start-up script

Replace the folder name with yours:

```bash
python3 m27_patch.py build m27_dump_DATE_TIME
sudo python3 m27_patch.py write m27_dump_DATE_TIME
sudo rkdeveloptool rd
```

- `build` prepares the change on the PC without touching the console: it adds a single file, `/system/etc/install-recovery.sh`, which Android runs by itself at every boot.
- `write` asks you to type `SI` (yes), writes a few tens of KB and reads them back. If it is interrupted **do not power off**: run the same command again.
- `rd` reboots the console.

At the end of the copy `m27_dump.py` also prints an analysis: it is normal for it to say that the kernel has no ADB, the module in step 3 takes care of that.

To undo, before any other change to `/system`: `sudo python3 m27_patch.py restore m27_dump_DATE_TIME`.

## 3. Enable ADB

1. Power off the console and put the microSD in the PC.
2. Copy the two files in `1_sblocco/microsd/` to the root of the card: `m27_boot.sh` and `m27_adb.ko`.
3. Put the card back, power on the console and connect the USB cable.
4. Wait about a minute, then:

```bash
sudo adb devices
sudo adb shell id
```

The console must be listed as `device` and `id` must answer `uid=0(root)`.

If it is not listed, read `m27_adb.txt` on the microSD. If there is a file named `m27_adb.blocco`, the previous load was interrupted: delete it and reboot.

## 4. Install Linux

With the console running Android and connected:

```bash
cd ../2_linux
./installa.sh
```

The script:
- checks that this is the right console
- copies the Nintendo 64 libraries from your console
- downloads PPSSPP 1.17.1 from the official site
- installs everything in `/data/local/m27` (about 160 MB), without writing to the microSD

Try the menu before making it automatic:

```bash
sudo adb shell sh /data/local/m27/m27_linux.sh
```

Open a few games and check picture, buttons and sound. START goes back to Android. To change the language press SELECT: it is the first entry.

## 5. Boot straight into Linux

```bash
./avvio_diretto.sh attiva
sudo adb reboot
```

From now on the console starts in the Linux menu.

**To go back to Android:**

| When | How |
|---|---|
| From the menu | Settings → Open Android |
| At power-on | hold **SELECT** from the logo until Android starts |
| For good | `./avvio_diretto.sh disattiva` |

Android also starts by itself if the menu closes with an error, or if it failed to start the last two times.

## Buttons

| Button | Menu | Game |
|---|---|---|
| D-pad / left stick | move | directions |
| A / B | open / back | A / B |
| X | list or covers | X |
| L1 R1 | jump one page | L R |
| L2 R2 | previous / next letter | L2 R2 |
| SELECT | settings | SELECT |
| START held for one second | – | menu: save, load, restart, quit |
| SELECT + R1 / SELECT + L1 | – | save / load state at once |
| VOL− VOL+ | volume | volume |

Volume changes in steps of 5; keep the button pressed to go on.

## Games, BIOS files and customisation

Games go in `roms/` on the microSD, in the original folders:

`nes FC nesh snes sfc megadrive genesis GENH MASTERSYSTEM gamegear gb gbc gba GBAH arcade cps1 cps2 cps3 fbneo mame psx n64 psp DREAMCAST pcengine PCENGINECD NGP ngpc WONDERSWAN WONDERSWANCOLOR atari2600 atari5200 atari7800 atarilynx DOS`

- Covers are in `roms/SYSTEM/images/`, with the same name as the game. System icons are read from `iroms/`, already on the original card.
- Games with Chinese or Japanese file names are shown with an English title: first from `sorgenti/menu/titoli.txt`, then from the folder's `gamelist.xml`. Files are not renamed. Some titles are uncertain: corrections are welcome.
- BIOS files go in `/data/local/m27/bios`: `sudo adb push FILE /data/local/m27/bios/`
- Saves: `/data/local/m27/salvataggi`; PSP: `/data/local/m27/psp`
- Lights around the joysticks: Settings → Joystick lights (On / Off). The hardware only allows on or off.
- Your own background: `sudo adb push photo.jpg /data/local/m27/sfondo.jpg`, then Settings → Home background → My picture

## Updating

With a newer version of this project, from the `2_linux` folder. The menu can stay open, but not a game. Settings and saves are not touched.

```bash
./aggiorna.sh
sudo adb reboot
```

## Backing up your saves

Saves exist only in the console's memory: copy them to the PC now and then.

```bash
mkdir -p ~/m27_saves && cd ~/m27_saves
for f in salvataggi bios psp/SAVEDATA psp/PPSSPP_STATE config.txt recenti.txt; do
  mkdir -p "$(dirname "$f")"
  sudo adb pull "/data/local/m27/$f" "$f"
done
sudo chown -R $USER .
```

An error on an item that does not exist yet is normal.

## Checking the files on the console

```bash
./controlla.sh
```

It only reads and deletes nothing. Next to each file it prints `serve` (needed, program in use), `dati` (data: settings, saves, logs) or `VECCHIO?` (old? not recognised: check before deleting it, it may belong to the vendor).

## Where the files are

| Where | What |
|---|---|
| Internal memory, `/data/local/m27` | menu, emulators, settings, saves, BIOS files |
| Internal memory, `/system/etc/install-recovery.sh` | script that starts Linux at power-on |
| microSD | games, covers, icons, `m27_boot.sh` and `m27_adb.ko` |

## Changing the microSD

The new card must be formatted as **FAT32** (cards of 64 GB and above come as exFAT, which the console almost certainly cannot read). Copy everything from the old one, including `roms`, `iroms`, `m27_boot.sh` and `m27_adb.ko`. Menu and saves stay in the console.

## Troubleshooting

| Problem | What to do |
|---|---|
| 0 games | check the microSD, then `./avvio_diretto.sh stato` |
| A game does not start | `sudo adb shell cat /data/local/m27/log.txt` |
| Black screen at power-on | power on again holding SELECT |
| ADB does not answer | open Android from the menu and wait a minute |
| The joysticks do not light up | Settings → Joystick lights → On |
| The number of games differs from Android | Android counts the entries in `gamelist.xml`, here the files actually present are counted |
| "Permission denied" when running a script | `chmod +x *.sh` |
| Nintendo 64 does not work | the installer reported missing libraries: the factory Mupen64Plus app is needed |

The microSD that comes with the console is often of poor quality: make a copy and, if you can, use a new card.

## Uninstalling

```bash
./avvio_diretto.sh disattiva
sudo adb shell rm -r /data/local/m27
```

⚠️ The second command also deletes saves and BIOS files. Then remove `m27_boot.sh` and `m27_adb.ko` from the microSD. Without them, the file added to `/system` does nothing.

## Script messages

| Message | Meaning |
|---|---|
| `Scrivi SI per continuare` | type SI (yes) to continue |
| `Fatto e riletto` | written and verified |
| `ERRORE: ...` | error, the script has stopped |
| `kernel non previsto, mi fermo senza toccare nulla` | unexpected kernel, nothing was changed |
| `il menu Linux e' aperto` | the Linux menu is running: go back to Android first |
| `copiato male: spazio finito?` | copy failed, the internal memory may be full |
| `manca l'aggancio` | the start-up script is missing: redo step 2 |
| `Installato` / `Attivato` / `Disattivato` / `Aggiornati` | installed / enabled / disabled / updated |
| `Riavvia con` | reboot with |
