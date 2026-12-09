#!/bin/sh
# Build and run the reSIDfp benchmark inside the mt32pi-build container.
#   /src = D:\Sources\CPP\ACRSynth (read-only)
set -e
B=/tmp/sidbench
mkdir -p $B
R=/src/src/synth/sid/residfp
g++ -O2 -std=c++14 -w -iquote /src/include/synth/sid/residfp -iquote /src/include/synth/sid/residfp/resample \
    $R/*.cpp $R/resample/SincResampler.cpp /src/tests/sid/sid_bench.cpp -o $B/sid_bench
$B/sid_bench
