#!/bin/sh
# Překlad enginu M1 s přepínači kernelu Pi (aarch64-none-elf, -std=c++14, newlib
# z circle-stdlib, -Wall -Wextra -Werror; engine PicoFaceM1 jako převzatý kód s -w)
# v kontejneru mt32pi-build – jen kontrola překladu (objekty do /tmp), podle
# tests/linndrum/check_aarch64.sh. /src = repozitář (worktree), /work jen ke čtení.
#   docker run --rm -v mt32pi-work:/work:ro -v "<repozitář>:/src:ro" mt32pi-build sh /src/tests/m1/check_aarch64.sh
set -e
B=/tmp/m1aarch64
mkdir -p $B
STDLIB=/work/hammond/external/circle-stdlib
CIRCLE=$STDLIB/libs/circle
STDDEF=$(sed -n 's/^STDDEF_INCPATH = //p' $CIRCLE/Config.mk | tr -d '"')
F="-O2 -g -std=c++14 -Wno-aligned-new -mcpu=cortex-a53 -mlittle-endian -fsigned-char -ffreestanding -U__unix__ -U__linux__ -ffunction-sections -fdata-sections \
   -DAARCH=64 -DRASPPI=3 -D__circle__=450000 -DSTDLIB_SUPPORT=3 -D__VCCOREVER__=0x04000000 -DARM_ALLOW_MULTI_CORE \
   -I $CIRCLE/include -I $CIRCLE/addon -I $STDLIB/install/aarch64-none-circle/include -I $STDDEF -I $STDLIB/include \
   -I /src/include -I /work/hammond/build-munt/include -I /work/hammond/external/inih -I /src/src/synth/m1/picofacem1"
W="-Wall -Wextra -Wno-unused-parameter -Wno-parentheses -Werror"

for f in m1_engine m1_fx; do
    aarch64-none-elf-g++ $F -w -c /src/src/synth/m1/picofacem1/m1_engine/$f.cpp -o $B/$f.o
done
for f in m1/m1rom m1/m1core m1synth; do
    aarch64-none-elf-g++ $F $W -c /src/src/synth/$f.cpp -o $B/$(basename $f).o
done
aarch64-none-elf-g++ $F $W -c /src/src/controllermap.cpp -o $B/controllermap.o
aarch64-none-elf-g++ $F $W -c /src/src/panel.cpp -o $B/panel.o
aarch64-none-elf-g++ $F $W -c /src/src/config.cpp -o $B/config.o
aarch64-none-elf-size -t $B/*.o | tail -1
# Nedefinované symboly z knihovny (newlib) – exp2f, lrintf … musí existovat
aarch64-none-elf-nm -u $B/m1_engine.o $B/m1_fx.o $B/m1core.o | sort -u
echo "aarch64 OK"
