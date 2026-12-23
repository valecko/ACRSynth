# archive/banks/demoscene – patche enginu Demoscene

Kopie souborů z archivů v `archive/src/wavesabre/` a `archive/src/tunefish/`
(beze změny), ze kterých `tools/demoscene_presets.py` vyrábí
`src/synth/demoscene/demoscenepresets.inc`. Zkopírováno 2026-12-23.

- `wavesabre-tests/*.als` (39 souborů) – testovací projekty Ableton Live
  z WaveSabre (`Tests/WaveSabreConvertTests/Tests`, commit `9245fb8`), MIT.
  Presety = stopy, kde je první zapnutý plugin Falcon nebo Slaughter, i se
  zapnutými efekty WaveSabre za ním a tempem projektu (72 Falcon,
  123 Slaughter). Projekty `cputest`, `blanktest`, `compoedit`, `looppoints`,
  `GroupTest` a `SideChain` se přeskakují (duplicity, testy).
- `tunefish/factorypatches.hpp` – tovární patche Tunefish 4
  (`src/tunefish4/Source`, commit `7e48ce8`), GPL-3.0-or-later; 91 patchů
  (bez „INIT“).
- `tunefish/patches/tf4programs` – tytéž programy jako texty (jen pro
  srovnání, nepoužívá se).

Opakování převodu (z kořene repozitáře, archiv je v hlavní složce):

```powershell
C:\ProgramData\anaconda3\python.exe -I tools\demoscene_presets.py archive\src\wavesabre\extracted\WaveSabre-9245fb822c6ab74da607315a55b5149e80329114 archive\src\tunefish\extracted\tunefish-7e48ce8683155d5c37eb317b7ed509481c76a352 src\synth\demoscene\demoscenepresets.inc
```
