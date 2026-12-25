#!/system/bin/sh
# Avvio diretto del menu Linux. Lo chiama /system/etc/install-recovery.sh appena init ha finito, prima che Android sia partito.
# Parte Android invece del menu se: manca avvio_diretto, si tiene premuto SELECT, oppure il menu non e' partito nelle ultime 2 accensioni.
D=/data/local/m27
SD=/mnt/external_sd
PROVA=$D/avvio.prova
BLOCCO=$D/adb.blocco
DRV=/sys/bus/platform/drivers/usb20_otg

[ -f $D/avvio_diretto ] && [ -x $D/m27_menu ] || exit 0

log() { read -r u x < /proc/uptime; echo "[$u] $*" >> $D/avvio.txt; }
montata() { while read -r a b c; do [ "$b" = $SD ] && return 0; done < /proc/mounts; return 1; }
gira() { ps | while read u pid ppid vs rs wc pc st nm; do case "$nm" in */m27_menu) echo si;; esac; done; }

echo "=== avvio diretto" > $D/avvio.txt
n=0
[ -f $PROVA ] && read -r n < $PROVA
case "$n" in 0|1) ;; *) log "menu non partito due volte: lascio partire Android"; rm $PROVA; exit 0;; esac
echo $((n+1)) > $PROVA
sync

stop
stop bootanim
log "android fermato"
if $D/m27_menu --select 2000; then
  log "SELECT premuto: parte Android"
  rm $PROVA
  start
  exit 0
fi

# microSD: la monta vold come farebbe Android; se non riesce, sola lettura
i=0; v=
while ! montata && [ $i -lt 60 ]; do
  if [ -z "$v" ] || ! kill -0 $v 2>/dev/null; then	# mai due richieste insieme: vold puo' metterci tempo
    [ -n "$v" ] && [ $i -ge 10 ] && break
    vdc volume mount external_sd >> $D/avvio.txt 2>&1 &
    v=$!
  fi
  sleep 1
  i=$((i+1))
done
ro=0
if ! montata; then
  for b in /dev/block/vold/179:*; do
    montata || { mount -t vfat -o ro $b $SD >> $D/avvio.txt 2>&1 && ro=1; }
  done
fi
if montata; then log "microSD pronta (sola lettura: $ro)"; else log "microSD NON montata"; fi

(
  sleep 10
  if [ -n "$(gira)" ]; then rm $PROVA; sync; log "menu avviato"; else log "menu NON avviato"; fi
  # ADB via USB: il modulo si salta una volta se il caricamento precedente non e' finito
  if [ -f $BLOCCO ]; then rm $BLOCCO; sync; log "ADB: saltato per questa volta"; exit; fi
  if [ ! -f $D/m27_adb.ko ] || [ -e /dev/android_adb ]; then exit; fi
  echo 1 > $BLOCCO; sync
  echo 0 > $DRV/dwc_otg_conn_en
  sleep 1
  insmod $D/m27_adb.ko >> $D/avvio.txt 2>&1
  i=0
  while [ ! -e /dev/android_adb ] && [ $i -lt 10 ]; do sleep 1; i=$((i+1)); done
  stop adbd
  sleep 1
  start adbd
  sleep 4
  rm $BLOCCO; sync
  log "ADB: $(getprop init.svc.adbd)"
) &

M27_DIRETTO=1 sh $D/m27_linux.sh avvia < /dev/null > $D/log.txt 2>&1
log "menu chiuso: parte Android"
[ $ro = 1 ] && umount $SD
rm $PROVA 2>/dev/null
start
sleep 5
echo m27_linux > /sys/power/wake_unlock
exit 0
