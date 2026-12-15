#!/bin/sh
# Překlad enginu Home Keys s přepínači kernelu Pi (aarch64-none-elf, Circle Rules.mk se
# STDLIB_SUPPORT=3: -std=c++14, newlib z circle-stdlib, -Wall -Wextra -Werror pro náš
# kód) v kontejneru mt32pi-build – jen kontrola překladu, kernel se
# nestaví (objekty do /tmp). Podle tests/vector/check_aarch64.sh: přeloží i společné
# soubory se zapojením enginu (src/mt32pi.cpp, controllermap.cpp, config.cpp, panel.cpp).
#   docker run --rm -v mt32pi-work:/work:ro -v "<kořen repozitáře>:/src:ro" mt32pi-build sh /src/tests/homekeys/check_aarch64.sh
set -e
B=/tmp/homekeysaarch64
mkdir -p $B
STDLIB=/work/hammond/external/circle-stdlib
CIRCLE=$STDLIB/libs/circle
STDDEF=$(sed -n 's/^STDDEF_INCPATH = //p' $CIRCLE/Config.mk | tr -d '"')
F="-O2 -g -std=c++14 -Wno-aligned-new -mcpu=cortex-a53 -mlittle-endian -fsigned-char -ffreestanding -U__unix__ -U__linux__ -ffunction-sections -fdata-sections \
   -DAARCH=64 -DRASPPI=3 -D__circle__=450000 -DSTDLIB_SUPPORT=3 -D__VCCOREVER__=0x04000000 -DARM_ALLOW_MULTI_CORE \
   -I $CIRCLE/include -I $CIRCLE/addon -I $STDLIB/install/aarch64-none-circle/include -I $STDDEF -I $STDLIB/include \
   -I /src/include -I /work/hammond/build-munt/include"
W="-Wall -Wextra -Wno-unused-parameter -Wno-parentheses -Werror"

for f in h8/h8 gz70sp/gt913 gz70sp/gt913_sound gz70sp/gz70spcore gz70spsynth homekeys/homekeyscore homekeys/homekeysnames \
         homekeys/homekeysgt913 homekeys/homekeysmatrix homekeys/hd6301emu homekeys/homekeyshd6301 homekeys/gew7emu homekeys/homekeysgew7 homekeyssynth; do
    aarch64-none-elf-g++ $F $W -isystem /src/external/ymfm/src -c /src/src/synth/$f.cpp -o $B/$(basename $f).o
done
aarch64-none-elf-size -t $B/*.o | tail -1

# Společné soubory (hlavičky ostatních enginů a knihoven z /work/hammond)
H=/work/hammond
I="-I /src -I $H/external/inih -isystem $H/external/Synth_Dexed/src -isystem /src/include/dexedcompat \
   -I $H/build-fluidsynth/include -I $H/external/fluidsynth/include \
   -isystem $H/external/setBfree/src -isystem $H/external/setBfree/b_overdrive -isystem $H/external/setBfree/b_reverb \
   -isystem $H/external/setBfree/b_whirl -DMT32_PI_VERSION=\"check\""
for f in mt32pi controllermap config panel; do
    aarch64-none-elf-g++ $F $W $I -c /src/src/$f.cpp -o $B/common_$f.o
done
echo "aarch64 compile OK"
