#!/bin/sh
# Kontrola skutečných sad pásků (tests/tape/tape_scan.cpp) v kontejneru mt32pi-build.
#   docker run --rm -v "<worktree>\out:/out" -v "<worktree>:/src:ro" mt32pi-build sh /src/tests/tape/build_tape_scan.sh [3]
# Sady čte z /out/win/tape (jako Windows verze), ukázky zapíše do /out/tape_scan/<sada>.wav.
# Volitelný argument 3 = middle_c_octave 3 (C3 = nota 60).
set -e
B=/tmp/tapescan
mkdir -p $B
F="-O2 -std=c++14 -I /src/include"
g++ $F -Wall -Wextra -Werror /src/src/synth/tape/tapecore.cpp /src/src/synth/granular/granularwav.cpp \
    /src/tests/tape/tape_scan.cpp -o $B/tape_scan
$B/tape_scan /out/win/tape /out/tape_scan ${1:-4}
