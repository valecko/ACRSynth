#!/bin/sh
# Stav ovladačů hudebních nástrojů v MAME: stáhne zdroje složek výrobců z GitHubu
# pro daný commit a vypíše řádky SYST/CONS (rok, název, příznaky MACHINE_*).
# Použití: sh tests/mame/mame_status.sh [commit] [výstupní složka]
# Výstup: <složka>/status.txt "soubor | rok | výrobce název | příznaky"
R=${1:-148ff819fe7d13dde7a208f65566f4e747b5f3c5}
O=${2:-./mame_status}
mkdir -p "$O" && cd "$O" || exit 1
for d in akai alesis casio elektron emusys ensoniq fairlight kawai korg kurzweil linn moog novation oberheim roland sequential paia yamaha skeleton misc; do
  for f in $(curl -s "https://api.github.com/repos/mamedev/mame/contents/src/mame/$d?ref=$R" | grep '"name"' | sed 's/.*: "\(.*\)",/\1/' | grep '\.cpp$'); do
    curl -s "https://raw.githubusercontent.com/mamedev/mame/$R/src/mame/$d/$f" -o "$d.$f"
  done
done
for f in *.cpp; do
  grep -hE "^\s*(SYST|CONS|COMP)\s*\(" "$f" | awk -F'"' -v f="$f" '{fl=$NF; gsub(/MACHINE_SUPPORTS_SAVE|MACHINE_/,"",fl); gsub(/[ ,)|]+/," ",fl); split($1,a,","); gsub(/[^0-9?]/,"",a[1]); print f" | "a[1]" | "$(NF-3)" "$(NF-1)" |"fl}'
done | sed 's/\.cpp//' | sort -u > status.txt
# hrající stroje = bez NOT_WORKING a NO_SOUND
grep -v -E "NOT_WORKING|NO_SOUND" status.txt
