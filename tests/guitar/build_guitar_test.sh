#!/bin/sh
# Překlad a spuštění host testu enginu Guitar v kontejneru mt32pi-build (nativní g++, bez Circle).
#   docker run --rm -v "<kořen repozitáře>:/src:ro" -v "<kořen repozitáře>\out\guitar:/out" mt32pi-build sh /src/tests/guitar/build_guitar_test.sh [--quick]
# Jádro src/synth/guitar/*.cpp s -Wall -Wextra -Werror. Demo WAV a CSV odezvy jdou do /out.
set -e
B=/tmp/guitartest
mkdir -p $B /out
F="-O2 -std=c++14 -I /src/include"
for f in /src/src/synth/guitar/*.cpp; do
    g++ $F -Wall -Wextra -Werror -c $f -o $B/$(basename $f .cpp).o
done
g++ $F -Wall -Wextra -c /src/tests/guitar/guitar_test.cpp -o $B/guitar_test.o
g++ $B/*.o -lm -o $B/guitar_test
$B/guitar_test /out "$@"
