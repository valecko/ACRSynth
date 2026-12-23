#!/bin/sh
# Build and run the Physical (Elements + Rings + Warps + Tides) host test inside
# the mt32pi-build container (native g++).
#   /src = ACRSynth source tree (read-only), /out = its out folder
# eurorack and stmlib come from the clones in /work/hammond (docker/build_hammond.sh).
# Arguments: [elements_voices] [rings_polyphony] [warps_voices] [tides_voices] (default 4 4 4 6)
# Output: /out/physical/physical_test.wav (all models) + physical_test_NN.wav per model
set -e
W=/work/hammond/external
B=/tmp/physicaltest
mkdir -p $B /out/physical

# Same layout as the kernel: "elements/...", "rings/...", "warps/...", "tides2/..." from
# eurorack, "stmlib/..." from external
SRCS="$(find $W/eurorack/elements/dsp $W/eurorack/rings/dsp $W/eurorack/warps/dsp -name '*.cc') $W/eurorack/elements/resources.cc \
      $W/eurorack/rings/resources.cc $W/eurorack/warps/resources.cc $W/eurorack/tides2/poly_slope_generator.cc \
      $W/eurorack/tides2/resources.cc $W/stmlib/dsp/units.cc $W/stmlib/utils/random.cc"

g++ -O2 -std=c++14 -w -DTEST -include /src/include/plaitscompat/plaits_prefix.h -I /src/include -iquote $W/eurorack -iquote $W \
    $SRCS /src/src/synth/physical/physicalcore.cpp /src/src/synth/physical/ringspart.cpp \
    /src/src/synth/physical/warpsvoice.cpp /src/src/synth/physical/tidesvoice.cpp \
    /src/tests/physical/physical_wav_test.cpp -o $B/physical_wav_test

$B/physical_wav_test /out/physical/physical_test.wav "$@"
