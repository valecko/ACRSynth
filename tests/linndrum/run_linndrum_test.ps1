# Spustí host test enginu LinnDrum v Dockeru (obraz mt32pi-build).
#   run_linndrum_test.ps1              - syntetické EPROM + archive\roms\linndrum (pokud existuje)
#   run_linndrum_test.ps1 <složka ROM> - jiná složka se vzorkovými EPROM
param([string]$RomDir)
$Root = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
if (-not $RomDir) { $RomDir = "$Root\archive\roms\linndrum" }
$Mounts = @('-v', "${Root}:/src:ro", '-v', "$Root\out:/out")
if (Test-Path $RomDir) { $Mounts += @('-v', "${RomDir}:/roms:ro") }
docker run --rm @Mounts mt32pi-build sh /src/tests/linndrum/build_linndrum_test.sh
exit $LASTEXITCODE
