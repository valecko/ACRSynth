#!/bin/sh
# Check setBfree core for implicit declarations / pointer truncation on aarch64
cd /work/hammond/external/setBfree
for f in src/tonegen.c src/vibrato.c src/midi.c src/program.c src/pgmParser.c src/cfgParser.c src/state.c \
         b_overdrive/overdrive.c b_reverb/reverb.c b_whirl/whirl.c b_whirl/eqcomp.c; do
    aarch64-none-elf-gcc -mcpu=cortex-a53 -std=gnu99 -fsyntax-only \
        -Wimplicit-function-declaration -Wint-conversion -Wincompatible-pointer-types \
        -DNDEBUG -DSHAREDIR='"."' -Isrc -Ib_overdrive -Ib_reverb -Ib_whirl "$f" 2>&1 \
        | grep -E "warning|error" | grep -E "implicit|int-conversion|incompatible|error" | sed "s|^|$f: |"
done
echo "--- undefined symbols needed by libsetbfree.a:"
aarch64-none-elf-nm /work/hammond/build-setbfree/libsetbfree.a | awk '$1=="U"{print $2}' | sort -u | tr '\n' ' '
echo
