#!/bin/sh
# Build and run the OPL3 host test inside the mt32pi-build container (native g++).
#   /src = D:\Sources\CPP\ACRSynth (read-only), /out = D:\Sources\CPP\ACRSynth\out
# ymfm comes from the clone in /work/hammond (see docker/build_hammond.sh).
set -e
YM=/work/hammond/external/ymfm/src
B=/tmp/opl3test
mkdir -p $B

# Nuked CQM and ESFMu (C, copied from 86Box into src/synth/opl3) as in Kernel.mk: -w
for f in cqm/snd_cqm_nuked esfmu/esfm esfmu/esfm_registers; do
    gcc -O2 -std=gnu11 -w -c /src/src/synth/opl3/$f.c -o $B/$(basename $f).o
done

g++ -O2 -std=c++14 -Wall -Wextra -Wno-unused-parameter \
    -I /src/include -isystem $YM \
    $YM/ymfm_opl.cpp $YM/ymfm_adpcm.cpp $YM/ymfm_pcm.cpp \
    /src/src/synth/opl3/oplmidi.cpp /src/tests/opl3/opl3_wav_test.cpp \
    $B/snd_cqm_nuked.o $B/esfm.o $B/esfm_registers.o -o $B/opl3_wav_test

# opl3_test.wav, opl3_cqm_test.wav, opl3_esfm_test.wav
$B/opl3_wav_test /out
