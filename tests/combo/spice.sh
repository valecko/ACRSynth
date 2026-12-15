#!/bin/sh
# Frekvenční charakteristiky filtrů Combo v ngspice (AC analýza 20 Hz - 20 kHz).
# ngspice není v obrazu mt32pi-build: nainstaluje se jen do dočasného kontejneru
# (--rm, obraz se nemění). Netlisty tests/combo/spice/*.cir zapisuje combo_test
# (--netlists, ze stejných dat jako engine); výsledky jdou do /out/combo/spice/*.txt
# a combo_test je pak porovná s analogovým přenosem (tolerance 0,1 dB).
#   docker run --rm -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\out:/out" mt32pi-build sh /src/tests/combo/spice.sh
set -e
command -v ngspice >/dev/null 2>&1 || {
    apt-get update -qq >/dev/null
    DEBIAN_FRONTEND=noninteractive apt-get install -y -qq ngspice >/dev/null
}
ngspice --version | head -2
mkdir -p /out/combo/spice
cd /out/combo/spice
n=0
for f in /src/tests/combo/spice/*.cir; do
    ngspice -b "$f" >/dev/null 2>&1 || { echo "ngspice failed: $f"; exit 1; }
    n=$((n + 1))
done
echo "ngspice: $n netlists simulated into /out/combo/spice"
