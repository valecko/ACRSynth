#!/bin/sh
# Build and run the GUS host test inside the mt32pi-build container (native g++, no Circle).
#   /src     = D:\Sources\CPP\ACRSynth (read-only), /out = D:\Sources\CPP\ACRSynth\out
#   /patches = optional patch set folder (read-only), $1 = its config file (e.g. timidity.cfg)
#   tests\gus\run_gus_test.ps1 mounts the folders and runs this script.
set -e
B=/tmp/gustest
mkdir -p $B /out/gus
S=/src/src/synth/gus
# GF1 from 86Box (taken code): -w; the ACRSynth player with all warnings as errors
gcc -O2 -std=gnu11 -w -c $S/gf1/gf1.c -o $B/gf1.o
for f in guspatch guscore; do
    g++ -O2 -std=c++14 -I /src/include -Wall -Wextra -Werror -c $S/$f.cpp -o $B/$f.o
done
g++ -O2 -std=c++14 -I /src/include -Wall -Wextra -c /src/tests/gus/gus_wav_test.cpp -o $B/gus_wav_test.o
g++ $B/*.o -lm -o $B/gus_wav_test

if [ -n "$1" ] && [ -d /patches ]; then
    $B/gus_wav_test /out/gus /patches "$1"
else
    $B/gus_wav_test /out/gus
fi
