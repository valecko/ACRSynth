#!/bin/sh
# Profil renderu perkusí Geonkicku (gprof) – které funkce DSP stojí nejvíc času.
# Použito 2026-12-23 při rozhodnutí o líném renderu kitů (viz TESTS_GEONKICK.md).
#   docker run --rm -v "<repozitář>:/src:ro" mt32pi-build sh /src/tests/geonkick/profile_geonkick.sh
set -e
B=/tmp/gkprof; mkdir -p $B; D=/src/src/synth/geonkick
for f in envelope oscillator filter distortion gkick_buffer; do gcc -O2 -pg -fno-inline -std=gnu11 -w -c $D/dsp/$f.c -o $B/$f.o; done
gcc -O2 -pg -std=gnu11 -I $D/dsp -c $D/gkick_acrsynth.c -o $B/a.o
g++ -O2 -pg -std=gnu++17 -I /src/include -c $D/geonkickcore.cpp -o $B/c.o
g++ -O2 -pg -std=gnu++17 -I /src/include -c /src/tests/geonkick/geonkick_wav_test.cpp -o $B/t.o
g++ -pg $B/*.o -lm -o $B/t
cd $B; mkdir -p o; ./t o > /dev/null; gprof -b -p ./t gmon.out | head -25
