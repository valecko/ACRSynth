#!/bin/sh
# Host testy enginu Pico – nativní g++ v kontejneru mt32pi-build, hlavičky Circle z win/shim.
#  1) pico_test: CPicoSynth s falešnými nástroji (logika variant, zámek, paměť)
#  2) pico_vs_test: CPicoSynth se skutečným Prophet VS (obal, jádro, PicoFaceVS)
# Ostatní skutečné nástroje mají vlastní testy: tests/d50, tests/m1, tests/solina, tests/prophetvs.
#   docker run --rm -v "<repozitář>:/src:ro" -v mt32pi-work:/work mt32pi-build sh /src/tests/pico/build_pico_test.sh
# (svazek mt32pi-work je potřeba jen pro pico_vs_test: hlavičky munt a inih kvůli config.h)
set -e
B=/tmp/picotest
mkdir -p $B/vs
F="-O2 -std=gnu++14 -I /src/win/shim -I /src/include -Wall -Wextra -Wno-unused-parameter"
g++ $F -Werror -c /src/src/synth/picosynth.cpp -o $B/picosynth.o
g++ $F -c /src/src/midimonitor.cpp -o $B/midimonitor.o
g++ $F -c /src/tests/pico/pico_test.cpp -o $B/pico_test.o
g++ $B/picosynth.o $B/midimonitor.o $B/pico_test.o -o $B/pico_test
$B/pico_test

if [ -d /work/hammond/build-munt/include ]; then
    W=/work/hammond
    P=/src/src/synth/prophetvs/picofacevs
    FV="$F -I $W/external/inih -I $W/build-munt/include -I $W/external/munt/mt32emu/src"
    g++ -O2 -std=gnu++17 -w -I $P -c $P/provs_engine.cpp -o $B/vs/provs_engine.o
    g++ -O2 -std=gnu++17 -I /src/include -isystem $P -Wall -Wextra -Werror -c /src/src/synth/prophetvs/prophetvscore.cpp -o $B/vs/prophetvscore.o
    g++ $FV -c /src/src/synth/prophetvssynth.cpp -o $B/vs/prophetvssynth.o
    g++ $FV -Wno-mismatched-new-delete -c /src/tests/pico/pico_vs_test.cpp -o $B/vs/pico_vs_test.o
    g++ $B/picosynth.o $B/midimonitor.o $B/vs/*.o -lm -o $B/pico_vs_test
    $B/pico_vs_test
else
    echo "pico_vs_test SKIPPED: mount the mt32pi-work volume (-v mt32pi-work:/work)"
    exit 1
fi
