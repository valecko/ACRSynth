#!/bin/sh
# Rebuild Circle's libraries in the /work/hammond build tree after a change of the
# Circle configuration that the top-level Makefile writes (CIRCLE_CONFIG), e.g. the
# KERNEL_MAX_SIZE define added for ACRSynth. Fresh builds (CI) get it automatically;
# an existing Docker volume has Circle configured already and needs this once.
#   docker run --rm -v mt32pi-work:/work -v "D:\Sources\CPP\ACRSynth:/src:ro" mt32pi-build sh /src/docker/rebuild_circle.sh
set -e
C=/work/hammond/external/circle-stdlib/libs/circle

# value from the top-level Makefile (replaces an older value in the volume)
MAX=$(grep -o "KERNEL_MAX_SIZE=0x[0-9a-fA-F]*" /src/Makefile | head -1)
sed -i "/KERNEL_MAX_SIZE/d" $C/Config.mk
echo "DEFINE += -D$MAX" >> $C/Config.mk
grep "DEFINE" $C/Config.mk

cd $C
./makeall --nosample clean > /dev/null 2>&1 || true
./makeall --nosample > /tmp/circle_build.log 2>&1 || { tail -30 /tmp/circle_build.log; exit 1; }
make -C addon/SDCard clean > /dev/null && make -C addon/SDCard > /dev/null
make -C addon/fatfs clean > /dev/null && make -C addon/fatfs > /dev/null
make -C addon/qemu clean > /dev/null && make -C addon/qemu > /dev/null
cd addon/wlan && (./makeall --nosample clean > /dev/null 2>&1 || true) && ./makeall --nosample > /tmp/wlan_build.log 2>&1 || { tail -30 /tmp/wlan_build.log; exit 1; }
echo "Circle rebuilt with: $(grep KERNEL_MAX_SIZE $C/Config.mk)"
