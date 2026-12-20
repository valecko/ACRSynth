# Spustí host test enginu D-50 v Dockeru (obraz mt32pi-build).
#   run_d50_test.ps1               - bez ROM + archive\roms\d50 (pokud existuje)
#   run_d50_test.ps1 <složka ROM>  - jiná složka s PCM ROM a bankami *.syx
param([string]$RomDir)
$Root = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
if (-not $RomDir) { $RomDir = "$Root\archive\roms\d50" }
$Mounts = @('-v', "${Root}:/src:ro", '-v', "$Root\out:/out")
if (Test-Path $RomDir) { $Mounts += @('-v', "${RomDir}:/roms:ro") }
docker run --rm @Mounts mt32pi-build sh /src/tests/d50/build_d50_test.sh
exit $LASTEXITCODE
