#!/bin/bash
# Scarica e compila gli emulatori elencati in emulatori.txt, poi li unisce a play.c.
#   ./compila_emulatori.sh            tutti (MAME e FBNeo richiedono parecchi minuti e qualche GB)
#   ./compila_emulatori.sh nes snes   solo alcuni
set -e
cd "$(dirname "$0")"; S=$PWD; export PATH=$S/strumenti:$PATH
mkdir -p lavoro uscita
fail=
while IFS='|' read -r e repo sha dir opt; do
	case "$e" in ''|\#*) continue;; esac
	[ $# = 0 ] || [[ " $* " == *" $e "* ]] || continue
	echo "== $e: $repo"
	w=$S/lavoro/$e
	if [ ! -d "$w/.git" ]; then
		git init -q "$w"
		git -C "$w" fetch -q --depth 1 "https://github.com/$repo" "$sha"
		git -C "$w" checkout -q FETCH_HEAD
		if [ "$e" = psx ]; then git -C "$w" submodule update -q --init --depth 1; fi
	fi
	(
		cd "$w/$dir"
		if [ "$e" = neo ]; then make generate-files; fi
		# il collegamento finale come .so qui non serve e puo' fallire: contano i file .o
		make -k -j"$(nproc)" $opt CC=m27cf CXX=m27xf AR=m27ar LD=m27xf || true
	) > "lavoro/$e.log" 2>&1 < /dev/null
	# solo oggetti ARM: alcuni emulatori compilano anche programmini per il PC
	find "$w" -name '*.o' | while read -r o; do [ "$(od -An -tx1 -j18 -N1 "$o")" = " 28" ] && echo "$o"; done > "lavoro/$e.lista"
	rm -f "lavoro/$e.a"
	split -l 300 "lavoro/$e.lista" "lavoro/$e.parte."
	for p in "lavoro/$e.parte."*; do xargs -d '\n' m27ar qcs "lavoro/$e.a" < "$p"; rm "$p"; done
	cp "$(find "$w" -name libretro.h | head -1)" "lavoro/$e.libretro.h"
	mkdir -p "lavoro/inc_$e"; cp "lavoro/$e.libretro.h" "lavoro/inc_$e/libretro.h"
	# play.c va compilato con il libretro.h di quell'emulatore: si copia accanto
	cp menu/{play.c,puff.h,ui.h,plat.h} "lavoro/inc_$e/"
	if m27cc -O2 -w -c "lavoro/inc_$e/play.c" -o "lavoro/play_$e.o" &&
	   (cd menu && m27cxx -O2 -w -static -s "../lavoro/play_$e.o" -x c plat.c ui.c puff.c -x none "../lavoro/$e.a" -lm -lpthread -o "../uscita/m27_$e") 2> "lavoro/$e.link"; then
		ls -l "uscita/m27_$e" | awk '{print "   ok", $5, $9}'
	else
		echo "   NON RIUSCITO: vedi lavoro/$e.log e lavoro/$e.link"; fail="$fail $e"
	fi
done < emulatori.txt
[ -z "$fail" ] || { echo "falliti:$fail"; exit 1; }
