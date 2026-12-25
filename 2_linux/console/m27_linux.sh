#!/system/bin/sh
# Menu Linux della M27. Con M27_DIRETTO=1 lo chiama m27_avvio.sh all'accensione, altrimenti ferma Android e all'uscita lo riavvia.
D=/data/local/m27

pids() { ps | while read u pid ppid vs rs wc pc st nm; do case "$nm" in *$1) echo $pid;; esac; done; }

if [ "$1" != avvia ]; then
  if [ -n "$(pids /m27_menu)" ]; then echo "gia' in esecuzione"; exit 1; fi
  trap '' HUP
  sh $D/m27_linux.sh avvia < /dev/null > $D/log.txt 2>&1 &
  echo "avviato"
  exit 0
fi
trap '' HUP
echo $$ > $D/attivo
echo m27_linux > /sys/power/wake_lock
if [ -z "$M27_DIRETTO" ]; then stop; sleep 1; fi
n=0
while :; do
  $D/m27_menu
  r=$?
  echo "menu terminato: $r"
  n=$((n+1))
  # se il menu si chiude per errore si riprova, poi si lascia partire Android
  [ $r = 0 ] || [ $n -ge 3 ] && break
  sleep 1
done
rm $D/attivo
if [ -n "$M27_DIRETTO" ]; then exit 0; fi	# Android lo riavvia m27_avvio.sh
start
sleep 5
echo m27_linux > /sys/power/wake_unlock
