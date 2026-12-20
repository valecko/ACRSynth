# Spustí host test enginu MIDIverb v Dockeru (obraz mt32pi-build).
#   run_midiverb_test.ps1              - syntetický mikrokód + archive\roms\midiverb (pokud existuje)
#   run_midiverb_test.ps1 <složka ROM> - jiná složka s ROM mikrokódu
# Výstup: out\midiverb\*.wav (v hlavní složce repozitáře i ve worktree podle umístění skriptu)
param([string]$RomDir)
$Root = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
if (-not $RomDir) { $RomDir = "$Root\archive\roms\midiverb" }
New-Item -ItemType Directory -Force "$Root\out" | Out-Null
$Mounts = @('-v', "${Root}:/src:ro", '-v', "$Root\out:/out")
if (Test-Path $RomDir) { $Mounts += @('-v', "${RomDir}:/roms:ro") }
docker run --rm @Mounts mt32pi-build sh /src/tests/midiverb/build_midiverb_test.sh
exit $LASTEXITCODE
