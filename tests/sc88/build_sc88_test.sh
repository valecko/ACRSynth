#!/bin/sh
# Překlad a spuštění host testu enginu SC-88 v kontejneru mt32pi-build (nativní g++, bez Circle).
#   MSYS_NO_PATHCONV=1 docker run --rm -v "<kořen repozitáře>:/src:ro" \
#       -v "<složka s ROM>:/rom:ro" -v "<kořen>\out\sc88:/out" \
#       mt32pi-build sh /src/tests/sc88/build_sc88_test.sh [/rom [sc88|sc88pro]]
# Bez argumentu jen testy bez ROM (tabulka ROM, HLE sub-CPU, stroj s čekací
# smyčkou) a syntetické měření zátěže čipu XP (xp_bench). Jádro (port H8/510,
# XP, LSP z MAME, CSC88Core) s -Wall -Wextra -Werror a -std=c++14 jako na Pi.
# Výstup: /out/sc88_demo.wav
set -e
B=/tmp/sc88test
mkdir -p $B
for f in h8500/h8500 h8500/h8500periph sc88/sc88cpu sc88/roland_xp sc88/roland_lsp sc88/sc88core; do
    W="-Wall -Wextra -Werror"
    # generovaný h8500.hxx (h8500make.py z MAME) má varování signed/unsigned
    [ $f = h8500/h8500 ] && W="$W -Wno-sign-compare"
    g++ -O2 -std=c++14 -I /src/include $W -c /src/src/synth/$f.cpp -o $B/$(basename $f).o
done
g++ -O2 -std=c++14 -I /src/include -Wall -Wextra -c /src/tests/sc88/sc88_test.cpp -o $B/sc88_test.t
g++ -O2 -std=c++14 -I /src/include -Wall -Wextra -c /src/tests/sc88/xp_bench.cpp -o $B/xp_bench.t
g++ $B/*.o $B/sc88_test.t -lm -o $B/sc88_test
g++ $B/roland_xp.o $B/xp_bench.t -lm -o $B/xp_bench
if [ -n "$1" ]; then
    $B/sc88_test "$1" /out ${2:-sc88}
else
    $B/sc88_test --norom
    echo "XP synthetic load (ms per 1 s):"
    $B/xp_bench 0 2 1
    $B/xp_bench 64 2 1
    $B/xp_bench 0 2 0
    $B/xp_bench 64 2 0
fi
