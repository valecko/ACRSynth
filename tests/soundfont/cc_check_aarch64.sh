#!/bin/sh
# Kontrola překladu vybraných souborů pro aarch64 (-fsyntax-only), bez buildu kernelu
# Argumenty: vlastní seznam objektů (např. src/panel.o src/synth/mt32synth.o)
set -e
rm -rf /tmp/h && mkdir /tmp/h && cd /tmp/h
for f in /work/hammond/* /work/hammond/.[!.]*; do n=$(basename "$f"); [ "$n" = src ] || [ "$n" = include ] || ln -s "$f" "$n"; done
cp -r /src/src /src/include .
OBJS=${*:-src/soundfontmanager.o src/synth/soundfontsynth.o src/panel.o src/mt32pi.o}
for o in $OBJS; do
  cmd=$(make -n -f Kernel.mk "$o" 2>/dev/null | grep -E "aarch64-none-elf-g\+\+|-c " | tail -1)
  [ -n "$cmd" ] || { echo "no command for $o"; make -n -f Kernel.mk "$o" | tail -5; exit 1; }
  echo "== $o"
  eval "$(echo "$cmd" | sed 's/ -o [^ ]*\.o/ -fsyntax-only/')" 2>&1 | grep -E "error|warning: .*(soundfont|panel|mt32pi\.cpp)" || true
done
echo done
