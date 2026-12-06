#!/bin/sh
# Build and run the AMY host test inside the mt32pi-build container (native gcc/g++).
#   /src = D:\Sources\CPP\ACRSynth (read-only), /out = D:\Sources\CPP\ACRSynth\out
# AMY comes from the clone in /work/hammond (see docker/build_hammond.sh).
set -e
A=/work/hammond/external/amy/src
B=/tmp/amytest
mkdir -p $B

# Same AMY sources and defines as Kernel.mk
AMY_SRCS="algorithms amy envelope examples parse filters oscillators pcm interp_partials custom delay \
          log2_exp2 patches transfer sequencer instrument amy_midi api midi_mappings cv_trigger note_output"
AMY_DEFS="-DAMY_NO_MINIAUDIO -DAMY_HOST_MIDI -DAMY_WAVETABLE"

OBJS=""
for f in $AMY_SRCS; do
    gcc -O2 -std=gnu11 -w $AMY_DEFS -I $A -c $A/$f.c -o $B/$f.o
    OBJS="$OBJS $B/$f.o"
done
gcc -O2 -std=gnu11 -w $AMY_DEFS -I $A -I /src/include -c /src/src/synth/amy/amyglue.c -o $B/amyglue.o

g++ -O2 -std=c++14 -Wall -Wextra -I /src/include \
    /src/src/synth/amy/amycore.cpp /src/tests/amy/amy_wav_test.cpp $B/amyglue.o $OBJS -lm -lpthread -o $B/amy_wav_test

$B/amy_wav_test /out/amy_test.wav
