#!/bin/sh
# Build and run the AWE32 host test inside the mt32pi-build container (native g++, no Circle).
#   /src   = D:\Sources\CPP\ACRSynth (read-only), /out = D:\Sources\CPP\ACRSynth\out
#   /roms  = D:\Sources\CPP\ACRSynth\archive\roms\awe32 (read-only, optional: AWE32.RAW + ROM bank *.sf2)
#   /banks = D:\Sources\CPP\ACRSynth\out\win\soundfonts\Cards (read-only, optional: Creative_1mgm.sf2)
#   tests\awe32\run_awe32_test.ps1 mounts the folders that exist and runs this script.
# Without the ROM the synthetic tests (and the Creative bank, if present) run, exit code 2.
set -e
B=/tmp/awe32test
mkdir -p $B /out/awe32
S=/src/src/synth/awe32
# EMU8000 from 86Box (taken code): -w; the ACRSynth driver with all warnings as errors
gcc -O2 -std=gnu11 -w -c $S/emu8k/snd_emu8k.c -o $B/snd_emu8k.o
for f in sf2bank awe32core; do
    g++ -O2 -std=c++14 -I /src/include -Wall -Wextra -Werror -c $S/$f.cpp -o $B/$f.o
done
g++ -O2 -std=c++14 -I /src/include -Wall -Wextra -c /src/tests/awe32/awe32_wav_test.cpp -o $B/awe32_wav_test.o
g++ $B/*.o -lm -o $B/awe32_wav_test

set +e
$B/awe32_wav_test /roms /banks /out/awe32
RC=$?
set -e
# 2 = no ROM: the other tests ran (and passed)
[ $RC -eq 0 ] || [ $RC -eq 2 ]
