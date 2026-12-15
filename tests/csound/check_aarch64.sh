#!/bin/sh
# Překlad enginu Csound s přepínači kernelu Pi (aarch64-none-elf, Circle Rules.mk se
# STDLIB_SUPPORT=3: newlib z circle-stdlib, -Wall -Wextra -Werror pro vlastní kód)
# v kontejneru mt32pi-build – jen kontrola překladu, kernel se nestaví (objekty do
# /work/hammond/build-csound-aarch64). Podle tests/guitar/check_aarch64.sh: přeloží
# knihovnu Csound (csound.mk, parser vygenerovaný dřív v obrazu mt32pi-win přes
# docker/fetch_csound.sh), jádro, obal a společné soubory se zapojením enginu
# a vypíše symboly, které knihovna potřebuje a newlib / Circle nemají.
#   docker run --rm -v mt32pi-work:/work -v "<kořen repozitáře>:/src:ro" mt32pi-build sh /src/tests/csound/check_aarch64.sh
set -e
EXT=/work/hammond/external
[ -f $EXT/csound-cfg/csound_prslex.c ] || { echo "run docker/fetch_csound.sh in mt32pi-win first"; exit 1; }
B=/work/hammond/build-csound-aarch64
mkdir -p $B
STDLIB=$EXT/circle-stdlib
CIRCLE=$STDLIB/libs/circle
STDDEF=$(sed -n 's/^STDDEF_INCPATH = //p' $CIRCLE/Config.mk | tr -d '"')
ARCH="-O2 -mcpu=cortex-a53 -mlittle-endian -fsigned-char -ffreestanding -U__unix__ -U__linux__ -ffunction-sections -fdata-sections \
   -DAARCH=64 -DRASPPI=3 -D__circle__=450000 -DSTDLIB_SUPPORT=3 -D__VCCOREVER__=0x04000000 -DARM_ALLOW_MULTI_CORE"
NEWLIB="-I $STDLIB/install/aarch64-none-circle/include -I $STDDEF"
# Vlastní kód: Circle před newlib (Circle má vlastní <assert.h>), jako v Rules.mk
F="$ARCH -g -std=c++14 -Wno-aligned-new -I $CIRCLE/include -I $CIRCLE/addon $NEWLIB -I $STDLIB/include \
   -I /src/include -I /work/hammond/build-munt/include"
W="-Wall -Wextra -Wno-unused-parameter -Wno-parentheses -Werror"
CSI="-isystem $EXT/csound/include -isystem $EXT/csound-cfg/include"

# Knihovna (stejná pravidla jako host test, jen překladač a přepínače Pi)
make -s -f /src/tests/csound/csound_lib.mk -j$(nproc) EXT=$EXT OBJ=$B/lib \
    CC=aarch64-none-elf-gcc CXX=aarch64-none-elf-g++ AR=aarch64-none-elf-ar XFLAGS="$ARCH $NEWLIB" \
    CXXPREFIX="-include /src/include/csoundcompat/csound_prefix.h"
aarch64-none-elf-g++ $F $W $CSI -c /src/src/synth/csound/csoundcore.cpp -o $B/csoundcore.o
aarch64-none-elf-g++ $F $W -c /src/src/synth/csoundsynth.cpp -o $B/csoundsynth.o
aarch64-none-elf-gcc $ARCH $NEWLIB -std=gnu11 -Wall -Wextra -Werror -c /src/src/synth/csound/csoundcompat.c -o $B/csoundcompat.o
aarch64-none-elf-size -t $B/lib/libcsound.a | tail -1
aarch64-none-elf-size $B/csoundcore.o $B/csoundsynth.o

# Nedefinované symboly jádra + knihovny (bez obalu) proti libc / libm / libstdc++ / Circle.
# Linker vezme z knihovny jen objekty, které jádro potřebuje (jako při linkování kernelu).
L=$STDLIB/install/aarch64-none-circle/lib
LC_ALL=C; export LC_ALL
EH=$(aarch64-none-elf-g++ -mcpu=cortex-a53 -print-file-name=libgcc_eh.a)
CPPLIB=$(aarch64-none-elf-g++ -mcpu=cortex-a53 -print-file-name=libstdc++.a)
GCCLIB=$(aarch64-none-elf-g++ -mcpu=cortex-a53 -print-libgcc-file-name)
aarch64-none-elf-ld -r -o $B/csoundall.o $B/csoundcore.o $B/csoundcompat.o --whole-archive $B/lib/libcsound.a --no-whole-archive
aarch64-none-elf-nm -g --defined-only $L/libc.a $L/libm.a $L/libcirclenewlib.a $CIRCLE/lib/libcircle.a $EH $CPPLIB $GCCLIB 2>/dev/null \
    | awk 'NF==3{print $3}' | sort -u > $B/def
aarch64-none-elf-nm -u $B/csoundall.o | awk '{print $2}' | sort -u > $B/undef
MISSING=$(comm -23 $B/undef $B/def || true)
if [ -n "$MISSING" ]; then echo "UNDEFINED:"; echo "$MISSING"; exit 1; fi

# Lokalizace jako v Kernel.mk: globální zůstanou jen csound* (kolize jmen s jinými enginy)
aarch64-none-elf-ld -r -o $B/csoundlib.o --whole-archive $B/lib/libcsound.a --no-whole-archive
aarch64-none-elf-objcopy -w --keep-global-symbol='csound*' $B/csoundlib.o $B/csoundlocal.o
OTHER=$(aarch64-none-elf-nm -g --defined-only $B/csoundlocal.o | awk 'NF==3 && $3 !~ /^csound/{print $3}')
if [ -n "$OTHER" ]; then echo "GLOBAL NON-API SYMBOLS:"; echo "$OTHER" | head; exit 1; fi
echo "localized: $(aarch64-none-elf-nm -g --defined-only $B/csoundlocal.o | wc -l) global csound* symbols"

# Společné soubory (hlavičky ostatních enginů a knihoven z /work/hammond)
H=/work/hammond
I="-I /src -I $H/external/inih -isystem $H/external/Synth_Dexed/src -isystem /src/include/dexedcompat \
   -I $H/build-fluidsynth/include -I $H/external/fluidsynth/include \
   -isystem $H/external/setBfree/src -isystem $H/external/setBfree/b_overdrive -isystem $H/external/setBfree/b_reverb \
   -isystem $H/external/setBfree/b_whirl -DMT32_PI_VERSION=\"check\""
for f in mt32pi controllermap config panel; do
    aarch64-none-elf-g++ $F $W $I -c /src/src/$f.cpp -o $B/common_$f.o
done
echo "aarch64 compile OK"
