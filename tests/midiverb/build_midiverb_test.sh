#!/bin/sh
# Překlad a spuštění host testu enginu MIDIverb v kontejneru mt32pi-build (nativní g++, bez Circle).
#   /src  = složka repozitáře (jen čtení), /out = její out\
#   /roms = volitelná složka s ROM mikrokódu (mvobj_2-6-86.u51, midifex_7-17-86.u51),
#           např. archive\roms\midiverb; tests\midiverb\run_midiverb_test.ps1 ji připojí.
set -e
B=/tmp/midiverbtest
O=${MIDIVERB_OUT:-/out/midiverb}
mkdir -p $B $O
S=/src/src/synth/midiverb
# Kód enginu se všemi varováními jako chybami
for f in midiverbdsp midiverbcore; do
    g++ -O2 -std=gnu++17 -I /src/include -Wall -Wextra -Werror -c $S/$f.cpp -o $B/$f.o
done
g++ -O2 -std=gnu++17 -I /src/include -Wall -Wextra -c /src/tests/midiverb/midiverb_wav_test.cpp -o $B/midiverb_wav_test.o
g++ $B/*.o -lm -o $B/midiverb_wav_test

if [ -d /roms ]; then
    $B/midiverb_wav_test $O /roms
else
    $B/midiverb_wav_test $O
fi
