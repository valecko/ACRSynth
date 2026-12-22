#!/bin/sh
# Překlad nástroje Prophet VS (jádro CProphetVSCore + PicoFaceVS) s přepínači kernelu Pi
# (aarch64-none-elf, newlib z circle-stdlib, -Wall -Wextra -Werror; PicoFaceVS jako převzatý
# kód s -w, obojí -std=gnu++17) v kontejneru mt32pi-build – jen kontrola překladu (objekty do
# /tmp), podle tests/m1/check_aarch64.sh. Obal (engine Pico) dělá jiná větev, proto se zde
# nepřekládá. /src = repozitář (worktree), /work jen ke čtení.
#   docker run --rm -v mt32pi-work:/work:ro -v "<repozitář>:/src:ro" mt32pi-build sh /src/tests/prophetvs/check_aarch64.sh
set -e
B=/tmp/vsaarch64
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
P=/src/src/synth/prophetvs/picofacevs

aarch64-none-elf-g++ $F -std=gnu++17 -w -isystem $P -c $P/provs_engine.cpp -o $B/provs_engine.o
aarch64-none-elf-g++ $F -std=gnu++17 $W -isystem $P -c /src/src/synth/prophetvs/prophetvscore.cpp -o $B/prophetvscore.o
aarch64-none-elf-size -t $B/provs_engine.o $B/prophetvscore.o | tail -3
# Nedefinované symboly z knihovny (newlib) – exp2f, lroundf … musí existovat
aarch64-none-elf-nm -u $B/provs_engine.o $B/prophetvscore.o | sort -u
echo "aarch64 OK"
