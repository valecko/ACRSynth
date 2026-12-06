#!/bin/sh
# Build and run the Plaits host test inside the mt32pi-build container (native g++).
#   /src = D:\Sources\CPP\ACRSynth (read-only), /out = D:\Sources\CPP\ACRSynth\out
# Plaits (eurorack) and stmlib come from the clones in /work/hammond (docker/build_hammond.sh).
set -e
W=/work/hammond/external
B=/tmp/plaitstest
mkdir -p $B

# Same layout as the kernel: "plaits/..." from eurorack, "stmlib/..." from external
SRCS="$(find $W/eurorack/plaits/dsp -name '*.cc') $W/eurorack/plaits/resources.cc $W/stmlib/dsp/units.cc $W/stmlib/utils/random.cc"

g++ -O2 -std=c++14 -w -DTEST -include /src/include/plaitscompat/plaits_prefix.h -I /src/include -iquote $W/eurorack -iquote $W \
    $SRCS /src/src/synth/plaits/plaitscore.cpp /src/tests/plaits/plaits_wav_test.cpp -o $B/plaits_wav_test

$B/plaits_wav_test /out/plaits_test.wav
