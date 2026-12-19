# Spustí host test enginu GUS v Dockeru (obraz mt32pi-build).
#   run_gus_test.ps1                        - jen syntetické patche
#   run_gus_test.ps1 <složka sady> <config> - navíc ukázka se skutečnou sadou (např. freepats)
param([string]$PatchDir, [string]$Config)
$Root = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$Mounts = @('-v', "${Root}:/src:ro", '-v', "$Root\out:/out")
$Args2 = @()
if ($PatchDir -and (Test-Path $PatchDir)) {
    $Mounts += @('-v', "${PatchDir}:/patches:ro")
    $Args2 += $Config
}
docker run --rm @Mounts mt32pi-build sh /src/tests/gus/build_gus_test.sh @Args2
exit $LASTEXITCODE
