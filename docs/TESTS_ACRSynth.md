# TESTS – ACRSynth (společné)

Testy jednotlivých enginů: `TESTS_DEXED.md`, `TESTS_OPL3.md`, `TESTS_MINISYNTH.md`,
`TESTS_OPEN303.md`, `TESTS_PLAITS.md`, `TESTS_AMY.md`, `TESTS_PHYSICAL.md`, `TESTS_EPIANO.md`, `TESTS_STK.md`, `TESTS_AEOLUS.md`, `TESTS_JX10.md`, `TESTS_OBXD.md`, `TESTS_PIANO.md`, `TESTS_IMFC.md`, `TESTS_SC55.md`, `TESTS_CHIPS.md`, `TESTS_FMCHIPS.md`, `TESTS_GRANULAR.md`, `TESTS_VECTOR.md`, `TESTS_FAUST.md`, `TESTS_TAPE.md`, `TESTS_BRISTOL.md`, `TESTS_TX81Z.md`.

## 2026-12-24 10-41-08 midiplayer_test – přehrávač MIDI souborů
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: MIDIPLAYER, SMF, PANEL, OLED, TLAČÍTKA

`tests/midiplayer/build_midiplayer_test.sh` (`mt32pi-build`, g++ se sanitizery): test si vytvoří
složky a soubory a přes tlačítka `CPanel` ověří pořadí složek a souborů, časy událostí (tempo,
running status, SMPTE, SysEx dělený F0/F7), pauzu, sloupce kanálů po 5 s, výměnu enginu za hraní,
engine s jedním zvukem, zdržení, vadné soubory a všechny useknuté délky souboru. Stránky OLED vypíše.
Překlad: `check_aarch64.sh` (`mt32pi-build`; midiplayer, panel, mt32pi) a `check_win.sh`
(`mt32pi-win`; midiplayer, panel, hat, main_win). Obojí OK, aplikace ani deska neověřeny.

## 2026-12-15 13-50-00 soundfont_render – SoundFont (FluidSynth bez glib) do WAV, Windows build
- Stav: **OK** · Opakovat: ano · Prostředí: Docker, Win · Klíče: SOUNDFONT, FLUIDSYNTH, WINDOWS, WAV

Engine 1 SoundFont ve Windows verzi. FluidSynth 2.3.1 se záplatou kernelu (bez
glib) + `patches/fluidsynth-2.3.1-win.patch` přeložen MinGW ve `win/build_win.sh`;
build `ACRSynth.exe` (s JV-880) prošel, archiv `out\builds\ACRSynth 2026-12-15 13-52.exe` (build od nuly včetně FluidSynthu).

Render test (nativní g++ v `mt32pi-win`, nezměněný `CSoundFontSynth`,
`CSoundFontManager`, `CConfig` a FluidSynth s toutéž záplatou):

```powershell
docker run --rm -v mt32pi-work:/work -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\archive:/archive:ro" -v "D:\Sources\CPP\ACRSynth\out:/out" mt32pi-win sh /src/tests/soundfont/build_render_test.sh
```

Volné SoundFonty z `archive\` (do commitu nejdou): `VintageDreamsWaves-v2.sf2`
(FluidSynth `sf2/`) a `HS-TR-808-Drums.sf2` (AMY). Výsledek (17× OK), WAV v
`out\soundfont\` (`soundfont_a4.wav`, `soundfont_load.wav`, `soundfont_drums.wav`):

| Měření | Výsledek |
|---|---|
| A4, program 16 „Triangle Simple“, CC 91/93 = 0 | 439,4 Hz (−2,5 centu; preset má vibrato ±20 centů, průměr 0,8 s) |
| úroveň noty (gain 0,2, velocity 100) | RMS −14,9 dBFS, špička −6,8 dBFS |
| 2,5–3 s po note off | −160 dBFS, žádný aktivní hlas |
| CC 7 = 50 / CC 11 = 64 | −12,0 dB / −11,9 dB (křivka GM) |
| pitch bend 0x3000 (rozsah 2) | +101 centů |
| CC 10 = 0 (kick 808, kanál 10) | L −42,8 dB, R −67,6 dB |
| zátěž: 10 s, 15 kanálů × 6 not/s, polyfonie 64 | 0,4–0,5 s (4–5 % reálného času, PC x86-64) |
| přepnutí SoundFontu (`SetVariant`) | 808 → bicí na kanálu 10 hrají, zpět → A4 v toleranci 3 centů |

Pozn.: melodický preset má stereo vzorky, CC 10 ho posouvá jen o ~1,5 dB
(chování FluidSynthu), proto se panoráma měří na mono kicku. Stávající host testy
`build_soundfont_test.sh` znovu OK (`host_stubs.cpp` má nově `HOST_REAL_CONFIG`).
Překlad `soundfontsynth.cpp` pro aarch64 (`cc_check_aarch64.sh
src/synth/soundfontsynth.o`) bez chyb. Selftest ani GUI se nespouštěly.

Windows (MinGW varianta, stejný FluidSynth a `win/shim` jako `ACRSynth.exe`):

```powershell
.\out\soundfont\soundfont_render_test.exe out\soundfont\sfroot out\soundfont\win
```

Prostředí Win: **ALL OK** (17× OK), všechny hodnoty shodné s Linuxem (A4 439,37 Hz,
RMS −14,9 dBFS, ticho −160 dBFS, CC 7/11 −12 dB, bend +101 centů, kick L −42,8 /
R −67,6 dB), zátěž 0,48 s / 10 s. Varování FluidSynthu na stderr: 580×
`Failed to allocate a synthesis process` v zátěžové části (90 note-on najednou
při polyfonii 64 – očekávané) a `Sample 'SineWave': ROM sample ignored`
(VintageDreamsWaves odkazuje na ROM vzorek).

## 2026-12-15 13-45-00 build_render_test – nástroje render testu SoundFontu
- Stav: **NÁSTROJ** · Opakovat: ano · Prostředí: Docker · Klíče: SOUNDFONT, FLUIDSYNTH, WAV, WINDOWS

`tests/soundfont/soundfont_render_test.cpp` (MIDI → WAV, měření), `render_stubs.cpp`
(`CTimer`, `CZoneAllocator` nad haldou, prázdné `CUserInterface`),
`rendershim/fatfs/ff.h` (FatFs nad POSIX bez náhradního `config.h`),
`build_render_test.sh` (Linux, FluidSynth do `/work/tests/soundfont-render`) a
`build_render_test_win.sh` (MinGW s `win/shim/winshim.cpp`, FluidSynth z
`$WIN_WORK`, výchozí `/work/win-soundfont`; kořen SD s volnými SF2 do
`out\soundfont\sfroot`). Použito pro záznam „soundfont_render“ výše.

## 2026-12-11 16-55-00 presety – program change, MT-32 presety, šipky Windows
- Stav: **ČÁSTEČNĚ** · Opakovat: ano · Prostředí: Docker · Klíče: PANEL, PRESET, MT32, MIDI

Po sjednocení presetů: Windows build (`out\builds\ACRSynth 2026-12-11 16-53.exe`)
bez chyb, `tests\soundfont\build_soundfont_test.sh` (panelgroups OK),
`tests\infoscreen` OK, `tests\soundfont\cc_check_aarch64.sh` se seznamem 25
změněných souborů (panel, mt32synth a 23 enginů) bez chyb. Neověřeno: aplikace ve
Windows (šipky, MT-32 presety) a Pi.

```
docker run --rm -v mt32pi-work:/work -v "D:\Sources\CPP\ACRSynth:/src:ro" mt32pi-build sh -c "sh /src/tests/soundfont/cc_check_aarch64.sh src/panel.o src/synth/mt32synth.o"
```

## 2026-12-11 17-00-00 soundfont_groups – skupiny SoundFontů a položky menu
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: SOUNDFONT, SKUPINY, PANEL, MENU

Host testy (nativní g++ v `mt32pi-build`, FatFs nahrazen POSIX shimem
v `tests\soundfont\shim`):
- `soundfontmanager_test.cpp` – `CSoundFontManager` s podsložkami: kořen +
  `GM` + `retro`, prázdná a skrytá složka, soubory, které nejsou SF2, stejná
  složka na USB; pořadí skupin a SoundFontů, první/počet, stálé ukazatele názvů
  po novém prohledání, karta bez kořene, jen kořen (dnešní stav), prázdná karta.
- `panelgroups_test.cpp` – `CPanel` se třemi položkami jednoho enginu: tlačítka
  3/2 přepínají skupiny bez `PanelSwitchSynth`, název sleduje skupinu i při
  změně mimo panel, zástupce bez enginu.

Výsledek 2026-12-11: `soundfontmanager_test: OK`, `panelgroups_test: OK`.
`tests\soundfont\cc_check_aarch64.sh` (`-fsyntax-only` pro aarch64 nad
`/work/hammond`, bez buildu kernelu): soundfontmanager, soundfontsynth, panel,
mt32pi bez chyb.

```
docker run --rm -v mt32pi-work:/work -v "D:\Sources\CPP\ACRSynth:/src:ro" mt32pi-build sh /src/tests/soundfont/build_soundfont_test.sh
docker run --rm -v mt32pi-work:/work -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\tests\soundfont:/s:ro" mt32pi-build sh /s/cc_check_aarch64.sh
```

## 2026-12-11 15-00-00 sort_soundfonts – rozdělení SoundFontů do skupin
- Stav: **NÁSTROJ** · Opakovat: ano · Prostředí: Win · Klíče: SOUNDFONT, SF2, SKUPINY

`tests\soundfont\sort_soundfonts.py <složka> [--do]` přesune 90 SoundFontů ze
sbírky archive.org do podsložek GM, Classic, Roland, Cards, Merlin, Retro, Large
(návrh v `docs\SOUNDFONTY.md`). Bez `--do` jen vypíše plán. Použito 2026-12-11 na
`out\win\soundfonts` (všech 90 přesunuto, v kořeni zůstaly jen `.cfg`, `.ps1`,
`.txt`). Na SD kartě uživatele lze pustit stejně.

## 2026-12-11 14-00-00 sf2_info – metadata SoundFontů (blok INFO)
- Stav: **NÁSTROJ** · Opakovat: ano · Prostředí: Win · Klíče: SOUNDFONT, SF2, METADATA, LICENCE

`tests\soundfont\sf2_info.py <složka> [výstup.json]` přečte z každého `.sf2`
blok INFO (název, autor, datum, copyright, komentář, software), počet presetů,
banky a bicí sady. Použilo se pro rešerši 90 SoundFontů z archive.org
(`docs\SOUNDFONTY.md`): hlavičky opravily část údajů z webu (např. několik
„SC-55“ souborů je ve skutečnosti Roland GS sada z Windows `gm.dls`).

```
C:\ProgramData\anaconda3\python.exe -I tests\soundfont\sf2_info.py out\win\soundfonts sf2_info.json
```

## 2026-12-09 17-30-00 selftest – presety v každé variantě (≤ 16 presetů)
- Stav: **OK** · Opakovat: ano · Prostředí: Win · Klíče: SELFTEST, PRESET, PANEL, CHIPS

`win/main_win.cpp` `SelfTest()`: u enginu s víc variantami a nejvýš 16 presety
v dané variantě přehraje po každé variantě i všechny její presety (řádky
`vN-p` v reportu); poslední (= první) varianta má presety jako dřív. Týká se
Chips (presety podle čipu); JV-880 má v režimu performance 0 presetů, ostatní
enginy s variantami mají presetů víc než 16 nebo žádné – jejich řádky se
nezměnily. Výsledek v `TESTS_CHIPS.md` (2026-12-09 17-30-00).

## 2026-12-09 14-00-00 akai_crc – ověření ROM Akai podle MAME
- Stav: **NÁSTROJ** · Opakovat: ano · Prostředí: Win · Klíče: AKAI, ROM, CRC, MAME, SAMPLER

```powershell
C:\ProgramData\anaconda3\python.exe -I tests\roms\akai_crc.py archive\roms\akai -v
```

Porovná CRC32 členů ZIP (i vnořených) s tabulkou z MAME `akai/s3000.cpp` a
`akai/s1000.cpp` (master 2026-12-09). Použito k roztřídění 68 nahraných ROM:
17 ponecháno v `archive\roms\akai\` (12 se shodou CRC, CD3000i v2.0 po spojení
čipů, ostatní bez sady v MAME / nečitelné), 51 přesunuto do
`archive\roms\akai_other\`. Výsledek v `archive\roms\akai\README.md`.

## 2026-12-09 11-45-00 selftest – nedostupné a plánované enginy v menu
- Stav: **OK** · Opakovat: ano · Prostředí: Docker, Win · Klíče: SELFTEST, PANEL, OLED, INFOSCREEN, NEDOSTUPNÝ

Stejné příkazy jako záznam „2026-12-08 17-20-00“ (host test `tests/infoscreen` OK,
21 profilů). Windows `--selftest` prochází tlačítky všech 29 položek menu:
20 hrajících enginů OK (MT-32 bez akordu na kanálech 2–9 TICHO jako dřív),
`N/A` u SoundFont (`Not in Windows build`), SoundScape (`Missing ensoniq.2m`),
OPL4 (`Missing yrw801.rom`) a osmi plánovaných (`Not implemented yet`, XG MU50 až
SID). U nedostupných ukládá `<n>_<engine>_na.pbm` (OLED: engine + N/A, důvod,
co je potřeba, pozice) a `_info.bmp` (rámeček ENGINE NOT AVAILABLE místo
sloupců kanálů); obojí ručně zkontrolováno. První běh odhalil zaseknutí na prvním
plánovaném enginu (stejné `TSynth` = 0xFF) – opraveno předáním ukazatele v
`CPanel::IHost::PanelSwitchSynth`.

## 2026-12-08 21-30-00 infoscreen + controllermap a selftest se SC-55 (19 profilů)
- Stav: **OK** · Opakovat: ano · Prostředí: Docker, Win · Klíče: INFOSCREEN, CC, KNOBY, TÁHLA, SELFTEST, SC55

Stejné příkazy jako záznam „17-20-00“. `controllermap_test`: profil pro všech 19
enginů (`static_assert` do `TSynth::SC55`), nově SC-55 K3 → CC 91 a F9 → CC 7
kanál 10; OK. Windows `--selftest`: 18 enginů, SC-55 (č. 16 ve Windows pořadí)
5 variant a 64 ze 128 presetů OK, render 588 ms na 1 s; JV-880 (mini-jv880) dál OK
(`TESTS_SC55.md`). TICHO jen u starých položek (MT-32 bez ROM, DX7 / OB-Xd
jednotlivé tiché hlasy).

## 2026-12-08 20-30-00 infoscreen + controllermap a selftest s IMFC (18 profilů)
- Stav: **OK** · Opakovat: ano · Prostředí: Docker, Win · Klíče: INFOSCREEN, CC, KNOBY, TÁHLA, SELFTEST, IMFC

Stejné příkazy jako záznam níže. `controllermap_test`: profil pro všech 18
enginů (`static_assert` do `TSynth::Imfc`), nově IMFC F2 → CC 7 kanál 2 a K4 →
CC 5; OK. Windows `--selftest` (`nEngine < 32`, dřív 16 – se 17 enginy ve
Windows by poslední vypadl): 17 enginů, IMFC 7 variant a 48 presetů OK
(`TESTS_IMFC.md`).

## 2026-12-08 17-20-00 infoscreen + controllermap – informační displej a knoby / táhla
- Stav: **OK** · Opakovat: ano · Prostředí: Docker, Win · Klíče: INFOSCREEN, DISPLEJ, CC, KNOBY, TÁHLA, SELFTEST

```powershell
docker run --rm -v mt32pi-work:/work -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\out:/out" mt32pi-build sh /src/tests/infoscreen/build_infoscreen_test.sh
```

- `infoscreen_test`: snímek 320×240 (`out/infoscreen_test.bmp`, 2×), žádný zápis
  mimo buffer s větším pitch, bez OLED / s vypnutým OLED, 0,12 ms na snímek (PC).
- `controllermap_test`: profil pro všech 17 enginů, DX7 K1 → CC 74, Hammond F1
  obráceně, SoundFont F9 → CC 7 kanál 10, nepřiřazené zahozeny, ostatní CC beze
  změny, vypnutí a jiná čísla CC. Vypíše tabulku pro README.
- Windows `--selftest`: všech 14 enginů OK, `selftest\<n>_<engine>_info.bmp`.
- Neověřeno: video výstup na Pi (HDMI LCD, kompozit), skutečná klávesnice.

<!-- INDEX:START -->
<!-- INDEX:END -->

## 2026-12-07 15-30-00 Banky DX7 a OPL, přepínání bank OPL3, trhání zvuku ve Windows
- Stav: **ČÁSTEČNĚ** · Opakovat: ano · Prostředí: Win · Klíče: DEXED, OPL3, BANKY, WOPL, WAVEOUT, SELFTEST

Banky (stažené do `archive/banks`, viz README tam) do `out/sdcard` a `out/win`:

```powershell
C:\ProgramData\anaconda3\python.exe tools\install_banks.py
```

Selftest (rozšířený: u DX7 a OPL3 projde tlačítkem 2 všechny banky a na každé
zahraje akord + virbl na kanálu 10; měří čas `Render()`):

```powershell
D:\Sources\CPP\ACRSynth\out\win\ACRSynth.exe --selftest
```

Výsledek (`out\win\selftest\report.txt`): DX7 41 bank – 40 hraje, `SynprezFM_30`
má na prvním hlasu pomalý náběh (špička 0,004 za 0,4 s, není chyba). OPL3 14 bank
(vestavěná + 13 souborů) – všechny hrají, displej „OPL <název>“. Převodník
`tools/wopl2op2.py` ověřen na DMXOPL (113/175 nástrojů shodných bajt po bajtu,
zbytek = jiná verze banky). Čas výpočtu na 1 s zvuku: Hammond 31 ms, DX7 9, OPL3
24, MiniSynth 41, Open303 16, Plaits 18, AMY 10 → trhání nezpůsoboval výkon.

Trhání ve Windows: waveOut buffery se plnily podle indexu, po přetečení kruhu
v nesprávném pořadí, a 4 × 256 vzorků (21 ms) je pro mixér Windows málo. Opraveno
(pořadí, 6 × 512 vzorků = 64 ms, priorita vlákna). **Neověřeno poslechem.**

## 2026-12-07 11-36-00 Windows verze – build a selftest
- Stav: **ČÁSTEČNĚ** · Opakovat: ano · Prostředí: Win · Klíče: WINDOWS, MINGW, SELFTEST, DISPLEJ, SSD1306

Build (Docker obraz `mt32pi-win` = `mt32pi-build` + MinGW-w64 GCC 10 posix,
`docker/win/Dockerfile`):

```powershell
docker build -t mt32pi-win D:\Sources\CPP\ACRSynth\docker\win
```

```powershell
docker run --rm -v mt32pi-work:/work -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\out:/out" mt32pi-win sh /src/win/build_win.sh
```

Test bez okna (povoleno v `EXE_PERMIT.md`):

```powershell
D:\Sources\CPP\ACRSynth\out\win\ACRSynth.exe --selftest
```

Výsledek: `ACRSynth.exe` 1 842 688 B (statický, bez DLL). Selftest projde enginy
tlačítkem 1 a na každém zahraje akord (`out\win\selftest\report.txt`, WAV, PBM):
Hammond 0,215 · DX7 0,386 · OPL3 0,299 · MiniSynth 0,423 · Open303 0,693 · Plaits
0,632 · AMY 0,242 – vše OK. Snímky displeje odpovídají hatu (táhla Hammondu,
hlas DX7, preset Open303 s cutoff/rezonancí, model Plaits, „… mode“, „Volume: 99“).
MT-32 a JV-880 se nespustily – ve složce nejsou ROM (správně).

Opraveno během testu: setBfree otevírá cfg/pgm přes `fopen` relativně k pracovní
složce → aplikace nastaví pracovní složku na složku s EXE.

**Neověřeno:** okno (kreslení, myš, klávesy), zvuk přes waveOut a MIDI vstup – GUI
se spouští jen po dotazu; MT-32 a JV-880 s ROM.

## 2026-12-06 19-00-00 build_demo – ukázka zvuků všech nových enginů
- Stav: **NÁSTROJ** · Opakovat: ano · Prostředí: Docker · Klíče: DEMO, WAV, HAMMOND, DEXED, OPL3, MINISYNTH, OPEN303, PLAITS, AMY

Renderuje 10–13 zvuků každého enginu přes stejné jádro jako kernel (výchozí
`gain` enginu a měkký limiter) a spojí je do jednoho souboru:

```powershell
docker run --rm -v mt32pi-work:/work -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\out:/out" mt32pi-build sh /src/tests/demo/build_demo.sh
```

```powershell
C:\ProgramData\anaconda3\python.exe tests\demo\concat_demo.py
```

Soubory: `tests/demo/demo_common.h` (fráze, basová linka, rytmus, zápis WAV),
`demo_<engine>.cpp`, `build_demo.sh`, `concat_demo.py`. Výstup `out/demo/`:
`<engine>.wav` + `<engine>.txt`, `ACRSynth_demo.wav` (4:58,5) + `ACRSynth_demo.txt`.

Špičky (ukazují i rozdíly hlasitosti mezi enginy): Hammond 0,225 · DX7 0,954 ·
OPL3 0,652 · MiniSynth 0,626 · Open303 0,833 · Plaits 0,830 · AMY 0,652.
Hammond s výchozím `gain = 0.5` je o ~10 dB tišší (viz `TODO_ACRSynth.md`).
Hlasy DX7 jsou z bank v příkladu Synth_Dexed (jen lokální ukázka, nešíří se).
Použito pro `README_ACRSynth.md` (oddíl Ukázky zvuků).

## 2026-12-14 12-00-00 mame_status – stav ovladačů syntezátorů v MAME
- Stav: **NÁSTROJ** · Opakovat: ano · Prostředí: Win · Klíče: MAME, ENGINE, YAMAHA, ROLAND, ROM

Stáhne z GitHubu zdroje složek výrobců (Akai, Alesis, Casio, Ensoniq, E-mu, Kawai,
Korg, Roland, Sequential, Yamaha, skeleton/misc…) pro daný commit MAME a vypíše
stroje bez `MACHINE_NOT_WORKING` a `MACHINE_NO_SOUND`.

```sh
sh tests/mame/mame_status.sh 148ff819fe7d13dde7a208f65566f4e747b5f3c5 <scratch>/mame
```

Použito pro výběr dalších enginů z MAME (14. 12. 2026): ze 437 strojů 12 výrobců
hraje 37 (Casio 19, Ensoniq 5, Roland 5, Sequential 3, Alesis 2, Linn, Novation,
Oberheim po 1); Korg, Kawai, E-mu, Akai, Quasimidi bez funkčního zvuku.

## 2026-12-17 09-00-00 renumber – přečíslování enginů podle druhu
- Stav: **NÁSTROJ** · Opakovat: ne · Prostředí: Win + Docker · Klíče: RENUMBER, TSYNTH, SYSEX, MENU, CONTROLLERMAP

Jednorázové přečíslování 44 enginů (0 MT-32, 1 SoundFont, pak GM a jiné moduly, klávesy, piana,
varhany, klasické syntezátory, FM, čipy, fyzikální modely, makrooscilátory, vzorky, ostatní,
programovatelné; ve skupině podle abecedy). Seznamy OLD/NEW jsou v `renumber_code.py`.

- `tests/renumber/renumber_code.py` – přeskládá `TSynth` (`synth.h`), `ENUM_SYSTEMDEFAULTSYNTH`
  (`config.h`), profily v `controllermap.cpp` (doplní `TSynth` do profilu) a seznam v host testu.
- `tests/renumber/renumber_docs.py` – kapitoly a SysEx v `docs/README_ACRSynth.md`, tabulka SysEx
  v `ACRSynth_changes.md`, `docs/PREHLED_ENGINU.html`, `docs/POPIS_ENGINU.html`,
  `site/engines_en.json`, SysEx v `site/data/engines/*.json` a čísla v `docs/README_<ENGINE>.md`.
  Historické záznamy (deníky, starší oddíly internals, rešerše) nemění.

```powershell
C:\ProgramData\anaconda3\python.exe -I tests\renumber\renumber_code.py .
C:\ProgramData\anaconda3\python.exe -I tests\renumber\renumber_docs.py .
C:\ProgramData\anaconda3\python.exe -I site\build_site.py "2026-12-16 18-42"
C:\ProgramData\anaconda3\python.exe -I site\tools\readme_engine_table.py
```

Ověření: host test `tests/infoscreen/build_infoscreen_test.sh` (profily v novém pořadí, kontrola
`Engine` profilu), syntax aarch64 (`cc_check_aarch64.sh`: mt32pi, controllermap, panel, config,
infoscreen), Windows build. Na desce neověřeno (buildy Pi pozastavené).

## 2026-12-17 11-00-00 pibuild – plný build kernelu Pi s JV-880
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: BUILD, KERNEL, KERNEL_MAX_SIZE, JV880, SDCARD

První plný build kernelu od 8. 12. (44 enginů, `JV880=1`). Opravené chyby jsou popsané
v `ACRSynth_internals.md`, oddíl „Plný build kernelu Pi“.

- `docker/build_hammond.sh` – build kernelu; nově kontroluje konec kernelu (`_end`) proti
  `0x80000 + KERNEL_MAX_SIZE`.
- `tests/pibuild/make_k.sh` – stejný překlad s `make -k`, vypíše všechny chyby najednou
  (`out/build_make_k.log`). Použito k nalezení zbylých chyb po prvních dvou bězích.
- `tests/pibuild/merge_cfg.py` – návrh `mt32-pi.cfg`: šablona `sdcard/mt32-pi.cfg` s hodnotami
  uživatele z `config/mt32-pi.cfg` → `out/mt32-pi.cfg.navrh` (změněné 4 klíče: I2S, tlačítka,
  SSD1306, inverted).

```powershell
docker run --rm -v mt32pi-work:/work -v "D:\Sources\CPP\ACRSynth:/src:ro" mt32pi-build sh /src/docker/rebuild_circle.sh
docker run --rm -v mt32pi-work:/work -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\out:/out" mt32pi-build sh /src/docker/build_hammond.sh
C:\ProgramData\anaconda3\python.exe -I tests\pibuild\merge_cfg.py
```

Výsledek: `kernel8.img` 6 410 959 B (gzip, nekomprimovaně 11 876 808 B), konec kernelu 0xE9CDB8,
limit 0x1880000. Na desce neověřeno.
