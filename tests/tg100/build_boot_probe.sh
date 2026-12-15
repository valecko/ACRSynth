#!/bin/sh
# Překlad a spuštění diagnostiky bootu TG100 (tests/tg100/boot_probe.cpp) v kontejneru mt32pi-build.
#   MSYS_NO_PATHCONV=1 docker run --rm -v "<kořen>:/src:ro" -v "<kořen>\archive\roms\tg100\tg100_extracted:/rom:ro" \
#       mt32pi-build sh /src/tests/tg100/build_boot_probe.sh
set -e
B=/tmp/tg100probe
mkdir -p $B
for f in h8500/h8500 h8500/h8500periph tg100/tg100cpu tg100/tg100sound; do
    W="-Wall -Wextra -Werror"
    # generovaný h8500.hxx (převzatý z MAME) má varování signed/unsigned
    [ $f = h8500/h8500 ] && W="$W -Wno-sign-compare"
    g++ -O2 -std=c++14 -I /src/include $W -c /src/src/synth/$f.cpp -o $B/$(basename $f).o
done
g++ -O2 -std=c++14 -I /src/include -Wall -Wextra -c /src/tests/tg100/boot_probe.cpp -o $B/boot_probe.o
g++ $B/*.o -lm -o $B/boot_probe
$B/boot_probe /rom
