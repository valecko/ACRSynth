#!/bin/sh
# Překlad a spuštění host testu enginu Faust v kontejneru mt32pi-build (nativní g++, bez Circle).
#   docker run --rm -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\out:/out" mt32pi-build sh /src/tests/faust/build_faust_test.sh [--levels]
# Jádro (faustcore, faustpresets) s -Wall -Wextra -Werror, generovaný kód s -Wall -Wextra.
# Demo WAV jde do /out/faust_demo.wav.
set -e
B=/tmp/fausttest
mkdir -p $B
F="-O2 -std=c++14 -I /src/include"
for f in faustcore faustpresets; do
    g++ $F -Wall -Wextra -Werror -c /src/src/synth/faust/$f.cpp -o $B/$f.o
done
for f in /src/src/synth/faust/gen/*.cpp; do
    g++ $F -Wall -Wextra -c $f -o $B/$(basename $f .cpp).o
done
g++ $F -Wall -Wextra -c /src/tests/faust/faust_test.cpp -o $B/faust_test.o
g++ $B/*.o -lm -o $B/faust_test
$B/faust_test /out "$@"
