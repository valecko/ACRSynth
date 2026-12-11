#!/bin/sh
# Překlad a spuštění host testu enginu GZ-70SP v kontejneru mt32pi-build (nativní g++, bez Circle).
#   MSYS_NO_PATHCONV=1 docker run --rm -v "<kořen repozitáře>:/src:ro" -v "<složka s romsxgm.bin>:/rom:ro" \
#       -v "<kořen>\out:/out" mt32pi-build sh /src/tests/gz70sp/build_gz70sp_test.sh [/rom/ROMSXGM.BIN]
# Bez argumentu jen test bez ROM. Jádro src/synth/gz70sp/*.cpp (port GT913 z MAME,
# CGZ70SPCore) s -Wall -Wextra -Werror a -std=c++14 jako na Pi.
# Výstup: /out/gz70sp_demo.wav
set -e
B=/tmp/gz70sptest
mkdir -p $B
for f in h8/h8 gz70sp/gt913 gz70sp/gt913_sound gz70sp/gz70spcore; do
    g++ -O2 -std=c++14 -I /src/include -Wall -Wextra -Werror -c /src/src/synth/$f.cpp -o $B/$(basename $f).o
done
g++ -O2 -std=c++14 -I /src/include -Wall -Wextra -c /src/tests/gz70sp/gz70sp_test.cpp -o $B/gz70sp_test.o
g++ $B/*.o -lm -o $B/gz70sp_test
if [ -n "$1" ]; then
    $B/gz70sp_test "$1" /out
else
    $B/gz70sp_test --norom
fi
