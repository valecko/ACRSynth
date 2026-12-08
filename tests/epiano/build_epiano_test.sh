#!/bin/sh
# Build and run the ePiano (mda ePiano) host test inside the mt32pi-build container.
#   /src = D:\Sources\CPP\ACRSynth (read-only), /out = D:\Sources\CPP\ACRSynth\out
# The sample data comes from the mda-lv2 clone in /work/hammond/external
# (docker/build_hammond.sh clones it; cloned here too if missing).
set -e
W=/work/hammond/external
MDALV2_SHA=fb85abef3e5400cc8b93fe79b727e8baef9f685c
B=/tmp/epianotest
mkdir -p $B

if [ ! -f $W/mda-lv2/src/mdaEPianoData.h ]; then
    git clone -q https://gitlab.com/drobilla/mda-lv2.git $W/mda-lv2
    git -C $W/mda-lv2 checkout -q $MDALV2_SHA
fi

g++ -O2 -std=c++14 -Wall -Wextra -Wno-unused-parameter -I /src/include -iquote $W/mda-lv2/src \
    /src/src/synth/epiano/epianocore.cpp /src/tests/epiano/epiano_wav_test.cpp -o $B/epiano_wav_test

$B/epiano_wav_test /out/epiano_test.wav
