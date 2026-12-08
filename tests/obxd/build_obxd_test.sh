#!/bin/sh
# Build and run the OB-Xd host tests inside the mt32pi-build container.
#   /src = D:\Sources\CPP\ACRSynth (read-only), /out = D:\Sources\CPP\ACRSynth\out,
#   /work = Docker volume mt32pi-work (OB-Xd clone from docker/build_hammond.sh)
# Usage: docker run --rm -v mt32pi-work:/work -v "D:\Sources\CPP\ACRSynth:/src:ro"
#        -v "D:\Sources\CPP\ACRSynth\out:/out" mt32pi-build sh /src/tests/obxd/build_obxd_test.sh
set -e
OBXD=/work/hammond/external/obxd
B=/tmp/obxdtest
mkdir -p $B

# The OB-Xd engine headers only via -isystem (no warnings, generic names), as in Kernel.mk
FLAGS="-O2 -std=c++14 -Wall -Wextra -Wno-unused-parameter -I /src/include -isystem $OBXD/Source/Engine"
CORE="/src/src/synth/obxd/obxdcore.cpp /src/src/synth/obxd/obxdprograms.cpp"

# 1. Fast math (obxd_fastmath.h) against libm: same output within -40 dB
g++ $FLAGS -DOBXD_EXACT_MATH $CORE /src/tests/obxd/obxd_compare.cpp -o $B/obxd_compare_exact
g++ $FLAGS $CORE /src/tests/obxd/obxd_compare.cpp -o $B/obxd_compare
$B/obxd_compare_exact render $B/exact.raw
$B/obxd_compare render $B/fast.raw
$B/obxd_compare compare $B/exact.raw $B/fast.raw

# 2. Programs, tuning, velocity, sustain, pitch bend, voice stealing, render time
g++ $FLAGS $CORE /src/tests/obxd/obxd_wav_test.cpp -o $B/obxd_wav_test
$B/obxd_wav_test /out/obxd_test.wav
