# Spustí host test enginu TR707 v Dockeru (obraz mt32pi-build).
#   run_tr707_test.ps1              - syntetické ROM + archive\roms\tr707 (pokud existuje)
#   run_tr707_test.ps1 <složka ROM> - jiná složka se ROM
param([string]$RomDir)
$Root = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
if (-not $RomDir) { $RomDir = "$Root\archive\roms\tr707" }
$Mounts = @('-v', "${Root}:/src:ro", '-v', "$Root\out:/out")
if (Test-Path $RomDir) { $Mounts += @('-v', "${RomDir}:/roms:ro") }
docker run --rm @Mounts mt32pi-build sh /src/tests/tr707/build_tr707_test.sh
exit $LASTEXITCODE
