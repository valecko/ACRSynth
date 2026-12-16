# Povolené nástroje

Nástroje, které Claude smí spouštět bez ptaní (viz `CLAUDE.md`).

| Nástroj | Cesta | K čemu | Povoleno |
|---|---|---|---|
| Docker | `C:\Program Files\Docker\Docker\resources\bin\docker.exe` | build v kontejneru `mt32pi-build` (`docker/*.sh`) | 2026-12-06 |
| git | `git` (Git for Windows) | práce s repozitářem ACRSynth; push jen po dotazu | 2026-12-06 |
| ACRSynth.exe `--selftest` | `out\win\ACRSynth.exe --selftest` | test Windows verze bez okna, zvuku a MIDI (WAV + snímky displeje do `out\win\selftest`); spuštění s oknem jen po dotazu | 2026-12-07 |
| 7-Zip | `C:\Program Files\7-Zip\7z.exe` | výpis a rozbalení archivů (`.7z` apod.) z `archive\` do nové prázdné složky; nic z nich nespouštět | 2026-12-09 |
| soundfont_render_test.exe | `out\soundfont\soundfont_render_test.exe` | konzolový render test SoundFontu (bez okna a zvuku, WAV do `out\soundfont\win`), z `tests/soundfont/build_render_test_win.sh` | 2026-12-15 |
| GitHub CLI (gh) | `archive\tools\gh\gh_2.107.0\bin\gh.exe` | vytváření GitHub releasů a nahrání zipu (publikační session); přihlášení `gh auth login` dělá uživatel | 2026-12-16 |

Příkaz pro build Hammondu (z kořene repozitáře):

```powershell
docker run --rm -v mt32pi-work:/work -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\out:/out" mt32pi-build sh /src/docker/build_hammond.sh
```
