# TESTS – Home Keys (engine 39, klávesy Casio GT913 z MAME)

Jádro `CHomeKeysCore` (`src/synth/homekeys/homekeyscore.cpp`) nad sdíleným portem
GT913 (`src/synth/gz70sp/gt913*.cpp`, `src/synth/h8/h8.cpp`), obal
`CHomeKeysSynth` (`src/synth/homekeyssynth.cpp`). ROM jsou jen v
`archive/roms/homekeys/` (pro test složka `all/`), do testu se připojí read-only.

<!-- INDEX:START -->
<!-- INDEX:END -->

## 2026-12-15 13-15-00 homekeys_test s ROM – rodina GEW7 (9 modelů Yamaha)
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: HOMEKEYS, YAMAHA, GEW7, ROM

`homekeys_test` se všemi ROM v `archive/roms/homekeys/all` (Casio 5, PSR-11,
PSR-150, PSR-110, PSR-75, PSR-180, PSR-76, PSS-12, PSS-6, PSR-190, PSR-78; PSS-170
bez ROM přeskočen): **ALL OK**, `yamaha_synth_test` ALL OK. Modely GEW7: náběh
1500 ms emulovaného času, A4 439,90–440,00 Hz (nota 36 = C2 sedí u všech),
program change mění spektrum (L1 0,24–0,53), 8 not = 9–12 hlasů čipu, po uvolnění
ticho (PSS-12 / PSS-6 hlásí 12 aktivních slotů, výstup je tichý). Zátěž na PC
64–89 ms CPU na 1 s zvuku. Demo špičky PSR-180 a novější ~1,1 (GEW7 ořezává na
16 bitů jako v MAME). Log `out\homekeys\test_all.log`, WAV
`out\homekeys\homekeys_<model>.wav` (neposlechnuto).

Průběh: první běh selhal (11 chyb) – generátor nebral `port_pullup_w` jako
výstupní callback (chyběl výběr řádků 10–14 na PF / PC), pak PSR-180 po číslicích
1, 3, 7 spouštěl bicí pady / Start (viz `gew7_button_diag`) → ioport dostává celý
latch bez masky DDR.

```powershell
docker run --rm -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\archive\roms\homekeys\all:/rom:ro" -v "D:\Sources\CPP\ACRSynth\out\homekeys:/out" mt32pi-build sh /src/tests/homekeys/build_homekeys_test.sh /rom
```

## 2026-12-15 13-05-00 gew7_button_diag – falešné stisky tlačítek na PSR-180
- Stav: **DIAGNOSTIKA** · Opakovat: ne · Prostředí: Docker · Klíče: HOMEKEYS, GEW7, MATICE, PSR-180

`tests/homekeys/gew7_button_diag.cpp`: po startu jen program change 0, 11 … 99
a špička výstupu. S maskou DDR v zápisu portu zněl PSR-180 po pc 11 / 33 / 77
(číslice 1, 3, 7 = sloupce 13 a 14 sdílejí bity s bicími pady a Start / Stop) →
sloupec displeje zůstal vybraný. Se zápisem celého latche ticho, celý host test
OK. Překlad (objekty jako `build_homekeys_test.sh`, bez testu):

```powershell
docker run --rm -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\archive\roms\homekeys\all:/rom:ro" mt32pi-build sh -c 'B=/tmp/b; mkdir -p $B; for f in h8/h8 gz70sp/gt913 gz70sp/gt913_sound homekeys/homekeyscore homekeys/homekeysnames homekeys/homekeysgt913 homekeys/homekeysmatrix homekeys/hd6301emu homekeys/homekeyshd6301 homekeys/gew7emu homekeys/homekeysgew7; do g++ -O2 -std=c++14 -I /src/include -isystem /src/external/ymfm/src -c /src/src/synth/$f.cpp -o $B/$(basename $f).o; done; for f in ymfm_opl ymfm_adpcm ymfm_pcm; do g++ -O2 -std=c++14 -c /src/external/ymfm/src/$f.cpp -o $B/$f.o; done; g++ -O2 -std=c++14 -I /src/include /src/tests/homekeys/gew7_button_diag.cpp $B/*.o -o $B/d && $B/d /rom/xp687a00.ic6 10'
```

## 2026-12-15 12-50-00 gen_gew7_models.py – tabulky zapojení modelů GEW7 z MAME
- Stav: **NÁSTROJ** · Opakovat: ano · Prostředí: Win · Klíče: HOMEKEYS, GEW7, MATICE, GENERÁTOR

`tests/homekeys/gen_gew7_models.py` čte bloky `INPUT_PORTS` z
`yamaha/ympsr150.cpp` (včetně `PORT_INCLUDE` / `PORT_MODIFY`) a generuje
`include/synth/homekeys/gew7models.hxx`: pole portů (`keys_r`, `keys_w`,
`pwm_col_w`, přepínač, LCD), klávesy (nota MIDI, C1 MAME = 36) a tlačítka panelu
s názvy, defvalue čtení / zápisu. Zapojení callbacků portů (`port_in_cb` /
`port_out_cb`, `port_pullup_w` patří mezi výstupy), vynucené bity a výstupní
kanál jsou ručně v tabulce `MACHINES`. `--list` vypíše tlačítka a rozsah not
modelů (podklad pro výběr hlasů).

```powershell
C:\ProgramData\anaconda3\python.exe -I tests\homekeys\gen_gew7_models.py archive\src\mame\mame-148ff819fe7d13dde7a208f65566f4e747b5f3c5\src\mame\yamaha\ympsr150.cpp include\synth\homekeys\gew7models.hxx
```

## 2026-12-15 13-20-00 Regrese po rodině GEW7 – aarch64, infoscreen, Windows
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: HOMEKEYS, AARCH64, BUILD, INFOSCREEN

`check_aarch64.sh` „aarch64 compile OK“, `tests\infoscreen` OK, Windows build
(`OUT=/out/win_homekeys`) OK → archiv `out\builds\ACRSynth 2026-12-15 13-17.exe`
(nespuštěn). GZ-70SP se nespouštěl (sdílené jádro GT913 beze změny).

## 2026-12-15 12-30-00 homekeys_test s ROM Yamaha – PSR-11 a PSR-150 s firmwarem
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: HOMEKEYS, YAMAHA, HD6301, GEW7, LADĚNÍ, ZÁTĚŽ

Stejný `homekeys_test` jako u Casio, ROM `yamaha6301y0a72.ic1` a `xl561a00.ic4`
zkopírované do `archive/roms/homekeys/all`. PSS-170 přeskočen (ROM nestažena).

| Model | Náběh (emul.) | A4 | Program change | 8 not | Zátěž PC (bez not / 8 not) | Špička dema |
|---|---|---|---|---|---|---|
| PSR-11 | 1000 ms | 440,00 Hz | 0 → 10 jiné spektrum (L1 1,02) | 8 hlasů, pak 0 | 30 / 27 ms | 0,268 |
| PSR-150 | 1500 ms | 439,95 Hz (program 20; 0: 440,35, 50: 436,75) | 0 → 10 jiné spektrum (L1 0,26) | 9 hlasů, pak 1 (ticho) | 85 / 78 ms | 0,914 |

Ladění A4 potvrzuje zapojení klávesové matice, změna spektra volbu hlasu
tlačítky / číselníkem. Demo WAV v `out\homekeys\homekeys_psr11.wav`,
`homekeys_psr150.wav` (neposlechnuto).

```powershell
docker run --rm -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\archive\roms\homekeys\all:/rom:ro" -v "D:\Sources\CPP\ACRSynth\out\homekeys:/out" mt32pi-build sh /src/tests/homekeys/build_homekeys_test.sh /rom
```

## 2026-12-15 11-40-00 yamaha_synth_test – Yamaha PSR-11 / PSS-170 / PSR-150 se syntetickou ROM
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: HOMEKEYS, YAMAHA, HD6301, GEW7, MATICE

`tests/homekeys/yamaha_synth_test.cpp` (spouští ho `build_homekeys_test.sh` před
`homekeys_test`). Bez ROM z MAME: ručně napsaný strojový kód 6301 (PSR-11,
PSS-170, 16 KB) a 65C02 (PSR-150, 512 KB s tabulkou vzorků GEW7 a čtvercovým
vzorkem) čte klávesu C6 z matice podle zapojení MAME a zapíná / vypíná tón na
YM3812 / YM2413 (ymfm) nebo PCM GEW7. U PSR-150 tón zazní jen po přerušení
časovače 0 (ověřuje časovač, IRQ, RTI a mazání příznaku). Kontroly: náběh, ticho,
C6 = tón a 1 hlas, uvolnění = 0 hlasů, B5 nespouští, bez neplatné instrukce.

| Model | Špička tónu | Zátěž PC (ms na 1 s zvuku, samotný test) |
|---|---|---|
| PSR-11 | 0,127 | 40–42 |
| PSS-170 | 0,105 | 38–41 |
| PSR-150 | 0,986 | 58 |

Firmware Yamaha **neověřen** (ROM nestaženy). Při souběžném Windows buildu
vycházejí zátěže asi 3× vyšší – měřit bez souběhu.

```powershell
docker run --rm -v "D:\Sources\CPP\ACRSynth:/src:ro" mt32pi-build sh /src/tests/homekeys/build_homekeys_test.sh --norom
```

## 2026-12-15 11-45-00 gen_w65c02.py – generátor instrukcí W65C02 pro GEW7
- Stav: **NÁSTROJ** · Opakovat: ano · Prostředí: Win · Klíče: HOMEKEYS, GEW7, W65C02, GENERÁTOR

`tests/homekeys/gen_w65c02.py` čte popisy instrukcí MAME (`om6502.lst`,
`ow65c02.lst`, `dw65c02.lst` z archivované složky `cpu/m6502`) a vypisuje jen
„full“ varianty pro třídu `gew7_device` do
`include/synth/homekeys/w65c02ops.hxx` (185 instrukcí + `do_exec_full`). Kód MAME
neimportuje (nahrazuje `m6502make.py`), ověřuje, že žádná instrukce nemá `eat-all-cycles`.

```powershell
C:\ProgramData\anaconda3\python.exe -I tests\homekeys\gen_w65c02.py archive\src\mame\mame-148ff819fe7d13dde7a208f65566f4e747b5f3c5\src\devices\cpu\m6502 include\synth\homekeys\w65c02ops.hxx
```

## 2026-12-15 11-50-00 Regrese po přidání Yamaha – Casio s ROM, GZ-70SP, infoscreen, aarch64, Windows
- Stav: **OK** · Opakovat: ne · Prostředí: Docker · Klíče: HOMEKEYS, GT913, GZ70SP, WINDOWS, BUILD

Po rozdělení jádra na stroje (`homekeysgt913.cpp` atd.): `homekeys_test` s ROM
ALL OK (všech 5 Casio modelů naběhne, ladí, 8 not; Yamaha bez ROM přeskočeny),
`gz70sp_test` ALL OK, `tests\infoscreen` OK (Home Keys profil beze změny),
`check_aarch64.sh` „aarch64 compile OK“, Windows build (`make` s
`OUT=/out/win_homekeys`, `out\win` drží cizí proces) → archiv
`out\builds\ACRSynth 2026-12-15 12-01.exe`, nespuštěn (GUI v podsession ne).
Zátěže z tohoto běhu nejsou srovnatelné (souběžný Windows build).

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
| CTK-630 | 489 ms | 439,90 Hz | 79 / 82 ms | 0,59 |

Výsledek **ALL OK**; CTK-630 doměřen později týž den s ROM z MAME 0.290
(`build_homekeys_test.sh /rom ctk630`). Výstup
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
(5+ = hlas 4), **CTK-630 0–98/99** (99+ zní jako 98; ponecháno 100 podle panelu)
→ počty v `homekeysnames.h`.

## 2026-12-15 10-10-00 rom_strings.py a extract_names.py – názvy hlasů z ROM
- Stav: **NÁSTROJ** · Opakovat: ano · Prostředí: Win · Klíče: HOMEKEYS, PRESET, ROM, NÁZVY

`tests/homekeys/rom_strings.py <model> <rom> [min] [dekódovaná.bin]` dekóduje ROM
jako `DecodeRom` a vypíše ASCII řetězce; `extract_names.py <ROM dir>` vypíše pole
C++ s názvy: CTK-551 (100, tabulka za `#Piano 1 `) a CTK-601 (128 GM od
`GrandPno`). CTK-630, CTK-530 a AP-10 názvy v ROM nemají. Použito pro `homekeysnames.cpp`.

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
