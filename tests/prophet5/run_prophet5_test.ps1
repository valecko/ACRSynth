# Spustí host test enginu Prophet-5 / Six-Trak v Dockeru (obraz mt32pi-build).
# Výstup: out\prophet5\*.wav (ve složce repozitáře nebo worktree podle umístění skriptu)
$Root = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
New-Item -ItemType Directory -Force "$Root\out" | Out-Null
docker run --rm -v "${Root}:/src:ro" -v "$Root\out:/out" mt32pi-build sh /src/tests/prophet5/build_prophet5_test.sh
exit $LASTEXITCODE
