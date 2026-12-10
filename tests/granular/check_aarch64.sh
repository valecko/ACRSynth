#!/bin/sh
# Překlad enginu Granular s přepínači kernelu Pi (aarch64-none-elf, Circle Rules.mk
# se STDLIB_SUPPORT=3: -std=c++14, newlib z circle-stdlib, -Wall -Wextra -Werror pro
# náš kód, -w pro Beads / stmlib, -DTEST a prefix jako Plaits v Kernel.mk) v kontejneru
# mt32pi-build – jen kontrola překladu, kernel se nestaví (objekty do /tmp).
# Podle tests/fmchips/check_aarch64.sh.
#   docker run --rm -v mt32pi-work:/work:ro -v "D:\Sources\CPP\ACRSynth:/src:ro" mt32pi-build sh /src/tests/granular/check_aarch64.sh
set -e
B=/tmp/granularaarch64
mkdir -p $B
STDLIB=/work/hammond/external/circle-stdlib
CIRCLE=$STDLIB/libs/circle
STDDEF=$(sed -n 's/^STDDEF_INCPATH = //p' $CIRCLE/Config.mk | tr -d '"')
EXT=/work/hammond/external
F="-O2 -g -std=c++14 -Wno-aligned-new -mcpu=cortex-a53 -mlittle-endian -fsigned-char -ffreestanding -U__unix__ -U__linux__ -ffunction-sections -fdata-sections \
   -DAARCH=64 -DRASPPI=3 -D__circle__=450000 -DSTDLIB_SUPPORT=3 -D__VCCOREVER__=0x04000000 -DARM_ALLOW_MULTI_CORE \
   -I $CIRCLE/include -I $CIRCLE/addon -I $STDLIB/install/aarch64-none-circle/include -I $STDDEF -I $STDLIB/include \
   -I /src/include -I /work/hammond/build-munt/include"
PL="-DTEST -iquote $EXT/eurorack -iquote $EXT -include /src/include/plaitscompat/plaits_prefix.h"
W="-Wall -Wextra -Wno-unused-parameter -Wno-parentheses -Werror"

for f in beads/dsp/trigger_generator beads/dsp/mu_law beads/resources; do
    aarch64-none-elf-g++ $F $PL -w -c $EXT/eurorack/$f.cc -o $B/$(echo $f | tr / _).o
done
aarch64-none-elf-g++ $F $W $PL -c /src/src/synth/granular/granularcore.cpp -o $B/granularcore.o
aarch64-none-elf-g++ $F $W -c /src/src/synth/granular/granularwav.cpp -o $B/granularwav.o
aarch64-none-elf-g++ $F $W -c /src/src/synth/granularsynth.cpp -o $B/granularsynth.o
aarch64-none-elf-size -t $B/*.o | tail -1
echo "aarch64 compile OK"
