#!/bin/sh
# Profil zátěže jádra Demoscene (gprof) v kontejneru mt32pi-build.
#   docker run --rm -v "<repozitář>:/src:ro" mt32pi-build sh /src/tests/demoscene/profile_demoscene.sh <varianta> "<preset>" <noty>
set -e
B=/tmp/demoscenebench
mkdir -p $B
D=/src/src/synth/demoscene
P="-O2 -pg -fno-omit-frame-pointer -fno-inline-functions-called-once"
for f in $D/wavesabre/*.cpp; do
    g++ $P -std=gnu++14 -w -I $D/wavesabre -c $f -o $B/ws_$(basename $f .cpp).o
done
for f in runtime/runtime runtime/random runtime/simd synth/tf4 synth/tf4fx; do
    g++ $P -std=gnu++14 -w -c $D/tunefish/$f.cpp -o $B/tf_$(basename $f).o
done
g++ $P -std=gnu++14 -I /src/include -c $D/demoscenecore.cpp -o $B/demoscenecore.o
g++ $P -std=gnu++14 -I /src/include -c /src/tests/demoscene/demoscene_bench.cpp -o $B/bench.o
g++ -pg $B/*.o -lm -o $B/bench
cd $B
./bench "$1" "$2" "$3"
gprof -b -p ./bench gmon.out | head -25
