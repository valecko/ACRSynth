# TESTS – OPL3 (engine Yamaha YMF262 / ymfm, varianty Creative CQM a ESS ESFM)

<!-- INDEX:START -->
<!-- INDEX:END -->

## 2026-12-06 15-50-00 opl3_wav_test – GM přehrávač OPL3 na PC
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: OPL3, YMFM, GENMIDI, WAV, GM

Spouští jádro enginu `src/synth/opl3/oplmidi.cpp` (stejný kód jako v kernelu) s
ymfm a vestavěnou bankou DMXOPL3 nativním g++ v kontejneru `mt32pi-build` a
zapisuje `out/opl3_test.wav` (12,3 s, 48 kHz stereo).

Spuštění (předtím musí proběhnout `docker/build_hammond.sh`, který naklonuje ymfm
do svazku `mt32pi-work`):

```powershell
docker run --rm -v mt32pi-work:/work -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\out:/out" mt32pi-build sh /src/tests/opl3/build_opl3_test.sh
```

Soubory: `tests/opl3/opl3_wav_test.cpp`, `tests/opl3/build_opl3_test.sh`.
Od 2026-12-18 test hraje stejnou sekvenci na třech čipech (viz záznam „varianty CQM a ESFM“
níže); výsledky ymfm v tabulce platí dál.

| Část | Výsledek |
|---|---|
| 1. banka | načtena; program 1 „Acoustic Grand Piano“, 49 „String Ensemble 1 (DMX)“ |
| 2. melodie | piano akord špička 0,235 (6 hlasů – dvojhlasý nástroj), smyčce 0,081 |
| 3. bicí (kanál 10) | kick/snare/hi-hat špička 0,183 |
| 4. pitch bend +2 půltóny | poměr průchodů nulou 1,128 (očekáváno 1,122) |
| 5. sustain | pedál drží notu, uvolnění pedálu ji pustí, po `AllNotesOff` ticho |
| 6. 30 not najednou | 18 hlasů (krádež nejstaršího), špička 0,460 |
| 7. rychlost (x86, orientačně) | 0,023–0,028 s CPU na 1 s zvuku |

## 2026-12-06 15-56-00 build kernelu s OPL3 (Docker)
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: OPL3, YMFM, BUILD, KERNEL, DOCKER

`docker/build_hammond.sh` (pi3-64): 0 varování, `kernel8.img` 633 263 B gzip
(s DX7 bez OPL3 616 481 B). ymfm se překládá s `-w` (třetí strana), vlastní kód
s `-Werror -Wextra`.

## 2026-12-18 18-20-00 opl3_wav_test – varianty Creative CQM a ESS ESFM
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: OPL3, CQM, ESFM, WAV, VARIANTY

Stejná GM sekvence (části 1–6) na ymfm, Nuked CQM a ESFMu (režim OPL3), zápis
`out/opl3_test.wav`, `out/opl3_cqm_test.wav`, `out/opl3_esfm_test.wav` (každý 12,3 s,
48 kHz). Navíc: 8. žádné NaN / Inf, 9. přepnutí čipu (`COPLMidi::SetChip`) zastaví hlasy,
nechá program kanálu a další nota hraje na novém čipu (ymfm → ESFM → CQM).
Spuštění stejným příkazem jako výše (`build_opl3_test.sh` přeloží i C jádra s `-w`).

| Část | ymfm | CQM | ESFM |
|---|---|---|---|
| piano akord (špička) | 0,235 | 0,251 | 0,235 |
| smyčce | 0,081 | 0,094 | 0,083 |
| bicí | 0,183 | 0,188 | 0,180 |
| pitch bend +2 (poměr) | 1,128 | 1,128 | 1,128 |
| sustain, ticho po uvolnění | ok | ok | ok |
| 30 not (18 hlasů, špička) | 0,460 | 0,476 | 0,460 |
| NaN / Inf | ne | ne | ne |
| CPU na 1 s zvuku (x86, 2 běhy) | 23–29 ms | 86–102 ms | 118–186 ms |

Úrovně CQM a ESFM byly bez úpravy poloviční (piano 0,125 / 0,117) → v `COPLMidi::Render`
×2. Poměr zátěže proti ymfm: CQM ~3,5×, ESFM ~5–6×. Odhad Pi 3 (7–10× PC): ymfm 16–29 %,
CQM 60–100 %, ESFM 80–190 % jádra – nutno změřit na desce.

## 2026-12-18 18-25-00 build Windows a kernelu Pi s variantami CQM a ESFM
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: OPL3, CQM, ESFM, BUILD, KERNEL, WINDOWS

`win/build_win.sh` (`mt32pi-win`): OK, archiv `out\builds\ACRSynth 2026-12-18 19-16.exe`
(13 957 632 B). `docker/build_hammond.sh` (pi3-64, s JV-880): 0 varování, `kernel8.img`
6 429 977 B gzip (předtím 6 410 959 B, +19 KB), `_end` 0xea6a38 < limit 0x1880000.
`out\sdcard\` nebylo aktualizováno (dělá hlavní session).

## 2026-12-18 18-05-00 extract_86box_fm.py – vyjmutí Nuked CQM a ESFMu z 86Boxu
- Stav: **NÁSTROJ** · Opakovat: ano · Prostředí: Win · Klíče: OPL3, CQM, ESFM, 86BOX, EXTRAKCE

Z archivu `archive/src/86box/86Box-397e850f….zip` zapíše `src/synth/opl3/esfmu/esfm.c`,
`esfm.h`, `esfm_registers.c` (beze změny) a `src/synth/opl3/cqm/snd_cqm_nuked.c/.h`
(jen jádro čipu, ovladač 86Boxu odříznutý, změny s komentářem `ACRSynth:`). Použit pro
převzatý kód variant CQM a ESFM; opakované spuštění dá stejné soubory.

```powershell
C:\ProgramData\anaconda3\python.exe -I tests\opl3\extract_86box_fm.py
```

## Neověřeno
- Varianty CQM a ESFM na Pi 3: poslech, zátěž CPU při 18 hlasech (zejména ESFM), přepínání
  tlačítkem 1 a OLED (`CQM <banka>`, `ESFM <banka>`). Windows GUI nespuštěno (jen build).
- Běh na Pi 3 (zvuk, zátěž CPU při 18 hlasech – ymfm běží na 49 716 Hz, LCD,
  načtení vlastní banky ze SD). Na desku jen po dotazu.
