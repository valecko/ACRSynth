#!/bin/sh
# Host test enginu Pico (CPicoSynth s falešnými nástroji) – nativní g++ v kontejneru
# mt32pi-build, hlavičky Circle z win/shim. Skutečné nástroje: tests/d50, tests/m1, tests/solina.
#   docker run --rm -v "<repozitář>:/src:ro" mt32pi-build sh /src/tests/pico/build_pico_test.sh
set -e
B=/tmp/picotest
mkdir -p $B
F="-O2 -std=gnu++14 -I /src/win/shim -I /src/include -Wall -Wextra -Wno-unused-parameter"
g++ $F -Werror -c /src/src/synth/picosynth.cpp -o $B/picosynth.o
g++ $F -c /src/src/midimonitor.cpp -o $B/midimonitor.o
g++ $F -c /src/tests/pico/pico_test.cpp -o $B/pico_test.o
g++ $B/*.o -o $B/pico_test
$B/pico_test
