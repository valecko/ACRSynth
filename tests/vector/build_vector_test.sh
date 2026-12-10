#!/bin/sh
# Překlad a spuštění host testu enginu Vector v kontejneru mt32pi-build (nativní g++, bez Circle).
#   docker run --rm -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\out:/out" mt32pi-build sh /src/tests/vector/build_vector_test.sh
# Jádro src/synth/vector/*.cpp (vlastní kód, bez knihoven) s -Wall -Wextra -Werror.
# Demo WAV jde do /out/vector_demo.wav.
set -e
B=/tmp/vectortest
mkdir -p $B
F="-O2 -std=c++14 -I /src/include"
for f in /src/src/synth/vector/*.cpp; do
    g++ $F -Wall -Wextra -Werror -c $f -o $B/$(basename $f .cpp).o
done
g++ $F -Wall -Wextra -c /src/tests/vector/vector_test.cpp -o $B/vector_test.o
g++ $B/*.o -lm -o $B/vector_test
$B/vector_test /out
