# Spustí host test enginu Geonkick v Dockeru (obraz mt32pi-build).
# Výstup: out\geonkick\*.wav (ve složce repozitáře nebo worktree podle umístění skriptu)
$Root = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
New-Item -ItemType Directory -Force "$Root\out" | Out-Null
docker run --rm -v "${Root}:/src:ro" -v "$Root\out:/out" mt32pi-build sh /src/tests/geonkick/build_geonkick_test.sh
exit $LASTEXITCODE
