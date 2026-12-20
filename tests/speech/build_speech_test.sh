#!/bin/sh
# Build and run the Speech host test inside the mt32pi-build container (native g++, no Circle).
#   /src  = worktree / repository root (read-only), /out = out folder
#   /roms = optional folder with sp0256-al2.bin and sc01a.bin (read-only), archive\roms\speech
#   tests\speech\run_speech_test.ps1 mounts the folders and runs this script.
set -e
B=/tmp/speechtest
mkdir -p $B /out/speech
S=/src/src/synth/speech
# The engine code with all warnings as errors
for f in chipsp0256 chipvotrax chiptms5220 chipmea8000 speechphonemes speechcore; do
    g++ -O2 -std=gnu++17 -I /src/include -Wall -Wextra -Werror -c $S/$f.cpp -o $B/$f.o
done
g++ -O2 -std=gnu++17 -I /src/include -Wall -Wextra -c /src/tests/speech/speech_wav_test.cpp -o $B/speech_wav_test.o
g++ $B/*.o -lm -o $B/speech_wav_test

if [ -d /roms ]; then
    $B/speech_wav_test /out/speech /roms
else
    $B/speech_wav_test /out/speech
fi
