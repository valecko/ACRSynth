#!/bin/sh
# Host testy skupin SoundFontů: prohledávání podsložek (CSoundFontManager) a
# položky menu se skupinou (CPanel) – nativní g++ v kontejneru mt32pi-build.
#   docker run --rm -v mt32pi-work:/work -v "D:\Sources\CPP\ACRSynth:/src:ro" mt32pi-build sh /src/tests/soundfont/build_soundfont_test.sh
set -e
B=/work/tests/soundfont
mkdir -p $B
T=/src/tests/soundfont
# Vlastní shim (FatFs nad POSIX, config.h, ini.h) má přednost před win/shim
g++ -std=gnu++17 -O2 -Wall -Wextra -I $T/shim -I /src/win/shim -I /src/include \
    $T/soundfontmanager_test.cpp /src/src/soundfontmanager.cpp $T/host_stubs.cpp \
    $T/hostfs_posix.cpp $T/hostfs_dir.cpp -o $B/soundfontmanager_test
g++ -std=gnu++17 -O2 -Wall -Wextra -I $T/shim -I /src/win/shim -I /src/include \
    $T/panelgroups_test.cpp /src/src/panel.cpp /src/src/midiplayer.cpp /src/src/midimonitor.cpp \
    $T/host_stubs.cpp $T/hostfs_posix.cpp $T/hostfs_dir.cpp \
    -o $B/panelgroups_test
$B/soundfontmanager_test
$B/panelgroups_test
