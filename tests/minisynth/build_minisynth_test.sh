#!/bin/sh
# Build and run the MiniSynth host test inside the mt32pi-build container (native g++).
#   /src = D:\Sources\CPP\ACRSynth (read-only), /out = D:\Sources\CPP\ACRSynth\out
# MiniSynth modules come from the clone in /work/hammond (see docker/build_hammond.sh);
# tests/minisynth/compat replaces the Circle headers they use.
set -e
MS=/work/hammond/external/minisynth
B=/tmp/minisynthtest
mkdir -p $B

g++ -O2 -std=c++14 -w -DRASPPI=3 -include /src/tests/minisynth/compat/minisynth_prefix.h \
    -I /src/tests/minisynth/compat -I /src/include -iquote $MS/src \
    $MS/src/amplifier.cpp $MS/src/envelopegenerator.cpp $MS/src/filter.cpp $MS/src/mixer.cpp \
    $MS/src/oscillator.cpp $MS/src/parameter.cpp $MS/src/patch.cpp $MS/src/reverbmodule.cpp \
    $MS/src/voice.cpp /src/src/synth/minisynth/minisynthcore.cpp \
    /src/tests/minisynth/minisynth_wav_test.cpp -o $B/minisynth_wav_test

$B/minisynth_wav_test $MS/config /out/minisynth_test.wav
