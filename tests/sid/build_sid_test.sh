#!/bin/sh
# Build and run the SID (reSIDfp) host test inside the mt32pi-build container.
#   /src = D:\Sources\CPP\ACRSynth (read-only), /out = D:\Sources\CPP\ACRSynth\out
# reSIDfp is compiled from the copy in src/synth/sid/residfp (no download).
set -e
B=/tmp/sidtest
mkdir -p $B
R=/src/src/synth/sid/residfp
RQ="-iquote /src/include/synth/sid/residfp -iquote /src/include/synth/sid/residfp/resample"

for f in $R/*.cpp $R/resample/SincResampler.cpp; do
    o=$B/$(basename $f .cpp).o
    [ $o -nt $f ] || g++ -O2 -std=c++14 -w $RQ -c $f -o $o
done

g++ -O2 -std=c++14 -Wall -Wextra -I /src/include $RQ -c /src/src/synth/sid/sidcore.cpp -o $B/sidcore.o
g++ -O2 -std=c++14 -Wall -Wextra -I /src/include -c /src/tests/sid/sid_wav_test.cpp -o $B/sid_wav_test.o
g++ $B/*.o -o $B/sid_wav_test

$B/sid_wav_test /out/sid_test.wav
