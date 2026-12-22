#!/bin/sh
# Překlad a spuštění host testu enginu Prophet-5 / Six-Trak v kontejneru mt32pi-build
# (nativní g++, bez Circle). Engine nepotřebuje ROM.
#   /src = složka repozitáře (jen čtení), /out = její out\
#   docker run --rm -v "<repozitář>:/src:ro" -v "<repozitář>\out:/out" mt32pi-build sh /src/tests/prophet5/build_prophet5_test.sh
set -e
B=/tmp/prophet5test
O=${PROPHET5_OUT:-/out/prophet5}
mkdir -p $B $O
# Kód enginu se všemi varováními jako chybami
g++ -O2 -std=gnu++17 -I /src/include -Wall -Wextra -Werror -c /src/src/synth/prophet5/prophet5core.cpp -o $B/prophet5core.o
g++ -O2 -std=gnu++17 -I /src/include -Wall -Wextra -c /src/tests/prophet5/prophet5_wav_test.cpp -o $B/prophet5_wav_test.o
g++ $B/*.o -lm -o $B/prophet5_wav_test
$B/prophet5_wav_test $O
