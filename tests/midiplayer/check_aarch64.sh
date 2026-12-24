#!/bin/sh
# Překlad přehrávače a souborů s jeho zapojením s přepínači kernelu Pi (jako
# tests/geonkick/check_aarch64.sh) – jen kontrola překladu, kernel se nestaví.
#   docker run --rm -v mt32pi-work:/work:ro -v "D:\Sources\CPP\ACRSynth:/src:ro" mt32pi-build sh /src/tests/midiplayer/check_aarch64.sh
set -e
B=/tmp/midiplayeraarch64
mkdir -p $B
# Přepínače a hlavičky (F, H, W) se berou z testu Geonkicku
sed -n '/^B=/d; /^STDLIB=/,/^W=/p' /src/tests/geonkick/check_aarch64.sh > $B/flags.sh
. $B/flags.sh
[ -f $B/version.h ] || printf '#define MT32_PI_VERSION "test"\n' > $B/version.h
for f in midiplayer panel mt32pi; do
    aarch64-none-elf-g++ $F $H -include $B/version.h $W -c /src/src/$f.cpp -o $B/$f.o
    echo "$f OK"
done
aarch64-none-elf-nm -u $B/midiplayer.o | tr '\n' ' '
echo
echo "aarch64 OK"
