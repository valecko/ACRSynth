#!/bin/sh
# Překlad a spuštění host testu nástroje reface DX (Pico) v kontejneru mt32pi-build (nativní g++, bez Circle).
#   /src = repozitář (jen ke čtení), /out = jeho složka out
#   docker run --rm -v "<repozitář>:/src:ro" -v "<repozitář>\out:/out" mt32pi-build sh /src/tests/refacedx/build_refacedx_test.sh
set -e
B=/tmp/refacedxtest
mkdir -p $B /out/refacedx
P=/src/src/synth/refacedx/picofacedx
# Tabulka továrních hlasů PicoFaceDX (převzatý kód, C++17, bez varování)
g++ -O2 -std=gnu++17 -w -I $P -c $P/presets.cpp -o $B/presets.o
# Vlastní kód: všechna varování jako chyby, hlavičky enginu jako systémové
g++ -O2 -std=gnu++17 -I /src/include -isystem $P -Wall -Wextra -Werror -c /src/src/synth/refacedx/refacedxcore.cpp -o $B/refacedxcore.o
g++ -O2 -std=gnu++17 -I /src/include -isystem $P -Wall -Wextra -c /src/tests/refacedx/refacedx_wav_test.cpp -o $B/refacedx_wav_test.o
g++ $B/*.o -lm -o $B/refacedx_wav_test
$B/refacedx_wav_test /out/refacedx
