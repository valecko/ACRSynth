#!/bin/sh
# Překlad společných souborů, do kterých se zapojují enginy TR707 a RZ1 (mt32pi.cpp,
# panel.cpp, controllermap.cpp, config.cpp), s přepínači kernelu Pi – jen kontrola
# překladu (objekty do /tmp), bez buildu kernelu (sdílený svazek mt32pi-work jen ke čtení).
#   docker run --rm -v mt32pi-work:/work:ro -v "<worktree>:/src:ro" mt32pi-build sh /src/tests/tr707/check_aarch64_integration.sh
set -e
B=/tmp/drumsintegration
mkdir -p $B
H=/work/hammond
EXT=$H/external
STDLIB=$EXT/circle-stdlib
CIRCLE=$STDLIB/libs/circle
STDDEF=$(sed -n 's/^STDDEF_INCPATH = //p' $CIRCLE/Config.mk | tr -d '"')
F="-O2 -g -std=c++14 -Wno-aligned-new -mcpu=cortex-a53 -mlittle-endian -fsigned-char -ffreestanding -U__unix__ -U__linux__ -ffunction-sections -fdata-sections \
   -DAARCH=64 -DRASPPI=3 -D__circle__=450000 -DSTDLIB_SUPPORT=3 -D__VCCOREVER__=0x04000000 -DARM_ALLOW_MULTI_CORE -DMT32_PI_VERSION=\"check\" \
   -I $CIRCLE/include -I $CIRCLE/addon -I $STDLIB/install/aarch64-none-circle/include -I $STDDEF -I $STDLIB/include \
   -I /src/include -I /src -I $EXT/inih -isystem $EXT/Synth_Dexed/src -isystem /src/include/dexedcompat -isystem $EXT/ymfm/src \
   -I $H/build-munt/include -I $H/build-fluidsynth/include -I $EXT/fluidsynth/include \
   -isystem $EXT/setBfree/src -isystem $EXT/setBfree/b_overdrive -isystem $EXT/setBfree/b_reverb -isystem $EXT/setBfree/b_whirl"
W="-Wall -Wextra -Wno-unused-parameter -Wno-parentheses -Werror"

for f in mt32pi panel controllermap config; do
    aarch64-none-elf-g++ $F $W -c /src/src/$f.cpp -o $B/$f.o
done
echo "aarch64 integration OK"
