#!/bin/sh
# Překlad a spuštění host testu enginu Demoscene v kontejneru mt32pi-build
# (nativní gcc/g++, bez Circle). Engine nepotřebuje ROM ani soubory.
#   /src = složka repozitáře (jen čtení), /out = její out\
#   docker run --rm -v "<repozitář>:/src:ro" -v "<repozitář>\out:/out" mt32pi-build sh /src/tests/demoscene/build_demoscene_test.sh
set -e
B=/tmp/demoscenetest
O=${DEMOSCENE_OUT:-/out/demoscene}
mkdir -p $B $O
D=/src/src/synth/demoscene
# Převzatý kód WaveSabre a Tunefish (bez úprav varování, -w jako v Kernel.mk)
for f in $D/wavesabre/*.cpp; do
    g++ -O2 -std=gnu++14 -w -I $D/wavesabre -c $f -o $B/ws_$(basename $f .cpp).o
done
for f in runtime/runtime runtime/random runtime/simd synth/tf4 synth/tf4fx; do
    g++ -O2 -std=gnu++14 -w -c $D/tunefish/$f.cpp -o $B/tf_$(basename $f).o
done
# Jádro enginu se všemi varováními jako chybami
g++ -O2 -std=gnu++14 -I /src/include -Wall -Wextra -Werror -c $D/demoscenecore.cpp -o $B/demoscenecore.o
g++ -O2 -std=gnu++17 -I /src/include -I /src/win/shim -Wall -Wextra -c /src/tests/demoscene/demoscene_wav_test.cpp -o $B/demoscene_wav_test.o
# Profil knobů (porovnání názvů s jádrem); typy Circle z win/shim
g++ -O2 -std=gnu++17 -I /src/include -I /src/win/shim -Wall -Wextra -c /src/src/controllermap.cpp -o $B/controllermap.o
g++ $B/*.o -lm -o $B/demoscene_wav_test
$B/demoscene_wav_test $O $DEMOSCENE_ARGS
