#!/bin/sh
# Baseline build of unmodified mt32-pi for Raspberry Pi 3 (64-bit) inside container.
# /work is a docker volume (on D: disk image), /out is bind-mounted Windows folder.
set -e
cd /work
if [ ! -d mt32-pi ]; then
    git clone -q https://github.com/dwhinham/mt32-pi.git
    cd mt32-pi
    git checkout -q 075b528
    make submodules
else
    cd mt32-pi
fi
make -j"$(nproc)" BOARD=pi3-64 > /out/build_baseline.log 2>&1 || { tail -40 /out/build_baseline.log; exit 1; }
tail -5 /out/build_baseline.log
ls -la kernel8.img
cp kernel8.img /out/kernel8_baseline.img
