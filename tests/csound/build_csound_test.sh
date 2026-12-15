#!/bin/sh
# Překlad a spuštění host testu enginu Csound v kontejneru mt32pi-win (nativní gcc,
# bez Circle; obraz mt32pi-win má flex a bison pro první vygenerování parseru).
#   docker run --rm -v mt32pi-work:/work -v "<kořen repozitáře>:/src:ro" -v "<kořen>\out:/out" mt32pi-win sh /src/tests/csound/build_csound_test.sh
# Csound 7 (docker/fetch_csound.sh do /work/hammond/external/csound) se seznamem
# zdrojů z csound.mk, jádro src/synth/csound/csoundcore.cpp s -Wall -Wextra -Werror.
# Test běží v kopii sdcard/ (/tmp/cssd), .csd se čtou z "csound/<banka>" jako na Pi.
# WAV ukázky jdou do /out/csound_*.wav. Objekty knihovny zůstávají ve svazku
# (/work/hammond/build-csound-test). S parametry "diag <soubor.csd> [nota]" místo testu
# spustí tests/csound/csound_diag.cpp (cesta k .csd relativně k /tmp/cssd).
# S parametry "scan <soubory.csd>" spustí tests/csound/csound_scan.cpp (CSV na stdout,
# WAV do /out), např. kandidáty ze scan_csd.py připojené jako /scan.
set -e
EXT=/work/hammond/external
sh /src/docker/fetch_csound.sh $EXT
B=/work/hammond/build-csound-test
mkdir -p $B
make -s -f /src/tests/csound/csound_lib.mk -j$(nproc) EXT=$EXT OBJ=$B/lib CC=gcc CXX=g++ XFLAGS="-O2"
CSI="-isystem $EXT/csound/include -isystem $EXT/csound-cfg/include"
g++ -O2 -std=c++14 -I /src/include $CSI -Wall -Wextra -Werror -c /src/src/synth/csound/csoundcore.cpp -o $B/csoundcore.o
g++ -O2 -std=c++14 -I /src/include -Wall -Wextra -c /src/tests/csound/csound_test.cpp -o $B/csound_test.o
g++ $B/csound_test.o $B/csoundcore.o $B/lib/libcsound.a -lm -lpthread -o $B/csound_test
rm -rf /tmp/cssd && mkdir -p /tmp/cssd && cp -r /src/sdcard/csound /tmp/cssd/
cd /tmp/cssd
if [ "$1" = diag ]; then
    shift
    g++ -O2 -std=c++14 -I /src/include -Wall -Wextra -c /src/tests/csound/csound_diag.cpp -o $B/csound_diag.o
    g++ $B/csound_diag.o $B/csoundcore.o $B/lib/libcsound.a -lm -lpthread -o $B/csound_diag
    $B/csound_diag "$@"
elif [ "$1" = scan ]; then
    shift
    g++ -O2 -std=c++14 -I /src/include -Wall -Wextra -Werror -c /src/tests/csound/csound_scan.cpp -o $B/csound_scan.o
    g++ $B/csound_scan.o $B/csoundcore.o $B/lib/libcsound.a -lm -lpthread -o $B/csound_scan
    $B/csound_scan /out "$@"
else
    $B/csound_test /out
fi
