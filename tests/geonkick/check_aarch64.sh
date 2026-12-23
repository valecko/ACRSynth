#!/bin/sh
# Překlad enginu Geonkick s přepínači kernelu Pi (aarch64-none-elf, newlib z
# circle-stdlib) v kontejneru mt32pi-build – jen kontrola překladu (objekty do
# /tmp), podle tests/prophet5/check_aarch64.sh:
#   - DSP Geonkicku (C, -std=gnu99 jako Circle Rules.mk, -w jako v Kernel.mk),
#   - vlastní C pomocník, jádro a obal (-std=c++14, -Wall -Wextra -Werror),
#   - společné soubory s integrací (mt32pi.cpp, panel.cpp, controllermap.cpp, config.cpp).
# Pi build se v podsession nespouští (sdílený svazek).
#   docker run --rm -v mt32pi-work:/work:ro -v "<repozitář>:/src:ro" mt32pi-build sh /src/tests/geonkick/check_aarch64.sh
set -e
B=/tmp/geonkickaarch64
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

D=/src/src/synth/geonkick
for f in envelope oscillator filter distortion gkick_buffer; do
    aarch64-none-elf-gcc $A -std=gnu99 -w -c $D/dsp/$f.c -o $B/$f.o
done
aarch64-none-elf-gcc $A -std=gnu99 $W -c $D/gkick_acrsynth.c -o $B/gkick_acrsynth.o
aarch64-none-elf-g++ $F $W -c $D/geonkickcore.cpp -o $B/geonkickcore.o
aarch64-none-elf-g++ $F $W -c /src/src/synth/geonkicksynth.cpp -o $B/geonkicksynth.o
for f in mt32pi panel controllermap config; do
    aarch64-none-elf-g++ $F $H -include $B/version.h $W -c /src/src/$f.cpp -o $B/host_$f.o
done
aarch64-none-elf-size -t $B/envelope.o $B/oscillator.o $B/filter.o $B/distortion.o $B/gkick_buffer.o \
    $B/gkick_acrsynth.o $B/geonkickcore.o $B/geonkicksynth.o | tail -1
# Nedefinované symboly jádra + DSP (mají zůstat jen knihovní funkce libc / libm / libstdc++)
aarch64-none-elf-ld -r -o $B/geonkick_all.o $B/envelope.o $B/oscillator.o $B/filter.o $B/distortion.o \
    $B/gkick_buffer.o $B/gkick_acrsynth.o $B/geonkickcore.o
aarch64-none-elf-nm -u $B/geonkick_all.o | tr '\n' ' '
echo
echo "aarch64 OK"
