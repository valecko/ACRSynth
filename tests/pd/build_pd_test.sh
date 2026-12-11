#!/bin/sh
# Překlad a spuštění host testu enginu Pd v kontejneru mt32pi-build (nativní gcc, bez Circle).
#   docker run --rm -v mt32pi-work:/work -v "<kořen repozitáře>:/src:ro" -v "<kořen>\out:/out" mt32pi-build sh /src/tests/pd/build_pd_test.sh
# libpd (docker/fetch_libpd.sh do /work/hammond/external/libpd) se seznamem zdrojů z
# libpd.mk, jádro src/synth/pd/pdcore.cpp s -Wall -Wextra -Werror. Test běží v kopii
# sdcard/ (/tmp/pdsd), patche se otevírají relativně "pd/<banka>" jako na Pi.
# WAV ukázky jdou do /out/pd_*.wav.
set -e
EXT=/work/hammond/external
sh /src/docker/fetch_libpd.sh $EXT
P=$EXT/libpd
B=/tmp/pdtest
mkdir -p $B/pd
DEFS=$(sed -n 's/^LIBPD_DEFS\t*= *//p' /src/libpd.mk)
PDI="-I $P/pure-data/src -I $P/libpd_wrapper"
for f in $(sed -n '/^LIBPD_SRCS/,/z_print_util.c/p' /src/libpd.mk | sed 's/^LIBPD_SRCS//' | tr -d '\\=' | tr ' \t' '\n\n' | grep '\.c$'); do
    o=$B/pd/$(basename $f .c).o
    [ $o -nt $P/$f ] || gcc -O2 -w $DEFS $PDI -c $P/$f -o $o
done
g++ -O2 -std=c++14 -I /src/include $PDI -Wall -Wextra -Werror -c /src/src/synth/pd/pdcore.cpp -o $B/pdcore.o
g++ -O2 -std=c++14 -I /src/include -Wall -Wextra -c /src/tests/pd/pd_test.cpp -o $B/pd_test.o
g++ $B/pd_test.o $B/pdcore.o $B/pd/*.o -lm -lpthread -o $B/pd_test
rm -rf /tmp/pdsd && mkdir -p /tmp/pdsd && cp -r /src/sdcard/pd /tmp/pdsd/
cd /tmp/pdsd && $B/pd_test /out
