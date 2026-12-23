#!/bin/sh
# Překlad a spuštění host testu enginu ADPCM v kontejneru mt32pi-build
# (nativní g++, bez Circle). ROM her netřeba: test si vyrobí syntetické ROM.
#   /src = složka repozitáře (jen čtení), /out = její out\
#   docker run --rm -v "<repozitář>:/src:ro" -v "<repozitář>\out:/out" mt32pi-build sh /src/tests/adpcm/build_adpcm_test.sh
set -e
B=/tmp/adpcmtest
O=${ADPCM_OUT:-/out/adpcm}
mkdir -p $B $O
# Kód enginu se všemi varováními jako chybami
for f in adpcmchips adpcmcore; do
    g++ -O2 -std=gnu++17 -I /src/include -Wall -Wextra -Werror -c /src/src/synth/adpcm/$f.cpp -o $B/$f.o
done
g++ -O2 -std=gnu++17 -I /src/include -Wall -Wextra -c /src/tests/adpcm/adpcm_wav_test.cpp -o $B/adpcm_wav_test.o
g++ $B/*.o -lm -o $B/adpcm_wav_test
$B/adpcm_wav_test $O
