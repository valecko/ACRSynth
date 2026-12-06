#!/bin/sh
# Build and run the Open303 host test inside the mt32pi-build container (native g++).
#   /src = D:\Sources\CPP\ACRSynth (read-only), /out = D:\Sources\CPP\ACRSynth\out
# Open303 comes from the clone in /work/hammond (see docker/build_hammond.sh).
set -e
O3=/work/hammond/external/open303/Source/DSPCode
B=/tmp/open303test
mkdir -p $B

gcc -O2 -w -c $O3/fft4g.c -o $B/fft4g.o
g++ -O2 -std=c++14 -w -fno-strict-aliasing -include /src/include/open303compat/open303_prefix.h -I /src/include -iquote $O3 \
    $O3/rosic_*.cpp $O3/GlobalFunctions.cpp $B/fft4g.o \
    /src/src/synth/open303/open303core.cpp /src/tests/open303/open303_wav_test.cpp -o $B/open303_wav_test

$B/open303_wav_test /out/open303_test.wav
