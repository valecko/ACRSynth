#!/bin/sh
# Host test informačního displeje (CInfoScreen) a přiřazení knobů / táhel
# (CControllerMap) – nativní g++ v kontejneru mt32pi-build.
#   docker run --rm -v mt32pi-work:/work -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\out:/out" mt32pi-build sh /src/tests/infoscreen/build_infoscreen_test.sh
# Výstup: /out/infoscreen_test.bmp (640 x 480, 2x zvětšeno)
set -e
B=/work/tests/infoscreen
mkdir -p $B
g++ -std=gnu++17 -O2 -Wall -Wextra -I /src/win/shim -I /src/include \
    /src/tests/infoscreen/infoscreen_test.cpp /src/src/infoscreen.cpp /src/src/midimonitor.cpp \
    -o $B/infoscreen_test
g++ -std=gnu++17 -O2 -Wall -Wextra -I /src/win/shim -I /src/include \
    /src/tests/infoscreen/controllermap_test.cpp /src/src/controllermap.cpp \
    -o $B/controllermap_test
$B/infoscreen_test /out/infoscreen_test.bmp
$B/controllermap_test
