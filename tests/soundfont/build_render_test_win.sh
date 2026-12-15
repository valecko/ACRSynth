#!/bin/sh
# Render test SoundFontu pro Windows: soundfont_render_test.cpp přeložený MinGW se stejným
# FluidSynthem (/work/win-soundfont/build-fluidsynth z win/build_win.sh, WIN_WORK) a s
# win/shim/winshim.cpp (FatFs nad Win32) jako ACRSynth.exe. Spouští se ve Windows (konzole):
#   out\soundfont\soundfont_render_test.exe out\soundfont\sfroot out\soundfont\win
#   docker run --rm -v mt32pi-work:/work -v "<kořen repozitáře>:/src:ro" -v "D:\Sources\CPP\ACRSynth\archive:/archive:ro" -v "<výstup>:/out" mt32pi-win sh /src/tests/soundfont/build_render_test_win.sh
set -e
EXT=/work/hammond/external
W=${WIN_WORK:-/work/win-soundfont}
FSHOME=$W/fluidsynth
FLUIDSYNTH=$W/build-fluidsynth
T=/src/tests/soundfont
[ -f $FLUIDSYNTH/src/libfluidsynth.a ] || { echo "run win/build_win.sh with WIN_WORK=$W first"; exit 1; }
mkdir -p /out/soundfont/win

I="-I /src/win/shim -I /src/include -I $EXT/inih -I /work/hammond/build-munt/include -I $EXT/munt/mt32emu/src \
   -I $FLUIDSYNTH/include -I $FSHOME/include"
x86_64-w64-mingw32-g++ -std=gnu++14 -O2 -w $I \
    $T/soundfont_render_test.cpp /src/src/synth/soundfontsynth.cpp /src/src/soundfontmanager.cpp /src/src/config.cpp \
    /src/src/midimonitor.cpp $T/render_stubs.cpp /src/win/shim/winshim.cpp \
    -x c $EXT/inih/ini.c -x none $FLUIDSYNTH/src/libfluidsynth.a -static -o /out/soundfont/soundfont_render_test.exe
x86_64-w64-mingw32-strip /out/soundfont/soundfont_render_test.exe

# Kořen SD karty s volnými SoundFonty pro spuštění ve Windows
R=/out/soundfont/sfroot
rm -rf $R && mkdir -p $R/soundfonts
cp /archive/src/mt32-pi/mt32-pi/external/fluidsynth/sf2/VintageDreamsWaves-v2.sf2 $R/soundfonts/
cp /archive/src/amy/amy/sounds/HS-TR-808-Drums.sf2 $R/soundfonts/
ls -la /out/soundfont/soundfont_render_test.exe
