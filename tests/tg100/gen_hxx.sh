#!/bin/sh
# Přegeneruje dekodér instrukcí H8/500 (src/synth/h8500/h8500.hxx, enginy TG100 a SC-88)
# skriptem MAME h8500make.py z archivu (commit 148ff819) – v kontejneru mt32pi-build (python3).
#   MSYS_NO_PATHCONV=1 docker run --rm -v "<kořen repozitáře>:/src" mt32pi-build sh /src/tests/tg100/gen_hxx.sh
# Režim "s" = jádro (ne disassembler); konce řádků LF.
set -e
M=/src/archive/src/mame/mame-148ff819fe7d13dde7a208f65566f4e747b5f3c5/src/devices/cpu/h8500
cd /tmp
python3 $M/h8500make.py $M/h8500.lst s /src/src/synth/h8500/h8500.hxx
sed -i 's/\r$//' /src/src/synth/h8500/h8500.hxx
wc -l /src/src/synth/h8500/h8500.hxx
