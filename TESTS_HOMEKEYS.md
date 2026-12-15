# TESTS – Home Keys (engine 39, klávesy Casio GT913 z MAME)

Jádro `CHomeKeysCore` (`src/synth/homekeys/homekeyscore.cpp`) nad sdíleným portem
GT913 (`src/synth/gz70sp/gt913*.cpp`, `src/synth/h8/h8.cpp`), obal
`CHomeKeysSynth` (`src/synth/homekeyssynth.cpp`). ROM jsou jen v
`archive/roms/homekeys/` (pro test složka `all/`), do testu se připojí read-only.

<!-- INDEX:START -->
<!-- INDEX:END -->

## 2026-12-15 10-20-00 homekeys_test s ROM – náběh, ladění A4, program change, polyfonie, zátěž, WAV
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: HOMEKEYS, GT913, LADĚNÍ, ZÁTĚŽ, WAV

`tests/homekeys/homekeys_test.cpp` s ROM z `archive/roms/homekeys/all` (sada MAME
0.264, starší názvy souborů). Pro každý model: CRC, náběh firmwaru do příjmu MIDI
(ve standby pulz tlačítka napájení = NMI, stisk 150 ms), ticho, A4 přes programy,
program change mění spektrum, 8 not = 8 hlasů čipu a po doznění 0, zátěž, demo WAV.

| Model | Náběh (emul.) | A4 | Zátěž PC (bez not / 8 not) | Špička dema |
|---|---|---|---|---|
| CTK-551 | 127 ms | 440,00 Hz | 111 / 107 ms | 0,31 |
| CTK-601 | 454 ms | 439,85 Hz | 111 / 108 ms | 0,37 |
| CTK-530 | 489 ms | 440,10 Hz | 75 / 71 ms | 0,30 |
| AP-10 | 230 ms | 439,65 Hz | 79 / 77 ms | 0,54 |

Výsledek **ALL OK**; CTK-630 přeskočen (ROM není v sadě 0.264). Výstup
`out/homekeys/homekeys_<model>.wav` (stupnice + akordy přes hlasy; nikdo zatím
neposlouchal). Poznámka: první měření CTK-551 ukázalo 306 ms – při souběhu jiné
zátěže na PC, opakování 111 ms.

Opravy během testu: dekódování AP-10 / CTK-630 a CTK-530 (slovo CPU = nativní
slovo big-endian regionu, bez prohození bajtů), CTK-601 a CTK-530 se po studeném
startu samy vypnou – náběh čeká i na konec standby a drží stisk napájení 150 ms.

```powershell
docker run --rm -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\archive\roms\homekeys\all:/rom:ro" -v "D:\Sources\CPP\ACRSynth\out\homekeys:/out" mt32pi-build sh /src/tests/homekeys/build_homekeys_test.sh /rom
```

## 2026-12-15 10-15-00 HOMEKEYS_PROBE – počet hlasů přijímaných přes MIDI
- Stav: **DIAGNOSTIKA** · Opakovat: ne · Prostředí: Docker · Klíče: HOMEKEYS, PRESET, PROGRAM, GT913

`homekeys_test` s proměnnou `HOMEKEYS_PROBE=1` (`docker run -e HOMEKEYS_PROBE=1 …`):
program change 0–127 na kanálu 1, A4, podpis harmonických a rozdíl proti předchozímu
programu (≈ 0 = PC ignorován / stejný hlas). Výsledek: **CTK-551 0–99** (100+ jeden
pevný hlas), **CTK-601 0–127** (GM), **CTK-530 0–63** (64+ = hlas 63), **AP-10 0–4**
(5+ = hlas 4) → počty v `homekeysnames.h`.

## 2026-12-15 10-10-00 rom_strings.py a extract_names.py – názvy hlasů z ROM
- Stav: **NÁSTROJ** · Opakovat: ano · Prostředí: Win · Klíče: HOMEKEYS, PRESET, ROM, NÁZVY

`tests/homekeys/rom_strings.py <model> <rom> [min] [dekódovaná.bin]` dekóduje ROM
jako `DecodeRom` a vypíše ASCII řetězce; `extract_names.py <ROM dir>` vypíše pole
C++ s názvy: CTK-551 (100, tabulka za `#Piano 1 `) a CTK-601 (128 GM od
`GrandPno`). CTK-530 a AP-10 názvy v ROM nemají. Použito pro `homekeysnames.cpp`.

```powershell
C:\ProgramData\anaconda3\python.exe -I tests\homekeys\extract_names.py archive\roms\homekeys\all
```

## 2026-12-15 09-30-00 homekeys_test --norom – kontrola jádra bez ROM
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: HOMEKEYS, GT913, ROM, HOST

`tests/homekeys/homekeys_test.cpp` + `build_homekeys_test.sh` (g++ -std=c++14
-Wall -Wextra -Werror v `mt32pi-build`, bez Circle). Bez ROM ověří, že chybějící
nebo špatně velká ROM je odmítnuta, render bez běžícího firmwaru je ticho a všech
5 modelů má tabulku (název, soubor, velikost, CRC, takt, počet hlasů).
Výsledek: **ALL OK**.

S ROM (`homekeys_test <ROM dir> <out dir> [model]`) navíc pro každý model: CRC,
náběh firmwaru, ticho bez not, ladění A4 přes programy 0–70 (±1,5 Hz), program
change mění spektrum, polyfonie 8 not a doznění, zátěž, demo WAV
`homekeys_<model>.wav` – viz záznam „2026-12-15 10-20-00“.

```powershell
docker run --rm -v "D:\Sources\CPP\ACRSynth:/src:ro" mt32pi-build sh /src/tests/homekeys/build_homekeys_test.sh --norom
```

## 2026-12-15 09-35-00 gz70sp_test – regrese GZ-70SP po zobecnění gt913_device
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: GZ70SP, GT913, HOMEKEYS, REGRESE

Po úpravách sdíleného jádra GT913 (konfigurace, háčky portů, FIFO klávesnice, NMI)
znovu `tests/gz70sp/build_gz70sp_test.sh` s ROM
`archive/roms/gz70sp/LANA3_extracted/ROMSXGM.BIN`: **ALL OK** – náběh 511 ms
emulovaného času, A4 438,65 / 439,85 Hz, program, snare, pan OK, 16 hlasů,
zátěž 112 ms bez not / 121 ms se 16 notami (1 s zvuku na PC).

## 2026-12-15 09-45-00 infoscreen + controllermap – profil Home Keys (40 profilů)
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: HOMEKEYS, CONTROLLERMAP, INFOSCREEN, CC

`tests/infoscreen/build_infoscreen_test.sh`: static_assert na počet profilů
(`TSynth::HomeKeys + 1`), nové kontroly knob 1 → CC 1, knob 4 → CC 64,
fader 2 → hlasitost kanálu 2, fader 9 → CC 7. Výsledek **OK**.

```powershell
docker run --rm -v mt32pi-work:/work -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\out:/out" mt32pi-build sh /src/tests/infoscreen/build_infoscreen_test.sh
```

## 2026-12-15 09-50-00 check_aarch64 – překlad enginu Home Keys s přepínači kernelu Pi
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: HOMEKEYS, AARCH64, BUILD, GT913

`tests/homekeys/check_aarch64.sh` (podle `tests/gz70sp/check_aarch64.sh`):
`aarch64-none-elf-g++` s přepínači Circle a `-Werror` pro H8, GT913, GZ-70SP,
Home Keys (jádro, názvy, obal) a společné soubory (`mt32pi.cpp`,
`controllermap.cpp`, `config.cpp`, `panel.cpp`). Kernel se nestaví.
Výsledek **aarch64 compile OK** (objekty enginů 204 kB).

```powershell
docker run --rm -v mt32pi-work:/work:ro -v "D:\Sources\CPP\ACRSynth:/src:ro" mt32pi-build sh /src/tests/homekeys/check_aarch64.sh
```

## 2026-12-15 09-57-00 Windows build s Home Keys
- Stav: **ČÁSTEČNĚ** · Opakovat: ne · Prostředí: Docker · Klíče: HOMEKEYS, WINDOWS, BUILD

`win/build_win.sh` v `mt32pi-win`: překlad OK, linkování do `out\win\` selhalo
(spuštěná aplikace drží `ACRSynth.exe`), proto `make` znovu s
`OUT=/out/win_homekeys` → `out\win_homekeys\ACRSynth.exe`, archiv
`out\builds\ACRSynth 2026-12-15 09-57.exe`; po opravách s ROM znovu totéž →
`out\builds\ACRSynth 2026-12-15 10-23.exe` (aarch64 kontrola znovu OK). Exe
nespuštěno (GUI v podsession ne).
