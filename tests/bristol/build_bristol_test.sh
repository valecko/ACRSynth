#!/bin/sh
# Překlad a spuštění host testu enginu Bristol v kontejneru mt32pi-build (nativní gcc, bez Circle).
#   docker run --rm -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\out:/out" mt32pi-build sh /src/tests/bristol/build_bristol_test.sh [hlasy]
# Převzatý kód (src/synth/bristol/upstream) s -w -fcommon jako v Kernel.mk, vlastní kód
# (bristolhost.c, bristolgui.c, bristolcore.cpp) s -Wall -Wextra -Werror.
# WAV jdou do /out/bristol/.
set -e
B=/tmp/bristoltest
O=/out/bristol
mkdir -p $B $O
I="-I /src/include"
for f in /src/src/synth/bristol/upstream/*.c; do
    gcc -O2 -w -fcommon -c $f -o $B/u_$(basename $f .c).o
done
for f in /src/src/synth/bristol/*.c; do
    gcc -O2 $I -Wall -Wextra -Wno-unused-parameter -Werror -c $f -o $B/$(basename $f .c).o
done
g++ -O2 -std=c++14 $I -Wall -Wextra -Werror -c /src/src/synth/bristol/bristolcore.cpp -o $B/bristolcore.o
g++ -O2 -std=c++14 $I -Wall -Wextra -c /src/tests/bristol/bristol_test.cpp -o $B/bristol_test.o
g++ $B/*.o -lm -o $B/bristol_test
$B/bristol_test $O "$@"

# Druhý běh jako MinGW: RAND_MAX = 32767 (glibc / newlib 2^31 - 1). Kopie Bristolu
# nesmí na RAND_MAX záviset (drift ladění v midinote.c ve Windows padal, 2026-12-11).
echo "== again with RAND_MAX 32767 (MinGW)"
M=$B/mingw
mkdir -p $M
for f in /src/src/synth/bristol/upstream/*.c; do
    gcc -O2 -w -fcommon -include /src/tests/bristol/compat/randmax_mingw.h -c $f -o $M/u_$(basename $f .c).o
done
g++ $M/u_*.o $(ls $B/*.o | grep -v "/u_") -lm -o $M/bristol_test
$M/bristol_test /tmp "$@" | grep -E "FAIL|ALL OK"
