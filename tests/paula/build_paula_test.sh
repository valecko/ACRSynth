#!/bin/sh
# Build and run the Paula host test inside the mt32pi-build container (native g++, no Circle).
#   /src  = D:\Sources\CPP\ACRSynth (read-only), /out = D:\Sources\CPP\ACRSynth\out
#   /mods = optional folder with MOD files (read-only), e.g. archive\tunes\Paula
#   tests\paula\run_paula_test.ps1 mounts the folders and runs this script.
set -e
B=/tmp/paulatest
mkdir -p $B /out/paula
S=/src/src/synth/paula
# The engine code with all warnings as errors
for f in paulachip modbank paulacore; do
    g++ -O2 -std=gnu++17 -I /src/include -Wall -Wextra -Werror -c $S/$f.cpp -o $B/$f.o
done
g++ -O2 -std=gnu++17 -I /src/include -Wall -Wextra -c /src/tests/paula/paula_wav_test.cpp -o $B/paula_wav_test.o
g++ $B/*.o -lm -o $B/paula_wav_test

if [ -d /mods ]; then
    $B/paula_wav_test /out/paula /mods
else
    $B/paula_wav_test /out/paula
fi
