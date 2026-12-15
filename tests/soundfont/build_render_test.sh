#!/bin/sh
# Render test enginu SoundFont: CSoundFontSynth + FluidSynth 2.3.1 bez glib (stejné
# záplaty jako kernel a Windows build) nativně v kontejneru mt32pi-win, výstup WAV.
# Volné SoundFonty z archive/ (VintageDreamsWaves-v2 z FluidSynth, HS-TR-808-Drums z AMY)
# se kopírují do dočasného kořene SD karty /tmp/sfroot/soundfonts.
#   docker run --rm -v mt32pi-work:/work -v "<kořen repozitáře>:/src:ro" -v "D:\Sources\CPP\ACRSynth\archive:/archive:ro" -v "<výstup>:/out" mt32pi-win sh /src/tests/soundfont/build_render_test.sh
set -e
EXT=/work/hammond/external
B=/work/tests/soundfont-render
FSHOME=$B/fluidsynth
FLUIDSYNTH=$B/build-fluidsynth
T=/src/tests/soundfont
mkdir -p $B /out/soundfont

# FluidSynth nativně (Linux x86-64), jen záplata kernelu: glib se při překladu nepoužije
if [ ! -f $FLUIDSYNTH/src/libfluidsynth.a ]; then
    rm -rf $FSHOME $FLUIDSYNTH
    mkdir -p $FSHOME
    git config --global --add safe.directory '*'
    git -C $EXT/fluidsynth archive HEAD | tar -x -C $FSHOME
    patch -d $FSHOME -p1 -s < /src/patches/fluidsynth-2.3.1-circle.patch
    cmake -S $FSHOME -B $FLUIDSYNTH -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_FLAGS_RELEASE="-O2" -DBUILD_SHARED_LIBS=OFF \
        -Denable-aufile=OFF -Denable-dbus=OFF -Denable-floats=ON -Denable-ipv6=OFF -Denable-jack=OFF \
        -Denable-ladspa=OFF -Denable-libinstpatch=OFF -Denable-libsndfile=OFF -Denable-midishare=OFF \
        -Denable-network=OFF -Denable-openmp=OFF -Denable-oss=OFF -Denable-pipewire=OFF -Denable-pulseaudio=OFF \
        -Denable-readline=OFF -Denable-sdl2=OFF -Denable-threads=OFF -Denable-alsa=OFF -Denable-systemd=OFF \
        > $B/fluidsynth_cmake.log
    cmake --build $FLUIDSYNTH --target libfluidsynth -j"$(nproc)" > $B/fluidsynth_build.log
fi

# Kód enginu beze změn: src/synth/soundfontsynth.cpp, src/soundfontmanager.cpp, src/config.cpp
I="-I $T/rendershim -I /src/win/shim -I /src/include -I $EXT/inih -I /work/hammond/build-munt/include -I $EXT/munt/mt32emu/src \
   -I $FLUIDSYNTH/include -I $FSHOME/include"
g++ -std=gnu++14 -O2 -w -DHOST_REAL_CONFIG $I \
    $T/soundfont_render_test.cpp /src/src/synth/soundfontsynth.cpp /src/src/soundfontmanager.cpp /src/src/config.cpp \
    /src/src/midimonitor.cpp $T/render_stubs.cpp $T/host_stubs.cpp $T/hostfs_posix.cpp $T/hostfs_dir.cpp \
    -x c $EXT/inih/ini.c -x none $FLUIDSYNTH/src/libfluidsynth.a -lm -lpthread -o $B/soundfont_render_test

R=/tmp/sfroot
rm -rf $R && mkdir -p $R/soundfonts
cp /archive/src/mt32-pi/mt32-pi/external/fluidsynth/sf2/VintageDreamsWaves-v2.sf2 $R/soundfonts/
cp /archive/src/amy/amy/sounds/HS-TR-808-Drums.sf2 $R/soundfonts/
$B/soundfont_render_test $R /out/soundfont
