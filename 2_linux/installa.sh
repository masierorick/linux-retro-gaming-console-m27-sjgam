#!/bin/bash
# Installa Linux Retro Gaming Console nella memoria interna della M27. Non scrive sulla microSD e non tocca /system.
#   ./installa.sh          (con ADB="adb" davanti, se sul tuo PC adb funziona senza sudo)
set -e
cd "$(dirname "$0")"
D=/data/local/m27
ADB=${ADB:-sudo adb}
a() { $ADB "$@" < /dev/null; }
fine() { echo "ERRORE: $*"; exit 1; }
for c in adb python3 curl md5sum sha256sum; do command -v $c > /dev/null || fine "manca il programma $c"; done

echo "1/5 controllo la console"
a wait-for-device
v=$(a shell cat /proc/version | tr -d '\r')
case "$v" in *"3.0.36+ "*"#1857 "*) ;; *) fine "kernel non previsto, mi fermo senza toccare nulla: $v";; esac
if a shell ps | grep -q m27_menu; then fine "il menu Linux e' aperto: Impostazioni > Apri Android (oppure START), poi rilancia."; fi

echo "2/5 Nintendo 64: prendo le librerie Mupen64Plus dalla tua console"
mkdir -p downloads/n64 downloads/psp
n64=1
while read -r m f; do
	if [ "$(md5sum "downloads/n64/$f" 2> /dev/null | cut -c1-32)" != "$m" ]; then
		a pull "/data/app-lib/mupen64plus-ae/$f" "downloads/n64/$f" > /dev/null 2>&1 || true
	fi
	[ "$(md5sum "downloads/n64/$f" 2> /dev/null | cut -c1-32)" = "$m" ] || { echo "    $f manca o e' di un'altra versione"; n64=0; }
done << L
406b7e71a7a5ff3407622785b0be5c79 libSDL2.so
efa3c301526edbeb0c4ccf717aeac125 libmupen64plus-core.so
ab97b8b3413d5739a7f6504ee00204c3 libmupen64plus-rsp-hle.so
1b2e6c8e56cefc90dcc7137bd17c36a0 libmupen64plus-video-gln64.so
c67c2a165fb835304181527030d8fdb1 libmupen64plus-video-rice.so
L
[ $n64 = 1 ] || echo "    -> il Nintendo 64 non funzionera', tutto il resto si'"

echo "3/5 PSP: PPSSPP ufficiale 1.17.1"
P=downloads/psp/libppsspp_jni.so
H=0ca95256334ef811bb7f395a3e23648ba3ba7839447f3b6881d0c813266e7bf3
if [ ! -f downloads/psp/assets.apk ] || [ "$(sha256sum $P 2> /dev/null | cut -c1-64)" != $H ]; then
	[ -f downloads/ppsspp.apk ] || { curl -fL -o downloads/ppsspp.parte https://www.ppsspp.org/files/1_17_1/ppsspp.apk && mv downloads/ppsspp.parte downloads/ppsspp.apk; } ||
		fine "scarica a mano PPSSPP 1.17.1 per Android da ppsspp.org e salvalo come 2_linux/downloads/ppsspp.apk"
	python3 - << 'L'
import zipfile
z = zipfile.ZipFile("downloads/ppsspp.apk")
open("downloads/psp/libppsspp_jni.so", "wb").write(z.read("lib/armeabi-v7a/libppsspp_jni.so"))
with zipfile.ZipFile("downloads/psp/assets.apk", "w", zipfile.ZIP_STORED) as o:
    for n in z.namelist():
        if n.startswith("assets/") and not n.endswith("/"):
            o.writestr(n, z.read(n))
L
	[ "$(sha256sum $P | cut -c1-64)" = $H ] || fine "questo ppsspp.apk non e' la versione 1.17.1 ufficiale: cancellalo e rilancia."
fi

echo "4/5 copio i programmi (circa 190 MB, qualche minuto)"
a shell mkdir -p $D/n64 $D/psp/cache
lista=()
for f in console/m27_*; do lista+=("$f|$D/${f##*/}"); done
for f in console/n64/*; do lista+=("$f|$D/n64/${f##*/}"); done
if [ $n64 = 1 ]; then for f in downloads/n64/*.so; do lista+=("$f|$D/n64/${f##*/}"); done; fi
for f in console/psp/m27.ini downloads/psp/libppsspp_jni.so downloads/psp/assets.apk; do lista+=("$f|$D/psp/${f##*/}"); done
[ -f downloads/flycast.so ] && lista+=("downloads/flycast.so|$D/flycast.so")
dim() { a shell "ls -l $1" | tr -d '\r' | awk '{print $4}'; }
for l in "${lista[@]}"; do
	s=${l%|*}; d=${l#*|}
	a push "$s" "$d" > /dev/null 2>&1 || true
	[ "$(dim "$d")" = "$(stat -c %s "$s")" ] || fine "$d copiato male: spazio finito? $(a shell df /data | tr -d '\r' | tail -1)"
done

echo "5/5 permessi"
a shell "chmod 755 $D/m27_*; sync"
echo
echo "Installato: ${#lista[@]} file."
echo "Prova:            $ADB shell sh $D/m27_linux.sh     (START per tornare ad Android)"
echo "Avvio automatico: ./avvio_diretto.sh attiva"
