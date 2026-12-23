#!/bin/sh
# Host testy enginu Pico – nativní g++ v kontejneru mt32pi-build, hlavičky Circle z win/shim.
#  1) pico_test: CPicoSynth s falešnými nástroji (logika variant, zámek, paměť)
#  2) pico_vs_test: CPicoSynth se skutečným Prophet VS (obal, jádro, PicoFaceVS)
#  3) pico_jv_test: CPicoSynth se skutečným JV-880 (obal, jádro, PicoFaceJV); bez ROM
#     jen chybějící ROM, s ROM uživatele v /roms (jen ke čtení) i přepínání a presety
#  4) pico_juno_test: CPicoSynth se skutečným Juno-60 (obal, PicoFaceJ6) a nástroj přímo:
#     presety, 6 hlasů, knoby, úrovně 56 patchů, zátěž CPU; WAV do /out, je-li připojená
#  5) pico_dx_test: CPicoSynth se skutečným reface DX (obal, jádro, PicoFaceDX)
#  6) pico_refacecp_test: CPicoSynth se skutečným reface CP (obal, PicoFaceCP, Rd I z mda-lv2)
#     a nástroj přímo: bez sad na kartě jen Rd I, se sadami (/sets = složka refacecp
#     z tests/pico/make_refacecp_sets.py) všech 6 typů, presety, efekty, úrovně, zátěž; WAV do /out/refacecp
#  7) pico_obx_test: CPicoSynth se skutečným OB-X (obal, PicoFaceOB) a nástroj přímo: kategorie,
#     351 patchů, ladění, hlasy, knoby, úrovně, zátěž; WAV do /out/obx; pak zátěž s 8/12/16 hlasy
#  8) pico_refaceyc_test: CPicoSynth se skutečným reface YC (obal, PicoFaceYC) a nástroj přímo:
#     ladění, stopy, CC, hlasy, registrace, převzorkování, zátěž; WAV do /out/refaceyc
#  9) pico_mellotron_test: CPicoSynth se skutečným Mellotronem (obal, PicoFaceMT); bez pásek jen
#     chybějící data, s páskami (/tapes = složka tape z tests/tape/make_ccby_sets.py) načtení,
#     shoda s původní bankou PicoFaceMT (/mtdata = její src/data), ladění, volič, CC, zátěž; WAV do /out/mellotron
# 10) pico_rd_test: CPicoSynth se skutečným RD (obal, PicoFaceRD, převod ROM přes jádro MKS-20); bez ROM
#     jen chybějící ROM, se syntetickou sadou (/rdfake = výstup tests/pico/make_rd_fake_roms.py:
#     roms + ref) shoda převodu v C++ s originálními skripty tools/rd_extract, presety, MIDI, zátěž
# 11) pico_minimoog_test: CPicoSynth se skutečným Minimoogem (obal, PicoFaceMD) a nástroj přímo:
#     ladění přes převzorkování, mono, bend, sustain, CC, úrovně 25 presetů, zátěž; WAV do /out/minimoog
# Ostatní skutečné nástroje mají vlastní testy: tests/d50, tests/m1, tests/solina, tests/prophetvs.
#   docker run --rm -v "<repozitář>:/src:ro" -v mt32pi-work:/work [-v "D:\Sources\CPP\ACRSynth\archive\roms\jv880:/roms:ro"] [-v "<repozitář>\out\juno60:/out"] [-v "<složka refacecp>:/sets:ro"] mt32pi-build sh /src/tests/pico/build_pico_test.sh
# (svazek mt32pi-work je potřeba jen pro pico_vs_test: hlavičky munt a inih kvůli config.h)
set -e
B=/tmp/picotest
mkdir -p $B/vs $B/jv $B/juno $B/dx $B/cp $B/obx $B/yc $B/mt $B/rd $B/md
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

    U=/src/src/synth/juno60/picofacej6
    for f in juno juno_fx juno_params juno_presets; do
        g++ -O2 -std=gnu++17 -w -I $U -c $U/juno/$f.cpp -o $B/juno/$f.o
    done
    g++ $FV -std=gnu++17 -Werror -I $U -c /src/src/synth/juno60synth.cpp -o $B/juno/juno60synth.o
    g++ $FV -Wno-mismatched-new-delete -c /src/tests/pico/pico_juno_test.cpp -o $B/juno/pico_juno_test.o
    g++ $B/picosynth.o $B/midimonitor.o $B/juno/*.o -lm -o $B/pico_juno_test
    if [ -d /out ]; then $B/pico_juno_test /out; else $B/pico_juno_test; fi

    D=/src/src/synth/refacedx/picofacedx
    g++ -O2 -std=gnu++17 -w -I $D -c $D/presets.cpp -o $B/dx/presets.o
    g++ -O2 -std=gnu++17 -I /src/include -isystem $D -Wall -Wextra -Werror -c /src/src/synth/refacedx/refacedxcore.cpp -o $B/dx/refacedxcore.o
    g++ $FV -Werror -c /src/src/synth/refacedxsynth.cpp -o $B/dx/refacedxsynth.o
    g++ $FV -Wno-mismatched-new-delete -c /src/tests/pico/pico_dx_test.cpp -o $B/dx/pico_dx_test.o
    g++ $B/picosynth.o $B/midimonitor.o $B/dx/*.o -lm -o $B/pico_dx_test
    $B/pico_dx_test

    C=/src/src/synth/refacecp/picofacecp
    CI="-I $C/include -I $C/effects"
    g++ -O2 -std=gnu++17 -w $CI -idirafter $W/external/mda-lv2/src -c $C/src/mdaEPiano.cpp -o $B/cp/mdaEPiano.o
    g++ $FV -std=gnu++17 -Werror $CI -c /src/src/synth/refacecpsynth.cpp -o $B/cp/refacecpsynth.o
    g++ $FV -std=gnu++17 -Wno-mismatched-new-delete -c /src/tests/pico/pico_refacecp_test.cpp -o $B/cp/pico_refacecp_test.o
    g++ $B/picosynth.o $B/midimonitor.o $B/cp/*.o -lm -o $B/pico_refacecp_test
    $B/pico_refacecp_test
    if [ -d /sets ]; then
        OUT=; if [ -d /out ]; then mkdir -p /out/refacecp; OUT=/out/refacecp; fi
        $B/pico_refacecp_test /sets $OUT
    fi

    O=/src/src/synth/obx/picofaceob
    OI="-I $O/include"
    g++ -O2 -std=gnu++17 -w $OI -c $O/src/OB_Engine.cpp -o $B/obx/OB_Engine.o
    g++ $FV -std=gnu++17 -Werror $OI -c /src/src/synth/obxpicosynth.cpp -o $B/obx/obxpicosynth.o
    g++ $FV -std=gnu++17 -Wno-mismatched-new-delete -c /src/tests/pico/pico_obx_test.cpp -o $B/obx/pico_obx_test.o
    g++ $B/picosynth.o $B/midimonitor.o $B/obx/*.o -lm -o $B/pico_obx_test
    OUT=; if [ -d /out ]; then mkdir -p /out/obx; OUT=/out/obx; fi
    $B/pico_obx_test $OUT
    # polyfonie: stejný test přeložený s víc hlasy, jen zátěž CPU
    for V in 6 12 16; do
        mkdir -p $B/obx$V
        g++ -O2 -std=gnu++17 -w $OI -DPICOFACEOB_MAX_VOICES=$V -c $O/src/OB_Engine.cpp -o $B/obx$V/OB_Engine.o
        g++ $FV -std=gnu++17 $OI -DPICOFACEOB_MAX_VOICES=$V -c /src/src/synth/obxpicosynth.cpp -o $B/obx$V/obxpicosynth.o
        g++ $B/picosynth.o $B/midimonitor.o $B/obx$V/*.o $B/obx/pico_obx_test.o -lm -o $B/pico_obx_test$V
        $B/pico_obx_test$V --cpu
    done

    Y=/src/src/synth/refaceyc/picofaceyc
    YI="-isystem $Y/include -isystem $Y/include/yc_engine -isystem $Y/effects"
    g++ $FV -std=gnu++17 -Werror $YI -c /src/src/synth/refaceycsynth.cpp -o $B/yc/refaceycsynth.o
    g++ $FV -std=gnu++17 -Wno-mismatched-new-delete -c /src/tests/pico/pico_refaceyc_test.cpp -o $B/yc/pico_refaceyc_test.o
    g++ $B/picosynth.o $B/midimonitor.o $B/yc/*.o -lm -o $B/pico_refaceyc_test
    OUT=; if [ -d /out ]; then mkdir -p /out/refaceyc; OUT=/out/refaceyc; fi
    $B/pico_refaceyc_test $OUT
    # polyfonie: stejný test s víc hlasy (reface YC má 128), jen zátěž CPU
    for V in 32 64; do
        mkdir -p $B/yc$V
        g++ $FV -std=gnu++17 $YI -DPICOFACEYC_MAX_VOICES=$V -c /src/src/synth/refaceycsynth.cpp -o $B/yc$V/refaceycsynth.o
        g++ $B/picosynth.o $B/midimonitor.o $B/yc$V/*.o $B/yc/pico_refaceyc_test.o -lm -o $B/pico_refaceyc_test$V
        $B/pico_refaceyc_test$V --cpu
    done

    M=/src/src/synth/mellotron/picofacemt
    for f in engine mello_click; do g++ -O2 -std=gnu++17 -w -I $M/include -c $M/src/$f.cpp -o $B/mt/$f.o; done
    g++ $FV -std=gnu++17 -Werror -I $M/include -c /src/src/synth/mellotronsynth.cpp -o $B/mt/mellotronsynth.o
    MTREF=
    if [ -d /mtdata ]; then
        # původní banka PicoFaceMT (jen pole pásek, bez mello_bank.cpp) pro porovnání s načtenými WAV
        mkdir -p $B/mtref
        for f in /mtdata/mello_*_*.cpp; do g++ -O1 -std=gnu++17 -w -I $M/include -I /mtdata -c $f -o $B/mtref/$(basename $f .cpp).o; done
        MTREF="-DMELLO_REFERENCE -I /mtdata"
    fi
    g++ $FV -std=gnu++17 -Wno-mismatched-new-delete -I $M/include $MTREF -c /src/tests/pico/pico_mellotron_test.cpp -o $B/mt/pico_mellotron_test.o
    g++ $B/picosynth.o $B/midimonitor.o $B/mt/*.o $( [ -n "$MTREF" ] && echo $B/mtref/*.o ) -lm -o $B/pico_mellotron_test
    $B/pico_mellotron_test
    if [ -d /tapes ]; then
        OUT=; if [ -d /out ]; then mkdir -p /out/mellotron; OUT=/out/mellotron; fi
        $B/pico_mellotron_test /tapes $OUT
    fi

    RDD=/src/src/synth/rd/picofacerd
    for f in rd_new_engine rd_effects; do g++ -O2 -std=gnu++17 -w -I $RDD/include -I $RDD/include/rd_engine -I $RDD/effects -c $RDD/src/$f.cpp -o $B/rd/$f.o; done
    for f in mcu spaced sound_chip; do g++ -O2 -std=gnu++14 -w -I /src/include -c /src/src/synth/mks20/$f.cpp -o $B/rd/$f.o; done
    g++ $F -Werror -Wno-missing-field-initializers -c /src/src/synth/mks20/mks20core.cpp -o $B/rd/mks20core.o
    g++ $F -Werror -c /src/src/synth/rdpicodata.cpp -o $B/rd/rdpicodata.o
    g++ $FV -std=gnu++17 -Werror -isystem $RDD/include -isystem $RDD/include/rd_engine -c /src/src/synth/rdpicosynth.cpp -o $B/rd/rdpicosynth.o
    g++ $FV -std=gnu++17 -Wno-mismatched-new-delete -c /src/tests/pico/pico_rd_test.cpp -o $B/rd/pico_rd_test.o
    g++ $B/picosynth.o $B/midimonitor.o $B/rd/*.o -lm -lpthread -o $B/pico_rd_test
    $B/pico_rd_test
    if [ -d /rdfake ]; then
        OUT=; if [ -d /out ]; then mkdir -p /out/rd; OUT=/out/rd; fi
        $B/pico_rd_test /rdfake/roms /rdfake/ref $OUT
    fi

    MD=/src/src/synth/minimoog/picofacemd
    MDF="-std=gnu++17 -I $MD/include -DMOOG_HOST_BUILD -DSAMPLES_PER_BUFFER=64"
    for f in moog moog_fx moog_params moog_presets moog_voice; do g++ -O2 $MDF -w -c $MD/src/$f.cpp -o $B/md/$f.o; done
    g++ $FV $MDF -Werror -c /src/src/synth/minimoogsynth.cpp -o $B/md/minimoogsynth.o
    g++ $FV $MDF -Wno-mismatched-new-delete -c /src/tests/pico/pico_minimoog_test.cpp -o $B/md/pico_minimoog_test.o
    g++ $B/picosynth.o $B/midimonitor.o $B/md/*.o -lm -o $B/pico_minimoog_test
    OUT=; if [ -d /out ]; then mkdir -p /out/minimoog; OUT=/out/minimoog; fi
    $B/pico_minimoog_test $OUT
else
    echo "pico_vs_test SKIPPED: mount the mt32pi-work volume (-v mt32pi-work:/work)"
    exit 1
fi
