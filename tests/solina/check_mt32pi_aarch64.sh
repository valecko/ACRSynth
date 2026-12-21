#!/bin/sh
# Kontrola překladu src/mt32pi.cpp (všechny enginy včetně Soliny) pro aarch64 – jen
# překlad do /tmp, bez linkování; include cesty z pracovního svazku mt32pi-work.
#   docker run --rm -v mt32pi-work:/work:ro -v "<repozitář>:/src:ro" mt32pi-build sh /src/tests/solina/check_mt32pi_aarch64.sh
set -e
STDLIB=/work/hammond/external/circle-stdlib; CIRCLE=$STDLIB/libs/circle
STDDEF=$(sed -n 's/^STDDEF_INCPATH = //p' $CIRCLE/Config.mk | tr -d '"')
INC=""
for d in /work/hammond/external/*/include /work/hammond/build-*/include; do INC="$INC -I $d"; done
aarch64-none-elf-g++ -O2 -std=c++14 -Wno-aligned-new -mcpu=cortex-a53 -fsigned-char -ffreestanding -U__unix__ -U__linux__ -DAARCH=64 -DRASPPI=3 -D__circle__=450000 -DSTDLIB_SUPPORT=3 -D__VCCOREVER__=0x04000000 -DARM_ALLOW_MULTI_CORE -I $CIRCLE/include -I $CIRCLE/addon -I $STDLIB/install/aarch64-none-circle/include -I $STDDEF -I $STDLIB/include -I /src/include -I /work/hammond/external/inih $INC -Wall -Wextra -Wno-unused-parameter -Wno-parentheses -DMT32_PI_VERSION=\"test\" -c /src/src/mt32pi.cpp -o /tmp/mt32pi.o 2>&1 | head -20
echo done
