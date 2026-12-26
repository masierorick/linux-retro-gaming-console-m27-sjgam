#!/bin/bash
# Aggiorna menu ed emulatori di Linux Retro Gaming Console. Si puo' lanciare con il menu aperto, ma senza un gioco in corso.
set -e
cd "$(dirname "$0")"
D=/data/local/m27
ADB=${ADB:-sudo adb}
a() { $ADB "$@" < /dev/null; }
a wait-for-device
a shell ls $D/m27_menu | grep -q "No such" && { echo "ERRORE: Linux Retro Gaming Console non e' installato"; exit 1; }
n=0
for f in console/m27_*; do
	b=${f##*/}
	a push "$f" $D/nuovo.tmp > /dev/null 2>&1 || true
	d=$(a shell ls -l $D/nuovo.tmp | tr -d '\r' | awk '{print $4}')
	if [ "$d" != "$(stat -c %s "$f")" ]; then
		a shell rm $D/nuovo.tmp > /dev/null
		echo "ERRORE: $b copiato male, la versione di prima resta al suo posto. Rilancia lo script."; exit 1
	fi
	a shell "chmod 755 $D/nuovo.tmp; mv $D/nuovo.tmp $D/$b"
	echo "ok  $b"; n=$((n+1))
done
a shell sync
echo "Aggiornati $n programmi. Riavvia con: $ADB reboot"
