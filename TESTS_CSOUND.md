# TESTS – Csound (Csound 7, soubory .csd)

Jádro `CCsoundCore` (`src/synth/csound/csoundcore.cpp`, obal API Csoundu),
engine `CCsoundSynth` (`src/synth/csoundsynth.cpp`). Knihovna Csound 7.0.0
(LGPL 2.1+) beze změn, seznam zdrojů v `csound.mk`. Bez ROM; demo `.csd`
v `sdcard/csound/`.

<!-- INDEX:START – generuje tools/tests_index.py, ručně neupravovat -->

## Přehled

Stav: **OK** prošel · **CHYBA** ukazuje otevřenou chybu · **ČÁSTEČNĚ** část neověřena · **MĚŘENÍ** výkon/paměť (srovnávací hodnoty) · **DIAGNOSTIKA** jednorázové hledání příčiny · **NÁSTROJ** pomocný skript · **ZASTARALÉ** už neplatí. Opakovat: **ano** = vhodný jako regresní test.

Celkem 7 záznamů: OK 3, ČÁSTEČNĚ 1, NÁSTROJ 3.

| Test | Stav | Opakovat | Prostředí | Klíče |
|---|---|---|---|---|
| 2026-12-15 15-30-00 gen_csound_mk.py – seznam zdrojů knihovny (csound.mk) | NÁSTROJ | ano | Docker | CSOUND, BUILD, CMAKE |
| 2026-12-15 16-00-00 csound_diag – rozbor jednoho .csd (rms, hlasy, log) | NÁSTROJ | ne | Docker | CSOUND, CSD, DIAGNOSTIKA |
| 2026-12-15 16-10-00 wav_zoom.py – výřez WAV a 2. diference do PNG | NÁSTROJ | ne | Win | CSOUND, KLIKY, WAV |
| 2026-12-15 16-30-00 csound_test – demo .csd, ticho, kliky, ladění, hlasy, zátěž, WAV | OK | ano | Docker | CSOUND, CSD, KLIKY, ZÁTĚŽ, WAV |
| 2026-12-15 17-30-00 check_aarch64 – překlad Csoundu s přepínači kernelu Pi | OK | ano | Docker | CSOUND, AARCH64, CIRCLE, NEWLIB |
| 2026-12-15 17-40-00 infoscreen + controllermap s profilem Csound (44 profilů) | OK | ano | Docker | CSOUND, CC, CONTROLLERMAP, INFOSCREEN |
| 2026-12-15 18-19-00 Windows build s enginem Csound | ČÁSTEČNĚ | ano | Docker | CSOUND, WINDOWS, BUILD |

<!-- INDEX:END -->

## 2026-12-15 16-30-00 csound_test – demo .csd, ticho, kliky, ladění, hlasy, zátěž, WAV
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: CSOUND, CSD, KLIKY, ZÁTĚŽ, WAV

- Soubory: `tests/csound/csound_test.cpp` + `build_csound_test.sh` (obraz
  `mt32pi-win`, nativní g++ pro Linux; knihovnu staví `csound_lib.mk` do
  `/work/hammond/build-csound-test/lib`, `csoundcore.cpp` s
  `-Wall -Wextra -Werror`). WAV do `out/cstest/`.
- Spuštění (z kořene worktree / repozitáře):
  `docker run --rm -v mt32pi-work:/work -v "<kořen>:/src:ro" -v "<kořen>\out\cstest:/out" mt32pi-win sh /src/tests/csound/build_csound_test.sh`
  (`CSTEST_LOG=1` vypíše i log Csoundu).
- Co ověřuje:
  - všech 5 demo `.csd` se přeloží, vydá zvuk a po note off do 3 s utichne;
  - chybný `.csd` vrátí chybu kompilace (bez pádu), engine zůstane použitelný;
  - **detektor kliků** se sám kontroluje: utnutý sinus musí být klik (poměr
    268,5), plynulý sinus ne; práh poměru 25 (hrany pily dávají ~20);
  - kliky u melodických presetů 0, u bicích se jen vypisují (náběhy úderů);
  - pluck: A3 = **220,00 Hz** (streson, dřív wgpluck2 217,9 Hz);
  - kanál `voices` (`active:k(1)`) hlásí správně 8/16/32 hlasů;
  - špička výstupu < 1 (fm_epiano 0,853 po snížení úrovně).
- Zátěž na PC (% jednoho jádra, 8 / 16 / 32 hlasů):
  - subtractive 5,3 / 11,0 / 21,7 %;
  - fm_epiano 2,1 / 4,1 / 8,5 %;
  - pluck_guitar 3,6 / 7,6 / 16,4 % (wgpluck2 verze 3,3 / 6,9 / 14,5 %);
  - pad_strings 7,5 / 14,6 / 29,3 % (idle s dozvukem 1,5 %);
  - drum_kit (16 úderů) 28,6 ms CPU na 1 s zvuku;
  - kompilace presetu při přepnutí (pad) 7,2–7,6 ms.
- Výsledek: **ALL OK (0 failures)**.

## 2026-12-15 16-00-00 csound_diag – rozbor jednoho .csd (rms, hlasy, log)
- Stav: **NÁSTROJ** · Opakovat: ne · Prostředí: Docker · Klíče: CSOUND, CSD, DIAGNOSTIKA

- Soubor: `tests/csound/csound_diag.cpp`, spuštění
  `... mt32pi-win sh /src/tests/csound/build_csound_test.sh diag <soubor.csd> [nota]` (cesta relativně ke složce `sdcard/csound`).
- Načte `.csd`, každých 100 ms vypíše rms, počet hlasů a log Csoundu. Použit
  k nalezení tichých presetů (výchozí hodnota `chn_k` je jen nápověda, proto
  `chnset` v hlavičce) a chybného `active(1)` (vyhodnotí se jen při init).

## 2026-12-15 16-10-00 wav_zoom.py – výřez WAV a 2. diference do PNG
- Stav: **NÁSTROJ** · Opakovat: ne · Prostředí: Win · Klíče: CSOUND, KLIKY, WAV

- Soubor: `tests/csound/wav_zoom.py <wav> <čas_ms> [šířka_ms] <png>`
  (`C:\ProgramData\anaconda3\python.exe -I`, matplotlib).
- Použit k rozboru „kliků“ v subtractive: šlo o hrany pily (poměr ~20), ne
  o chybu obálky → práh detektoru 25 a samokontrola detektoru.

## 2026-12-15 15-30-00 gen_csound_mk.py – seznam zdrojů knihovny (csound.mk)
- Stav: **NÁSTROJ** · Opakovat: ano · Prostředí: Docker · Klíče: CSOUND, BUILD, CMAKE

- Soubory: `tests/csound/gen_csound_mk.py`, `docker/fetch_csound.sh`,
  `docker/csound/Custom.cmake`.
- Spuštění (v `mt32pi-win`, po `fetch_csound.sh`):
  `python3 /src/tests/csound/gen_csound_mk.py /work/hammond/external > /src/csound.mk`
  (worktree připojit pro zápis).
- Z `compile_commands.json` CMake konfigurace (BARE_METAL, bez pluginů, float)
  vybere zdroje cíle `csound` (277 souborů, z toho 12 C++), definice a include
  cesty. Joystick (plugin) je vyřazený.

## 2026-12-15 17-30-00 check_aarch64 – překlad Csoundu s přepínači kernelu Pi
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: CSOUND, AARCH64, CIRCLE, NEWLIB

- Soubor: `tests/csound/check_aarch64.sh` (obraz `mt32pi-build`, potřebuje
  vygenerovaný parser v `/work/hammond/external/csound-cfg` z `mt32pi-win`).
- Spuštění: `docker run --rm -v mt32pi-work:/work -v "<kořen>:/src:ro" mt32pi-build sh /src/tests/csound/check_aarch64.sh`
- Přeloží celou knihovnu (C++ s `include/csoundcompat/csound_prefix.h`),
  `csoundcore`, `csoundsynth` a `csoundcompat.c` s `-Werror` a s include
  Circle + newlib, společné soubory (mt32pi, controllermap, config, panel);
  `ld -r` celé knihovny hlídá nedefinované symboly mimo libc / Circle.
- Lokalizace jako v `Kernel.mk` (`ld -r` + `objcopy --keep-global-symbol='csound*'`):
  globálních zůstane 611 symbolů API `csound*`, žádný jiný.
- Výsledek: **aarch64 compile OK**. Velikost knihovny: text 2 891 315 B,
  data 109 260 B, bss 8 802 B (~3,0 MB); csoundcore.o 3 974 B,
  csoundsynth.o 19 636 B.
- Kernel (`Kernel.mk`) se zatím nestavěl – viz `TODO_CSOUND.md`.

## 2026-12-15 17-40-00 infoscreen + controllermap s profilem Csound (44 profilů)
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: CSOUND, CC, CONTROLLERMAP, INFOSCREEN

- Soubory: `tests/infoscreen/` (beze změny skriptu),
  `tests/infoscreen/controllermap_test.cpp` doplněn o Csound.
- Spuštění: jako u ostatních enginů (`mt32pi-build`), výstup do `out/cstest`.
- static_assert počtu profilů podle `TSynth` prošel, profil Csound (k1–k8,
  f1–f8, F9 Volume) se zobrazí. Výsledek: exit 0, **OK**.

## 2026-12-15 18-19-00 Windows build s enginem Csound
- Stav: **ČÁSTEČNĚ** · Opakovat: ano · Prostředí: Docker · Klíče: CSOUND, WINDOWS, BUILD

- Spuštění: `docker run --rm -e WIN_WORK=/work/win-csound -v mt32pi-work:/work -v "<kořen>:/src:ro" -v "<kořen>\out:/out" mt32pi-win sh /src/win/build_win.sh`
- Výsledek: `out\win\ACRSynth.exe` 13 910 528 B, archiv
  `out\builds\ACRSynth 2026-12-15 18-19.exe`.
- Opravy pro MinGW: `-include windows.h` pro C zdroje Csoundu (bez libsndfile
  ho nic nevloží), `csoundcompat.c` (pipe, fork, kill), knihovna slinkovaná do
  jednoho objektu s globálními jen `csound*` (kolize `reverb` se setBfree).
- **Neověřeno:** spuštění exe (okno, zvuk) – jen na pokyn uživatele.
