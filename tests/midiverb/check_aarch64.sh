#!/bin/sh
# Překlad enginu MIDIverb s přepínači kernelu Pi (aarch64-none-elf, -std=c++14,
# newlib z circle-stdlib, -Wall -Wextra -Werror) v kontejneru mt32pi-build – jen
# kontrola překladu (objekty do /tmp), podle tests/linndrum/check_aarch64.sh.
# Navíc se přeloží společné soubory s integrací enginu (mt32pi.cpp, panel.cpp,
# controllermap.cpp) – Pi build se v podsession nespouští (sdílený svazek).
#   docker run --rm -v mt32pi-work:/work:ro -v "<repozitář>:/src:ro" mt32pi-build sh /src/tests/midiverb/check_aarch64.sh
set -e
B=/tmp/midiverbaarch64
mkdir -p $B
STDLIB=/work/hammond/external/circle-stdlib
CIRCLE=$STDLIB/libs/circle
STDDEF=$(sed -n 's/^STDDEF_INCPATH = //p' $CIRCLE/Config.mk | tr -d '"')
F="-O2 -g -std=c++14 -Wno-aligned-new -mcpu=cortex-a53 -mlittle-endian -fsigned-char -ffreestanding -U__unix__ -U__linux__ -ffunction-sections -fdata-sections \
   -DAARCH=64 -DRASPPI=3 -D__circle__=450000 -DSTDLIB_SUPPORT=3 -D__VCCOREVER__=0x04000000 -DARM_ALLOW_MULTI_CORE \
   -I $CIRCLE/include -I $CIRCLE/addon -I $STDLIB/install/aarch64-none-circle/include -I $STDDEF -I $STDLIB/include \
   -I /src/include -I /work/hammond/build-munt/include"
E=/work/hammond/external
# Hlavičky ostatních enginů, které mt32pi.cpp vkládá (cesty jako v Kernel.mk)
H="-I /work/hammond/build-fluidsynth/include -I $E/fluidsynth/include -I $E/inih \
   -isystem $E/setBfree/src -isystem $E/setBfree/b_overdrive -isystem $E/setBfree/b_reverb -isystem $E/setBfree/b_whirl \
   -isystem $E/Synth_Dexed/src -isystem /src/include/dexedcompat -isystem $E/ymfm/src"
echo '#define MT32_PI_VERSION "check"' > $B/version.h
W="-Wall -Wextra -Wno-unused-parameter -Wno-parentheses -Werror"

for f in midiverb/midiverbdsp midiverb/midiverbcore midiverbsynth; do
    aarch64-none-elf-g++ $F $W -c /src/src/synth/$f.cpp -o $B/$(basename $f).o
done
for f in mt32pi panel controllermap; do
    aarch64-none-elf-g++ $F $H -include $B/version.h $W -c /src/src/$f.cpp -o $B/host_$f.o
done
aarch64-none-elf-size -t $B/*.o | tail -1
echo "aarch64 OK"
