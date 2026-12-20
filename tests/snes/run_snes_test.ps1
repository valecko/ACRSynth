# Spustí host test enginu SNES v Dockeru (obraz mt32pi-build).
#   run_snes_test.ps1                      - vestavěná sada + výchozí výběr SoundFontů
#   run_snes_test.ps1 -All                 - všechny SoundFonty ve složce (2 úrovně)
#   run_snes_test.ps1 -Sf2Dir <složka> [soubory...]
# Výchozí složka SoundFontů: out\win\soundfonts hlavní složky projektu (jen čtení).
param([string]$Sf2Dir, [switch]$All, [Parameter(ValueFromRemainingArguments = $true)][string[]]$Files)
$Root = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
if (-not $Sf2Dir) { $Sf2Dir = 'D:\Sources\CPP\ACRSynth\out\win\soundfonts' }
if (-not $Files -and -not $All) {
    $Files = @('GM/TimGM6mb.sf2', 'Cards/Creative_1mgm.sf2', 'Retro/Super_Nintendo_Unofficial_update.sf2',
               'GM/GeneralUser GS v1.471.sf2', 'Roland/Roland_SC-55.sf2')
}
New-Item -ItemType Directory -Force "$Root\out" | Out-Null
$Mounts = @('-v', "${Root}:/src:ro", '-v', "$Root\out:/out")
if (Test-Path $Sf2Dir) { $Mounts += @('-v', "${Sf2Dir}:/sf2:ro") }
docker run --rm @Mounts mt32pi-build sh /src/tests/snes/build_snes_test.sh @Files
exit $LASTEXITCODE
