#!/bin/sh
# Překlad a spuštění host testu enginu TG100 v kontejneru mt32pi-build (nativní g++, bez Circle).
#   MSYS_NO_PATHCONV=1 docker run --rm -v "<kořen repozitáře>:/src:ro" \
#       -v "<kořen>\archive\roms\tg100\tg100_extracted:/rom:ro" -v "<kořen>\out\tg100:/out" \
#       mt32pi-build sh /src/tests/tg100/build_tg100_test.sh [/rom]
# Bez argumentu jen test bez ROM. Jádro (port H8/520, GEW8, YM3413 z MAME, CTG100Core)
# s -Wall -Wextra -Werror a -std=c++14 jako na Pi.
# Výstup: /out/tg100_demo.wav
set -e
B=/tmp/tg100test
mkdir -p $B
for f in h8500/h8500 h8500/h8500periph tg100/tg100cpu tg100/tg100sound tg100/tg100core; do
    W="-Wall -Wextra -Werror"
    # generovaný h8500.hxx (h8500make.py z MAME) má varování signed/unsigned
    [ $f = h8500/h8500 ] && W="$W -Wno-sign-compare"
    g++ -O2 -std=c++14 -I /src/include $W -c /src/src/synth/$f.cpp -o $B/$(basename $f).o
done
g++ -O2 -std=c++14 -I /src/include -Wall -Wextra -c /src/tests/tg100/tg100_test.cpp -o $B/tg100_test.o
g++ $B/*.o -lm -o $B/tg100_test
if [ -n "$1" ]; then
    $B/tg100_test "$1" /out
else
    $B/tg100_test --norom
fi
