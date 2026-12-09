#!/bin/sh
# Build and run the Theremin host test inside the mt32pi-build container.
#   /src = worktree or D:\Sources\CPP\ACRSynth (read-only), /out = its out\ folder
# Own code only (no external sources needed).
set -e
B=/tmp/thereminttest
mkdir -p $B

g++ -O2 -std=c++14 -Wall -Wextra -Wno-unused-parameter -I /src/include \
    /src/src/synth/theremin/theremincore.cpp /src/tests/theremin/theremin_wav_test.cpp -o $B/theremin_wav_test

$B/theremin_wav_test /out/theremin_test.wav /out/theremin_glissando.wav
