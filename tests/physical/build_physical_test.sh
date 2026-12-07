#!/bin/sh
# Build and run the Physical (Elements + Rings) host test inside the mt32pi-build
# container (native g++).
#   /src = D:\Sources\CPP\ACRSynth (read-only), /out = D:\Sources\CPP\ACRSynth\out
# eurorack and stmlib come from the clones in /work/hammond (docker/build_hammond.sh).
# Arguments: [elements_voices] [rings_polyphony] (default 4 4)
set -e
W=/work/hammond/external
B=/tmp/physicaltest
mkdir -p $B

# Same layout as the kernel: "elements/...", "rings/..." from eurorack, "stmlib/..." from external
SRCS="$(find $W/eurorack/elements/dsp $W/eurorack/rings/dsp -name '*.cc') $W/eurorack/elements/resources.cc \
      $W/eurorack/rings/resources.cc $W/stmlib/dsp/units.cc $W/stmlib/utils/random.cc"

g++ -O2 -std=c++14 -w -DTEST -include /src/include/plaitscompat/plaits_prefix.h -I /src/include -iquote $W/eurorack -iquote $W \
    $SRCS /src/src/synth/physical/physicalcore.cpp /src/src/synth/physical/ringspart.cpp /src/tests/physical/physical_wav_test.cpp -o $B/physical_wav_test

$B/physical_wav_test /out/physical_test.wav "$@"
