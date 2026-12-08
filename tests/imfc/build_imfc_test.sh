#!/bin/sh
# Build and run the IMFC (IBM Music Feature Card) host test inside the mt32pi-build
# container.
#   /src = D:\Sources\CPP\ACRSynth (read-only), /out = D:\Sources\CPP\ACRSynth\out
# ymfm and the DOSBox Staging clone (imfc_rom.c) come from /work/hammond/external
# (docker/build_hammond.sh clones them; DOSBox Staging is cloned here too if missing,
# same pinned commit).
set -e
W=/work/hammond/external
YM=$W/ymfm/src
DOSBOX_SHA=ff10a11461bbfb9ddbf7f8eb989804694d31768e
B=/tmp/imfctest
mkdir -p $B

if [ ! -f $W/dosbox-staging/src/hardware/audio/imfc_rom.c ]; then
    git init -q $W/dosbox-staging
    git -C $W/dosbox-staging remote add origin https://github.com/dosbox-staging/dosbox-staging.git
    git -C $W/dosbox-staging sparse-checkout set --no-cone '/src/hardware/audio/imfc*' '/LICENSE' '/licenses/GPL-2.0*'
    git -C $W/dosbox-staging fetch -q --depth 1 --filter=blob:none origin $DOSBOX_SHA
    git -C $W/dosbox-staging checkout -q FETCH_HEAD
fi

CXX="g++ -O2 -std=c++14 -Wall -Wextra -Wno-unused-parameter -I /src/include -isystem $YM"
# The firmware port is third-party code: own translation unit, -w, imfc_rom.c via -iquote
$CXX -w -iquote $W/dosbox-staging/src/hardware/audio -c /src/src/synth/imfc/imfcfirmware.cpp -o $B/imfcfirmware.o
$CXX -w -c $YM/ymfm_opm.cpp -o $B/ymfm_opm.o
$CXX -c /src/src/synth/imfc/imfccore.cpp -o $B/imfccore.o
$CXX -c /src/tests/imfc/imfc_wav_test.cpp -o $B/imfc_wav_test.o
$CXX $B/imfcfirmware.o $B/ymfm_opm.o $B/imfccore.o $B/imfc_wav_test.o -o $B/imfc_wav_test

$B/imfc_wav_test /out/imfc_test.wav
