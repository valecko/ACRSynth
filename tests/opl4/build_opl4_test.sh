#!/bin/sh
# Build and run the OPL4 host test inside the mt32pi-build container (native g++, no Circle).
#   /src  = D:\Sources\CPP\ACRSynth (read-only), /out = D:\Sources\CPP\ACRSynth\out
#   /roms = D:\Sources\CPP\ACRSynth\out\win\opl4 (read-only: yrw801.rom – only read, never copied)
#   docker run --rm -v mt32pi-work:/work -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\out:/out" \
#     -v "D:\Sources\CPP\ACRSynth\out\win\opl4:/roms:ro" mt32pi-build sh /src/tests/opl4/build_opl4_test.sh
# Without the ROM only the synthetic-ROM checks run (exit code 2).
# 86Box comes from /work/hammond/external (docker/fetch_86box.sh, pinned commit), ymfm
# from /work/hammond/external/ymfm (docker/build_hammond.sh).
set -e
W=/work/hammond/external
B=/tmp/opl4test
mkdir -p $B $W
sh /src/docker/fetch_86box.sh $W

X=$W/86Box/src
FLAGS="-O2 -iquote $X/sound -I $X/include -isystem $W/ymfm/src"
# Third-party code (86Box tables, ymfm): -w; the ACRSynth core with all warnings as errors
gcc $FLAGS -w -c /src/src/synth/opl4/opl4emu_yrw801.c -o $B/opl4emu_yrw801.o
for f in ymfm_opl ymfm_pcm ymfm_adpcm; do
    g++ -O2 -std=c++14 -w -c $W/ymfm/src/$f.cpp -o $B/$f.o
done
g++ $FLAGS -std=c++14 -I /src/include -Wall -Wextra -Werror -c /src/src/synth/opl4/opl4core.cpp -o $B/opl4core.o
g++ $FLAGS -std=c++14 -I /src/include -Wall -Wextra -c /src/tests/opl4/opl4_wav_test.cpp -o $B/opl4_wav_test.o
g++ $B/*.o -lm -o $B/opl4_wav_test

R=/roms
[ -d $R ] || R=/nonexistent
set +e
$B/opl4_wav_test $R /out
RC=$?
set -e
# 2 = no ROM: only the synthetic checks ran (they passed)
[ $RC -eq 0 ] || [ $RC -eq 2 ]
