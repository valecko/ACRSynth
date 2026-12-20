# Spustí host test enginu DMX v Dockeru (obraz mt32pi-build).
#   run_dmx_test.ps1              - syntetické EPROM + archive\roms\dmx (pokud existuje)
#   run_dmx_test.ps1 <složka ROM> - jiná složka se vzorkovými EPROM
param([string]$RomDir)
$Root = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
if (-not $RomDir) { $RomDir = "$Root\archive\roms\dmx" }
$Mounts = @('-v', "${Root}:/src:ro", '-v', "$Root\out:/out")
if (Test-Path $RomDir) { $Mounts += @('-v', "${RomDir}:/roms:ro") }
docker run --rm @Mounts mt32pi-build sh /src/tests/dmx/build_dmx_test.sh
exit $LASTEXITCODE
