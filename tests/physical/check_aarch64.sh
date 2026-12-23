#!/bin/sh
# Překlad enginu Physical (Elements, Rings, Warps, Tides 2) s přepínači kernelu Pi
# (aarch64-none-elf, Circle Rules.mk se STDLIB_SUPPORT=3: -std=c++14, newlib z
# circle-stdlib, -Wall -Wextra -Werror pro náš kód, -w pro eurorack / stmlib, -DTEST
# a prefix jako Plaits v Kernel.mk) v kontejneru mt32pi-build – jen kontrola překladu,
# kernel se nestaví (objekty do /tmp). Podle tests/granular/check_aarch64.sh.
#   docker run --rm -v mt32pi-work:/work:ro -v "<ACRSynth>:/src:ro" mt32pi-build sh /src/tests/physical/check_aarch64.sh
set -e
B=/tmp/physicalaarch64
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
W="-Wall -Wextra -Wno-unused-parameter -Werror"

# Nové zdroje eurorack (Warps, Tides 2) jako PHYSICAL_OBJS v Kernel.mk
for f in warps/dsp/filter_bank warps/dsp/modulator warps/dsp/oscillator warps/dsp/vocoder warps/resources \
         tides2/poly_slope_generator tides2/resources; do
    aarch64-none-elf-g++ $F $PL -w -c $EXT/eurorack/$f.cc -o $B/$(echo $f | tr / _).o
done
# Jádro a obaly (PHYSICAL_CORE: + -Wno-unused-local-typedefs)
for f in physicalcore ringspart warpsvoice tidesvoice; do
    aarch64-none-elf-g++ $F $W -Wno-unused-local-typedefs $PL -c /src/src/synth/physical/$f.cpp -o $B/$f.o
done
aarch64-none-elf-g++ $F $W -c /src/src/synth/physicalsynth.cpp -o $B/physicalsynth.o
aarch64-none-elf-g++ $F $W -c /src/src/controllermap.cpp -o $B/controllermap.o
aarch64-none-elf-size -t $B/*.o | tail -1
echo "aarch64 compile OK"
