#!/bin/sh
# Překlad kompilátoru Faust 2.95.5 ze zdrojů v archivu (archive/src/faust/faust-2.95.5.tar.gz)
# v kontejneru mt32pi-build; výsledek je ve svazku mt32pi-work (/work/faust), na C: nic.
# Jen backendy C/C++ (light.cmake bez WASM), bez LLVM, OSC a HTTP – stačí pro `faust -lang cpp`.
#   docker run --rm -v mt32pi-work:/work -v "D:\Sources\CPP\ACRSynth:/src:ro" mt32pi-build sh /src/tests/faust/build_faust_compiler.sh
# Spouští se jednou; tests/faust/generate.sh pak volá /work/faust/bin/faust.
set -e
V=2.95.5
W=/work/faust
if [ -x $W/bin/faust ] && $W/bin/faust --version | grep -q "$V"; then
    $W/bin/faust --version | head -1
    exit 0
fi
rm -rf $W/faust-$V
mkdir -p $W
tar xzf /src/archive/src/faust/faust-$V.tar.gz -C $W
cd $W/faust-$V/build
cmake -S . -B faustdir -C backends/light.cmake -C targets/regular.cmake \
      -DWASM_BACKEND=OFF -DINCLUDE_OSC=OFF -DINCLUDE_HTTP=OFF -DCMAKE_BUILD_TYPE=Release \
      -DCMAKE_INSTALL_PREFIX=$W > $W/cmake.log
cmake --build faustdir --target faust -j"$(nproc)" > $W/build.log 2>&1 || { tail -40 $W/build.log; exit 1; }
mkdir -p $W/bin
cp bin/faust $W/bin/faust
$W/bin/faust --version | head -1
