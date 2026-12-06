#!/bin/sh
# Build and run the Dexed host test inside the mt32pi-build container (native g++).
#   /src = D:\Sources\CPP\ACRSynth (read-only), /out = D:\Sources\CPP\ACRSynth\out
# Synth_Dexed sources come from the submodule clone in /work/hammond (see docker/build_hammond.sh).
set -e
DX=/work/hammond/external/Synth_Dexed
T=/src/tests/dexed
B=/tmp/dexedtest
mkdir -p $B

g++ -O2 -std=c++14 -w -D__circle__ \
    -I $T/compat -I /src/include/dexedcompat -I $DX/src -I $DX/examples/Banks \
    $DX/src/PluginFx.cpp $DX/src/dexed.cpp $DX/src/dx7note.cpp $DX/src/env.cpp $DX/src/exp2.cpp \
    $DX/src/fm_core.cpp $DX/src/fm_op_kernel.cpp $DX/src/freqlut.cpp $DX/src/lfo.cpp \
    $DX/src/pitchenv.cpp $DX/src/porta.cpp $DX/src/sin.cpp \
    $DX/src/EngineMkI.cpp $DX/src/EngineMsfa.cpp $DX/src/EngineOpl.cpp \
    $T/dexed_wav_test.cpp -o $B/dexed_wav_test

$B/dexed_wav_test /out/dexed_test.wav
