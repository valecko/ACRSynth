#!/bin/sh
# Build and run the SC-55 (Nuked-SC55) host test inside the mt32pi-build container
# (native g++, no Circle).
#   /src  = D:\Sources\CPP\ACRSynth (read-only), /out = D:\Sources\CPP\ACRSynth\out
#   /roms = D:\Sources\CPP\ACRSynth\out\win\sc55 (read-only, the user's Roland ROMs –
#           only read, never copied)
#   docker run --rm -v mt32pi-work:/work -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\out:/out" \
#     -v "D:\Sources\CPP\ACRSynth\out\win\sc55:/roms:ro" mt32pi-build sh /src/tests/sc55/build_sc55_test.sh
# Without /roms the test checks only the clean failure without ROMs (exit code 1).
# Nuked-SC55 comes from /work/hammond/external (docker/build_hammond.sh clones it;
# cloned here too if missing, same pinned commit).
set -e
W=/work/hammond/external
NUKEDSC55_SHA=0410d61474da6c013761625e2e27e4cf7643d2e0
B=/tmp/sc55test
mkdir -p $B

if [ ! -f $W/Nuked-SC55/src/mcu.cpp ]; then
    git clone -q https://github.com/nukeykt/Nuked-SC55.git $W/Nuked-SC55
fi
git -C $W/Nuked-SC55 checkout -q $NUKEDSC55_SHA

N=$W/Nuked-SC55/src
CXX="g++ -O2 -std=c++14 -I /src/include"
# Emulator: unchanged upstream sources inside namespace NukedSC55 (third-party code: -w).
# $1 = extra flags, $2 = output name. NUKEDSC55_REFERENCE = without the ACRSynth
# speed-ups (upstream TIMER_Clock, MCU_Interrupt_Handle in every instruction).
build() {
    mkdir -p $B/$2
    for f in mcu interrupt opcodes timer submcu pcm; do
        $CXX $1 -w -iquote $N -iquote /src/include/sc55compat -c /src/src/synth/sc55/sc55emu_$f.cpp -o $B/$2/sc55emu_$f.o
    done
    $CXX $1 -Wall -Wextra -Werror -c /src/src/synth/sc55/sc55core.cpp -o $B/$2/sc55core.o
    $CXX $1 -Wall -Wextra -c /src/tests/sc55/sc55_wav_test.cpp -o $B/$2/sc55_wav_test.o
    $CXX $1 $B/$2/*.o -o $B/$2/sc55_wav_test
}
build "" fast
$B/fast/sc55_wav_test /roms /out

# SC55_PROFILE=1: gprof flat profile of the emulator (with SC55_ONLY=<model>)
if [ -n "$SC55_PROFILE" ]; then
    build "-pg" prof
    (cd $B/prof && ./sc55_wav_test /roms $B/prof > /dev/null && gprof -b -p ./sc55_wav_test gmon.out | head -25)
fi

# SC55_REFERENCE=1: the same test without the speed-ups, WAVs must be identical
if [ -n "$SC55_REFERENCE" ]; then
    build "-DNUKEDSC55_REFERENCE" ref
    mkdir -p $B/refout
    $B/ref/sc55_wav_test /roms $B/refout | grep -E "CPU|==" || true
    for f in $B/refout/*.wav; do
        cmp -s $f /out/$(basename $f) && echo "identical: $(basename $f)" || { echo "DIFFERENT: $(basename $f)"; exit 1; }
    done
fi
