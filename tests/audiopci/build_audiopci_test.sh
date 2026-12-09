#!/bin/sh
# Build and run the AudioPCI host test inside the mt32pi-build container (native g++, no Circle).
#   /src  = D:\Sources\CPP\ACRSynth (read-only), /out = D:\Sources\CPP\ACRSynth\out
#   /roms = D:\Sources\CPP\ACRSynth\out\win\audiopci (read-only: eapci*.ecw – only read, never copied)
#   docker run --rm -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\out:/out" \
#     -v "D:\Sources\CPP\ACRSynth\out\win\audiopci:/roms:ro" mt32pi-build sh /src/tests/audiopci/build_audiopci_test.sh
# Without the banks only the synthetic-bank checks run (exit code 2).
set -e
B=/tmp/audiopcitest
mkdir -p $B
FLAGS="-O2 -std=c++14 -I /src/include -Wall -Wextra -Werror"
for f in ecwbank audiopcicore; do
    g++ $FLAGS -c /src/src/synth/audiopci/$f.cpp -o $B/$f.o
done
g++ $FLAGS -c /src/tests/audiopci/audiopci_test.cpp -o $B/audiopci_test.o
g++ $B/*.o -lm -o $B/audiopci_test

R=/roms
[ -d $R ] || R=-
set +e
$B/audiopci_test $R /out
RC=$?
set -e
# 2 = no banks: only the synthetic checks ran (they passed)
[ $RC -eq 0 ] || [ $RC -eq 2 ]
