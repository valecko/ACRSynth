#!/bin/sh
# Build and run the M1 host test inside the mt32pi-build container (native g++, no Circle).
#   /src = the repository (read-only), /out = its out folder
#   /rom = optional folder with m1rom.bin made from the user's ROM set (read-only)
#   tests\m1\run_m1_test.ps1 mounts the folders and runs this script.
# The synthetic test image comes from tools/m1_extract/m1_make_sd.py --synthetic
# (run_m1_test.ps1 writes it into out\m1\synthetic first).
set -e
B=/tmp/m1test
mkdir -p $B /out/m1
P=/src/src/synth/m1/picofacem1
# PicoFaceM1 engine (third-party code, C++14 like the kernel, warnings off)
for f in m1_engine m1_fx; do
    g++ -O2 -std=gnu++14 -w -I $P -c $P/m1_engine/$f.cpp -o $B/$f.o
done
# Our code with all warnings as errors
for f in m1rom m1core; do
    g++ -O2 -std=gnu++14 -I /src/include -I $P -Wall -Wextra -Werror -c /src/src/synth/m1/$f.cpp -o $B/$f.o
done
g++ -O2 -std=gnu++14 -I /src/include -I $P -Wall -Wextra -c /src/tests/m1/m1_wav_test.cpp -o $B/m1_wav_test.o
g++ $B/*.o -lm -o $B/m1_wav_test

if [ -f /rom/m1rom.bin ]; then
    $B/m1_wav_test /out/m1 /out/m1/synthetic/m1rom.bin /out/m1/synthetic/m1rom_markers.txt /rom/m1rom.bin
else
    $B/m1_wav_test /out/m1 /out/m1/synthetic/m1rom.bin /out/m1/synthetic/m1rom_markers.txt
fi
