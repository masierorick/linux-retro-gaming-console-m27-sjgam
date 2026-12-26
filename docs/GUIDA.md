# Guida: ADB e Linux sulla console portatile (handheld) SJGAM M27

> **Questa guida vale solo per la handheld SJGAM M27** con chip Rockchip RK3188, Android 4.4 e kernel di fabbrica 3.0.36+ #1857. Non seguirla su altre console, nemmeno su altri modelli SJGAM: potresti renderle inutilizzabili.

*English version: [GUIDE.en.md](GUIDE.en.md)*

Servono un PC con Linux (i comandi sono per Ubuntu/Debian), un **cavo USB dati** (non solo di ricarica), la batteria carica e un lettore di microSD.

## 0. Prepara il PC

```bash
sudo apt install rkdeveloptool e2fsprogs adb python3 curl git
git clone https://github.com/masierorick/linux-retro-gaming-console-m27-sjgam
cd linux-retro-gaming-console-m27-sjgam
```

## 1. Backup

Metti la console in modalità **Loader**:

1. Spegnila.
2. Tieni premuto **VOL−** e collegala al PC con il cavo USB.
3. Accendila continuando a tenere premuto VOL−.

Lo schermo può restare nero. Controlla dal PC:

```bash
sudo rkdeveloptool ld
```

Deve comparire una riga con `Vid=0x2207,Pid=0x310b` e `Loader`.

- Non compare nulla: cambia cavo o porta USB e ripeti.
- Compare un robottino Android sullo schermo: sei nel recovery. Spegni e ripeti la sequenza.
- Compare `Maskrom`: non proseguire, spegni e ripeti.

Copia il contenuto della console (sola lettura):

```bash
cd 1_unlock
sudo python3 m27_dump.py --system
```

Si crea una cartella `m27_dump_DATA_ORA`. **Copiala subito in un posto sicuro**: è l'unico modo per tornare indietro.

## 2. Aggiungi lo script di avvio

Sostituisci il nome della cartella con il tuo:

```bash
python3 m27_patch.py build m27_dump_DATA_ORA
sudo python3 m27_patch.py write m27_dump_DATA_ORA
sudo rkdeveloptool rd
```

- `build` prepara la modifica sul PC, senza toccare la console: aggiunge il solo file `/system/etc/install-recovery.sh`, che Android esegue da solo a ogni avvio.
- `write` chiede di scrivere `SI`, scrive poche decine di KB e li rilegge. Se si interrompe **non spegnere**: rilancia lo stesso comando.
- `rd` riavvia la console.

Alla fine della copia `m27_dump.py` stampa anche un'analisi: è normale che dica che il kernel non ha ADB, ci pensa il modulo del passo 3.

Per annullare, prima di qualsiasi altra modifica a `/system`: `sudo python3 m27_patch.py restore m27_dump_DATA_ORA`.

## 3. Attiva ADB

1. Spegni la console e metti la microSD nel PC.
2. Copia nella cartella principale della scheda i due file di `1_unlock/microsd/`: `m27_boot.sh` e `m27_adb.ko`.
3. Rimetti la scheda, accendi la console e collega il cavo USB.
4. Aspetta circa un minuto, poi:

```bash
sudo adb devices
sudo adb shell id
```

La console deve comparire come `device` e `id` deve rispondere `uid=0(root)`.

Se non compare, leggi `m27_adb.txt` sulla microSD. Se c'è un file `m27_adb.blocco`, il caricamento precedente si è interrotto: cancellalo e riavvia.

## 4. Installa Linux

Con la console accesa in Android e collegata:

```bash
cd ../2_linux
./installa.sh
```

Lo script:
- controlla che la console sia quella giusta
- copia dalla console le librerie del Nintendo 64
- scarica PPSSPP 1.17.1 dal sito ufficiale
- installa tutto in `/data/local/m27` (circa 160 MB), senza scrivere sulla microSD

Prova il menu prima di renderlo automatico:

```bash
sudo adb shell sh /data/local/m27/m27_linux.sh
```

Apri qualche gioco e controlla immagine, tasti e audio. Con START si torna ad Android.

## 5. Avvio diretto

```bash
./avvio_diretto.sh attiva
sudo adb reboot
```

Da ora la console si accende nel menu Linux.

**Per tornare ad Android:**

| Quando | Come |
|---|---|
| Dal menu | Impostazioni → Apri Android |
| All'accensione | tieni premuto **SELECT** dal logo finché parte Android |
| Per sempre | `./avvio_diretto.sh disattiva` |

Android riparte anche da solo se il menu si chiude per errore o se non è partito nelle ultime due accensioni.

## Tasti

| Tasto | Menu | Gioco |
|---|---|---|
| Croce / levetta sinistra | sposta | direzioni |
| A / B | apri / indietro | A / B |
| X | elenco o copertine | X |
| L1 R1 | salta di una pagina | L R |
| L2 R2 | lettera precedente / successiva | L2 R2 |
| SELECT | impostazioni | SELECT |
| START tenuto un secondo | – | menu: salva, carica, riavvia, esci |
| SELECT + R1 / SELECT + L1 | – | salva / carica subito lo stato |
| VOL− VOL+ | volume | volume |

Il volume cambia di 5 in 5; tenendo premuto il tasto continua da solo.

## Giochi, BIOS e personalizzazione

I giochi vanno in `roms/` sulla microSD, nelle cartelle originali:

`nes FC nesh snes sfc megadrive genesis GENH MASTERSYSTEM gamegear gb gbc gba GBAH arcade cps1 cps2 cps3 fbneo mame psx n64 psp DREAMCAST pcengine PCENGINECD NGP ngpc WONDERSWAN WONDERSWANCOLOR atari2600 atari5200 atari7800 atarilynx DOS`

- Le copertine stanno in `roms/SISTEMA/images/`, con lo stesso nome del gioco. Le icone dei sistemi si leggono da `iroms/`, già presente sulla scheda originale.
- I giochi con il nome del file in cinese o giapponese compaiono con il titolo inglese: prima da `source/menu/titoli.txt`, poi dal `gamelist.xml` della cartella. I file non vengono rinominati. Una parte dei titoli è incerta: le correzioni sono benvenute.
- I BIOS vanno in `/data/local/m27/bios`: `sudo adb push FILE /data/local/m27/bios/`
- Salvataggi: `/data/local/m27/salvataggi`; PSP: `/data/local/m27/psp`
- Luci intorno ai joystick: Impostazioni → Luci dei joystick (Sì / No). L'hardware permette solo acceso o spento.
- Sfondo tuo: `sudo adb push foto.jpg /data/local/m27/sfondo.jpg`, poi Impostazioni → Sfondo della home → Immagine mia

## Aggiornare

Con una versione nuova di questo progetto, dalla cartella `2_linux`. Il menu può restare aperto, ma non un gioco. Impostazioni e salvataggi non vengono toccati.

```bash
./aggiorna.sh
sudo adb reboot
```

## Copia dei salvataggi

I salvataggi stanno solo nella memoria della console: copiali ogni tanto sul PC.

```bash
mkdir -p ~/m27_salvataggi && cd ~/m27_salvataggi
for f in salvataggi bios psp/SAVEDATA psp/PPSSPP_STATE config.txt recenti.txt; do
  mkdir -p "$(dirname "$f")"
  sudo adb pull "/data/local/m27/$f" "$f"
done
sudo chown -R $USER .
```

Un errore su una voce che non esiste ancora è normale.

## Controllare i file sulla console

```bash
./controlla.sh
```

Legge soltanto, non cancella nulla. Accanto a ogni file scrive `serve` (programma in uso), `dati` (impostazioni, salvataggi, log) oppure `VECCHIO?` (non riconosciuto: controlla prima di cancellarlo, potrebbe essere del produttore).

## Dove stanno i file

| Dove | Cosa |
|---|---|
| Memoria interna, `/data/local/m27` | menu, emulatori, impostazioni, salvataggi, BIOS |
| Memoria interna, `/system/etc/install-recovery.sh` | script che avvia Linux all'accensione |
| microSD | giochi, copertine, icone, `m27_boot.sh` e `m27_adb.ko` |

## Cambiare microSD

La scheda nuova va formattata in **FAT32** (quelle da 64 GB in su escono in exFAT, che la console quasi certamente non legge). Copiaci tutto il contenuto della vecchia, compresi `roms`, `iroms`, `m27_boot.sh` e `m27_adb.ko`. Menu e salvataggi restano nella console.

## Problemi

| Problema | Cosa fare |
|---|---|
| 0 giochi | controlla la microSD, poi `./avvio_diretto.sh stato` |
| Un gioco non parte | `sudo adb shell cat /data/local/m27/log.txt` |
| Schermo nero all'accensione | riaccendi tenendo premuto SELECT |
| ADB non risponde | apri Android dal menu e aspetta un minuto |
| I joystick non si illuminano | Impostazioni → Luci dei joystick → Sì |
| Il numero di giochi è diverso da Android | Android conta le voci di `gamelist.xml`, qui si contano i file presenti |
| "Permesso negato" lanciando uno script | `chmod +x *.sh` |
| Nintendo 64 non funziona | l'installazione ha segnalato librerie mancanti: serve l'app Mupen64Plus di fabbrica |

La microSD di serie è spesso di scarsa qualità: fanne una copia e, se puoi, usa una scheda nuova.

## Disinstallare

```bash
./avvio_diretto.sh disattiva
sudo adb shell rm -r /data/local/m27
```

⚠️ Il secondo comando cancella anche salvataggi e BIOS. Poi togli `m27_boot.sh` e `m27_adb.ko` dalla microSD. Il file aggiunto a `/system`, senza questi, non fa nulla.
