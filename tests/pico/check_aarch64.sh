#!/bin/sh
# Překlad enginu Pico a změněných společných souborů s přepínači kernelu Pi
# (aarch64-none-elf, -std=c++14, newlib z circle-stdlib, -Wall -Wextra -Werror)
# v kontejneru mt32pi-build – jen kontrola překladu (objekty do /tmp), podle
# tests/m1/check_aarch64.sh. mt32pi.cpp se překládá bez -Werror (upstream varování).
#   docker run --rm -v mt32pi-work:/work:ro -v "<repozitář>:/src:ro" mt32pi-build sh /src/tests/pico/check_aarch64.sh
set -e
B=/tmp/picoaarch64
mkdir -p $B
STDLIB=/work/hammond/external/circle-stdlib
CIRCLE=$STDLIB/libs/circle
STDDEF=$(sed -n 's/^STDDEF_INCPATH = //p' $CIRCLE/Config.mk | tr -d '"')
INC=""
for d in /work/hammond/external/*/include /work/hammond/build-*/include; do INC="$INC -I $d"; done
F="-O2 -g -std=c++14 -Wno-aligned-new -mcpu=cortex-a53 -mlittle-endian -fsigned-char -ffreestanding -U__unix__ -U__linux__ -ffunction-sections -fdata-sections \
   -DAARCH=64 -DRASPPI=3 -D__circle__=450000 -DSTDLIB_SUPPORT=3 -D__VCCOREVER__=0x04000000 -DARM_ALLOW_MULTI_CORE \
   -I $CIRCLE/include -I $CIRCLE/addon -I $STDLIB/install/aarch64-none-circle/include -I $STDDEF -I $STDLIB/include \
   -I /src/include -I /work/hammond/external/inih $INC"
W="-Wall -Wextra -Wno-unused-parameter -Wno-parentheses"

for f in picosynth picoinstruments d50synth solinasynth prophetvssynth jvpicosynth refacedxsynth; do
    aarch64-none-elf-g++ $F $W -Werror -c /src/src/synth/$f.cpp -o $B/$f.o
done
# Jádro a engine Prophet VS (C++17) kontroluje tests/prophetvs/check_aarch64.sh, reface DX tests/refacedx/check_aarch64.sh
# JV-880 jako v Kernel.mk (include root PicoFaceJV, engine převzatý kód s -w)
J=/src/src/synth/jvpico/picofacejv
aarch64-none-elf-g++ $F -w -I $J -c $J/jv_engine/jv_engine.cpp -o $B/jv_engine.o
aarch64-none-elf-g++ $F $W -Werror -I $J -c /src/src/synth/jvpico/jvpicocore.cpp -o $B/jvpicocore.o
# Juno-60 jako v Kernel.mk (C++17, include root PicoFaceJ6, engine převzatý kód s -w)
U=/src/src/synth/juno60/picofacej6
for f in juno juno_fx juno_params juno_presets; do
    aarch64-none-elf-g++ $F -std=gnu++17 -w -I $U -c $U/juno/$f.cpp -o $B/$f.o
done
aarch64-none-elf-g++ $F -std=gnu++17 $W -Werror -I $U -c /src/src/synth/juno60synth.cpp -o $B/juno60synth.o
# reface CP jako v Kernel.mk (C++17, engine převzatý kód s -w, Rd I z mda-lv2 přes -idirafter)
C=/src/src/synth/refacecp/picofacecp
CI="-I $C/include -I $C/effects"
aarch64-none-elf-g++ $F -std=gnu++17 -w $CI -idirafter /work/hammond/external/mda-lv2/src -c $C/src/mdaEPiano.cpp -o $B/mdaEPiano.o
aarch64-none-elf-g++ $F -std=gnu++17 $W -Werror $CI -c /src/src/synth/refacecpsynth.cpp -o $B/refacecpsynth.o
# OB-X jako v Kernel.mk (C++17, engine PicoFaceOB převzatý kód s -w)
O=/src/src/synth/obx/picofaceob
aarch64-none-elf-g++ $F -std=gnu++17 -w -I $O/include -c $O/src/OB_Engine.cpp -o $B/OB_Engine.o
aarch64-none-elf-g++ $F -std=gnu++17 $W -Werror -I $O/include -c /src/src/synth/obxpicosynth.cpp -o $B/obxpicosynth.o
# Mellotron jako v Kernel.mk (C++17, engine PicoFaceMT s -w)
M=/src/src/synth/mellotron/picofacemt
for f in engine mello_click; do aarch64-none-elf-g++ $F -std=gnu++17 -w -I $M/include -c $M/src/$f.cpp -o $B/$f.o; done
aarch64-none-elf-g++ $F -std=gnu++17 $W -Werror -I $M/include -c /src/src/synth/mellotronsynth.cpp -o $B/mellotronsynth.o
# RD jako v Kernel.mk (C++17, engine PicoFaceRD s -w; převod ROM přes SoundChip enginu MKS-20)
RDD=/src/src/synth/rd/picofacerd
for f in rd_new_engine rd_effects; do aarch64-none-elf-g++ $F -std=gnu++17 -w -I $RDD/include -I $RDD/include/rd_engine -I $RDD/effects -c $RDD/src/$f.cpp -o $B/$f.o; done
aarch64-none-elf-g++ $F $W -Werror -c /src/src/synth/rdpicodata.cpp -o $B/rdpicodata.o
aarch64-none-elf-g++ $F -std=gnu++17 $W -Werror -isystem $RDD/include -isystem $RDD/include/rd_engine -c /src/src/synth/rdpicosynth.cpp -o $B/rdpicosynth.o
# Minimoog jako v Kernel.mk (C++17, engine PicoFaceMD s -w, MOOG_HOST_BUILD a bloky 64)
MD=/src/src/synth/minimoog/picofacemd
MDF="-std=gnu++17 -I $MD/include -DMOOG_HOST_BUILD -DSAMPLES_PER_BUFFER=64"
for f in moog moog_fx moog_params moog_presets moog_voice; do aarch64-none-elf-g++ $F $MDF -w -c $MD/src/$f.cpp -o $B/$f.o; done
aarch64-none-elf-g++ $F $MDF $W -Werror -c /src/src/synth/minimoogsynth.cpp -o $B/minimoogsynth.o
# reface YC jako v Kernel.mk (header-only PicoFaceYC přes -isystem)
Y=/src/src/synth/refaceyc/picofaceyc
aarch64-none-elf-g++ $F -std=gnu++17 $W -Werror -isystem $Y/include -isystem $Y/include/yc_engine -isystem $Y/effects -c /src/src/synth/refaceycsynth.cpp -o $B/refaceycsynth.o
# M1 jako v Kernel.mk (include root PicoFaceM1)
aarch64-none-elf-g++ $F $W -Werror -I /src/src/synth/m1/picofacem1 -c /src/src/synth/m1synth.cpp -o $B/m1synth.o
for f in controllermap panel config; do
    aarch64-none-elf-g++ $F $W -Werror -c /src/src/$f.cpp -o $B/$f.o
done
aarch64-none-elf-g++ $F $W -DMT32_PI_VERSION=\"test\" -c /src/src/mt32pi.cpp -o $B/mt32pi.o
aarch64-none-elf-size -t $B/*.o | tail -1
# Nedefinované symboly Pico (newlib): jen knihovní a ze tříd nástrojů
aarch64-none-elf-nm -u $B/picosynth.o | sort -u
echo "aarch64 OK"
