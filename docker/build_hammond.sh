#!/bin/sh
# Build mt32-pi with setBfree (Hammond) for Raspberry Pi 3 (64-bit) inside container.
#   /src   = D:\Sources\CPP\ACRSynth (repository root, read-only bind mount, our changes)
#   /work  = docker volume with prebuilt externals (from build_baseline.sh)
#   /out   = D:\Sources\CPP\ACRSynth\out
set -e
SETBFREE_SHA=39a2106444ed253912ccae10ee0e2ec1476f5863
DEXED_SHA=e3f524c8bd92cdd37d0aea2728ea991254dda8ab
YMFM_SHA=81aec25ccbb98f4873a255f7551ac4dadac59b4a
MINISYNTH_SHA=b8bfff3482bd67235fc7a415a829383e8eaefda6
OPEN303_SHA=313bf0d9ade7c1dcb6b3a74f5ea1780a29d70074
EURORACK_SHA=f4cfa7697095a28d292bff758beb51deb49b5a86
STMLIB_SHA=e3bd7c9cc00e4364166f9905c0509b6ffd0535ec
AMY_SHA=1f6526510a141ace3846eaf8b8773dbb404535c2
MINIJV880_SHA=126bf6ef9410e8336c441eec7c0b016bf2e87a32
MDALV2_SHA=fb85abef3e5400cc8b93fe79b727e8baef9f685c
STK_SHA=6aacd357d76250bb7da2b1ddf675651828784bbc
AEOLUS_SHA256=27dc6b77f3782ebbc6822f3d623e286f864f50011c86b5c9250f98549dbd4219
STOPS_SHA256=0e79a0b8e006cb0f67bfcf1e9097db0b4e10c1bb30e6d5c401a29e882411fcb0
OBXD_SHA=f1fcdd51eabcb7855cdd90818611cd7e357c359c
DOSBOX_SHA=ff10a11461bbfb9ddbf7f8eb989804694d31768e
NUKEDSC55_SHA=0410d61474da6c013761625e2e27e4cf7643d2e0
# MAME (not cloned): CZ-101, GZ-70SP, XG, TG100 and Ensoniq are ports kept in src/, originals in archive/src/mame
MAME_SHA=148ff819fe7d13dde7a208f65566f4e747b5f3c5

cd /work
if [ ! -d hammond ]; then
    echo "Creating /work/hammond from baseline build..."
    cp -a mt32-pi hammond
fi
cd hammond

# Our sources (no .git, externals or build dirs)
for f in Makefile Kernel.mk Config.mk setbfree.mk libpd.mk csound.mk .gitmodules; do cp /src/$f .; done
rm -rf src include sdcard
cp -r /src/src /src/include /src/sdcard .

if [ ! -d external/setBfree/src ]; then
    git clone -q https://github.com/pantherb/setBfree.git external/setBfree
    git -C external/setBfree checkout -q $SETBFREE_SHA
fi

if [ ! -d external/Synth_Dexed/src ]; then
    git clone -q https://codeberg.org/dcoredump/Synth_Dexed.git external/Synth_Dexed
    git -C external/Synth_Dexed checkout -q $DEXED_SHA
fi

if [ ! -d external/ymfm/src ]; then
    git clone -q https://github.com/aaronsgiles/ymfm.git external/ymfm
    git -C external/ymfm checkout -q $YMFM_SHA
fi

if [ ! -d external/minisynth/src ]; then
    git clone -q https://github.com/rsta2/minisynth.git external/minisynth
    git -C external/minisynth checkout -q $MINISYNTH_SHA
fi

if [ ! -d external/open303/Source ]; then
    git clone -q https://github.com/RobinSchmidt/Open303.git external/open303
    git -C external/open303 checkout -q $OPEN303_SHA
fi

if [ ! -d external/eurorack/plaits ]; then
    git clone -q https://github.com/pichenettes/eurorack.git external/eurorack
    git -C external/eurorack checkout -q $EURORACK_SHA
fi

if [ ! -f external/stmlib/stmlib.h ]; then
    rm -rf external/stmlib
    git clone -q https://github.com/pichenettes/stmlib.git external/stmlib
    git -C external/stmlib checkout -q $STMLIB_SHA
fi

if [ ! -d external/amy/src ]; then
    git clone -q https://github.com/shorepine/amy.git external/amy
    git -C external/amy checkout -q $AMY_SHA
fi

if [ ! -d external/mini-jv880/src ]; then
    git clone -q https://github.com/giulioz/mini-jv880.git external/mini-jv880
    git -C external/mini-jv880 checkout -q $MINIJV880_SHA
fi

# mda ePiano / mda Piano (GPLv3+ LV2 port of the mda plug-ins): only the sample data
# src/mdaEPianoData.h and src/mdaPianoData.h are used
if [ ! -f external/mda-lv2/src/mdaEPianoData.h ]; then
    git clone -q https://gitlab.com/drobilla/mda-lv2.git external/mda-lv2
    git -C external/mda-lv2 checkout -q $MDALV2_SHA
fi

# STK (Synthesis ToolKit in C++, MIT-like licence): sources and rawwaves
if [ ! -f external/stk/include/Stk.h ]; then
    git clone -q https://github.com/thestk/stk.git external/stk
    git -C external/stk checkout -q $STK_SHA
fi

# Aeolus 0.10.4 (GPLv3+) and its stops 0.4.0 (GPLv2+), release tarballs of the author
# (no git repository), checked by SHA-256: source in external/aeolus/source,
# stop files in external/aeolus/stops
if [ ! -f external/aeolus/stops/flute8.ae0 ]; then
    mkdir -p external/aeolus/stops
    wget -q -O /tmp/aeolus.tar.bz2 https://kokkinizita.linuxaudio.org/linuxaudio/downloads/aeolus-0.10.4.tar.bz2
    wget -q -O /tmp/stops.tar.bz2 https://kokkinizita.linuxaudio.org/linuxaudio/downloads/stops-0.4.0.tar.bz2
    echo "$AEOLUS_SHA256  /tmp/aeolus.tar.bz2" | sha256sum -c -
    echo "$STOPS_SHA256  /tmp/stops.tar.bz2" | sha256sum -c -
    tar xjf /tmp/aeolus.tar.bz2 -C external/aeolus --strip-components=1
    tar xjf /tmp/stops.tar.bz2 -C external/aeolus/stops --strip-components=1
fi

# OB-Xd 2.10 (discoDSP, GPLv3), the last GPL release: reales/OB-Xd itself now only
# holds a freeware README, the 2.10 release commit is kept in the Wasted-Audio mirror.
# Only the header-only engine (Source/Engine) and the MTS-ESP client header are used.
if [ ! -f external/obxd/Source/Engine/SynthEngine.h ]; then
    git clone -q https://github.com/Wasted-Audio/OB-Xd.git external/obxd
    git -C external/obxd checkout -q $OBXD_SHA
fi

# DOSBox Staging (GPL-2.0-or-later): only the IBM Music Feature Card firmware port
# src/hardware/audio/imfc.cpp (ported into src/synth/imfc) and its preset tables
# imfc_rom.c (included unchanged). Shallow sparse checkout of the pinned commit.
if [ ! -f external/dosbox-staging/src/hardware/audio/imfc_rom.c ]; then
    git init -q external/dosbox-staging
    git -C external/dosbox-staging remote add origin https://github.com/dosbox-staging/dosbox-staging.git
    git -C external/dosbox-staging sparse-checkout set --no-cone '/src/hardware/audio/imfc*' '/LICENSE' '/licenses/GPL-2.0*'
    git -C external/dosbox-staging fetch -q --depth 1 --filter=blob:none origin $DOSBOX_SHA
    git -C external/dosbox-staging checkout -q FETCH_HEAD
fi

# Nuked-SC55 (GPL-2.0-or-later since f6e5022): SC-55 engine, unchanged sources of
# src/ compiled inside namespace NukedSC55 (src/synth/sc55/sc55emu_*.cpp)
if [ ! -f external/Nuked-SC55/src/mcu.cpp ]; then
    git clone -q https://github.com/nukeykt/Nuked-SC55.git external/Nuked-SC55
fi
git -C external/Nuked-SC55 checkout -q $NUKEDSC55_SHA

# 86Box (GPL-2.0-or-later): Musashi 68000 + ES5506 OTTO of the SoundScape engine,
# GM player tables (YRW801) of the OPL4 engine
sh /src/docker/fetch_86box.sh external

# libpd + pure-data (BSD-3-Clause): Pure Data core of the Pd engine
sh /src/docker/fetch_libpd.sh external

# Csound 7 (LGPL-2.1-or-later): library of the Csound engine. The parser (flex + bison)
# must have been generated once in the mt32pi-win image (win/build_win.sh or
# tests/csound/build_csound_test.sh); this image has no flex.
sh /src/docker/fetch_csound.sh external

# JV880=1: local build with the Roland JV-880 engine (licence: must not be distributed,
# see synth/jv880/jv880core.h). Override with JV880=0 in the environment.
make -j"$(nproc)" BOARD=pi3-64 JV880=${JV880:-1} > /out/build_hammond.log 2>&1 || { grep -n -B2 -A6 -E "error|Error" /out/build_hammond.log | head -80; exit 1; }
tail -4 /out/build_hammond.log
# Code + data + bss must end below MEM_KERNEL_END (0x80000 + KERNEL_MAX_SIZE), above it Circle
# has its stacks: the kernel links fine but crashes on the board.
END=$(grep -E '^ +0x[0-9a-f]+ +_end = ' kernel8.map | awk '{print $1}')
MAX=$(grep -o 'KERNEL_MAX_SIZE=0x[0-9a-fA-F]*' external/circle-stdlib/libs/circle/Config.mk | cut -d= -f2)
echo "kernel end $END, limit $(printf '0x%x' $((0x80000 + MAX)))"
[ $((END)) -lt $((0x80000 + MAX)) ] || { echo "ERROR: kernel too large, raise KERNEL_MAX_SIZE in Makefile and run docker/rebuild_circle.sh"; exit 1; }
cp kernel8.img /out/kernel8.img
ls -la /out/kernel8.img
