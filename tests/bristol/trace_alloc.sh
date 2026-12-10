#!/bin/sh
# Diagnostika: alokace enginu Bristol po Initialize() s místem původu (soubor:řádek).
#   docker run --rm -v "D:\Sources\CPP\ACRSynth:/src:ro" mt32pi-build sh /src/tests/bristol/trace_alloc.sh
# Kopie bristolhost.c se sledováním v bristolmalloc() (sed), převzatý kód s -g.
set -e
B=/tmp/bristoltrace
mkdir -p $B
cd $B
sed -e 's|#include <string.h>|#include <string.h>\n#include <stdio.h>\nint hostTrace;|' \
    -e 's|^\thostAllocated += size;|\thostAllocated += size;\n\tif (hostTrace) fprintf(stderr, "ALLOC %d from %p\\n", size, __builtin_return_address(0));|' \
    -e 's|"upstream/bristol.h"|"/src/src/synth/bristol/upstream/bristol.h"|' \
    /src/src/synth/bristol/bristolhost.c > host.c
grep -q "hostTrace) fprintf" host.c
for f in /src/src/synth/bristol/upstream/*.c; do
    gcc -O1 -g -w -fcommon -c $f -o u_$(basename $f .c).o
done
gcc -O1 -g -I /src/include -c host.c -o host.o
gcc -O1 -g -I /src/include -c /src/src/synth/bristol/bristolgui.c -o gui.o
gcc -O1 -g -I /src/include -c /src/src/synth/bristol/bristolmemories.c -o mem.o
g++ -O1 -g -std=c++14 -I /src/include -c /src/src/synth/bristol/bristolcore.cpp -o core.o
g++ -O1 -g -std=c++14 -I /src/include -c /src/tests/bristol/trace_alloc.cpp -o trace.o
g++ -no-pie *.o -lm -o trace_alloc
./trace_alloc 2> alloc.txt || true
if [ ! -s alloc.txt ]; then
    echo "no allocation after Initialize"
    exit 0
fi
sort alloc.txt | uniq -c | sort -rn | head -20
for a in $(awk '{print $4}' alloc.txt | sort -u | head -20); do
    echo "$a: $(addr2line -f -e trace_alloc $a | tr '\n' ' ')"
done
exit 1
