#!/bin/sh
# Překlad enginu D-50 s přepínači kernelu Pi (aarch64-none-elf, newlib
# z circle-stdlib, -Wall -Wextra -Werror) v kontejneru mt32pi-build – jen kontrola
# překladu (objekty do /tmp), podle tests/linndrum/check_aarch64.sh. d50core.cpp
# s PicoFaceD5 jako v Kernel.mk: -std=gnu++17 a -isystem src/synth/d50/picofaced5.
#   docker run --rm -v mt32pi-work:/work:ro -v "<worktree>:/src:ro" mt32pi-build sh /src/tests/d50/check_aarch64.sh
set -e
B=/tmp/d50aarch64
mkdir -p $B
STDLIB=/work/hammond/external/circle-stdlib
CIRCLE=$STDLIB/libs/circle
STDDEF=$(sed -n 's/^STDDEF_INCPATH = //p' $CIRCLE/Config.mk | tr -d '"')
F="-O2 -g -std=c++14 -Wno-aligned-new -mcpu=cortex-a53 -mlittle-endian -fsigned-char -ffreestanding -U__unix__ -U__linux__ -ffunction-sections -fdata-sections \
   -fno-exceptions -fno-rtti -DAARCH=64 -DRASPPI=3 -D__circle__=450000 -DSTDLIB_SUPPORT=3 -D__VCCOREVER__=0x04000000 -DARM_ALLOW_MULTI_CORE \
   -I $CIRCLE/include -I $CIRCLE/addon -I $STDLIB/install/aarch64-none-circle/include -I $STDDEF -I $STDLIB/include \
   -I /src/include -I /work/hammond/build-munt/include -I /work/hammond/external/inih"
W="-Wall -Wextra -Wno-unused-parameter -Wno-parentheses -Werror"

aarch64-none-elf-g++ $F $W -std=gnu++17 -isystem /src/src/synth/d50/picofaced5 -c /src/src/synth/d50/d50core.cpp -o $B/d50core.o
aarch64-none-elf-g++ $F $W -c /src/src/synth/d50synth.cpp -o $B/d50synth.o
aarch64-none-elf-g++ $F $W -c /src/src/controllermap.cpp -o $B/controllermap.o
aarch64-none-elf-g++ $F $W -c /src/src/config.cpp -o $B/config.o
aarch64-none-elf-g++ $F $W -c /src/src/panel.cpp -o $B/panel.o
aarch64-none-elf-size -t $B/*.o
echo "aarch64 OK"
