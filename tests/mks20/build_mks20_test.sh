#!/bin/sh
# Překlad a spuštění host testu enginu MKS-20 v kontejneru mt32pi-build (nativní g++, bez Circle).
#   /src = kořen repozitáře (jen čtení), /out = složka out, /roms = volitelně složka s ROM
#   tests\mks20\run_mks20_test.ps1 připojí složky a spustí tento skript.
set -e
B=/tmp/mks20test
mkdir -p $B /out/mks20
S=/src/src/synth/mks20
F="-O2 -std=c++14 -I /src/include"
# Převzatý kód librdpiano / SpaceD bez varování (jako v Kernel.mk), vlastní jádro s -Werror
for f in mcu sound_chip spaced; do
    g++ $F -w -c $S/$f.cpp -o $B/$f.o
done
# mcu.h (librdpiano) inicializuje PAIR jako {0,0}
g++ $F -Wall -Wextra -Werror -Wno-missing-field-initializers -c $S/mks20core.cpp -o $B/mks20core.o
g++ $F -Wall -Wextra -c /src/tests/mks20/mks20_test.cpp -o $B/mks20_test.o
g++ $B/*.o -lm -o $B/mks20_test

if [ -d /roms ]; then
    $B/mks20_test /out/mks20 /roms
else
    $B/mks20_test /out/mks20
fi
