#!/bin/sh
# ACRMidiPlayer: překlad vlastních souborů přehrávače pro Windows (MinGW) pravidly
# player/Makefile do /tmp – jen kontrola překladu, aplikace se nesestavuje (nelinkuje)
# a enginy se nepřekládají (kromě soundfontsynth.cpp a sc88synth.cpp, které se pro přehrávač měnily).
#   docker run --rm -v mt32pi-work:/work:ro -v "<repozitář>:/src:ro" mt32pi-win sh /src/tests/midiplayer/check_player_win.sh
set -e
W=/work/win
O=/tmp/obj
T=
for f in player/enginehost player/playercore player/uistubs player/midiapp player/main_win win/shim/winshim \
    player/acrcomp/core/FileSys player/acrcomp/core/osd/UiCanvas player/acrcomp/core/osd/FileBrowser \
    player/acrcomp/core/osd/OsdMenu player/acrcomp/core/osd/TextViewer player/acrcomp/platform/win32/Win32Display; do
    T="$T $O/player/$f.o"
done
T="$T $O/core/src/midiplayer.o $O/core/src/synth/soundfontsynth.o $O/core/src/synth/sc88synth.o"
make -f /src/player/Makefile -j4 PLATFORM=win SRC=/src EXT=/work/hammond/external OBJ=$O MUNT=$W/build-munt \
    FSHOME=$W/fluidsynth FLUIDSYNTH=$W/build-fluidsynth OUT=/tmp JV880=1 $T
# Seznam objektů pro linker musí být úplný: každý objekt má pravidlo (make -n nic nepřekládá)
make -n -f /src/player/Makefile PLATFORM=win SRC=/src EXT=/work/hammond/external OBJ=$O MUNT=$W/build-munt \
    FSHOME=$W/fluidsynth FLUIDSYNTH=$W/build-fluidsynth OUT=/tmp JV880=1 > /tmp/plan.txt
grep -c "CPP\|CC " /tmp/plan.txt
grep "LINK" /tmp/plan.txt
echo "player win OK"
