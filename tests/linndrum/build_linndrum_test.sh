#!/bin/sh
# Build and run the LinnDrum host test inside the mt32pi-build container (native g++, no Circle).
#   /src  = D:\Sources\CPP\ACRSynth (read-only), /out = D:\Sources\CPP\ACRSynth\out
#   /roms = optional folder with the LinnDrum sample EPROMs (read-only), e.g. archive\roms\linndrum
#   tests\linndrum\run_linndrum_test.ps1 mounts the folders and runs this script.
set -e
B=/tmp/linndrumtest
mkdir -p $B /out/linndrum
S=/src/src/synth/linndrum
# The engine code with all warnings as errors
for f in linndrumaudio linndrumcore; do
    g++ -O2 -std=gnu++17 -I /src/include -Wall -Wextra -Werror -c $S/$f.cpp -o $B/$f.o
done
g++ -O2 -std=gnu++17 -I /src/include -Wall -Wextra -c /src/tests/linndrum/linndrum_wav_test.cpp -o $B/linndrum_wav_test.o
g++ $B/*.o -lm -o $B/linndrum_wav_test

if [ -d /roms ]; then
    $B/linndrum_wav_test /out/linndrum /roms
else
    $B/linndrum_wav_test /out/linndrum
fi
