#!/bin/sh
# Build and run the TR707 host test inside the mt32pi-build container (native g++, no Circle).
#   /src  = D:\Sources\CPP\ACRSynth (read-only), /out = D:\Sources\CPP\ACRSynth\out
#   /roms = optional folder with the TR707 ROMs (read-only), e.g. archive\roms\tr707
#   tests\tr707\run_tr707_test.ps1 mounts the folders and runs this script.
set -e
B=/tmp/tr707test
mkdir -p $B /out/tr707
S=/src/src/synth/tr707
# The engine code with all warnings as errors
for f in tr707audio tr707core; do
    g++ -O2 -std=gnu++17 -I /src/include -Wall -Wextra -Werror -c $S/$f.cpp -o $B/$f.o
done
g++ -O2 -std=gnu++17 -I /src/include -Wall -Wextra -c /src/tests/tr707/tr707_wav_test.cpp -o $B/tr707_wav_test.o
g++ $B/*.o -lm -o $B/tr707_wav_test

if [ -d /roms ]; then
    $B/tr707_wav_test /out/tr707 /roms
else
    $B/tr707_wav_test /out/tr707
fi
