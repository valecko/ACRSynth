#!/bin/sh
# Přegeneruje dekodéry instrukcí H8/300 a GT913 (src/synth/h8/h8.hxx – sdílené jádro, src/synth/gz70sp/gt913.hxx)
# skriptem MAME h8make.py z archivu (commit 148ff819) – v kontejneru mt32pi-build (python3).
#   MSYS_NO_PATHCONV=1 docker run --rm -v "<kořen repozitáře>:/src" mt32pi-build sh /src/tests/gz70sp/gen_hxx.sh
# Typ "o" = H8/300 (h8.lst), "g" = GT913 (gt913.lst); konce řádků LF.
set -e
M=/src/archive/src/mame/mame-148ff819fe7d13dde7a208f65566f4e747b5f3c5/src/devices/cpu/h8
O=/src/src/synth/gz70sp
cd /tmp
python3 $M/h8make.py $M/h8.lst s o /src/src/synth/h8/h8.hxx
python3 $M/h8make.py $M/gt913.lst s g $O/gt913.hxx
sed -i 's/\r$//' /src/src/synth/h8/h8.hxx $O/gt913.hxx
wc -l /src/src/synth/h8/h8.hxx $O/gt913.hxx
