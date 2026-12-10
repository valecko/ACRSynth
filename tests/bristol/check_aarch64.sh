#!/bin/sh
# Překlad enginu Bristol s přepínači kernelu Pi (aarch64-none-elf, Circle Rules.mk se
# STDLIB_SUPPORT=3: C -std=gnu99 -ffreestanding -nostdinc + newlib, C++ -std=c++14,
# -Wall -Wextra -Werror) v kontejneru mt32pi-build – jen kontrola překladu, kernel se
# nestaví (objekty do /tmp). Podle tests/vector/check_aarch64.sh: přeloží i společné
# soubory se zapojením enginu (src/mt32pi.cpp, controllermap.cpp, config.cpp).
#   docker run --rm -v mt32pi-work:/work:ro -v "D:\Sources\CPP\ACRSynth:/src:ro" mt32pi-build sh /src/tests/bristol/check_aarch64.sh
set -e
B=/tmp/bristolaarch64
mkdir -p $B
STDLIB=/work/hammond/external/circle-stdlib
CIRCLE=$STDLIB/libs/circle
STDDEF=$(sed -n 's/^STDDEF_INCPATH = //p' $CIRCLE/Config.mk | tr -d '"')
NEWLIB=$STDLIB/install/aarch64-none-circle/include
ARCH="-O2 -g -mcpu=cortex-a53 -mlittle-endian -fsigned-char -ffreestanding -U__unix__ -U__linux__ -ffunction-sections -fdata-sections \
   -DAARCH=64 -DRASPPI=3 -D__circle__=450000 -DSTDLIB_SUPPORT=3 -D__VCCOREVER__=0x04000000 -DARM_ALLOW_MULTI_CORE"
CF="$ARCH -nostdinc -I $NEWLIB -I $STDDEF -I $CIRCLE/include -I /src/include -std=gnu99"
F="$ARCH -std=c++14 -Wno-aligned-new -I $CIRCLE/include -I $CIRCLE/addon -I $NEWLIB -I $STDDEF -I $STDLIB/include \
   -I /src/include -I /work/hammond/build-munt/include"
W="-Wall -Wextra -Wno-unused-parameter -Wno-parentheses -Werror"

# Převzatý kód Bristolu: bez varování, -fcommon (jako Kernel.mk)
for f in /src/src/synth/bristol/upstream/*.c; do
    aarch64-none-elf-gcc $CF -w -fcommon -c $f -o $B/u_$(basename $f .c).o
done
# Vlastní C (host, GUI, paměti) s varováními kernelu
for f in bristolhost bristolgui bristolmemories; do
    aarch64-none-elf-gcc $CF -Wall $W -c /src/src/synth/bristol/$f.c -o $B/$f.o
done
for f in bristol/bristolcore bristolsynth; do
    aarch64-none-elf-g++ $F $W -c /src/src/synth/$f.cpp -o $B/$(basename $f).o
done
aarch64-none-elf-size -t $B/*.o | tail -1

# Nedefinované symboly převzatého kódu, které nedodá host ani newlib (kontrola náhrad)
aarch64-none-elf-ld -r -o $B/bristol_all.o $B/u_*.o $B/bristolhost.o $B/bristolgui.o $B/bristolmemories.o
echo "undefined (expected libc/libm only):"
aarch64-none-elf-nm -u $B/bristol_all.o | awk '{print $2}' | tr '\n' ' '
echo

# Společné soubory (hlavičky ostatních enginů a knihoven z /work/hammond)
H=/work/hammond
I="-I /src -I $H/external/inih -isystem $H/external/Synth_Dexed/src -isystem /src/include/dexedcompat \
   -isystem $H/external/ymfm/src -I $H/build-fluidsynth/include -I $H/external/fluidsynth/include \
   -isystem $H/external/setBfree/src -isystem $H/external/setBfree/b_overdrive -isystem $H/external/setBfree/b_reverb \
   -isystem $H/external/setBfree/b_whirl -DMT32_PI_VERSION=\"check\""
for f in mt32pi controllermap config; do
    aarch64-none-elf-g++ $F $W $I -c /src/src/$f.cpp -o $B/common_$f.o
done
echo "aarch64 compile OK"
