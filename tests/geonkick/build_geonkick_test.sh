#!/bin/sh
# Překlad a spuštění host testu enginu Geonkick v kontejneru mt32pi-build
# (nativní gcc/g++, bez Circle). Engine nepotřebuje ROM ani soubory.
#   /src = složka repozitáře (jen čtení), /out = její out\
#   docker run --rm -v "<repozitář>:/src:ro" -v "<repozitář>\out:/out" mt32pi-build sh /src/tests/geonkick/build_geonkick_test.sh
set -e
B=/tmp/geonkicktest
O=${GEONKICK_OUT:-/out/geonkick}
mkdir -p $B $O
D=/src/src/synth/geonkick
# Převzaté DSP Geonkicku (C, bez úprav varování) a vlastní C pomocník
for f in envelope oscillator filter distortion gkick_buffer; do
    gcc -O2 -std=gnu11 -w -c $D/dsp/$f.c -o $B/$f.o
done
gcc -O2 -std=gnu11 -Wall -Wextra -Werror -c $D/gkick_acrsynth.c -o $B/gkick_acrsynth.o
# Jádro enginu se všemi varováními jako chybami
g++ -O2 -std=gnu++17 -I /src/include -Wall -Wextra -Werror -c $D/geonkickcore.cpp -o $B/geonkickcore.o
g++ -O2 -std=gnu++17 -I /src/include -Wall -Wextra -c /src/tests/geonkick/geonkick_wav_test.cpp -o $B/geonkick_wav_test.o
g++ $B/*.o -lm -o $B/geonkick_wav_test
$B/geonkick_wav_test $O
