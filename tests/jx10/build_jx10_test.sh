#!/bin/sh
# Build and run the JX10 (mda JX10) host test inside the mt32pi-build container.
#   /src = D:\Sources\CPP\ACRSynth (read-only), /out = D:\Sources\CPP\ACRSynth\out
# CJX10Core needs no files from mda-lv2 (the DSP and the programs are ported).
set -e
B=/tmp/jx10test
mkdir -p $B

g++ -O2 -std=c++14 -Wall -Wextra -Wno-unused-parameter -I /src/include \
    /src/src/synth/jx10/jx10core.cpp /src/tests/jx10/jx10_wav_test.cpp -o $B/jx10_wav_test

$B/jx10_wav_test /out/jx10_test.wav
