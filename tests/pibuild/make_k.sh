#!/bin/sh
# Překlad kernelu Pi s make -k: vypíše všechny chyby překladu najednou (místo zastavení na první).
# Zdroje kopíruje stejně jako docker/build_hammond.sh, výstup /out/build_make_k.log.
#   docker run --rm -v mt32pi-work:/work -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\out:/out" mt32pi-build sh /src/tests/pibuild/make_k.sh
cd /work/hammond
for f in Makefile Kernel.mk Config.mk setbfree.mk libpd.mk csound.mk .gitmodules; do cp /src/$f .; done
rm -rf src include sdcard
cp -r /src/src /src/include /src/sdcard .
make -k -j"$(nproc)" BOARD=pi3-64 JV880=1 > /out/build_make_k.log 2>&1
echo "make exit $?"
grep -E "error|Error " /out/build_make_k.log | grep -v "^make" | sed 's/:[0-9]*:[0-9]*: error:/: error:/' | sort | uniq -c | sort -rn | head -60
grep -E "^make.*Error" /out/build_make_k.log | head -20
