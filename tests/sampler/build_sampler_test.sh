#!/bin/sh
# Build and run the Sampler host test inside the mt32pi-build container (native g++, no Circle).
#   /src  = worktree / repository (read-only), /out = its out folder
#   /real = optional folder with real sampler images (read-only, only read, never copied)
#   docker run --rm -v mt32pi-work-sampler:/work -v "<repo>:/src:ro" -v "<repo>\out:/out" \
#     [-v "<repo>\out\win\sampler:/real:ro"] mt32pi-build sh /src/tests/sampler/build_sampler_test.sh
# The synthetic test images are written to /work/samplertest and copied to /out/win/sampler
# (for the Windows selftest; they contain only generated waveforms).
set -e
B=/tmp/samplertest
W=/work/samplertest
mkdir -p $B $W /out/win/sampler
FLAGS="-O2 -std=c++14 -I /src/include -Wall -Wextra -Werror"
for f in samplercore samplerlibrary samplerakai sampleremu; do
    g++ $FLAGS -c /src/src/synth/sampler/$f.cpp -o $B/$f.o
done
g++ $FLAGS -c /src/tests/sampler/sampler_images.cpp -o $B/sampler_images.o
g++ $FLAGS -I /src/tests/sampler -c /src/tests/sampler/sampler_test.cpp -o $B/sampler_test.o
g++ $B/*.o -lm -o $B/sampler_test

# Real images: only the files that are not our synthetic ones
REAL=""
if [ -d /real ]; then
    mkdir -p /tmp/real
    for f in /real/*; do
        case "$(basename "$f")" in akai_test.iso|emu_test.iso|eos_test.e4b) ;; *) [ -f "$f" ] && ln -sf "$f" /tmp/real/ ;; esac
    done
    [ -n "$(ls /tmp/real)" ] && REAL=/tmp/real
fi
$B/sampler_test $W /out $REAL
cp $W/akai_test.iso $W/emu_test.iso $W/eos_test.e4b /out/win/sampler/
