#!/bin/sh
# Build and run the OPL3 host test inside the mt32pi-build container (native g++).
#   /src = D:\Sources\CPP\ACRSynth (read-only), /out = D:\Sources\CPP\ACRSynth\out
# ymfm comes from the clone in /work/hammond (see docker/build_hammond.sh).
set -e
YM=/work/hammond/external/ymfm/src
B=/tmp/opl3test
mkdir -p $B

g++ -O2 -std=c++14 -Wall -Wextra -Wno-unused-parameter \
    -I /src/include -isystem $YM \
    $YM/ymfm_opl.cpp $YM/ymfm_adpcm.cpp $YM/ymfm_pcm.cpp \
    /src/src/synth/opl3/oplmidi.cpp /src/tests/opl3/opl3_wav_test.cpp -o $B/opl3_wav_test

$B/opl3_wav_test /out/opl3_test.wav
