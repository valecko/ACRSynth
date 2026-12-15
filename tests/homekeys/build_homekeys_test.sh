#!/bin/sh
# Překlad a spuštění host testu enginu Home Keys v kontejneru mt32pi-build (nativní g++, bez Circle).
#   MSYS_NO_PATHCONV=1 docker run --rm -v "<kořen repozitáře>:/src:ro" -v "<složka s ROM>:/rom:ro" \
#       -v "<kořen>\out\homekeys:/out" mt32pi-build sh /src/tests/homekeys/build_homekeys_test.sh [/rom [model]]
# Bez argumentu jen test bez ROM. ROM ve složce mají názvy jako v MAME (README_HOMEKEYS.md).
# Jádro (port GT913 z MAME sdílený s GZ-70SP, CHomeKeysCore) s -Wall -Wextra -Werror a -std=c++14 jako na Pi.
# Výstup: /out/homekeys_<model>.wav
set -e
B=/tmp/homekeystest
mkdir -p $B
for f in h8/h8 gz70sp/gt913 gz70sp/gt913_sound homekeys/homekeyscore homekeys/homekeysnames; do
    g++ -O2 -std=c++14 -I /src/include -Wall -Wextra -Werror -c /src/src/synth/$f.cpp -o $B/$(basename $f).o
done
g++ -O2 -std=c++14 -I /src/include -Wall -Wextra -c /src/tests/homekeys/homekeys_test.cpp -o $B/homekeys_test.o
g++ $B/*.o -lm -o $B/homekeys_test
if [ -n "$1" ]; then
    $B/homekeys_test "$1" /out $2
else
    $B/homekeys_test --norom
fi
