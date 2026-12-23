# Spustí host test enginu ADPCM v Dockeru (obraz mt32pi-build).
# Výstup: out\adpcm\*.wav (ve složce repozitáře nebo worktree podle umístění skriptu)
$Root = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
New-Item -ItemType Directory -Force "$Root\out" | Out-Null
docker run --rm -v "${Root}:/src:ro" -v "$Root\out:/out" mt32pi-build sh /src/tests/adpcm/build_adpcm_test.sh
exit $LASTEXITCODE
