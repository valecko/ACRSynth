# Spustí host test enginu RZ1 v Dockeru (obraz mt32pi-build).
#   run_rz1_test.ps1              - syntetické ROM + archive\roms\rz1 (pokud existuje)
#   run_rz1_test.ps1 <složka ROM> - jiná složka se ROM
param([string]$RomDir)
$Root = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
if (-not $RomDir) { $RomDir = "$Root\archive\roms\rz1" }
$Mounts = @('-v', "${Root}:/src:ro", '-v', "$Root\out:/out")
if (Test-Path $RomDir) { $Mounts += @('-v', "${RomDir}:/roms:ro") }
docker run --rm @Mounts mt32pi-build sh /src/tests/rz1/build_rz1_test.sh
exit $LASTEXITCODE
