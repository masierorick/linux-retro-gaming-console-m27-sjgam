#!/bin/bash
# Avvio della M27 direttamente nel menu Linux.   ./avvio_diretto.sh attiva | disattiva | stato
set -e
D=/data/local/m27
ADB=${ADB:-sudo adb}
a() { $ADB "$@" < /dev/null; }
a wait-for-device
case "$1" in
attiva)
	a shell cat /system/etc/install-recovery.sh | grep -q m27_avvio.sh ||
		{ echo "ERRORE: in /system manca l'aggancio: rifai il passo 2 della guida (m27_patch.py)."; exit 1; }
	for f in m27_menu m27_avvio.sh m27_linux.sh m27_adb.ko; do
		if a shell "ls $D/$f" | grep -q "No such"; then echo "ERRORE: manca $f, lancia prima ./installa.sh"; exit 1; fi
	done
	a shell "echo 1 > $D/avvio_diretto; sync"
	echo "Attivato. Riavvia con: $ADB reboot"
	echo "Per aprire Android all'accensione tieni premuto SELECT dal logo.";;
disattiva)
	a shell "rm $D/avvio_diretto; sync"
	echo "Disattivato: alla prossima accensione parte Android.";;
stato)
	a shell "ls $D/avvio_diretto; cat $D/avvio.txt";;
*)	echo "uso: $0 attiva | disattiva | stato"; exit 1;;
esac
