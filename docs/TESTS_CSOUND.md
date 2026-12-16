# TESTS – Csound (Csound 7, soubory .csd)

Jádro `CCsoundCore` (`src/synth/csound/csoundcore.cpp`, obal API Csoundu),
engine `CCsoundSynth` (`src/synth/csoundsynth.cpp`). Knihovna Csound 7.0.0
(LGPL 2.1+) beze změn, seznam zdrojů v `csound.mk`. Bez ROM; demo `.csd`
v `sdcard/csound/`.

<!-- INDEX:START – generuje tools/tests_index.py, ručně neupravovat -->

## Přehled

Stav: **OK** prošel · **CHYBA** ukazuje otevřenou chybu · **ČÁSTEČNĚ** část neověřena · **MĚŘENÍ** výkon/paměť (srovnávací hodnoty) · **DIAGNOSTIKA** jednorázové hledání příčiny · **NÁSTROJ** pomocný skript · **ZASTARALÉ** už neplatí. Opakovat: **ano** = vhodný jako regresní test.

Celkem 11 záznamů: OK 4, ČÁSTEČNĚ 2, NÁSTROJ 5.

| Test | Stav | Opakovat | Prostředí | Klíče |
|---|---|---|---|---|
| 2026-12-15 15-30-00 gen_csound_mk.py – seznam zdrojů knihovny (csound.mk) | NÁSTROJ | ano | Docker | CSOUND, BUILD, CMAKE |
| 2026-12-15 16-00-00 csound_diag – rozbor jednoho .csd (rms, hlasy, log) | NÁSTROJ | ne | Docker | CSOUND, CSD, DIAGNOSTIKA |
| 2026-12-15 16-10-00 wav_zoom.py – výřez WAV a 2. diference do PNG | NÁSTROJ | ne | Win | CSOUND, KLIKY, WAV |
| 2026-12-15 16-30-00 csound_test – demo .csd, ticho, kliky, ladění, hlasy, zátěž, WAV | OK | ano | Docker | CSOUND, CSD, KLIKY, ZÁTĚŽ, WAV |
| 2026-12-15 17-30-00 check_aarch64 – překlad Csoundu s přepínači kernelu Pi | OK | ano | Docker | CSOUND, AARCH64, CIRCLE, NEWLIB |
| 2026-12-15 17-40-00 infoscreen + controllermap s profilem Csound (44 profilů) | OK | ano | Docker | CSOUND, CC, CONTROLLERMAP, INFOSCREEN |
| 2026-12-15 18-19-00 Windows build s enginem Csound | ČÁSTEČNĚ | ano | Docker | CSOUND, WINDOWS, BUILD |
| 2026-12-15 18-45-00 scan_csd.py – statické třídění sbírek .csd | NÁSTROJ | ano | Win | CSOUND, CSD, SBÍRKY, PYTHON |
| 2026-12-15 19-00-00 csound_scan – hromadná zkouška kandidátů ze sbírek | NÁSTROJ | ano | Docker | CSOUND, CSD, SBÍRKY, PÁD |
| 2026-12-15 19-20-00 csound_test – nástroje ze sbírek (7 nových .csd) | OK | ano | Docker | CSOUND, CSD, KLIKY, ZÁTĚŽ, SBÍRKY |
| 2026-12-15 19-30-00 Windows build s opravami enginu (sbírky .csd) | ČÁSTEČNĚ | ano | Docker | CSOUND, WINDOWS, BUILD |

<!-- INDEX:END -->

## 2026-12-15 19-20-00 csound_test – nástroje ze sbírek (7 nových .csd)
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: CSOUND, CSD, KLIKY, ZÁTĚŽ, SBÍRKY

- Rozšíření `tests/csound/csound_test.cpp` (záznam „csound_test“ výše, stejné
  spuštění): smyčka `Adapted` pro synth/moog_2osc, synth/wavetable_bass,
  keys/fm_rhodes, physical/bowed_string, drone/audrey_ii, drums/three_kicks,
  drums/phisem_shakers – překlad, zvuk, bez klipů, bez kliků (bicí jen
  informativně), ticho 1 s po doznění, zátěž.
- Opravy, které test našel: wavetable_bass a three_kicks klip (1,32 / 1,11 →
  nižší úroveň); audrey_ii neutichl (`portk` → lineární doběh, brána
  z `active:k(1, 0, 1)`); phisem_shakers chrastil při držené notě (PhISEM třese
  po celé `p3` → `schedule` 1,5 s); bowed_string téměř tichý (tlak `wgbow`
  0,03–0,1 → 1–5); moog_2osc 164 % jádra při 32 hlasech (`moogladder` →
  `moogladder2`).
- Zátěž PC 32 hlasů (% jádra): moog_2osc 23,1, wavetable_bass 18,5,
  fm_rhodes 37,0, bowed_string 34,7, audrey_ii 3,5 (mono, alwayson).
- Výsledek: **ALL OK (0 failures)**, všech 12 `.csd`.

## 2026-12-15 19-00-00 csound_scan – hromadná zkouška kandidátů ze sbírek
- Stav: **NÁSTROJ** · Opakovat: ano · Prostředí: Docker · Klíče: CSOUND, CSD, SBÍRKY, PÁD

- `tests/csound/csound_scan.cpp` nad `CCsoundCore` (jako engine na Pi): každý
  `.csd` v samostatném procesu (fork, limit 20 s, 1 GB). 0,5 s bez not,
  nota 60, akord 48+64+67, note off, 2 s doznění. Řádek CSV (načtení, chyba,
  rms úseků, špička, CPU, hlasy) a WAV.
- Spuštění: `docker run --rm -v mt32pi-work:/work -v "<kořen>:/src:ro" -v "<kandidáti>:/scan:ro" -v "<wav>:/out" mt32pi-win sh -c 'sh /src/tests/csound/build_csound_test.sh scan /scan/*.csd' > scan.csv`
- Použito k výběru nástrojů do bank a našlo 3 chyby enginu:
  - `<CsOptions>` autorů (`-Q`, `-Ma`, `-+rtmidi=…`) → „hostbased: unknown
    module“, Start failed. Oprava: engine obsah `<CsOptions>` ignoruje.
  - MIDI výstup bez zařízení → `-Q0` a prázdné callbacky výstupu.
  - **pád (SIGSEGV) v `midion`** (14 souborů), ASan: `kvar_out_on`, NULL
    `port`. Chyba Csoundu 7.0.0 (`KOUT_ON` v `H/midiout.h`), patch 1
    v `docker/fetch_csound.sh`.
- Výsledek po opravách: 80 kandidátů, 72 se načte, 8 chyb samotných `.csd`
  (chybějící `outic`, `kvel` před definicí, testy csound-explore pro Launchpad /
  BCR2000), **0 pádů**. Zní 28 (zbytek čeká na CC nebo MIDI soubor).

## 2026-12-15 18-45-00 scan_csd.py – statické třídění sbírek .csd
- Stav: **NÁSTROJ** · Opakovat: ano · Prostředí: Win · Klíče: CSOUND, CSD, SBÍRKY, PYTHON

- `tests/csound/scan_csd.py <extracted> <výstup>`: projde `.csd` sbírek
  a bloky `<CsoundSynthesizer>` z kapitol FLOSS Manual (`book/*.md`). Regexy
  na text bez komentářů zařadí soubor: `MIDI` (massign, cpsmidi, notnum, ctrl7,
  `-M`…), `FILES` (soundin, diskin, GEN01, cesty, sfload, OSC…), `GUI` (FL*,
  invalue, cabbage), `PLUGIN` (py*, lua, STK, faust, vst…). Kandidáti (MIDI bez
  souborů / GUI / pluginů) jdou do `<výstup>/cand/`, souhrn do `scan.csv`.
- Spuštění: `C:\ProgramData\anaconda3\python.exe -I tests\csound\scan_csd.py "D:\Sources\CPP\ACRSynth\archive\banks\csound\extracted" <výstup> > out.txt`
- Výsledek (archivy z `archive/banks/csound/README.md`): manuál Csoundu 1529
  souborů / 59 kandidátů, FLOSS 408 bloků / 14, csound-explore 42 / 7,
  csound-live-code 5 / 0. Většina sbírek je řízená skóre. Hratelné nástroje se
  proto vybraly ručně a přepsaly na MIDI (7 nástrojů z GPL zdrojů, viz
  `README_CSOUND.md`).

## 2026-12-15 19-30-00 Windows build s opravami enginu (sbírky .csd)
- Stav: **ČÁSTEČNĚ** · Opakovat: ano · Prostředí: Docker · Klíče: CSOUND, WINDOWS, BUILD

- `docker run --rm -e WIN_WORK=/work/win-csound -e WIN_OUT=/out/win -v mt32pi-work:/work -v "<worktree>:/src:ro" -v "<worktree>\out:/out" mt32pi-win sh /src/win/build_win.sh`
- `out\win\ACRSynth.exe` (worktree) 13 911 040 B, archiv
  `out\builds\ACRSynth 2026-12-15 19-30.exe`. Kontrola
  `tests/csound/check_aarch64.sh` znovu OK (patch 1, 611 lokalizovaných symbolů).
- **Pozor:** **vždy** předávat vlastní `WIN_WORK` a `WIN_OUT` (`/work/win-csound`,
  `/out/win-csound`). Bez nich build píše do sdíleného `/work/win` (stalo se
  omylem, koordinátor uklidil, viz deník v `TODO_CSOUND.md`).
- **Neověřeno:** spuštění exe.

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
