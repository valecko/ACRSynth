#!/bin/sh
# Překlad enginu SC-88 s přepínači kernelu Pi (aarch64-none-elf, Circle Rules.mk se
# STDLIB_SUPPORT=3: -std=c++14, newlib z circle-stdlib, -Wall -Wextra -Werror pro náš
# kód) v kontejneru mt32pi-build – jen kontrola překladu, kernel se
# nestaví (objekty do /tmp). Podle tests/vector/check_aarch64.sh: přeloží i společné
# soubory se zapojením enginu (src/mt32pi.cpp, controllermap.cpp, config.cpp, panel.cpp).
#   docker run --rm -v mt32pi-work:/work:ro -v "<kořen repozitáře>:/src:ro" mt32pi-build sh /src/tests/sc88/check_aarch64.sh
set -e
B=/tmp/sc88aarch64
mkdir -p $B
STDLIB=/work/hammond/external/circle-stdlib
CIRCLE=$STDLIB/libs/circle
STDDEF=$(sed -n 's/^STDDEF_INCPATH = //p' $CIRCLE/Config.mk | tr -d '"')
F="-O2 -g -std=c++14 -Wno-aligned-new -mcpu=cortex-a53 -mlittle-endian -fsigned-char -ffreestanding -U__unix__ -U__linux__ -ffunction-sections -fdata-sections \
   -DAARCH=64 -DRASPPI=3 -D__circle__=450000 -DSTDLIB_SUPPORT=3 -D__VCCOREVER__=0x04000000 -DARM_ALLOW_MULTI_CORE \
   -I $CIRCLE/include -I $CIRCLE/addon -I $STDLIB/install/aarch64-none-circle/include -I $STDDEF -I $STDLIB/include \
   -I /src/include -I /work/hammond/build-munt/include"
W="-Wall -Wextra -Wno-unused-parameter -Wno-parentheses -Werror"

# h8500.cpp obsahuje generovaný dekodér z MAME (h8500.hxx): bez -Wsign-compare
for f in h8500/h8500 h8500/h8500periph sc88/sc88cpu sc88/roland_xp sc88/roland_lsp sc88/sc88core sc88synth; do
    X=; [ $f = h8500/h8500 ] && X=-Wno-sign-compare
    aarch64-none-elf-g++ $F $W $X -c /src/src/synth/$f.cpp -o $B/$(basename $f).o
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
