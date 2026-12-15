#!/bin/sh
# Překlad enginu Ensoniq s přepínači kernelu Pi (aarch64-none-elf, Circle Rules.mk se
# STDLIB_SUPPORT=3: -std=c++14, newlib z circle-stdlib, -Wall -Wextra -Werror pro náš
# kód) v kontejneru mt32pi-build – jen kontrola překladu, kernel se nestaví (objekty
# do /tmp). Podle tests/tg100/check_aarch64.sh: přeloží i společné soubory se
# zapojením enginu (src/mt32pi.cpp, controllermap.cpp, config.cpp, panel.cpp).
#   docker run --rm -v mt32pi-work:/work:ro -v "<kořen repozitáře>:/src:ro" mt32pi-build sh /src/tests/ensoniq/check_aarch64.sh
# 86Box (Musashi) musí být v /work/hammond/external/86Box (stáhne ho build_ensoniq_test.sh).
set -e
B=/tmp/ensoniqaarch64
mkdir -p $B
STDLIB=/work/hammond/external/circle-stdlib
CIRCLE=$STDLIB/libs/circle
STDDEF=$(sed -n 's/^STDDEF_INCPATH = //p' $CIRCLE/Config.mk | tr -d '"')
ARCH="-O2 -g -mcpu=cortex-a53 -mlittle-endian -fsigned-char -ffreestanding -U__unix__ -U__linux__ -ffunction-sections -fdata-sections \
   -DAARCH=64 -DRASPPI=3 -D__circle__=450000 -DSTDLIB_SUPPORT=3 -D__VCCOREVER__=0x04000000 -DARM_ALLOW_MULTI_CORE \
   -I $CIRCLE/include -I $CIRCLE/addon -I $STDLIB/install/aarch64-none-circle/include -I $STDDEF -I $STDLIB/include \
   -I /src/include -I /work/hammond/build-munt/include"
F="$ARCH -std=c++14 -Wno-aligned-new"
W="-Wall -Wextra -Wno-unused-parameter -Wno-parentheses -Werror"
X=/work/hammond/external/86Box/src
M="-iquote $X/sound/musashi -iquote $X/sound -I $X/include"

# Musashi (převzatý kód): -w, jako v Kernel.mk
for f in ensemu_m68kcpu ensemu_m68kops; do
    aarch64-none-elf-gcc $ARCH -std=gnu11 -w $M -c /src/src/synth/ensoniq/$f.c -o $B/$f.o
done
for f in esq_es5505 esq_es5510 esq_duart; do
    aarch64-none-elf-g++ $F $W -c /src/src/synth/ensoniq/$f.cpp -o $B/$f.o
done
aarch64-none-elf-g++ $F $W $M -iquote /src/src/synth/ensoniq -c /src/src/synth/ensoniq/ensoniqcore.cpp -o $B/ensoniqcore.o
aarch64-none-elf-g++ $F $W -c /src/src/synth/ensoniqsynth.cpp -o $B/ensoniqsynth.o
aarch64-none-elf-size -t $B/*.o | tail -1
# Musashi musí mít všechny vnější symboly přejmenované (ens_*), jinak koliduje se SoundScape
if aarch64-none-elf-nm -g --defined-only $B/ensemu_*.o | awk '{print $3}' | grep -v '^ens_' | grep .; then
    echo "unrenamed Musashi symbols"; exit 1
fi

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
