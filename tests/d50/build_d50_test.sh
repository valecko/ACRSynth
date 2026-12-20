#!/bin/sh
# Build and run the D-50 host test inside the mt32pi-build container (native g++, no Circle).
#   /src  = repository root (read-only), /out = output folder for WAVs
#   /roms = optional folder with the D-50 PCM ROMs (IC29/IC30) and *.syx banks
#   tests\d50\run_d50_test.ps1 mounts the folders and runs this script.
set -e
B=/tmp/d50test
mkdir -p $B /out/d50
# Jádro se všemi varováními jako chybami (převzaté hlavičky PicoFaceD5 jsou -isystem)
g++ -O2 -std=gnu++17 -I /src/include -isystem /src/src/synth/d50/picofaced5 -Wall -Wextra -Werror \
    -c /src/src/synth/d50/d50core.cpp -o $B/d50core.o
g++ -O2 -std=gnu++17 -I /src/include -Wall -Wextra -c /src/tests/d50/d50_wav_test.cpp -o $B/d50_wav_test.o
g++ $B/*.o -lm -o $B/d50_wav_test

if [ -d /roms ]; then
    $B/d50_wav_test /out/d50 /roms
else
    $B/d50_wav_test /out/d50
fi
