#!/bin/sh
# Compile-only check of the SID engine with the flags of the Pi kernel build
# (aarch64-none-elf, Circle Rules.mk with STDLIB_SUPPORT=3: -std=c++14, newlib of
# circle-stdlib, -Wall -Wextra -Werror for our code, -w for reSIDfp) inside the
# mt32pi-build container. No kernel is built: objects go to /tmp.
#   docker run --rm -v mt32pi-work:/work:ro -v "D:\Sources\CPP\ACRSynth:/src:ro" mt32pi-build sh /src/tests/sid/check_aarch64.sh
set -e
B=/tmp/sidaarch64
mkdir -p $B
STDLIB=/work/hammond/external/circle-stdlib
CIRCLE=$STDLIB/libs/circle
STDDEF=$(sed -n 's/^STDDEF_INCPATH = //p' $CIRCLE/Config.mk | tr -d '"')
R=/src/src/synth/sid/residfp
RQ="-iquote /src/include/synth/sid/residfp -iquote /src/include/synth/sid/residfp/resample -include /src/include/sidcompat/sid_prefix.h"
F="-O2 -g -std=c++14 -Wno-aligned-new -mcpu=cortex-a53 -mlittle-endian -fsigned-char -ffreestanding -U__unix__ -U__linux__ -ffunction-sections -fdata-sections \
   -DAARCH=64 -DRASPPI=3 -D__circle__=450000 -DSTDLIB_SUPPORT=3 -D__VCCOREVER__=0x04000000 -DARM_ALLOW_MULTI_CORE \
   -I $CIRCLE/include -I $CIRCLE/addon -I $STDLIB/install/aarch64-none-circle/include -I $STDDEF -I $STDLIB/include \
   -I /src/include -I /work/hammond/build-munt/include"
W="-Wall -Wextra -Wno-unused-parameter -Wno-parentheses -Werror"

for f in $R/*.cpp $R/resample/SincResampler.cpp; do
    aarch64-none-elf-g++ $F -w $RQ -c $f -o $B/$(basename $f .cpp).o
done
aarch64-none-elf-g++ $F $W $RQ -c /src/src/synth/sid/sidcore.cpp -o $B/sidcore.o
aarch64-none-elf-g++ $F $W -c /src/src/synth/sidsynth.cpp -o $B/sidsynth.o
aarch64-none-elf-size -t $B/*.o | tail -1
echo "aarch64 compile OK"
