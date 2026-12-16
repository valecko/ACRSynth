# TESTS – Guitar (fyzikální model kytary)

Jádro `Guitar::CGuitarCore` (`src/synth/guitar/guitarcore.cpp`,
`guitarmodels.cpp`), obal `CGuitarSynth` (`src/synth/guitarsynth.cpp`). Bez ROM.

<!-- INDEX:START – generuje tools/tests_index.py, ručně neupravovat -->

## Přehled

Stav: **OK** prošel · **CHYBA** ukazuje otevřenou chybu · **ČÁSTEČNĚ** část neověřena · **MĚŘENÍ** výkon/paměť (srovnávací hodnoty) · **DIAGNOSTIKA** jednorázové hledání příčiny · **NÁSTROJ** pomocný skript · **ZASTARALÉ** už neplatí. Opakovat: **ano** = vhodný jako regresní test.

Celkem 5 záznamů: OK 4, ČÁSTEČNĚ 1.

| Test | Stav | Opakovat | Prostředí | Klíče |
|---|---|---|---|---|
| 2026-12-15 13-40-00 guitar_test – ladění strun, ohyb, dynamika, ticho, tlumení dlaní, strum, přidělení strun, zátěž, WAV | OK | ano | Docker | GUITAR, LADĚNÍ, STRUM, ZÁTĚŽ, WAV |
| 2026-12-15 13-50-00 analyze_response.py – odezvy těl a snímačů analyticky | OK | ano | Win | GUITAR, FILTRY, TĚLO, SNÍMAČE |
| 2026-12-15 14-00-00 check_aarch64 – překlad Guitar s přepínači kernelu Pi | OK | ano | Docker | GUITAR, AARCH64, CIRCLE, NEWLIB |
| 2026-12-15 14-00-00 infoscreen + controllermap s profilem Guitar (43 profilů) | OK | ano | Docker | GUITAR, CC, CONTROLLERMAP, INFOSCREEN |
| 2026-12-15 14-10-00 Windows build s enginem Guitar | ČÁSTEČNĚ | ano | Docker | GUITAR, WINDOWS, BUILD |

<!-- INDEX:END -->

## 2026-12-15 13-40-00 guitar_test – ladění strun, ohyb, dynamika, ticho, tlumení dlaní, strum, přidělení strun, zátěž, WAV
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: GUITAR, LADĚNÍ, STRUM, ZÁTĚŽ, WAV

- Soubory: `tests/guitar/guitar_test.cpp` + `build_guitar_test.sh` (nativní g++ v
  `mt32pi-build`, C++14, -Wall -Wextra -Werror). WAV a CSV do `out/guitar/`.
- Spuštění (z kořene worktree / repozitáře):
  `docker run --rm -v "<kořen>:/src:ro" -v "<kořen>\out\guitar:/out" mt32pi-build sh /src/tests/guitar/build_guitar_test.sh [--quick]`
  (`--quick` bez demo WAVů).
- Pro každou z 20 kytar:
  - **ladění**: každá struna prázdná a na 7. pražci (`PluckString`, bez
    zesilovače), frekvence z jemného Goertzelova skenu: **0,000 centu** u všech
    kromě unisono strun 12strunné (H, E: −1,85 / −2,20 centu = záměrné
    rozladění chóru 4 centy, tolerance 1 + 4 centy);
  - **ohyb** +2 půltóny: odchylka 0,000 centu;
  - **dynamika** (bez zesilovače – zkreslení dynamiku stlačuje): špička při
    síle 120 > 2× špička při síle 30 a vyšší spektrální těžiště;
  - **výstupní úroveň** se zesilovačem (síla 120): 0,22–0,93;
  - **ticho po note off**: RMS < −100 dB, žádná struna nezní;
  - **tlumení dlaní** (CC 105 = 110): < −30 dB za 0,5 s (−69 až −214 dB);
  - **demo WAV** `guitar_NN_<název>.wav` (10,5 s: tón, akord C, strum G
    dolů / nahoru, ohyb, tlumené osminy): špička ≤ 1,2 (soft limiter obalu
    má koleno 0,75).
- **Přidělení strun**: akord C v náhodném pořadí obsadí 5 strun správně
  (MIDI noty s1=52, s2=48, s3=55, s4=64, s5=60), E2 → F#2 na stejné struně (1 znějící), strum 30 ms dolů
  22,0 / 52,0 / 82,0 / 112,0 / 141,5 / 171,5 ms, nahoru obráceně (rozteč
  30 ± 1,5 ms), program change 6 u typu s 5 kytarami → preset 1.
- **Zátěž** (PC, 12strunná + zesilovač + dozvuk, akordy každých 250 ms):
  8,7–12,1 ms CPU na 1 s zvuku (0,9–1,2 % jádra PC); dema 2,4–15 ms/s.
  Při souběžném Windows buildu ve stejném Dockeru vyšlo 32 ms/s – měřit na
  nezatíženém PC.
  Pi 3 odhad 7–10× víc → 8–15 % jádra (cíl < 20 %), **na Pi neověřeno**.
- Opravy během ladění testu (2026-12-15): detekce úderu nahoru přes počet
  úderů struny (`GetPluckCount`), tlumení 2 ms před novou notou se odečítá od
  čekání strumu (jinak se znějící struny zpožďovaly o 2 ms), úroveň presetu a
  hlasitost až za zesilovačem (nemění zkreslení), `AllSoundOff` vrací směr
  strumu na „dolů“, úrovně presetů vyrovnány (demo špička 0,63–1,18).

## 2026-12-15 13-50-00 analyze_response.py – odezvy těl a snímačů analyticky
- Stav: **OK** · Opakovat: ano · Prostředí: Win · Klíče: GUITAR, FILTRY, TĚLO, SNÍMAČE

- Soubor: `tests/guitar/analyze_response.py` (numpy, matplotlib).
- Spuštění: `C:\ProgramData\anaconda3\python.exe -I tests\guitar\analyze_response.py out\guitar`
  po `guitar_test` (čte `out/guitar/guitar_response.csv`).
- Načte tabulky z `guitarmodels.cpp`, spočítá RBJ bikvady v double a porovná
  s C++ (float koeficienty): těla ≤ 0,047 dB, snímače ≤ 0,0001 dB.
- Každý mód těla bez silnějšího souseda v ±15 % je lokální maximum (3–9 módů
  na tělo). Nejsilnější: dreadnought 103 Hz (+5,9 dB), jumbo 93 Hz (+7,0 dB),
  klasická 100 Hz (+4,9 dB), archtop 250 Hz (+4,0 dB).
- Rezonance snímačů = analogový prototyp do 0,2 %: single coil 4459 Hz
  +9,1 dB, P90 3432 Hz +7,4 dB, humbucker 2395 Hz +5,5 dB, basové 2949 /
  2517 Hz.
- Hřeben polohy snímače: nula na harmonické k = 1/p o 16–29 dB pod maximem
  (Strat neck 0,247 → 4. harmonická −28,5 dB; bridge 0,075 → 13. −22,1 dB).
- Graf `out/guitar/guitar_response.png`.

## 2026-12-15 14-00-00 check_aarch64 – překlad Guitar s přepínači kernelu Pi
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: GUITAR, AARCH64, CIRCLE, NEWLIB

- Soubor: `tests/guitar/check_aarch64.sh` (podle `tests/combo/check_aarch64.sh`).
- Spuštění: `docker run --rm -v mt32pi-work:/work:ro -v "<kořen>:/src:ro" mt32pi-build sh /src/tests/guitar/check_aarch64.sh`
- `aarch64-none-elf-g++` -std=c++14 -Werror: guitarcore.o 17,7 kB, guitarmodels.o
  4,9 kB, guitarsynth.o 5,3 kB textu; jádro nepotřebuje symboly mimo
  newlib / Circle; přeloží se i `mt32pi.cpp`, `controllermap.cpp`,
  `config.cpp`, `panel.cpp` se zapojením enginu. Kernel se nestavěl.

## 2026-12-15 14-00-00 infoscreen + controllermap s profilem Guitar (43 profilů)
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: GUITAR, CC, CONTROLLERMAP, INFOSCREEN

- Soubor: `tests/infoscreen/build_infoscreen_test.sh` (`controllermap_test.cpp`
  doplněn: jména „(SC-88)“ a „Guitar“, smyčka do `TSynth::Guitar`, kontroly
  K1 → CC 102, K8 → CC 108, F1 → CC 7, F2 → CC 109, F9 → CC 11, zástupce
  SC-88 nic nepřevádí).
- Výsledek OK; BMP do `out/guitar/infoscreen/`.

## 2026-12-15 14-10-00 Windows build s enginem Guitar
- Stav: **ČÁSTEČNĚ** · Opakovat: ano · Prostředí: Docker · Klíče: GUITAR, WINDOWS, BUILD

- Kopie `win/build_win.sh` s oddělenými složkami: objekty ve svazku
  `/work/win_guitar`, výstup `out/guitar/win/` (worktree), Munt zkopírovaný
  z `/work/win/build-munt`.
- Spuštění: kopie skriptu s `W=/work/win_guitar`, `OUT=/out/guitar/win` (sed
  nad `win/build_win.sh`), `docker run --rm -v mt32pi-work:/work -v "<worktree>:/src:ro" -v "<worktree>\out:/out" mt32pi-win sh <kopie>`.
- Výsledek: překlad a link bez chyb (celý projekt od nuly, ~25 min),
  `ACRSynth.exe` 9,9 MB, obsahuje tabulky kytar. Archiv:
  `out\builds\ACRSynth 2026-12-15 14-16.exe`.
- ČÁSTEČNĚ: exe **nespuštěno** (GUI a zvuk jen se svolením uživatele),
  selftest se v podsession nespouští.
