#!/bin/sh
# Nedefinované symboly objektů z check_aarch64.sh proti newlib (libm.a, libc.a)
# z circle-stdlib: ukáže, které funkce převzatého enginu kernel Pi nenajde.
# Argumenty = názvy objektů bez .o (výchozí Juno-60), např. jv_engine jvpicocore.
#   docker run --rm -v mt32pi-work:/work:ro -v "<repozitář>:/src:ro" mt32pi-build sh /src/tests/pico/check_newlib_syms.sh [obj...]
# „MISSING“ u symbolů z vlastních objektů (tabulky enginu), memset a _Unwind_Resume
# (libgcc) je v pořádku.
OBJS=${*:-"juno juno_fx juno_params juno_presets juno60synth"}
sh /src/tests/pico/check_aarch64.sh > /dev/null
cd /tmp/picoaarch64
L=$(find /work/hammond/external/circle-stdlib/install -name libm.a | head -1)
for s in $(for f in $OBJS; do aarch64-none-elf-nm -u $f.o; done | awk '{print $2}' | grep -v "^_Z\|^__" | sort -u); do
    aarch64-none-elf-nm $L $(dirname $L)/libc.a 2>/dev/null | grep -q " T $s$" && echo "ok $s" || echo "MISSING $s"
done
