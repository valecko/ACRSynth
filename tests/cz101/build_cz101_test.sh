#!/bin/sh
# Překlad a spuštění host testu enginu CZ-101 v kontejneru mt32pi-build (nativní g++, bez Circle).
#   MSYS_NO_PATHCONV=1 docker run --rm -v "<kořen repozitáře>:/src:ro" -v "<kořen>\out:/out" mt32pi-build sh /src/tests/cz101/build_cz101_test.sh
# Jádro src/synth/cz101/*.cpp (port uPD933 z MAME, MIDI vrstva, SysEx) s -Wall -Wextra -Werror
# a -std=c++14 jako na Pi.
# Výstup: /out/cz101_demo.wav, /out/cz101_test_bank.syx
set -e
B=/tmp/cz101test
mkdir -p $B
for f in upd933 cz101core cz101voice; do
    g++ -O2 -std=c++14 -I /src/include -Wall -Wextra -Werror -c /src/src/synth/cz101/$f.cpp -o $B/$f.o
done
g++ -O2 -std=c++14 -I /src/include -Wall -Wextra -c /src/tests/cz101/cz101_test.cpp -o $B/cz101_test.o
g++ $B/*.o -lm -o $B/cz101_test
$B/cz101_test /out
