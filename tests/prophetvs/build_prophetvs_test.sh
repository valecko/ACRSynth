#!/bin/sh
# Překlad a spuštění host testu enginu Prophet VS v kontejneru mt32pi-build (nativní g++, bez Circle).
#   /src = repozitář (jen ke čtení), /out = jeho složka out
#   docker run --rm -v "<repozitář>:/src:ro" -v "<repozitář>\out:/out" mt32pi-build sh /src/tests/prophetvs/build_prophetvs_test.sh
set -e
B=/tmp/prophetvstest
mkdir -p $B /out/prophetvs
P=/src/src/synth/prophetvs/picofacevs
# PicoFaceVS (převzatý kód, C++17, bez varování)
g++ -O2 -std=gnu++17 -w -I $P -c $P/provs_engine.cpp -o $B/provs_engine.o
# Vlastní kód: všechna varování jako chyby, hlavičky enginu jako systémové
g++ -O2 -std=gnu++17 -I /src/include -isystem $P -Wall -Wextra -Werror -c /src/src/synth/prophetvs/prophetvscore.cpp -o $B/prophetvscore.o
g++ -O2 -std=gnu++17 -I /src/include -isystem $P -Wall -Wextra -c /src/tests/prophetvs/prophetvs_wav_test.cpp -o $B/prophetvs_wav_test.o
g++ $B/*.o -lm -o $B/prophetvs_wav_test
$B/prophetvs_wav_test /out/prophetvs
