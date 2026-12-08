#!/bin/sh
# Render time and instruction count of the OB-Xd engine, fast math vs libm,
# inside the mt32pi-build container (see TESTS_OBXD.md).
# Usage: docker run --rm -v mt32pi-work:/work -v "D:\Sources\CPP\ACRSynth:/src:ro"
#        mt32pi-build sh /src/tests/obxd/bench_obxd.sh [profile]
# "profile" also counts instructions with callgrind (installs valgrind into the
# throw-away container, needs network) and prints the top functions.
set -e
OBXD=/work/hammond/external/obxd
B=/tmp/obxdbench
mkdir -p $B
FLAGS="-O2 -g -std=c++14 -w -I /src/include -isystem $OBXD/Source/Engine"
CORE="/src/src/synth/obxd/obxdcore.cpp /src/src/synth/obxd/obxdprograms.cpp /src/tests/obxd/obxd_bench.cpp"

g++ $FLAGS $CORE -o $B/fast
g++ $FLAGS -DOBXD_EXACT_MATH $CORE -o $B/exact
echo "== fast math"; $B/fast
echo "== libm (OBXD_EXACT_MATH)"; $B/exact

if [ "$1" = "profile" ]; then
    apt-get -qq update > /dev/null 2>&1 && apt-get -qq install -y valgrind > /dev/null 2>&1
    for v in fast exact; do
        valgrind --tool=callgrind --callgrind-out-file=$B/cg.$v $B/$v profile > /dev/null 2>&1
        echo "== callgrind $v (6 voices, 1 s)"
        callgrind_annotate --inclusive=no $B/cg.$v 2> /dev/null | grep -E "PROGRAM TOTALS|Engine/|obxdcompat" | head -12
    done
fi
