#!/bin/sh
# Měření zátěže jádra D-50 na PC (nativní g++ v kontejneru mt32pi-build).
#   docker run --rm -v "<repo>:/src:ro" mt32pi-build sh /src/tests/d50/build_d50_bench.sh
set -e
B=/tmp/d50bench
mkdir -p $B
g++ -O2 -std=gnu++17 -I /src/include -isystem /src/src/synth/d50/picofaced5 \
    /src/tests/d50/d50_bench.cpp /src/src/synth/d50/d50core.cpp -lm -o $B/d50_bench
echo "--- bez FTZ"
$B/d50_bench 0
echo "--- s FTZ/DAZ"
$B/d50_bench 1
