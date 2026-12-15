#!/bin/sh
# Překlad a spuštění host testu enginu Combo v kontejneru mt32pi-build (nativní g++, bez Circle).
#   docker run --rm -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\out:/out" mt32pi-build sh /src/tests/combo/build_combo_test.sh
# Jádro src/synth/combo/*.cpp s -Wall -Wextra -Werror. Netlisty pro ngspice jdou do
# /out/combo/spice/*.cir, výsledky ngspice (tests/combo/spice.sh) se čtou z /out/combo/spice/*.txt.
# Demo WAV jdou do /out/combo/.
set -e
B=/tmp/combotest
mkdir -p $B /out/combo/spice
F="-O2 -std=c++14 -I /src/include"
for f in /src/src/synth/combo/*.cpp; do
    g++ $F -Wall -Wextra -Werror -c $f -o $B/$(basename $f .cpp).o
done
g++ $F -Wall -Wextra -c /src/tests/combo/combo_test.cpp -o $B/combo_test.o
g++ $B/*.o -lm -o $B/combo_test
$B/combo_test /out --netlists
$B/combo_test /out
