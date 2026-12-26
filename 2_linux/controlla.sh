#!/bin/bash
# Elenca i file di Linux Retro Gaming Console sulla SJGAM M27 e segnala quelli vecchi. Legge soltanto: non cancella nulla.
ADB=${ADB:-sudo adb}
D=/data/local/m27
a() { $ADB shell "$@" < /dev/null | tr -d '\r'; }
[ "$(a echo pronto)" = pronto ] || { echo "ERRORE: la console non risponde ad adb"; exit 1; }

PROG=" flycast.so n64 psp m27_adb.ko m27_avvio.sh m27_linux.sh m27_menu m27_host m27_host64 m27_hostpsp m27_a26 m27_a52 m27_a78 m27_dc m27_dos m27_fba m27_gb m27_gba m27_lynx m27_m03 m27_md m27_n64 m27_neo m27_nes m27_ngp m27_pce m27_psp m27_psx m27_snes m27_ws "
DATI=" config.txt conteggi.txt recenti.txt posizione.txt rotazione opzioni_3d.txt sfondo.jpg sfondo.png led salvataggi bios data avvio_diretto avvio.prova avvio.txt adb.blocco attivo log.txt hook.vecchio "
N64=" RiceVideoLinux.ini gln64.conf gln64rom.conf mupen64plus.ini libSDL2.so mupen64plus.cfg libmupen64plus-core.so libmupen64plus-rsp-hle.so libmupen64plus-video-gln64.so libmupen64plus-video-rice.so m27n64_audio.so m27n64_gfx.so m27n64_input.so "
SD=" m27_boot.sh m27_adb.ko m27_hotkey m27_boot.log m27_adb.txt "
VECCHI=()

# guarda CARTELLA PROGRAMMI DATI [filtro sul nome]
guarda() {
	echo; echo "== $1"
	while read -r tipo dim nome; do
		[ -n "$nome" ] || continue
		[[ "$nome" == ${4:-*} ]] || continue
		if [[ "$2" == *" $nome "* ]]; then s="serve"
		elif [[ "$3" == *" $nome "* ]]; then s="dati"
		else s="VECCHIO?"; VECCHI+=("$1/$nome"); fi
		printf '%-9s %9s  %s\n' "$s" "$dim" "$nome"
	done < <(a ls -l "$1" | awk '{ n = $0; if (!match(n, /[0-9][0-9]:[0-9][0-9] /)) next; n = substr(n, RSTART + 6) }
		/^d/ {print "d", "cartella", n} /^-/ {printf "f %.1fMB %s\n", $4/1048576, n} /^l/ {print "l", "link", n}')
}
guarda $D "$PROG" "$DATI"
guarda $D/n64 "$N64" ""
guarda /data/local/tmp " m27_hotkey " ""
guarda /mnt/external_sd "$SD" "" 'm27_*'

echo; echo "== spazio"
a df /data
echo
if a pm path it.m27.launcher 2> /dev/null | grep -q package:; then echo "App M27 Launcher ancora installata in Android (serve solo dentro Android)."; fi
if [ ${#VECCHI[@]} = 0 ]; then echo "Nessun file vecchio."; else
	echo "Da controllare (${#VECCHI[@]}):"; printf '  %s\n' "${VECCHI[@]}"
fi
