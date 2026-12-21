#!/bin/sh
# Překlad enginu GUS (GF1 + InterWave) s přepínači kernelu Pi (aarch64-none-elf,
# -std=c++14, newlib z circle-stdlib, -Wall -Wextra -Werror; gf1.c z 86Boxu jako
# převzatý kód s -w) v kontejneru mt32pi-build – jen kontrola překladu (objekty
# do /tmp), podle tests/solina/check_aarch64.sh. /src = repozitář (worktree),
# /work jen ke čtení.
#   docker run --rm -v mt32pi-work:/work:ro -v "<repozitář>:/src:ro" mt32pi-build sh /src/tests/gus/check_aarch64.sh
set -e
B=/tmp/gusaarch64
mkdir -p $B
STDLIB=/work/hammond/external/circle-stdlib
CIRCLE=$STDLIB/libs/circle
STDDEF=$(sed -n 's/^STDDEF_INCPATH = //p' $CIRCLE/Config.mk | tr -d '"')
A="-O2 -g -mcpu=cortex-a53 -mlittle-endian -fsigned-char -ffreestanding -U__unix__ -U__linux__ -ffunction-sections -fdata-sections \
   -DAARCH=64 -DRASPPI=3 -D__circle__=450000 -DSTDLIB_SUPPORT=3 -D__VCCOREVER__=0x04000000 -DARM_ALLOW_MULTI_CORE \
   -I $CIRCLE/include -I $CIRCLE/addon -I $STDLIB/install/aarch64-none-circle/include -I $STDDEF -I $STDLIB/include \
   -I /src/include -I /work/hammond/build-munt/include -I /work/hammond/external/inih"
F="$A -std=c++14 -Wno-aligned-new"
W="-Wall -Wextra -Wno-unused-parameter -Wno-parentheses -Werror"

aarch64-none-elf-gcc $A -std=gnu11 -w -c /src/src/synth/gus/gf1/gf1.c -o $B/gf1.o
for f in gus/guscore gus/guspatch gussynth; do
    aarch64-none-elf-g++ $F $W -c /src/src/synth/$f.cpp -o $B/$(basename $f).o
done
aarch64-none-elf-g++ $F $W -c /src/src/config.cpp -o $B/config.o
aarch64-none-elf-size -t $B/*.o | tail -1
# Nedefinované symboly z knihovny (newlib) – powf, log10f … musí existovat
aarch64-none-elf-nm -u $B/gf1.o $B/guscore.o $B/guspatch.o | sort -u
echo "aarch64 OK"
