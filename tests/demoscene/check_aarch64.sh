#!/bin/sh
# Překlad enginu Demoscene s přepínači kernelu Pi (aarch64-none-elf, newlib z
# circle-stdlib) v kontejneru mt32pi-build – jen kontrola překladu (objekty do
# /tmp), podle tests/geonkick/check_aarch64.sh:
#   - převzatý kód WaveSabre a Tunefish (-w a -I wavesabre jako v Kernel.mk),
#   - jádro a obal (-std=c++14, -Wall -Wextra -Werror),
#   - společné soubory s integrací (mt32pi.cpp, panel.cpp, controllermap.cpp, config.cpp).
# Pi build se v podsession nespouští (sdílený svazek).
#   docker run --rm -v mt32pi-work:/work:ro -v "<repozitář>:/src:ro" mt32pi-build sh /src/tests/demoscene/check_aarch64.sh
set -e
B=/tmp/demosceneaarch64
mkdir -p $B
STDLIB=/work/hammond/external/circle-stdlib
CIRCLE=$STDLIB/libs/circle
STDDEF=$(sed -n 's/^STDDEF_INCPATH = //p' $CIRCLE/Config.mk | tr -d '"')
A="-O2 -g -mcpu=cortex-a53 -mlittle-endian -fsigned-char -ffreestanding -U__unix__ -U__linux__ -ffunction-sections -fdata-sections \
   -DAARCH=64 -DRASPPI=3 -D__circle__=450000 -DSTDLIB_SUPPORT=3 -D__VCCOREVER__=0x04000000 -DARM_ALLOW_MULTI_CORE \
   -I $CIRCLE/include -I $CIRCLE/addon -I $STDLIB/install/aarch64-none-circle/include -I $STDDEF -I $STDLIB/include \
   -I /src/include -I /work/hammond/build-munt/include"
F="$A -std=c++14 -Wno-aligned-new"
E=/work/hammond/external
# Hlavičky ostatních enginů, které mt32pi.cpp vkládá (cesty jako v Kernel.mk)
H="-I /work/hammond/build-fluidsynth/include -I $E/fluidsynth/include -I $E/inih \
   -isystem $E/setBfree/src -isystem $E/setBfree/b_overdrive -isystem $E/setBfree/b_reverb -isystem $E/setBfree/b_whirl \
   -isystem $E/Synth_Dexed/src -isystem /src/include/dexedcompat -isystem $E/ymfm/src"
echo '#define MT32_PI_VERSION "check"' > $B/version.h
W="-Wall -Wextra -Wno-unused-parameter -Wno-parentheses -Werror"

D=/src/src/synth/demoscene
for f in $D/wavesabre/*.cpp; do
    aarch64-none-elf-g++ $F -w -I $D/wavesabre -c $f -o $B/ws_$(basename $f .cpp).o
done
for f in runtime/runtime runtime/random runtime/simd synth/tf4 synth/tf4fx; do
    aarch64-none-elf-g++ $F -w -c $D/tunefish/$f.cpp -o $B/tf_$(basename $f).o
done
aarch64-none-elf-g++ $F $W -c $D/demoscenecore.cpp -o $B/demoscenecore.o
aarch64-none-elf-g++ $F $W -c /src/src/synth/demoscenesynth.cpp -o $B/demoscenesynth.o
for f in mt32pi panel controllermap config; do
    aarch64-none-elf-g++ $F $H -include $B/version.h $W -c /src/src/$f.cpp -o $B/host_$f.o
done
echo "WaveSabre:"; aarch64-none-elf-size -t $B/ws_*.o | tail -1
echo "Tunefish:";  aarch64-none-elf-size -t $B/tf_*.o | tail -1
echo "Jadro + obal:"; aarch64-none-elf-size -t $B/demoscenecore.o $B/demoscenesynth.o | tail -1
# Nedefinované symboly jádra + převzatého kódu (mají zůstat jen knihovní funkce libc / libm / libstdc++)
aarch64-none-elf-ld -r -o $B/demoscene_all.o $B/ws_*.o $B/tf_*.o $B/demoscenecore.o
aarch64-none-elf-nm -u $B/demoscene_all.o | tr '\n' ' '
echo
echo "aarch64 OK"
