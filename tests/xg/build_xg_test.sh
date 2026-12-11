#!/bin/sh
# Překlad a spuštění host testu enginu XG v kontejneru mt32pi-build (nativní g++, bez Circle).
#   MSYS_NO_PATHCONV=1 docker run --rm -v "<kořen repozitáře>:/src:ro" -v "<kořen>\archive\roms\xg:/rom:ro" \
#       -v "<kořen>\out\xg:/out" mt32pi-build sh /src/tests/xg/build_xg_test.sh [/rom [db50xg|mu10|mu50]]
# Bez argumentu jen test bez ROM. Jádro (sdílené H8/300H src/synth/h8/h8*.cpp, port
# H8/3002/3003 a SWP00 z MAME, CXGCore) s -Wall -Wextra -Werror a -std=c++14 jako na Pi.
# Výstup: /out/xg_demo_<model>.wav
set -e
B=/tmp/xgtest
mkdir -p $B
for f in h8/h8 h8/h8h xg/xgcpu xg/swp00 xg/xgcore; do
    W="-Wall -Wextra -Werror"
    # převzatý SWP00 má upstreamová varování signed/unsigned
    [ $f = xg/swp00 ] && W="$W -Wno-sign-compare -Wno-unused-parameter"
    g++ -O2 -std=c++14 -I /src/include $W -c /src/src/synth/$f.cpp -o $B/$(basename $f).o
done
g++ -O2 -std=c++14 -I /src/include -Wall -Wextra -c /src/tests/xg/xg_test.cpp -o $B/xg_test.o
g++ $B/*.o -lm -o $B/xg_test
if [ -n "$1" ]; then
    $B/xg_test "$1" /out $2
else
    $B/xg_test --norom
fi
