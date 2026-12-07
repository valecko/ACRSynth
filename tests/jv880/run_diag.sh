#!/bin/sh
# DIAGNOSTIKA helper: builds tests/jv880/diag_panel.cpp once and runs it with the given steps.
#   sh /src/tests/jv880/run_diag.sh "<steps>" [nvram out]
set -e
J=/work/hammond/external/mini-jv880/src
B=/tmp/jv880diag
mkdir -p $B
if [ ! -x $B/diag_panel ]; then
    g++ -O2 -std=c++14 -w -include /src/include/jv880compat/jv880_prefix.h -I /src/tests/jv880/compat -I /src/include -iquote $J \
        $J/emulator/mcu.cpp $J/emulator/mcu_opcodes.cpp $J/emulator/pcm.cpp $J/emulator/lcd.cpp /src/tests/jv880/diag_panel.cpp -o $B/diag_panel
fi
$B/diag_panel /roms "$1" $2
