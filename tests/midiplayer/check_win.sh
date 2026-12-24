#!/bin/sh
# Překlad souborů se zapojením přehrávače pro Windows (MinGW) pravidly win/Makefile
# do /tmp – jen kontrola překladu, aplikace se nesestavuje.
#   docker run --rm -v mt32pi-work:/work:ro -v "D:\Sources\CPP\ACRSynth:/src:ro" mt32pi-win sh /src/tests/midiplayer/check_win.sh
set -e
W=/work/win
O=/tmp/obj
for f in core/src/midiplayer core/src/panel core/win/hat core/win/main_win; do
    T="$T $O/$f.o"
done
make -f /src/win/Makefile -j4 SRC=/src EXT=/work/hammond/external OBJ=$O MUNT=$W/build-munt \
    FSHOME=$W/fluidsynth FLUIDSYNTH=$W/build-fluidsynth OUT=/tmp JV880=1 $T
echo "win OK"
