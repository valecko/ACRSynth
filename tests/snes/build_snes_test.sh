#!/bin/sh
# Build and run the SNES host test inside the mt32pi-build container (native g++, no Circle).
#   /src = the repository (read-only), /out = its out folder, /sf2 = SoundFont folder (read-only)
#   tests\snes\run_snes_test.ps1 mounts the folders and runs this script; arguments = SoundFonts
#   relative to /sf2 (none = all of them two levels deep).
set -e
B=/tmp/snestest
mkdir -p $B /out/snes
S=/src/src/synth/snes
# The engine code with all warnings as errors (SPC_DSP is taken code: without -Werror)
for f in brr snesbank snescore; do
    g++ -O2 -std=gnu++17 -I /src/include -Wall -Wextra -Werror -c $S/$f.cpp -o $B/$f.o
done
g++ -O2 -std=gnu++17 -I /src/include -w -c $S/snesdsp.cpp -o $B/snesdsp.o
# SoundFont parser shared with AWE32 (unchanged)
g++ -O2 -std=gnu++17 -I /src/include -Wall -Wextra -c /src/src/synth/awe32/sf2bank.cpp -o $B/sf2bank.o
g++ -O2 -std=gnu++17 -I /src/include -Wall -Wextra -c /src/tests/snes/snes_wav_test.cpp -o $B/snes_wav_test.o
g++ $B/*.o -lm -o $B/snes_wav_test

$B/snes_wav_test /out/snes /sf2 "$@"
