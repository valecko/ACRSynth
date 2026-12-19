# Spustí host test enginu AWE32 v Dockeru (obraz mt32pi-build).
# ROM (archive\roms\awe32) a banka Creative (out\win\soundfonts\Cards) se připojí,
# jen pokud složky existují (jinak by je Docker založil prázdné).
$Root = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$Mounts = @('-v', "${Root}:/src:ro", '-v', "$Root\out:/out")
if (Test-Path "$Root\archive\roms\awe32") { $Mounts += @('-v', "$Root\archive\roms\awe32:/roms:ro") }
if (Test-Path "$Root\out\win\soundfonts\Cards") { $Mounts += @('-v', "$Root\out\win\soundfonts\Cards:/banks:ro") }
docker run --rm @Mounts mt32pi-build sh /src/tests/awe32/build_awe32_test.sh
exit $LASTEXITCODE
