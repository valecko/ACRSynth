#!/bin/sh
# Build and run the STK host test inside the mt32pi-build container (native g++).
#   /src = D:\Sources\CPP\ACRSynth (read-only), /out = D:\Sources\CPP\ACRSynth\out
# STK comes from the clone in /work/hammond/external (docker/build_hammond.sh
# clones it; cloned here too if missing).
# Arguments: [polyphony] (default 8) | tuning (diagnostic per-note tuning table)
#            | explore (tests/stk/stk_explore.cpp, settings exploration tool)
set -e
W=/work/hammond/external
STK_SHA=6aacd357d76250bb7da2b1ddf675651828784bbc
B=/tmp/stktest
mkdir -p $B

if [ ! -f $W/stk/include/Stk.h ]; then
    git clone -q https://github.com/thestk/stk.git $W/stk
    git -C $W/stk checkout -q $STK_SHA
fi

# Same STK source list as Kernel.mk (STK_SRCS); Stk.cpp and FileRead.cpp are replaced
STK_SRCS="ADSR BandedWG BeeThree BiQuad BlowBotl Bowed Clarinet DelayA DelayL Envelope FM FMVoices \
          FileLoop FileWvIn Fir Flute FormSwep HevyMetl Mandolin Modal ModalBar Moog Noise OnePole OneZero \
          PercFlut Phonemes PoleZero Rhodey Sampler Saxofony Shakers SineWave Sitar StifKarp TubeBell Twang \
          TwoZero Wurley"
# STK itself without warnings (third-party code), our files with -Wall -Wextra
mkdir -p $B/obj
OBJS=""
for s in $STK_SRCS; do
    [ $B/obj/$s.o -nt $W/stk/src/$s.cpp ] || g++ -O2 -std=c++14 -w -iquote $W/stk/include -c $W/stk/src/$s.cpp -o $B/obj/$s.o
    OBJS="$OBJS $B/obj/$s.o"
done

if [ "$1" = explore ]; then
    g++ -O2 -std=c++14 -w -I /src/include -iquote $W/stk/include -DSTK_RAWWAVES_DIR=\"$W/stk/rawwaves/\"         /src/src/synth/stk/stkbase.cpp /src/src/synth/stk/stkfileread.cpp /src/src/synth/stk/stkrawwaves.cpp         /src/src/synth/stk/stkcore.cpp /src/tests/stk/stk_explore.cpp $OBJS -o $B/stk_explore
    exec $B/stk_explore
fi

g++ -O2 -std=c++14 -Wall -Wextra -Wno-unused-parameter -I /src/include -iquote $W/stk/include \
    -DSTK_RAWWAVES_DIR=\"$W/stk/rawwaves/\" \
    /src/src/synth/stk/stkbase.cpp /src/src/synth/stk/stkfileread.cpp /src/src/synth/stk/stkrawwaves.cpp \
    /src/src/synth/stk/stkcore.cpp /src/tests/stk/stk_wav_test.cpp $OBJS -o $B/stk_wav_test

if [ "$1" = tuning ]; then exec $B/stk_wav_test tuning; fi
$B/stk_wav_test /out/stk_test.wav "$@"
