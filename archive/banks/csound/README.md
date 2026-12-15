# Csound – sbírky .csd (engine 43 · Csound)

Staženo 2026-12-15 (schválil uživatel v podsession enginu Csound) jako ZIP
snapshot daného commitu z GitHubu (`https://codeload.github.com/<repo>/zip/<commit>`).
Originální ZIPy jsou beze změny, `extracted/` je jejich rozbalený obsah pro práci.
`downloads.txt` obsahuje repozitář, větev, commit, soubor, velikost a SHA-256.
Soubory leží v hlavní pracovní kopii (`D:\Sources\CPP\ACRSynth\archive\banks\csound\`),
na GitHub jde jen tento README.

| Soubor | Repozitář (větev) | Commit | Velikost | Licence |
|---|---|---|---|---|
| `csound-flossmanual_csound-floss-6ce3d72.zip` | [csound-flossmanual/csound-floss](https://github.com/csound-flossmanual/csound-floss) (develop) | `6ce3d720726777e349a3b4e455fbe4385f201c80` | 27 032 632 B | GPL-3.0 (LICENSE v repozitáři) |
| `gosub_csound-explore-8e2745f.zip` | [gosub/csound-explore](https://github.com/gosub/csound-explore) (master) | `8e2745fa60facf6ff66c2b29d1567ff05140a8cf` | 80 052 B | GPL-3.0-or-later |
| `csound_manual-e283623.zip` | [csound/manual](https://github.com/csound/manual) (develop) | `e2836238a3c6f704d93b9943955c08e7d110735c` | 20 667 115 B | **neuvedena** |
| `kunstmusik_csound-live-code-556e369.zip` | [kunstmusik/csound-live-code](https://github.com/kunstmusik/csound-live-code) (main) | `556e36996a17ba17fb80eae19aec5df403b40c03` | 288 559 B | **neuvedena** |

- FLOSS manuál má příklady vložené v kapitolách (`book/*.md`, bloky
  `<CsoundSynthesizer>`), ne jako samostatné `.csd`.
- Bez licence (`csound/manual`, `csound-live-code`): jen archiv a inspirace,
  **nedávat do `sdcard/` ani do commitu**.
- Výběr hratelných nástrojů pro ACRSynth: `tests/csound/scan_csd.py` (statické
  třídění) a `tests/csound/csound_scan.cpp` (zkouška v enginu), výsledky
  v `TESTS_CSOUND.md`.
- Upraveno do `sdcard/csound/` (GPLv3, původ v hlavičce každého souboru):

| Preset na SD | Zdroj |
|---|---|
| `synth/moog_2osc.csd` | FLOSS `book/04-b-subtractive-synthesis.md`, příklad 1 |
| `physical/bowed_string.csd` | FLOSS `book/04-g-physical-modelling.md`, příklady 9 a 10 |
| `drums/phisem_shakers.csd` | FLOSS `book/04-g-physical-modelling.md`, příklad 12 |
| `keys/fm_rhodes.csd` | csound-explore `sccode/fm_rhodes.csd` |
| `synth/wavetable_bass.csd` | csound-explore `sccode/wavetable_bass.csd` |
| `drums/three_kicks.csd` | csound-explore `sccode/3kicks.csd` |
| `drone/audrey_ii.csd` | csound-explore `sccode/audreyII.csd` |
