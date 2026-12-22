#!/bin/sh
# Host test jádra JV-880 enginu Pico (CJVPicoCore + PicoFaceJV) v kontejneru
# mt32pi-build (nativní g++, bez Circle). ROM uživatele jen ke čtení z archivu.
#   docker run --rm -v "<repozitář>:/src:ro" -v "D:\Sources\CPP\ACRSynth\out:/out" \
#     -v "D:\Sources\CPP\ACRSynth\archive\roms\jv880:/roms:ro" mt32pi-build sh /src/tests/jvpico/build_jvpico_test.sh
set -e
B=/tmp/jvpicotest
mkdir -p $B /out/jvpico
P=/src/src/synth/jvpico/picofacejv
# PicoFaceJV (převzatý kód, C++14 jako kernel, bez varování)
g++ -O2 -std=gnu++14 -w -I $P -c $P/jv_engine/jv_engine.cpp -o $B/jv_engine.o
# Naše jádro se všemi varováními jako chybami
g++ -O2 -std=gnu++14 -I /src/include -I $P -Wall -Wextra -Werror -c /src/src/synth/jvpico/jvpicocore.cpp -o $B/jvpicocore.o
g++ -O2 -std=gnu++14 -I /src/include -I $P -Wall -Wextra -c /src/tests/jvpico/jvpico_wav_test.cpp -o $B/jvpico_wav_test.o
g++ $B/*.o -lm -o $B/jvpico_wav_test
$B/jvpico_wav_test /roms /out/jvpico
