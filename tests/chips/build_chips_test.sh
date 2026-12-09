#!/bin/sh
# Překlad a spuštění host testu enginu Chips v kontejneru mt32pi-build (nativní g++, bez Circle).
#   /src = kořen repozitáře (jen pro čtení), /out = výstup (WAV)
#   docker run --rm -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\out:/out" mt32pi-build sh /src/tests/chips/build_chips_test.sh
# Čipy z ACRComp (src/synth/chips/Chip*.cpp) a jádro chipscore.cpp s -Wall -Wextra -Werror.
set -e
B=/tmp/chipstest
mkdir -p $B
for f in /src/src/synth/chips/*.cpp; do
    g++ -O2 -std=c++14 -I /src/include -Wall -Wextra -Werror -c $f -o $B/$(basename $f .cpp).o
done
g++ -O2 -std=c++14 -I /src/include -Wall -Wextra -c /src/tests/chips/chips_wav_test.cpp -o $B/chips_wav_test.o
g++ $B/*.o -lm -o $B/chips_wav_test
$B/chips_wav_test /out
