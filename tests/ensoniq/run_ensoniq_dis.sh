#!/bin/sh
# Diagnostika: disassembler firmwaru v kontejneru mt32pi-build.
#   docker run --rm -v mt32pi-work:/work -v "<checkout>:/src:ro" \
#     -v "D:\Sources\CPP\ACRSynth\archive\roms\ensoniq\upd:/roms:ro" mt32pi-build \
#     sh /src/tests/ensoniq/run_ensoniq_dis.sh <high> <low> <hex addr> <count>
# high/low = cesty k ROM v /roms (např. vfx_0.287_extracted/vfx230-high.bin).
set -e
X=/work/hammond/external/86Box/src
B=/tmp/ensdis
mkdir -p $B
gcc -O1 -w -iquote $X/sound/musashi -I $X/include -c $X/sound/musashi/m68kdasm.c -o $B/m68kdasm.o
gcc -O1 -w -iquote $X/sound/musashi -I $X/include -c /src/tests/ensoniq/ensoniq_dis.c -o $B/dis.o
gcc $B/m68kdasm.o $B/dis.o -o $B/dis 2>&1 | head -20 || true
$B/dis /roms/$1 /roms/$2 $3 $4
