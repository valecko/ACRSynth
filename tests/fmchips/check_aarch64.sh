#!/bin/sh
# Překlad enginu FM Chips s přepínači kernelu Pi (aarch64-none-elf, Circle Rules.mk
# se STDLIB_SUPPORT=3: -std=c++14, newlib z circle-stdlib, -Wall -Wextra -Werror pro
# náš kód, -w pro ymfm) v kontejneru mt32pi-build – jen kontrola překladu, kernel
# se nestaví (objekty do /tmp). Podle tests/sid/check_aarch64.sh.
#   docker run --rm -v mt32pi-work:/work:ro -v "D:\Sources\CPP\ACRSynth:/src:ro" mt32pi-build sh /src/tests/fmchips/check_aarch64.sh
set -e
B=/tmp/fmchipsaarch64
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

for f in ymfm_opn ymfm_ssg; do
    aarch64-none-elf-g++ $F -w -c $YMFM/$f.cpp -o $B/$f.o
done
for f in /src/src/synth/fmchips/*.cpp; do
    aarch64-none-elf-g++ $F $W -c $f -o $B/$(basename $f .cpp).o
done
aarch64-none-elf-g++ $F $W -c /src/src/synth/fmchipssynth.cpp -o $B/fmchipssynth.o
aarch64-none-elf-size -t $B/*.o | tail -1
echo "aarch64 compile OK"
