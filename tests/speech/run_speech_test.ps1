# Spustí host test enginu Speech v Dockeru (obraz mt32pi-build).
#   run_speech_test.ps1               - ROM z archive\roms\speech (pokud existuje)
#   run_speech_test.ps1 <složka ROM>  - jiná složka s sp0256-al2.bin a sc01a.bin
# WAVy jsou v out\speech.
param([string]$RomDir)
$Root = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
if (-not $RomDir) { $RomDir = "$Root\archive\roms\speech" }
$Mounts = @('-v', "${Root}:/src:ro", '-v', "$Root\out:/out")
if (Test-Path $RomDir) { $Mounts += @('-v', "${RomDir}:/roms:ro") }
docker run --rm @Mounts mt32pi-build sh /src/tests/speech/build_speech_test.sh
exit $LASTEXITCODE
