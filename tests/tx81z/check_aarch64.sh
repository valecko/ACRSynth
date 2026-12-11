#!/bin/sh
# Překlad enginu TX81Z s přepínači kernelu Pi (aarch64-none-elf, Circle Rules.mk se
# STDLIB_SUPPORT=3: -std=c++14, newlib z circle-stdlib, -Wall -Wextra -Werror pro náš
# kód, -w pro ymfm) v kontejneru mt32pi-build – jen kontrola překladu, kernel se
# nestaví (objekty do /tmp). Podle tests/vector/check_aarch64.sh: přeloží i společné
# soubory se zapojením enginu (src/mt32pi.cpp, controllermap.cpp, config.cpp, panel.cpp).
#   docker run --rm -v mt32pi-work-tx81z:/work:ro -v "<kořen repozitáře>:/src:ro" mt32pi-build sh /src/tests/tx81z/check_aarch64.sh
set -e
B=/tmp/tx81zaarch64
mkdir -p $B
STDLIB=/work/hammond/external/circle-stdlib
CIRCLE=$STDLIB/libs/circle
STDDEF=$(sed -n 's/^STDDEF_INCPATH = //p' $CIRCLE/Config.mk | tr -d '"')
YMFM=/work/hammond/external/ymfm/src
F="-O2 -g -std=c++14 -Wno-aligned-new -mcpu=cortex-a53 -mlittle-endian -fsigned-char -ffreestanding -U__unix__ -U__linux__ -ffunction-sections -fdata-sections \
   -DAARCH=64 -DRASPPI=3 -D__circle__=450000 -DSTDLIB_SUPPORT=3 -D__VCCOREVER__=0x04000000 -DARM_ALLOW_MULTI_CORE \
   -I $CIRCLE/include -I $CIRCLE/addon -I $STDLIB/install/aarch64-none-circle/include -I $STDDEF -I $STDLIB/include \
   -I /src/include -I /work/hammond/build-munt/include -isystem $YMFM"
W="-Wall -Wextra -Wno-unused-parameter -Wno-parentheses -Werror"

aarch64-none-elf-g++ $F -w -c $YMFM/ymfm_opm.cpp -o $B/ymfm_opm.o
aarch64-none-elf-g++ $F -w -c /src/src/synth/tx81z/tx81zymfm.cpp -o $B/tx81zymfm.o
for f in tx81z/tx81zcore tx81z/tx81zvoice tx81zsynth; do
    aarch64-none-elf-g++ $F $W -c /src/src/synth/$f.cpp -o $B/$(basename $f).o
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
