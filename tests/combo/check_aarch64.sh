#!/bin/sh
# Překlad enginu Combo s přepínači kernelu Pi (aarch64-none-elf, Circle Rules.mk se
# STDLIB_SUPPORT=3: -std=c++14, newlib z circle-stdlib, -Wall -Wextra -Werror)
# v kontejneru mt32pi-build – jen kontrola překladu, kernel se nestaví (objekty do /tmp).
# Podle tests/xg/check_aarch64.sh: přeloží i společné soubory se zapojením enginu
# (src/mt32pi.cpp, controllermap.cpp, config.cpp, panel.cpp) a ověří, že jádro
# nepotřebuje symboly, které newlib / Circle nemají.
#   docker run --rm -v mt32pi-work:/work:ro -v "<kořen repozitáře>:/src:ro" mt32pi-build sh /src/tests/combo/check_aarch64.sh
set -e
B=/tmp/comboaarch64
mkdir -p $B
STDLIB=/work/hammond/external/circle-stdlib
CIRCLE=$STDLIB/libs/circle
STDDEF=$(sed -n 's/^STDDEF_INCPATH = //p' $CIRCLE/Config.mk | tr -d '"')
F="-O2 -g -std=c++14 -Wno-aligned-new -mcpu=cortex-a53 -mlittle-endian -fsigned-char -ffreestanding -U__unix__ -U__linux__ -ffunction-sections -fdata-sections \
   -DAARCH=64 -DRASPPI=3 -D__circle__=450000 -DSTDLIB_SUPPORT=3 -D__VCCOREVER__=0x04000000 -DARM_ALLOW_MULTI_CORE \
   -I $CIRCLE/include -I $CIRCLE/addon -I $STDLIB/install/aarch64-none-circle/include -I $STDDEF -I $STDLIB/include \
   -I /src/include -I /work/hammond/build-munt/include"
W="-Wall -Wextra -Wno-unused-parameter -Wno-parentheses -Werror"

for f in combo/combofilter combo/combomodels combo/combocore combosynth; do
    aarch64-none-elf-g++ $F $W -c /src/src/synth/$f.cpp -o $B/$(basename $f).o
done
aarch64-none-elf-size $B/combo*.o

# Nedefinované symboly jádra (bez obalu) proti libc / libm / libstdc++ / Circle
aarch64-none-elf-ld -r $B/combofilter.o $B/combomodels.o $B/combocore.o -o $B/comboall.o
L=$STDLIB/install/aarch64-none-circle/lib
LC_ALL=C; export LC_ALL
# Kernel s STDLIB_SUPPORT=3 linkuje i libstdc++ a libgcc_eh (výjimky), memcpy apod. dává Circle
EH=$(aarch64-none-elf-g++ -mcpu=cortex-a53 -print-file-name=libgcc_eh.a)
CPPLIB=$(aarch64-none-elf-g++ -mcpu=cortex-a53 -print-file-name=libstdc++.a)
GCCLIB=$(aarch64-none-elf-g++ -mcpu=cortex-a53 -print-libgcc-file-name)
aarch64-none-elf-nm -g --defined-only $L/libc.a $L/libm.a $L/libcirclenewlib.a $CIRCLE/lib/libcircle.a $EH $CPPLIB $GCCLIB 2>/dev/null \
    | awk 'NF==3{print $3}' | sort -u > $B/def
aarch64-none-elf-nm -u $B/comboall.o | awk '{print $2}' | sort -u > $B/undef
MISSING=$(comm -23 $B/undef $B/def || true)
if [ -n "$MISSING" ]; then echo "UNDEFINED: $MISSING"; exit 1; fi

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
