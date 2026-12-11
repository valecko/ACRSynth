#!/bin/sh
# Přegeneruje dekodér instrukcí H8/300H (src/synth/h8/h8h.hxx, engine XG)
# skriptem MAME h8make.py z archivu (commit 148ff819) – v kontejneru mt32pi-build (python3).
#   MSYS_NO_PATHCONV=1 docker run --rm -v "<kořen repozitáře>:/src" mt32pi-build sh /src/tests/xg/gen_hxx.sh
# Typ "h" = H8/300H (h8.lst); konce řádků LF. H8/300 a GT913 viz tests/gz70sp/gen_hxx.sh.
set -e
M=/src/archive/src/mame/mame-148ff819fe7d13dde7a208f65566f4e747b5f3c5/src/devices/cpu/h8
cd /tmp
python3 $M/h8make.py $M/h8.lst s h /src/src/synth/h8/h8h.hxx
sed -i 's/\r$//' /src/src/synth/h8/h8h.hxx
wc -l /src/src/synth/h8/h8h.hxx
