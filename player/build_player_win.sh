#!/bin/sh
# Build ACRMidiPlayer for Windows inside the mt32pi-win Docker image (MinGW-w64).
#   docker run --rm -v mt32pi-work:/work -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\out:/out" mt32pi-win sh /src/player/build_player_win.sh
# Run it after win/build_win.sh: it uses the same work folder (/work/win), so Munt,
# FluidSynth and the engine objects of the ACRSynth build are reused; only the player's
# own files are compiled. Without an earlier ACRSynth build the libraries and engines
# are built here (same rules as win/build_win.sh and win/Makefile).
# Output: /out/win/ACRMidiPlayer.exe next to ACRSynth.exe – the same mt32-pi.cfg and
# the same engine folders (ROMs, banks, SoundFonts, midi/).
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

# FluidSynth 2.3.1 (SoundFont engine) as a static MinGW library, as in win/build_win.sh
if [ ! -f $FLUIDSYNTH/src/libfluidsynth.a ]; then
    echo "== FluidSynth"
    rm -rf $FSHOME $FLUIDSYNTH
    mkdir -p $FSHOME
    git config --global --add safe.directory '*'
    git -C $EXT/fluidsynth archive HEAD | tar -x -C $FSHOME
    patch -d $FSHOME -p1 -s < /src/patches/fluidsynth-2.3.1-circle.patch
    patch -d $FSHOME -p1 -s < /src/patches/fluidsynth-2.3.1-win.patch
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

echo "== ACRMidiPlayer.exe"
make -f /src/player/Makefile -j"$(nproc)" PLATFORM=win SRC=/src EXT=$EXT OBJ=$W/obj MUNT=$MUNT FSHOME=$FSHOME FLUIDSYNTH=$FLUIDSYNTH OUT=$OUT JV880=${JV880:-1} \
    > $OUT/build_player_win.log 2>&1 || { grep -n -B2 -A8 -E "error|Error" $OUT/build_player_win.log | head -80; exit 1; }
tail -2 $OUT/build_player_win.log

# Standalone use (without an ACRSynth build in the same folder): the configuration and
# the folders of the 16 engines; ROMs are never copied (the user adds them), existing
# files are never overwritten (cp -n)
[ -f $OUT/mt32-pi.cfg ] || cp /src/sdcard/mt32-pi.cfg $OUT/
for d in soundfonts opl3 opl4 sc55 sc88 xg tg100 awe32 gus audiopci gz70sp soundscape snes mt32 jv880 midi; do
    if [ -d /src/sdcard/$d ]; then
        mkdir -p $OUT/$d
        cp -rn /src/sdcard/$d/. $OUT/$d/
    fi
done
ls -la $OUT/ACRMidiPlayer.exe
