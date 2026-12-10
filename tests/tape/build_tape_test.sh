#!/bin/sh
# Překlad a spuštění host testu enginu Tape v kontejneru mt32pi-build (nativní g++, bez Circle).
#   docker run --rm -v "<worktree>:/src:ro" -v "<worktree>\out:/out" mt32pi-build sh /src/tests/tape/build_tape_test.sh
# Jádro src/synth/tape/tapecore.cpp + načítání WAV src/synth/granular/granularwav.cpp
# (vlastní kód) s -Wall -Wextra -Werror. Demo WAV jde do /out/tape_demo.wav.
set -e
B=/tmp/tapetest
mkdir -p $B
F="-O2 -std=c++14 -I /src/include"
for f in /src/src/synth/tape/tapecore.cpp /src/src/synth/granular/granularwav.cpp; do
    g++ $F -Wall -Wextra -Werror -c $f -o $B/$(basename $f .cpp).o
done
g++ $F -Wall -Wextra -c /src/tests/tape/tape_test.cpp -o $B/tape_test.o
g++ $B/*.o -lm -o $B/tape_test
$B/tape_test /out
