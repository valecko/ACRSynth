#!/bin/sh
# Host testy ACRMidiPlayeru (player/) – nativní g++ v kontejneru mt32pi-build, bez okna a zvuku:
#   player_core_test  fáze 1: CMIDIPlayer (posun, smyčka), CPlayerCore do WAV (OPL3, SNES),
#                     zátěž renderu všech 16 enginů
#   player_app_test   fáze 2: CMidiApp, scénář kláves, snímky textové obrazovky
# Překládá se pravidly player/Makefile (PLATFORM=posix), stejné seznamy souborů jako Windows build.
#   docker run --rm -v mt32pi-work:/work -v "<repozitář>:/src:ro" -v "<výstup>:/out" [-v "<data enginů>:/data:ro"] mt32pi-build sh /src/tests/midiplayer/build_player_test.sh [core|app]
# /data = složka s ROM a bankami enginů jako vedle ACRSynth.exe (sc55/, soundfonts/, ...), jen ke čtení;
# bez ní se použije sdcard/ z repozitáře (enginy s ROM se jen vypíší jako chybějící).
# PLAYER_LOAD_SECONDS = délka měření zátěže jednoho enginu (výchozí 16 s = jedna skladba).
set -e
EXT=/work/hammond/external
W=/work/tests/player-posix
MUNT=$W/build-munt
FSHOME=/work/tests/soundfont-render/fluidsynth
FLUIDSYNTH=/work/tests/soundfont-render/build-fluidsynth
mkdir -p $W /out/midiplayer

# Munt (mt32emu) nativně
if [ ! -f $MUNT/libmt32emu.a ]; then
    echo "== Munt"
    cmake -S $EXT/munt/mt32emu -B $MUNT -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_FLAGS_RELEASE="-O2" \
        -Dlibmt32emu_C_INTERFACE=FALSE -Dlibmt32emu_SHARED=FALSE > $W/munt_cmake.log
    cmake --build $MUNT -j"$(nproc)" > $W/munt_build.log
fi
# FluidSynth nativně: knihovna z tests/soundfont/build_render_test.sh (stejné záplaty jako kernel)
if [ ! -f $FLUIDSYNTH/src/libfluidsynth.a ]; then
    echo "FluidSynth library missing: run tests/soundfont/build_render_test.sh first (mt32pi-win image)"
    exit 1
fi

T="core_test app_test"
[ "$1" = core ] && T=core_test
[ "$1" = app ] && T=app_test
make -f /src/player/Makefile -j"$(nproc)" PLATFORM=posix SRC=/src EXT=$EXT OBJ=$W/obj OUT=$W MUNT=$MUNT FSHOME=$FSHOME FLUIDSYNTH=$FLUIDSYNTH \
    JV880=${JV880:-1} $T > $W/build.log 2>&1 || { grep -n -B2 -A12 -E "error|Error|undefined" $W/build.log | head -150; exit 1; }
grep -n "warning" $W/build.log | head -40 || true

# Kořen s daty enginů: /data (ROM uživatele, jen ke čtení) nebo sdcard/ z repozitáře; log a
# dočasné soubory testu jdou do zapisovatelné kopie odkazů
R=$W/root
rm -rf $R && mkdir -p $R
D=/src/sdcard
[ -d /data ] && D=/data
for f in $D/*; do ln -s $f $R/$(basename $f); done

case "$T" in *core_test*)
    $W/player_core_test $R /out/midiplayer --load-seconds=${PLAYER_LOAD_SECONDS:-16} ;;
esac
case "$T" in *app_test*)
    $W/player_app_test $R /out/midiplayer ;;
esac
