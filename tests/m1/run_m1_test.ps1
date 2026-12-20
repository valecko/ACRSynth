# Spustí host test enginu M1 v Dockeru (obraz mt32pi-build).
#   run_m1_test.ps1             - syntetický obraz (bez ROM); s ROM v archive\roms\m1 navíc
#                                 převod do out\m1\rom\m1rom.bin a test všech presetů
#   run_m1_test.ps1 <složka>    - jiná složka s ROM M1 (IC36-43, IC30, OS Rev 19, M1preld.syx)
param([string]$RomDir)
$Root = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$Python = 'C:\ProgramData\anaconda3\python.exe'
if (-not $RomDir) { $RomDir = "$Root\archive\roms\m1" }
& $Python -I "$Root\tools\m1_extract\m1_make_sd.py" --synthetic "$Root\out\m1\synthetic"
if ($LASTEXITCODE) { exit $LASTEXITCODE }
$Mounts = @('-v', "${Root}:/src:ro", '-v', "$Root\out:/out")
if (Test-Path "$RomDir\IC36.bin") {
    & $Python -I "$Root\tools\m1_extract\m1_make_sd.py" $RomDir "$Root\out\m1\rom"
    if ($LASTEXITCODE) { exit $LASTEXITCODE }
    $Mounts += @('-v', "$Root\out\m1\rom:/rom:ro")
}
docker run --rm @Mounts mt32pi-build sh /src/tests/m1/build_m1_test.sh
exit $LASTEXITCODE
