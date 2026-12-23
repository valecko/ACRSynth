#!/bin/sh
# Host testy enginu Pico – nativní g++ v kontejneru mt32pi-build, hlavičky Circle z win/shim.
#  1) pico_test: CPicoSynth s falešnými nástroji (logika variant, zámek, paměť)
#  2) pico_vs_test: CPicoSynth se skutečným Prophet VS (obal, jádro, PicoFaceVS)
#  3) pico_jv_test: CPicoSynth se skutečným JV-880 (obal, jádro, PicoFaceJV); bez ROM
#     jen chybějící ROM, s ROM uživatele v /roms (jen ke čtení) i přepínání a presety
#  4) pico_dx_test: CPicoSynth se skutečným reface DX (obal, jádro, PicoFaceDX)
# Ostatní skutečné nástroje mají vlastní testy: tests/d50, tests/m1, tests/solina, tests/prophetvs.
#   docker run --rm -v "<repozitář>:/src:ro" -v mt32pi-work:/work [-v "D:\Sources\CPP\ACRSynth\archive\roms\jv880:/roms:ro"] mt32pi-build sh /src/tests/pico/build_pico_test.sh
# (svazek mt32pi-work je potřeba jen pro pico_vs_test: hlavičky munt a inih kvůli config.h)
set -e
B=/tmp/picotest
mkdir -p $B/vs $B/jv $B/dx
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

    J=/src/src/synth/jvpico/picofacejv
    g++ -O2 -std=gnu++14 -w -I $J -c $J/jv_engine/jv_engine.cpp -o $B/jv/jv_engine.o
    g++ -O2 -std=gnu++14 -I /src/include -I $J -Wall -Wextra -Werror -c /src/src/synth/jvpico/jvpicocore.cpp -o $B/jv/jvpicocore.o
    g++ $FV -Werror -c /src/src/synth/jvpicosynth.cpp -o $B/jv/jvpicosynth.o
    g++ $FV -Wno-mismatched-new-delete -c /src/tests/pico/pico_jv_test.cpp -o $B/jv/pico_jv_test.o
    g++ $B/picosynth.o $B/midimonitor.o $B/jv/*.o -lm -o $B/pico_jv_test
    if [ -f /roms/jv880_rom2.bin ]; then $B/pico_jv_test /roms; else $B/pico_jv_test; fi

    D=/src/src/synth/refacedx/picofacedx
    g++ -O2 -std=gnu++17 -w -I $D -c $D/presets.cpp -o $B/dx/presets.o
    g++ -O2 -std=gnu++17 -I /src/include -isystem $D -Wall -Wextra -Werror -c /src/src/synth/refacedx/refacedxcore.cpp -o $B/dx/refacedxcore.o
    g++ $FV -Werror -c /src/src/synth/refacedxsynth.cpp -o $B/dx/refacedxsynth.o
    g++ $FV -Wno-mismatched-new-delete -c /src/tests/pico/pico_dx_test.cpp -o $B/dx/pico_dx_test.o
    g++ $B/picosynth.o $B/midimonitor.o $B/dx/*.o -lm -o $B/pico_dx_test
    $B/pico_dx_test
else
    echo "pico_vs_test SKIPPED: mount the mt32pi-work volume (-v mt32pi-work:/work)"
    exit 1
fi
