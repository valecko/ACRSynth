#!/bin/sh
# Host test přehrávače MIDI souborů (CMIDIPlayer + CPanel) – nativní g++ se
# sanitizery v kontejneru mt32pi-build, FatFs nad POSIX z tests/soundfont.
#   docker run --rm -v mt32pi-work:/work -v "D:\Sources\CPP\ACRSynth:/src:ro" mt32pi-build sh /src/tests/midiplayer/build_midiplayer_test.sh
set -e
B=/work/tests/midiplayer
rm -rf $B
mkdir -p $B/sd
T=/src/tests/soundfont
g++ -std=gnu++17 -O1 -g -fsanitize=address,undefined -Wall -Wextra -Wno-unused-parameter -I $T/shim -I /src/win/shim -I /src/include \
    /src/tests/midiplayer/midiplayer_test.cpp /src/src/midiplayer.cpp /src/src/panel.cpp /src/src/midimonitor.cpp \
    $T/host_stubs.cpp $T/hostfs_posix.cpp $T/hostfs_dir.cpp -o $B/midiplayer_test
$B/midiplayer_test $B/sd > $B/log.txt 2>&1 || { grep -v "midiplayer\] " $B/log.txt; exit 1; }
grep -v "\[midiplayer\]" $B/log.txt
