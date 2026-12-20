#!/bin/sh
# Build and run the RZ1 host test inside the mt32pi-build container (native g++, no Circle).
#   /src  = D:\Sources\CPP\ACRSynth (read-only), /out = D:\Sources\CPP\ACRSynth\out
#   /roms = optional folder with the RZ1 ROMs (read-only), e.g. archive\roms\rz1
#   tests\rz1\run_rz1_test.ps1 mounts the folders and runs this script.
set -e
B=/tmp/rz1test
mkdir -p $B /out/rz1
S=/src/src/synth/rz1
# The engine code with all warnings as errors
for f in rz1audio rz1core; do
    g++ -O2 -std=gnu++17 -I /src/include -Wall -Wextra -Werror -c $S/$f.cpp -o $B/$f.o
done
g++ -O2 -std=gnu++17 -I /src/include -Wall -Wextra -c /src/tests/rz1/rz1_wav_test.cpp -o $B/rz1_wav_test.o
g++ $B/*.o -lm -o $B/rz1_wav_test

if [ -d /roms ]; then
    $B/rz1_wav_test /out/rz1 /roms
else
    $B/rz1_wav_test /out/rz1
fi
