#!/bin/sh
# Build ACRSynth for Windows inside the mt32pi-win Docker image (MinGW-w64).
#   docker build -t mt32pi-win D:\Sources\CPP\ACRSynth\docker\win            (once)
#   docker run --rm -v mt32pi-work:/work -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\out:/out" mt32pi-win sh /src/win/build_win.sh
# Engine sources: /work/hammond/external (docker/build_hammond.sh clones them).
# Output: /out/win/ACRSynth.exe + the SD card files (config, engine folders).
# JV880=1 (default) includes the JV-880 engine: such a build must not be distributed.
set -e
EXT=/work/hammond/external
# WIN_WORK / WIN_OUT: separate work and output folders (parallel sessions in git worktrees)
W=${WIN_WORK:-/work/win}
MUNT=$W/build-munt
FSHOME=$W/fluidsynth
FLUIDSYNTH=$W/build-fluidsynth
OUT=${WIN_OUT:-/out/win}
mkdir -p $W $OUT

# 86Box sources of the SoundScape and OPL4 engines (also fetched by docker/build_hammond.sh)
sh /src/docker/fetch_86box.sh $EXT
# libpd + pure-data of the Pd engine (also fetched by docker/build_hammond.sh)
sh /src/docker/fetch_libpd.sh $EXT
# Csound 7 of the Csound engine (flex + bison generate its parser once)
sh /src/docker/fetch_csound.sh $EXT

# Munt (mt32emu) as a static MinGW library
if [ ! -f $MUNT/libmt32emu.a ]; then
    echo "== Munt"
    cmake -S $EXT/munt/mt32emu -B $MUNT \
        -DCMAKE_SYSTEM_NAME=Windows \
        -DCMAKE_C_COMPILER=x86_64-w64-mingw32-gcc -DCMAKE_CXX_COMPILER=x86_64-w64-mingw32-g++ \
        -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_FLAGS_RELEASE="-O2" \
        -Dlibmt32emu_C_INTERFACE=FALSE -Dlibmt32emu_SHARED=FALSE > $W/munt_cmake.log
    cmake --build $MUNT -j"$(nproc)" > $W/munt_build.log
fi

# FluidSynth 2.3.1 (SoundFont engine) as a static MinGW library: a clean copy of the
# submodule with the kernel's no-glib patch plus the Windows patch (snprintf)
if [ ! -f $FLUIDSYNTH/src/libfluidsynth.a ]; then
    echo "== FluidSynth"
    rm -rf $FSHOME $FLUIDSYNTH
    mkdir -p $FSHOME
    git config --global --add safe.directory '*'
    git -C $EXT/fluidsynth archive HEAD | tar -x -C $FSHOME
    patch -d $FSHOME -p1 -s < /src/patches/fluidsynth-2.3.1-circle.patch
    patch -d $FSHOME -p1 -s < /src/patches/fluidsynth-2.3.1-win.patch
    # Same options as the kernel (Makefile, target fluidsynth); glib is only probed by CMake
    cmake -S $FSHOME -B $FLUIDSYNTH -DCMAKE_SYSTEM_NAME=Windows \
        -DCMAKE_C_COMPILER=x86_64-w64-mingw32-gcc -DCMAKE_CXX_COMPILER=x86_64-w64-mingw32-g++ \
        -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_FLAGS_RELEASE="-O2" -DBUILD_SHARED_LIBS=OFF \
        -Denable-aufile=OFF -Denable-dbus=OFF -Denable-dsound=OFF -Denable-floats=ON -Denable-ipv6=OFF \
        -Denable-jack=OFF -Denable-ladspa=OFF -Denable-libinstpatch=OFF -Denable-libsndfile=OFF \
        -Denable-midishare=OFF -Denable-network=OFF -Denable-oboe=OFF -Denable-openmp=OFF \
        -Denable-opensles=OFF -Denable-oss=OFF -Denable-pipewire=OFF -Denable-pulseaudio=OFF \
        -Denable-readline=OFF -Denable-sdl2=OFF -Denable-threads=OFF -Denable-wasapi=OFF \
        -Denable-waveout=OFF -Denable-winmidi=OFF > $W/fluidsynth_cmake.log
    cmake --build $FLUIDSYNTH --target libfluidsynth -j"$(nproc)" > $W/fluidsynth_build.log
fi

echo "== ACRSynth.exe"
make -f /src/win/Makefile -j"$(nproc)" SRC=/src EXT=$EXT OBJ=$W/obj MUNT=$MUNT FSHOME=$FSHOME FLUIDSYNTH=$FLUIDSYNTH OUT=$OUT JV880=${JV880:-1} \
    > $OUT/build_win.log 2>&1 || { grep -n -B2 -A8 -E "error|Error" $OUT/build_win.log | head -80; exit 1; }
tail -2 $OUT/build_win.log

# SD card contents next to the EXE (no ROMs: the user copies them, see README_ACRSynth.md)
cp /src/sdcard/mt32-pi.cfg $OUT/
for d in hammond dexed opl3 minisynth tx81z cz101 jv880 mt32 soundfonts pd csound; do
    mkdir -p $OUT/$d
    cp -r /src/sdcard/$d/. $OUT/$d/ 2>/dev/null || true
done
# SC-55: only if the folder exists in sdcard/ (README.txt); $OUT/sc55 holds the user's
# ROMs – never removed, existing files never overwritten (cp -n)
if [ -d /src/sdcard/sc55 ]; then
    mkdir -p $OUT/sc55
    cp -rn /src/sdcard/sc55/. $OUT/sc55/
fi
# GZ-70SP: the same for the user's romsxgm.bin ($OUT/gz70sp)
if [ -d /src/sdcard/gz70sp ]; then
    mkdir -p $OUT/gz70sp
    cp -rn /src/sdcard/gz70sp/. $OUT/gz70sp/
fi
# XG: the same for the user's DB50XG / MU10 / MU50 ROMs ($OUT/xg)
if [ -d /src/sdcard/xg ]; then
    mkdir -p $OUT/xg
    cp -rn /src/sdcard/xg/. $OUT/xg/
fi
# TG100: the same for the user's TG100 ROMs ($OUT/tg100)
if [ -d /src/sdcard/tg100 ]; then
    mkdir -p $OUT/tg100
    cp -rn /src/sdcard/tg100/. $OUT/tg100/
fi
# Home Keys: the same for the user's Casio keyboard ROMs ($OUT/homekeys)
if [ -d /src/sdcard/homekeys ]; then
    mkdir -p $OUT/homekeys
    cp -rn /src/sdcard/homekeys/. $OUT/homekeys/
fi
# Ensoniq: the same for the user's VFX / SD-1 ROMs ($OUT/ensoniq/<model>)
if [ -d /src/sdcard/ensoniq ]; then
    mkdir -p $OUT/ensoniq
    cp -rn /src/sdcard/ensoniq/. $OUT/ensoniq/
fi
# SC-88: the same for the user's SC-88 / SC-88Pro ROMs ($OUT/sc88)
if [ -d /src/sdcard/sc88 ]; then
    mkdir -p $OUT/sc88
    cp -rn /src/sdcard/sc88/. $OUT/sc88/
fi
# SoundScape: the same for the user's sample ROM and firmware ($OUT/soundscape)
if [ -d /src/sdcard/soundscape ]; then
    mkdir -p $OUT/soundscape
    cp -rn /src/sdcard/soundscape/. $OUT/soundscape/
fi
# OPL4: the same for the user's YRW801 ROM ($OUT/opl4)
if [ -d /src/sdcard/opl4 ]; then
    mkdir -p $OUT/opl4
    cp -rn /src/sdcard/opl4/. $OUT/opl4/
fi
# FM Chips: the same for the user's optional YM2608 rhythm ROM ($OUT/fmchips)
if [ -d /src/sdcard/fmchips ]; then
    mkdir -p $OUT/fmchips
    cp -rn /src/sdcard/fmchips/. $OUT/fmchips/
fi
# Sampler: the same for the user's sample CD / disk images ($OUT/sampler, never in git)
if [ -d /src/sdcard/sampler ]; then
    mkdir -p $OUT/sampler
    cp -rn /src/sdcard/sampler/. $OUT/sampler/
fi
# AudioPCI: the same for the user's ECW banks of the driver ($OUT/audiopci, never in git)
if [ -d /src/sdcard/audiopci ]; then
    mkdir -p $OUT/audiopci
    cp -rn /src/sdcard/audiopci/. $OUT/audiopci/
fi
# AWE32: the same for the user's AWE32.RAW and SoundFont banks ($OUT/awe32, never in git)
if [ -d /src/sdcard/awe32 ]; then
    mkdir -p $OUT/awe32
    cp -rn /src/sdcard/awe32/. $OUT/awe32/
fi
# GUS: the same for the user's GF1 patch sets ($OUT/gus, never in git)
if [ -d /src/sdcard/gus ]; then
    mkdir -p $OUT/gus
    cp -rn /src/sdcard/gus/. $OUT/gus/
fi
# Paula: the same for the user's MOD folders ($OUT/paula/<folder>, never in git)
if [ -d /src/sdcard/paula ]; then
    mkdir -p $OUT/paula
    cp -rn /src/sdcard/paula/. $OUT/paula/
fi
# LinnDrum: the same for the user's sample EPROMs ($OUT/linndrum, never in git)
if [ -d /src/sdcard/linndrum ]; then
    mkdir -p $OUT/linndrum
    cp -rn /src/sdcard/linndrum/. $OUT/linndrum/
fi
# DMX: the same for the user's sample EPROMs ($OUT/dmx, never in git)
if [ -d /src/sdcard/dmx ]; then
    mkdir -p $OUT/dmx
    cp -rn /src/sdcard/dmx/. $OUT/dmx/
fi
# Pico (D-50): the same for the user's PCM ROMs and .syx banks ($OUT/d50, never in git)
if [ -d /src/sdcard/d50 ]; then
    mkdir -p $OUT/d50
    cp -rn /src/sdcard/d50/. $OUT/d50/
fi
# TR707: the same for the user's voice ROMs ($OUT/tr707, never in git)
if [ -d /src/sdcard/tr707 ]; then
    mkdir -p $OUT/tr707
    cp -rn /src/sdcard/tr707/. $OUT/tr707/
fi
# RZ1: the same for the user's sound ROMs and sample WAVs ($OUT/rz1, never in git)
if [ -d /src/sdcard/rz1 ]; then
    mkdir -p $OUT/rz1
    cp -rn /src/sdcard/rz1/. $OUT/rz1/
fi
# MKS-20: the user's ROMs ($OUT/mks20, never in git; only README.txt comes from the repo)
if [ -d /src/sdcard/mks20 ]; then
    mkdir -p $OUT/mks20
    cp -rn /src/sdcard/mks20/. $OUT/mks20/
fi
# MIDIverb: the same for the user's microcode ROMs ($OUT/midiverb, never in git)
if [ -d /src/sdcard/midiverb ]; then
    mkdir -p $OUT/midiverb
    cp -rn /src/sdcard/midiverb/. $OUT/midiverb/
fi
# ADPCM: README and the user's arcade sample ROM sets ($OUT/adpcm, ROMs never in git)
if [ -d /src/sdcard/adpcm ]; then
    mkdir -p $OUT/adpcm
    cp -rn /src/sdcard/adpcm/. $OUT/adpcm/
fi
# Speech: README and the user's ROMs ($OUT/speech, ROMs never in git)
if [ -d /src/sdcard/speech ]; then
    mkdir -p $OUT/speech
    cp -rn /src/sdcard/speech/. $OUT/speech/
fi
# SNES: the same for the user's SoundFonts for BRR conversion ($OUT/snes, never in git)
if [ -d /src/sdcard/snes ]; then
    mkdir -p $OUT/snes
    cp -rn /src/sdcard/snes/. $OUT/snes/
fi
# Pico (M1): README and the user's m1rom.bin / .syx banks ($OUT/m1, never in git)
if [ -d /src/sdcard/m1 ]; then
    mkdir -p $OUT/m1
    cp -rn /src/sdcard/m1/. $OUT/m1/
fi
# Pico (Prophet VS): README and the user's .syx banks ($OUT/prophetvs, never in git)
if [ -d /src/sdcard/prophetvs ]; then
    mkdir -p $OUT/prophetvs
    cp -rn /src/sdcard/prophetvs/. $OUT/prophetvs/
fi
# Pico (reface DX): README and the user's .syx voice banks ($OUT/refacedx, never in git)
if [ -d /src/sdcard/refacedx ]; then
    mkdir -p $OUT/refacedx
    cp -rn /src/sdcard/refacedx/. $OUT/refacedx/
fi
# Granular: the user's WAV files ($OUT/granular, never in git; tests/granular writes test WAVs there)
if [ -d /src/sdcard/granular ]; then
    mkdir -p $OUT/granular
    cp -rn /src/sdcard/granular/. $OUT/granular/
fi
# Tape: the user's Mellotron / Chamberlin sample sets ($OUT/tape/<set>/, never in git;
# tests/tape/make_tape_samples.py writes synthetic test sets there)
if [ -d /src/sdcard/tape ]; then
    mkdir -p $OUT/tape
    cp -rn /src/sdcard/tape/. $OUT/tape/
fi
# MIDI file player: README and the user's MIDI files ($OUT/midi/<folder>, never in git)
if [ -d /src/sdcard/midi ]; then
    mkdir -p $OUT/midi
    cp -rn /src/sdcard/midi/. $OUT/midi/
fi
ls -la $OUT/ACRSynth.exe
