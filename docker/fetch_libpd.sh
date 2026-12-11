#!/bin/sh
# Fetch libpd (BSD-3-Clause) with its pure-data submodule (BSD-3-Clause) into
# <external dir>/libpd: pinned commits, shallow clones. Engine 37 Pd compiles the
# Pd core (pure-data/src) and libpd_wrapper unchanged, see Kernel.mk and win/Makefile.
# Used by docker/build_hammond.sh, win/build_win.sh and tests/pd.
#   sh fetch_libpd.sh /work/hammond/external
set -e
LIBPD_SHA=ba0dc63262901d658af8bbda5e619a60fa975e78
PUREDATA_SHA=f009fd8d7b537e209e09898d487fdf1bf547da2b
D=$1/libpd

if [ ! -f $D/libpd_wrapper/z_libpd.c ] || [ ! -f $D/pure-data/src/m_pd.h ] || \
   [ "$(git -C $D rev-parse HEAD 2>/dev/null)" != "$LIBPD_SHA" ]; then
    rm -rf $D
    git init -q $D
    git -C $D remote add origin https://github.com/libpd/libpd.git
    git -C $D fetch -q --depth 1 origin $LIBPD_SHA
    git -C $D checkout -q FETCH_HEAD
    # pure-data submodule: the commit recorded by libpd, fetched directly
    rm -rf $D/pure-data
    git init -q $D/pure-data
    git -C $D/pure-data remote add origin https://github.com/pure-data/pure-data.git
    git -C $D/pure-data fetch -q --depth 1 origin $PUREDATA_SHA
    git -C $D/pure-data checkout -q FETCH_HEAD
fi
[ "$(git -C $D/pure-data rev-parse HEAD)" = "$PUREDATA_SHA" ] || { echo "pure-data is not $PUREDATA_SHA"; exit 1; }
