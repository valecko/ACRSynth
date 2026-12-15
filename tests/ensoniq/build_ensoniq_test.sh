#!/bin/sh
# Build and run the Ensoniq host test inside the mt32pi-build container (native gcc/g++,
# no Circle).
#   /src  = ACRSynth checkout (read-only), /out = output folder (WAV files)
#   /roms = folder with one subfolder per model (read-only, only read, never copied):
#           archive\roms\ensoniq\upd (vfx_0.287_extracted, vfxsd_0.282_extracted, ...)
#   docker run --rm -v mt32pi-work:/work -v "<checkout>:/src:ro" -v "<out>:/out" \
#     -v "D:\Sources\CPP\ACRSynth\archive\roms\ensoniq\upd:/roms:ro" mt32pi-build \
#     sh /src/tests/ensoniq/build_ensoniq_test.sh
# Diagnostics: TRACE=1 prints panel bytes (core built with -DENSONIQ_TRACE),
# MODELS="vfx sd1" limits the models (docker run -e TRACE=1 -e MODELS=vfx ...).
# Without /roms only the clean failures without ROM are checked (exit code 2).
# Musashi comes from 86Box in /work/hammond/external (docker/fetch_86box.sh, pinned commit).
set -e
W=/work/hammond/external
B=/tmp/ensoniqtest
mkdir -p $B $W
sh /src/docker/fetch_86box.sh $W

X=$W/86Box/src
MFLAGS="-O2 -iquote $X/sound/musashi -iquote $X/sound -I $X/include -iquote /src/src/synth/ensoniq"
# Third-party code (Musashi, softfloat): -w; MAME ports and the core with all warnings as errors
gcc $MFLAGS -w -c /src/src/synth/ensoniq/ensemu_m68kcpu.c -o $B/ensemu_m68kcpu.o
gcc $MFLAGS -w -c /src/src/synth/ensoniq/ensemu_m68kops.c -o $B/ensemu_m68kops.o
gcc $MFLAGS -w -c /src/src/synth/soundscape/sscapeemu_softfloat.c -o $B/sscapeemu_softfloat.o
for f in esq_es5505 esq_es5510 esq_duart; do
    g++ -O2 -std=c++14 -I /src/include -Wall -Wextra -Werror -c /src/src/synth/ensoniq/$f.cpp -o $B/$f.o
done
DEFS=""
[ "$TRACE" = "1" ] && DEFS="-DENSONIQ_TRACE"
g++ $MFLAGS $DEFS -std=c++14 -I /src/include -Wall -Wextra -Werror -c /src/src/synth/ensoniq/ensoniqcore.cpp -o $B/ensoniqcore.o
g++ -O2 -std=c++14 -I /src/include -Wall -Wextra -c /src/tests/ensoniq/ensoniq_test.cpp -o $B/ensoniq_test.o
g++ $B/*.o -lm -o $B/ensoniq_test

# Musashi symbols: none of the renamed copy may clash with the SoundScape copy
nm $B/ensemu_m68kcpu.o $B/ensemu_m68kops.o | awk '$2 ~ /[TDBRC]/ {print $3}' | grep -v '^ens_' | grep -E '^m68k|^m68ki|^pmmu|^m680' && { echo "unrenamed Musashi symbols"; exit 1; } || true

R=/roms
ARGS=""
[ -n "$MODELS" ] || MODELS="vfx vfxsd sd1 sd132"
for m in $MODELS; do
    case $m in
        vfx) d=$R/vfx_0.287_extracted ;;
        *) d=$R/${m}_0.282_extracted ;;
    esac
    [ -d $d ] && ARGS="$ARGS $m=$d"
done
set +e
$B/ensoniq_test /out $ARGS
RC=$?
set -e
# 2 = no ROM: only the no-ROM checks ran (they passed)
[ $RC -eq 0 ] || [ $RC -eq 2 ]
