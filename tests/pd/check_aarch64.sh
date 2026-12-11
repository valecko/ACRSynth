#!/bin/sh
# Překlad enginu Pd s přepínači kernelu Pi (aarch64-none-elf, Circle Rules.mk se
# STDLIB_SUPPORT=3, newlib z circle-stdlib) v kontejneru mt32pi-build – jen kontrola
# překladu, kernel se nestaví (objekty do /tmp). Podle tests/tg100/check_aarch64.sh:
#  - libpd (seznam z libpd.mk) jako v Kernel.mk: include/pdcompat před newlib, -w;
#  - pdcompat.c, pdcore.cpp, pdsynth.cpp s -Wall -Wextra -Werror;
#  - společné soubory se zapojením enginu (mt32pi, controllermap, config, panel);
#  - nedefinované symboly Pd + pdcompat proti libc / libm / libcirclenewlib: smí
#    zbýt jen funkce, které dodává Circle (malloc, memcpy, ...).
#   docker run --rm -v mt32pi-work:/work -v "<kořen repozitáře>:/src:ro" mt32pi-build sh /src/tests/pd/check_aarch64.sh
set -e
EXT=/work/hammond/external
sh /src/docker/fetch_libpd.sh $EXT
P=$EXT/libpd
B=/tmp/pdaarch64
mkdir -p $B/pd
STDLIB=$EXT/circle-stdlib
CIRCLE=$STDLIB/libs/circle
STDDEF=$(sed -n 's/^STDDEF_INCPATH = //p' $CIRCLE/Config.mk | tr -d '"')
ARCH="-O2 -g -mcpu=cortex-a53 -mlittle-endian -fsigned-char -ffreestanding -U__unix__ -U__linux__ -ffunction-sections -fdata-sections \
   -DAARCH=64 -DRASPPI=3 -D__circle__=450000 -DSTDLIB_SUPPORT=3 -D__VCCOREVER__=0x04000000 -DARM_ALLOW_MULTI_CORE"
NEWLIB="-I $STDLIB/install/aarch64-none-circle/include -I $STDDEF -I $STDLIB/include"
DEFS=$(sed -n 's/^LIBPD_DEFS\t*= *//p' /src/libpd.mk)
PDI="-I $P/pure-data/src -I $P/libpd_wrapper"
W="-Wall -Wextra -Wno-unused-parameter -Wno-parentheses -Werror"

# libpd: jako pravidlo $(LIBPD_OBJS) v Kernel.mk
for f in $(sed -n '/^LIBPD_SRCS/,/z_print_util.c/p' /src/libpd.mk | sed 's/^LIBPD_SRCS//' | tr -d '\\=' | tr ' \t' '\n\n' | grep '\.c$'); do
    aarch64-none-elf-gcc -I /src/include/pdcompat $ARCH $NEWLIB -I $CIRCLE/include $DEFS $PDI -w -std=gnu99 \
        -c $P/$f -o $B/pd/$(basename $f .c).o
done
aarch64-none-elf-gcc -I /src/include/pdcompat $ARCH $NEWLIB $W -std=gnu99 -c /src/src/synth/pd/pdcompat.c -o $B/pdcompat.o

# Vlastní C++ kód enginu
F="$ARCH -std=c++14 -fno-exceptions -fno-rtti -Wno-aligned-new -I $CIRCLE/include -I $CIRCLE/addon $NEWLIB -I /src/include -I /work/hammond/build-munt/include"
aarch64-none-elf-g++ $F $W -isystem $P/pure-data/src -isystem $P/libpd_wrapper -c /src/src/synth/pd/pdcore.cpp -o $B/pdcore.o
aarch64-none-elf-g++ $F $W -c /src/src/synth/pdsynth.cpp -o $B/pdsynth.o

# Nedefinované symboly Pd + pdcompat + pdcore
aarch64-none-elf-ld -r $B/pd/*.o $B/pdcompat.o $B/pdcore.o -o $B/pdall.o
aarch64-none-elf-size $B/pdall.o $B/pdsynth.o
L=$STDLIB/install/aarch64-none-circle/lib
LC_ALL=C; export LC_ALL
aarch64-none-elf-nm -g --defined-only $L/libc.a $L/libm.a $L/libcirclenewlib.a 2>/dev/null | awk 'NF==3{print $3}' | sort -u > $B/def
aarch64-none-elf-nm -g --defined-only $CIRCLE/lib/libcircle.a 2>/dev/null | awk 'NF==3{print $3}' | sort -u > $B/defcircle
aarch64-none-elf-nm -u $B/pdall.o | awk '{print $2}' | sort -u > $B/undef
comm -23 $B/undef $B/def > $B/undef2
MISSING=$(comm -23 $B/undef2 $B/defcircle | grep -v '^_Z' || true)
echo "from Circle: $(comm -12 $B/undef2 $B/defcircle | tr '\n' ' ')"
if [ -n "$MISSING" ]; then echo "UNDEFINED: $MISSING"; exit 1; fi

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
