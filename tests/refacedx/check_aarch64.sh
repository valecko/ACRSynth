#!/bin/sh
# Překlad nástroje reface DX (Pico) s přepínači kernelu Pi (aarch64-none-elf, newlib
# z circle-stdlib, -Wall -Wextra -Werror) v kontejneru mt32pi-build – jen kontrola
# překladu (objekty do /tmp), podle tests/prophetvs/check_aarch64.sh. Jádro a tabulka
# hlasů jako v Kernel.mk (C++17, PicoFaceDX jako systémové hlavičky), obal C++14.
#   docker run --rm -v mt32pi-work:/work:ro -v "<repozitář>:/src:ro" mt32pi-build sh /src/tests/refacedx/check_aarch64.sh
set -e
B=/tmp/refacedxaarch64
mkdir -p $B
STDLIB=/work/hammond/external/circle-stdlib
CIRCLE=$STDLIB/libs/circle
STDDEF=$(sed -n 's/^STDDEF_INCPATH = //p' $CIRCLE/Config.mk | tr -d '"')
INC=""
for d in /work/hammond/external/*/include /work/hammond/build-*/include; do INC="$INC -I $d"; done
F="-O2 -g -Wno-aligned-new -mcpu=cortex-a53 -mlittle-endian -fsigned-char -ffreestanding -U__unix__ -U__linux__ -ffunction-sections -fdata-sections \
   -DAARCH=64 -DRASPPI=3 -D__circle__=450000 -DSTDLIB_SUPPORT=3 -D__VCCOREVER__=0x04000000 -DARM_ALLOW_MULTI_CORE \
   -I $CIRCLE/include -I $CIRCLE/addon -I $STDLIB/install/aarch64-none-circle/include -I $STDDEF -I $STDLIB/include \
   -I /src/include -I /work/hammond/external/inih $INC"
W="-Wall -Wextra -Wno-unused-parameter -Wno-parentheses -Werror"
P=/src/src/synth/refacedx/picofacedx

aarch64-none-elf-g++ $F -fbuiltin -std=gnu++17 -w -isystem $P -c $P/presets.cpp -o $B/presets.o
aarch64-none-elf-g++ $F -fbuiltin -std=gnu++17 $W -isystem $P -c /src/src/synth/refacedx/refacedxcore.cpp -o $B/refacedxcore.o
aarch64-none-elf-g++ $F -std=c++14 $W -c /src/src/synth/refacedxsynth.cpp -o $B/refacedxsynth.o
aarch64-none-elf-size -t $B/*.o | tail -4
# Nedefinované symboly z knihovny (newlib) – matematické funkce musí existovat
aarch64-none-elf-nm -u $B/presets.o $B/refacedxcore.o | grep -v "^ *U _Z" | sort -u
echo "aarch64 OK"
