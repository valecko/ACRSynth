#!/bin/sh
# Build and run the Aeolus host test inside the mt32pi-build container (native g++).
#   /src = D:\Sources\CPP\ACRSynth (read-only), /out = D:\Sources\CPP\ACRSynth\out
# Aeolus and its stops come from /work/hammond/external/aeolus (docker/build_hammond.sh
# downloads them; downloaded here too if missing, same versions and checksums).
# Arguments: [temperament 0..10] | levels (peaks of all registrations, for the level table)
#            | compare (original Aeolus rankwave.cc against src/synth/aeolus/aeolusrankwave.cpp:
#              init time and largest difference of the output)
set -e
W=/work/hammond/external
A=$W/aeolus
B=/tmp/aeolustest
mkdir -p $B

if [ ! -f $A/stops/flute8.ae0 ]; then
    mkdir -p $A/stops
    wget -q -O /tmp/aeolus.tar.bz2 https://kokkinizita.linuxaudio.org/linuxaudio/downloads/aeolus-0.10.4.tar.bz2
    wget -q -O /tmp/stops.tar.bz2 https://kokkinizita.linuxaudio.org/linuxaudio/downloads/stops-0.4.0.tar.bz2
    echo "27dc6b77f3782ebbc6822f3d623e286f864f50011c86b5c9250f98549dbd4219  /tmp/aeolus.tar.bz2" | sha256sum -c -
    echo "0e79a0b8e006cb0f67bfcf1e9097db0b4e10c1bb30e6d5c401a29e882411fcb0  /tmp/stops.tar.bz2" | sha256sum -c -
    tar xjf /tmp/aeolus.tar.bz2 -C $A --strip-components=1
    tar xjf /tmp/stops.tar.bz2 -C $A/stops --strip-components=1
fi

# Same Aeolus source list as Kernel.mk (AEOLUS_SRCS), without warnings (third-party code);
# rankwave.cc is replaced by src/synth/aeolus/aeolusrankwave.cpp
AEOLUS_SRCS="addsynth asection division exp2ap reverb rngen scales"
AFLAGS="-O2 -std=c++14 -w -I /src/include/aeoluscompat -include /src/include/aeoluscompat/aeolus_prefix.h -iquote $A/source"
mkdir -p $B/obj
OBJS=""
for s in $AEOLUS_SRCS; do
    [ $B/obj/$s.o -nt $A/source/$s.cc ] || g++ $AFLAGS -c $A/source/$s.cc -o $B/obj/$s.o
    OBJS="$OBJS $B/obj/$s.o"
done
g++ $AFLAGS -c /src/src/synth/aeolus/aeolusrankwave.cpp -o $B/obj/aeolusrankwave.o

TFLAGS="-O2 -std=c++14 -Wall -Wextra -Wno-unused-parameter -I /src/include -I /src/include/aeoluscompat -iquote $A/source"
TSRCS="/src/src/synth/aeolus/aeoluscore.cpp /src/src/synth/aeolus/aeolusstops.cpp /src/tests/aeolus/aeolus_wav_test.cpp"
g++ $TFLAGS -DAEOLUS_STOPS_DIR=\"$A/stops/\" $TSRCS $OBJS $B/obj/aeolusrankwave.o -o $B/aeolus_wav_test

if [ "$1" = compare ]; then
    g++ $AFLAGS -c $A/source/rankwave.cc -o $B/obj/rankwave.o
    g++ $TFLAGS -DAEOLUS_STOPS_DIR=\"$A/stops/\" $TSRCS $OBJS $B/obj/rankwave.o -o $B/aeolus_wav_test_orig
    echo "original rankwave.cc:"; $B/aeolus_wav_test_orig dump $B/orig.raw
    echo "aeolusrankwave.cpp:";   $B/aeolus_wav_test dump $B/table.raw
    exec $B/aeolus_wav_test diff $B/orig.raw $B/table.raw
fi
if [ "$1" = levels ]; then exec $B/aeolus_wav_test levels; fi
$B/aeolus_wav_test /out/aeolus_test.wav "$@"
