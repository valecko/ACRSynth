# Spustí host test enginu Paula v Dockeru (obraz mt32pi-build).
#   run_paula_test.ps1               - syntetické moduly + archive\tunes\Paula (pokud existuje)
#   run_paula_test.ps1 <složka MOD>  - jiná složka s moduly
param([string]$ModDir)
$Root = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
if (-not $ModDir) { $ModDir = "$Root\archive\tunes\Paula" }
$Mounts = @('-v', "${Root}:/src:ro", '-v', "$Root\out:/out")
if (Test-Path $ModDir) { $Mounts += @('-v', "${ModDir}:/mods:ro") }
docker run --rm @Mounts mt32pi-build sh /src/tests/paula/build_paula_test.sh
exit $LASTEXITCODE
