#!/system/bin/sh
# M27: ADB via USB. Eseguito a ogni avvio di Android da /system/etc/install-recovery.sh.
# Se la console si blocca durante il caricamento, all'avvio dopo il modulo viene saltato:
# per riprovare cancella m27_adb.blocco dalla microSD.
SD=/mnt/external_sd
DRV=/sys/bus/platform/drivers/usb20_otg
KO=$SD/m27_adb.ko
LOCK=$SD/m27_adb.blocco
LOG=$SD/m27_adb.txt

log() { echo "[$(cat /proc/uptime)] $*" >> $LOG; sync; }

echo "=== avvio" > $LOG
if grep -q '^m27_adb ' /proc/modules; then log "gia' caricato"; exit 0; fi
[ -f $KO ] || { log "manca m27_adb.ko"; exit 1; }
if ! grep -q '3\.0\.36+ .*#1857 ' /proc/version; then
  log "kernel diverso da 3.0.36+ #1857: modulo non caricato"
  cat /proc/version >> $LOG
  sync
  exit 1
fi
if [ -f $LOCK ]; then
  log "avvio precedente non riuscito: modulo saltato. Cancella m27_adb.blocco per riprovare."
  exit 0
fi

# Aspetta che Android abbia finito l'avvio
i=0
while [ "$(getprop sys.boot_completed)" != 1 ] && [ $i -lt 60 ]; do sleep 1; i=$((i+1)); done
sleep 5

echo blocco > $LOCK
sync
echo 0 > $DRV/dwc_otg_conn_en
sleep 1
log "carico il modulo"
insmod $KO >> $LOG 2>&1
i=0
while [ ! -e /dev/android_adb ] && [ $i -lt 10 ]; do sleep 1; i=$((i+1)); done
ls -l /dev/android_adb >> $LOG 2>&1
stop adbd
sleep 1
start adbd
sleep 5
rm $LOCK
log "adbd: $(getprop init.svc.adbd)"
