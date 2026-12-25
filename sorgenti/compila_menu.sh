#!/bin/bash
# Compila il menu e i programmi per N64, PSP e Dreamcast.
set -e
cd "$(dirname "$0")"; export PATH=$PWD/strumenti:$PATH
mkdir -p uscita/n64; U=../uscita
( cd menu
  m27cc -O2 -w -static -s gui.c ui.c plat.c -lm -lpthread -o $U/m27_menu
  m27cc -O2 -w -DREMOTE -c play.c -o $U/play_3d.o
  lega() { m27cxx -O2 -w -static -s $U/play_3d.o -x c "${@:2}" remote.c plat.c ui.c puff.c -lm -lpthread -o $U/$1; }
  lega m27_dc  '-DCORE="flycast.so"'
  lega m27_n64 '-DCORE="n64"' '-DHOST="m27_host64"'
  lega m27_psp '-DCORE="psp"' '-DHOST="m27_hostpsp"' )
# Programmi che usano la grafica Mali: parlano con le librerie di Android 4.4, senza Android in esecuzione
G="arm-linux-gnueabi-gcc-9 -marm -mcpu=cortex-a9 -mfpu=neon -mfloat-abi=softfp -O2 -std=gnu99 -fno-builtin -fno-stack-protector"
X="-Wl,--hash-style=sysv,-dynamic-linker,/system/bin/linker,-z,norelro -s"
( cd gpu
  L="$U/stub"; mkdir -p $L
  for l in c dl m; do arm-linux-gnueabi-gcc-9 -marm -mfloat-abi=soft -mcpu=cortex-a9 -w -fno-builtin -shared -nostdlib -Wl,-soname,lib$l.so -Wl,--hash-style=sysv stub/$l.c -o $L/lib$l.so; done
  E="-w -fno-pic -no-pie -nostdlib start.S"; Z="-L $L -lc -ldl -lgcc $X"
  $G $E host.c $Z -o $U/m27_host
  $G $E host64.c $Z -Wl,--dynamic-list=exp.txt -o $U/m27_host64
  $G $E hostpsp.c $Z -Wl,--dynamic-list=exppsp.txt -o $U/m27_hostpsp
  for t in GFX:gfx AUDIO:audio INPUT:input; do
    $G -w -fPIC -fvisibility=hidden -shared -nostdlib -D${t%%:*} n64plug.c -L $L -lgcc -Wl,-soname,m27n64_${t#*:}.so $X -o $U/n64/m27n64_${t#*:}.so
  done )
rm -r uscita/play_3d.o uscita/stub
ls -l uscita
