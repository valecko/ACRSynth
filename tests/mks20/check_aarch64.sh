#!/bin/sh
# Překlad enginu MKS-20 s přepínači kernelu Pi (aarch64-none-elf, Circle Rules.mk se
# STDLIB_SUPPORT=3: -std=c++14, newlib z circle-stdlib, -Wall -Wextra -Werror pro náš
# kód, převzatý librdpiano / SpaceD s -w jako v Kernel.mk) v kontejneru mt32pi-build –
# jen kontrola překladu, kernel se nestaví (objekty do /tmp). Podle tests/gz70sp/check_aarch64.sh:
# přeloží i společné soubory se zapojením enginu (src/mt32pi.cpp, controllermap.cpp, config.cpp, panel.cpp).
#   docker run --rm -v mt32pi-work:/work:ro -v "<kořen repozitáře>:/src:ro" mt32pi-build sh /src/tests/mks20/check_aarch64.sh
set -e
B=/tmp/mks20aarch64
mkdir -p $B
STDLIB=/work/hammond/external/circle-stdlib
CIRCLE=$STDLIB/libs/circle
STDDEF=$(sed -n 's/^STDDEF_INCPATH = //p' $CIRCLE/Config.mk | tr -d '"')
F="-O2 -g -std=c++14 -Wno-aligned-new -mcpu=cortex-a53 -mlittle-endian -fsigned-char -ffreestanding -U__unix__ -U__linux__ -ffunction-sections -fdata-sections \
   -DAARCH=64 -DRASPPI=3 -D__circle__=450000 -DSTDLIB_SUPPORT=3 -D__VCCOREVER__=0x04000000 -DARM_ALLOW_MULTI_CORE \
   -I $CIRCLE/include -I $CIRCLE/addon -I $STDLIB/install/aarch64-none-circle/include -I $STDDEF -I $STDLIB/include \
   -I /src/include -I /work/hammond/build-munt/include"
W="-Wall -Wextra -Wno-unused-parameter -Wno-parentheses -Werror"

for f in mcu sound_chip spaced; do
    aarch64-none-elf-g++ $F -w -c /src/src/synth/mks20/$f.cpp -o $B/$f.o
done
aarch64-none-elf-g++ $F $W -Wno-missing-field-initializers -c /src/src/synth/mks20/mks20core.cpp -o $B/mks20core.o
aarch64-none-elf-g++ $F $W -c /src/src/synth/mks20synth.cpp -o $B/mks20synth.o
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
