#!/bin/sh
# Fetch the 86Box sources of the SoundScape and OPL4 engines into <external dir>/86Box
# (shallow sparse checkout of a pinned commit, GPL-2.0-or-later):
#   src/sound/musashi/       Musashi 68000 core (MIT), vendored by 86Box
#   src/sound/snd_es5506.c   ES5506 OTTO (MAME BSD-3-Clause, C port by 86Box)
#   src/sound/snd_sscape.c   board emulation (reference of src/synth/soundscape/sscapecore.cpp)
#   src/include/86box/snd_es5506.h
#   src/sound/midi_opl4.c    OPL4 GM player (reference of src/synth/opl4/opl4core.cpp)
#   src/sound/midi_opl4_yrw801.c, yrw801.h   YRW801 instrument tables (compiled unchanged)
#   src/include/86box/opl4_defines.h         OPL4 register names (RoboPlay)
# Used by docker/build_hammond.sh, win/build_win.sh and tests/soundscape, tests/opl4.
#   sh fetch_86box.sh /work/hammond/external
set -e
B86_SHA=397e850f8360f6b9fbadfc4f6ec2ebe85a61a1ab
D=$1/86Box

if [ ! -f $D/src/sound/musashi/m68kcpu.c ] || [ ! -f $D/src/sound/midi_opl4_yrw801.c ] || \
   [ "$(git -C $D rev-parse HEAD 2>/dev/null)" != "$B86_SHA" ]; then
    rm -rf $D
    git init -q $D
    git -C $D remote add origin https://github.com/86Box/86Box.git
    git -C $D sparse-checkout set --no-cone '/src/sound/musashi/' '/src/sound/snd_es5506.c' '/src/sound/snd_sscape.c' \
        '/src/include/86box/snd_es5506.h' '/src/sound/midi_opl4.c' '/src/sound/midi_opl4_yrw801.c' \
        '/src/sound/yrw801.h' '/src/include/86box/opl4_defines.h' '/COPYING'
    git -C $D fetch -q --depth 1 --filter=blob:none origin $B86_SHA
    git -C $D checkout -q FETCH_HEAD
fi
