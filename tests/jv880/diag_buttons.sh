#!/bin/sh
# DIAGNOSTIKA 2026-12-07: which io_sd values does the JV-880 firmware use to scan
# the front panel buttons? Builds a temporary copy of the emulator (in /tmp, the
# submodule stays unchanged) that logs every new io_sd value read with DEV_P7DR.
set -e
J=/work/hammond/external/mini-jv880/src
P=/tmp/btnpatch
rm -rf $P && mkdir -p $P/emulator && cp $J/emulator/*.cpp $J/emulator/*.h $P/emulator/
cat > /tmp/btn.sed <<'SED'
s|    uint32_t button_pressed = mcu_button_pressed;|    uint32_t button_pressed = mcu_button_pressed; { static int seen[256]; if (!seen[io_sd]) { seen[io_sd] = 1; fprintf(stderr, "[io_sd %02x] ", io_sd); } }|
SED
sed -i -f /tmp/btn.sed $P/emulator/mcu.cpp
grep -c "seen\[io_sd\]" $P/emulator/mcu.cpp
g++ -O2 -std=c++14 -w -include /src/include/jv880compat/jv880_prefix.h -I /src/tests/jv880/compat -I /src/include -iquote $P \
    $P/emulator/mcu.cpp $P/emulator/mcu_opcodes.cpp $P/emulator/pcm.cpp $P/emulator/lcd.cpp /src/tests/jv880/diag_panel.cpp -o /tmp/diag_buttons
/tmp/diag_buttons /roms "${1:-PS>>}"
