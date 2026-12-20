# Spustí host test enginu MKS-20 v Dockeru (obraz mt32pi-build).
#   run_mks20_test.ps1             - bez ROM, nebo s ROM z archive\roms\mks20 (worktree i hlavní složka)
#   run_mks20_test.ps1 <složka>    - ROM z jiné složky
param([string]$RomDir)
$Root = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
if (-not $RomDir) {
    $RomDir = "$Root\archive\roms\mks20"
    # Ve worktree (.claude\worktrees\<název>) jsou ROM v archivu hlavní složky
    $Main = $Root -replace '\\\.claude\\worktrees\\[^\\]+$', ''
    if (-not (Test-Path "$RomDir\RD200_B.bin") -and (Test-Path "$Main\archive\roms\mks20")) { $RomDir = "$Main\archive\roms\mks20" }
}
New-Item -ItemType Directory -Force "$Root\out" | Out-Null
$Mounts = @('-v', "${Root}:/src:ro", '-v', "$Root\out:/out")
if (Test-Path $RomDir) { $Mounts += @('-v', "${RomDir}:/roms:ro") }
docker run --rm @Mounts mt32pi-build sh /src/tests/mks20/build_mks20_test.sh
exit $LASTEXITCODE
