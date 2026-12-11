#!/bin/sh
# Překlad a spuštění host testu enginu TX81Z v kontejneru mt32pi-build (nativní g++, bez Circle).
#   docker run --rm -v mt32pi-work-tx81z:/work:ro -v "<kořen repozitáře>:/src:ro" -v "<kořen>\out:/out" mt32pi-build sh /src/tests/tx81z/build_tx81z_test.sh
# ymfm (BSD-3) z /work/hammond/external/ymfm (stejný commit jako submodul external/ymfm):
# ymfm_opm.cpp samostatně, OPZ přes src/synth/tx81z/tx81zymfm.cpp (oprava pevné
# frekvence, -w jako cizí kód); ostatní jádro src/synth/tx81z/*.cpp s -Wall -Wextra -Werror.
# Výstup: /out/tx81z_opz.wav, /out/tx81z_opp.wav, /out/tx81z_test_vmem.syx, /out/tx81z_test_fb01.syx
set -e
YMFM=${YMFM:-/work/hammond/external/ymfm/src}
B=/tmp/tx81ztest
mkdir -p $B
g++ -O2 -std=c++14 -I $YMFM -c $YMFM/ymfm_opm.cpp -o $B/ymfm_opm.o
g++ -O2 -std=c++14 -isystem $YMFM -w -c /src/src/synth/tx81z/tx81zymfm.cpp -o $B/tx81zymfm.o
for f in tx81zcore tx81zvoice; do
    g++ -O2 -std=c++14 -I /src/include -isystem $YMFM -Wall -Wextra -Werror -c /src/src/synth/tx81z/$f.cpp -o $B/$f.o
done
g++ -O2 -std=c++14 -I /src/include -Wall -Wextra -c /src/tests/tx81z/tx81z_test.cpp -o $B/tx81z_test.o
g++ $B/*.o -lm -o $B/tx81z_test
$B/tx81z_test /out
