# Moduly MOD – Amiga Paula (ProTracker)

Testovací moduly enginu Paula (`tests/paula`, `src/synth/paula`). **Převzaté
z archivu ACRComp** (`D:\Sources\CPP\ACRComp\archive\tunes\Paula\`), zkopírované
2026-12-20 beze změny (SHA-256 ověřené). Původní zdroj: The Mod Archive
(modarchive.org), staženo v ACRComp curl přes `api.modarchive.org/downloads.php`
dne 2026-12-19. Všechny mají značku `M.K.` (4 kanály, 31 vzorků).

Moduly jsou autorská díla (licence podle modarchive.org, šíření jen odtud) –
do gitu ani do `sdcard\` nepatří (`.gitignore`: `*.mod`, `/archive/tunes/*/*`).

| Soubor | Zdroj | Velikost (B) | SHA-256 | Staženo |
|---|---|---|---|---|
| space_debris.mod | https://api.modarchive.org/downloads.php?moduleid=57925 | 347 582 | 71e1cbdc8d19fef19fdcf68021ca53e7b9e4d0cdd5266abba73dd369d70d911c | 2026-12-19 |
| stardstm.mod | https://api.modarchive.org/downloads.php?moduleid=59344 | 153 676 | 65f4a9515597eafa15c09ac99d7ef4fdc0c11c57b589ba621ff7b1b45dd4ef57 | 2026-12-19 |
| ELYSIUM.MOD | https://api.modarchive.org/downloads.php?moduleid=40475 | 130 010 | 73eaff8065dbc987045499b1bcf6d179a3043419a43306483caa96c93dfd4c37 | 2026-12-19 |
| hymn_to_aurora.mod | https://api.modarchive.org/downloads.php?moduleid=99684 | 112 590 | 354e66e420d3cf3f4b70969e6cb05c3aed3d2058f8ea2e56b4b22d52b81be288 | 2026-12-19 |

Stránka modulu: `https://modarchive.org/index.php?request=view_by_moduleid&query=<id>`.
Použití: `tests\paula\run_paula_test.ps1` (deník `docs\TESTS_PAULA.md`).
Pro Windows / SD kartu je zkopíruj do `paula\<složka>\` (např. `out\win\paula\demo\`).
