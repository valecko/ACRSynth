#!/bin/sh
# Build and run the JV-880 host test inside the mt32pi-build container (native g++).
#   /src  = D:\Sources\CPP\ACRSynth (read-only), /out = D:\Sources\CPP\ACRSynth\out
#   /roms = D:\Sources\CPP\ACRSynth\archive\roms\jv880 (read-only, the user's Roland ROMs)
# Mini-JV880 comes from the clone in /work/hammond (see docker/build_hammond.sh).
#   docker run --rm -v mt32pi-work:/work -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\out:/out" \
#     -v "D:\Sources\CPP\ACRSynth\archive\roms\jv880:/roms:ro" mt32pi-build sh /src/tests/jv880/build_jv880_test.sh
set -e
J=/work/hammond/external/mini-jv880/src
B=/tmp/jv880test
mkdir -p $B

g++ -O2 -std=c++14 -w -include /src/include/jv880compat/jv880_prefix.h \
    -I /src/tests/jv880/compat -I /src/include -iquote $J \
    $J/emulator/mcu.cpp $J/emulator/mcu_opcodes.cpp $J/emulator/pcm.cpp $J/emulator/lcd.cpp \
    /src/src/synth/jv880/jv880core.cpp /src/tests/jv880/jv880_wav_test.cpp -o $B/jv880_wav_test

$B/jv880_wav_test /roms /out/jv880_test.wav
