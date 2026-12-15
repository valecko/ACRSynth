#!/bin/sh
# Fetch Csound 7.0.0 (LGPL-2.1-or-later) into <external dir>/csound: the release tag
# archive from GitHub (SHA-256 checked, same file as archive/src/csound), unchanged.
# With flex and bison (image mt32pi-win) it also configures Csound once with CMake
# (docker/csound/Custom.cmake, native gcc) into <external dir>/csound-cfg and builds
# the generated parser / lexers there; csound.mk takes them from that folder
# (the Pi check in mt32pi-build, which has no flex, reuses them).
# Used by win/build_win.sh, tests/csound/build_csound_test.sh and check_aarch64.sh.
#   sh fetch_csound.sh /work/hammond/external
set -e
URL=https://codeload.github.com/csound/csound/tar.gz/refs/tags/7.0.0
SHA=c55de4a806da8063c7865c547924d0d6396d0264f0e4b063773a5ac76606b7b3
D=$1/csound
G=$1/csound-cfg

if [ ! -f $D/.acrsynth-$SHA ]; then
    rm -rf $D $D.tar.gz $G
    wget -q -O $D.tar.gz $URL
    echo "$SHA  $D.tar.gz" | sha256sum -c --status || { echo "csound archive: wrong SHA-256"; exit 1; }
    mkdir -p $D
    # The wasm test pages have symlinks outside the tree: not needed, skipped
    tar -xzf $D.tar.gz -C $D --strip-components=1 --exclude='csound-7.0.0/platform/wasm-wasi'
    rm -f $D.tar.gz
    touch $D/.acrsynth-$SHA
fi

# Patch 1 (Csound 7.0.0 bug): in KOUT_ON (opcode midion) the optional "port" argument
# pointer sits after the int32_t fields, so the engine never sets it and midion reads
# NULL (segfault on any .csd using midion). Move it next to the other argument
# pointers; touch midiout.c so builds without header dependencies recompile it.
if [ ! -f $D/.acrsynth-patch1 ]; then
    sed -i 's/^  cs_float  \*kchn,\*knum,\*kvel;$/  cs_float  *kchn,*knum,*kvel,*port;/; s/^  int32_t    last_chn, last_num, last_vel, \*port;$/  int32_t    last_chn, last_num, last_vel;/' $D/H/midiout.h
    grep -q 'kvel,\*port;' $D/H/midiout.h || { echo "csound: patch 1 failed"; exit 1; }
    touch $D/OOps/midiout.c
    touch $D/.acrsynth-patch1
fi

# Generated sources: csound_orcparse.c/.h (bison), csound_orclex.c, csound_prelex.c,
# csound_prslex.c (flex), include/float-version.h, include/version.h (CMake)
if [ ! -f $G/csound_prslex.c ]; then
    command -v bison >/dev/null && command -v flex >/dev/null || \
        { echo "csound: flex / bison missing, run this once in the mt32pi-win image"; exit 1; }
    rm -rf $G
    cmake -S $D -B $G -DCUSTOM_CMAKE=/src/docker/csound/Custom.cmake > $1/csound-cmake.log 2>&1 || \
        { tail -30 $1/csound-cmake.log; exit 1; }
    (cd $G && make -f CMakeFiles/csound.dir/build.make csound_orcparse.c csound_orclex.c \
        csound_prelex.c csound_prslex.c > $1/csound-gen.log 2>&1) || \
        { tail -30 $1/csound-gen.log; exit 1; }
    echo "csound parser generated in $G"
fi
