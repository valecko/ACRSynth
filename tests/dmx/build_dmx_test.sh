#!/bin/sh
# Build and run the DMX host test inside the mt32pi-build container (native g++, no Circle).
#   /src  = D:\Sources\CPP\ACRSynth (read-only), /out = D:\Sources\CPP\ACRSynth\out
#   /roms = optional folder with the DMX sample EPROMs (read-only), e.g. archive\roms\dmx
#   tests\dmx\run_dmx_test.ps1 mounts the folders and runs this script.
set -e
B=/tmp/dmxtest
mkdir -p $B /out/dmx
S=/src/src/synth/dmx
# The engine code with all warnings as errors
for f in dmxaudio dmxcore; do
    g++ -O2 -std=gnu++17 -I /src/include -Wall -Wextra -Werror -c $S/$f.cpp -o $B/$f.o
done
for f in linndrumaudio linndrumcore; do
    g++ -O2 -std=gnu++17 -I /src/include -Wall -Wextra -Werror -c /src/src/synth/linndrum/$f.cpp -o $B/$f.o
done
g++ -O2 -std=gnu++17 -I /src/include -Wall -Wextra -c /src/tests/dmx/dmx_wav_test.cpp -o $B/dmx_wav_test.o
g++ $B/*.o -lm -o $B/dmx_wav_test

if [ -d /roms ]; then
    $B/dmx_wav_test /out/dmx /roms
else
    $B/dmx_wav_test /out/dmx
fi
