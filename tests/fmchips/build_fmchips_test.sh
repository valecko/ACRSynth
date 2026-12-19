#!/bin/sh
# Překlad a spuštění host testu enginu FM Chips v kontejneru mt32pi-build (nativní g++, bez Circle).
#   /src = kořen repozitáře (jen pro čtení), /out = výstup (WAV), /work = svazek se zdroji enginů
#   docker run --rm -v mt32pi-work:/work:ro -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\out:/out" mt32pi-build sh /src/tests/fmchips/build_fmchips_test.sh [ROM]
# Volitelný argument ROM = cesta k ym2608_adpcm_rom.bin v kontejneru (výchozí
# /src/archive/roms/fmchips/ym2608_adpcm_rom.bin; když chybí, test skutečné ROM se přeskočí).
# ymfm (BSD-3) z /work/hammond/external/ymfm (stejný commit jako submodul external/ymfm),
# jádro src/synth/fmchips/*.cpp s -Wall -Wextra -Werror.
set -e
YMFM=${YMFM:-/work/hammond/external/ymfm/src}
B=/tmp/fmchipstest
mkdir -p $B
for f in ymfm_opn ymfm_opm ymfm_opl ymfm_adpcm ymfm_ssg ymfm_pcm; do
    g++ -O2 -std=c++14 -I $YMFM -c $YMFM/$f.cpp -o $B/$f.o
done
for f in /src/src/synth/fmchips/*.cpp; do
    g++ -O2 -std=c++14 -I /src/include -isystem $YMFM -Wall -Wextra -Werror -c $f -o $B/$(basename $f .cpp).o
done
g++ -O2 -std=c++14 -I /src/include -Wall -Wextra -c /src/tests/fmchips/fmchips_wav_test.cpp -o $B/fmchips_wav_test.o
g++ $B/*.o -lm -o $B/fmchips_wav_test
$B/fmchips_wav_test /out "$@"
