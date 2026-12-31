# TESTS – ACRMidiPlayer

Testy samostatného přehrávače MIDI souborů (`player/`). Test `CMIDIPlayer` s tlačítky
`CPanel` (ACRSynth) je v `TESTS_ACRSynth.md` (`midiplayer_test`).

<!-- INDEX:START -->
| Datum | Test | Stav | Opakovat | Prostředí | Klíče |
|---|---|---|---|---|---|
| 2026-12-31 11-25-00 | player_core_test – jádro bez okna, zátěž enginů | OK | ano | Docker | MIDIPLAYER, SEEK, SMYČKA, ZÁTĚŽ, WAV, ENGINY |
| 2026-12-31 11-40-00 | player_app_test – obrazovka a klávesy | OK | ano | Docker | MIDIPLAYER, MIDIAPP, OBRAZOVKA, KLÁVESY, ACRCOMP |
| 2026-12-31 11-45-00 | check_player_win – překlad MinGW | ČÁSTEČNĚ | ano | Docker | MIDIPLAYER, WINDOWS, MINGW, PŘEKLAD |
| 2026-12-31 11-20-00 | regrese ACRSynth po změně CMIDIPlayer | OK | ano | Docker | MIDIPLAYER, SMF, PANEL, INFOSCREEN, AARCH64 |
| 2026-12-31 10-10-00 | testsong.h, ppm2png.py – pomocné nástroje | NÁSTROJ | ano | Docker, Win | MIDIPLAYER, MIDI, GENERÁTOR, SNÍMKY |
<!-- INDEX:END -->

Společné spuštění host testů (nativní g++ v `mt32pi-build`, pravidla `player/Makefile`
s `PLATFORM=posix`; první běh přeloží Munt a enginy, asi 10 minut):

```
docker run --rm -v mt32pi-work:/work -v "<repozitář>:/src:ro" -v "<repozitář>\out:/out" [-v "D:\Sources\CPP\ACRSynth\out\win:/data:ro"] mt32pi-build sh /src/tests/midiplayer/build_player_test.sh [core|app]
```

`/data` = složka s ROM a bankami enginů uživatele (jako vedle `ACRSynth.exe`), jen ke
čtení; bez ní se použije `sdcard/` z repozitáře a enginy s ROM se jen vypíší jako
chybějící. Výstupy jdou do `out/midiplayer/`. Nativní FluidSynth se bere
z `tests/soundfont/build_render_test.sh` (`/work/tests/soundfont-render`).

## 2026-12-31 11-25-00 player_core_test – jádro bez okna, zátěž enginů
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: MIDIPLAYER, SEEK, SMYČKA, ZÁTĚŽ, WAV, ENGINY

`tests/midiplayer/player_core_test.cpp` (fáze 1). Skladbu skládá `testsong.h`
(16 s, 5 kanálů, až 12 not najednou).

1. **`CMIDIPlayer` s umělým časem** a záznamem zpráv: `PlayData` (prázdná a vadná
   data), délka 16 s, posun vpřed (note off znějících not, žádné přeskočené noty,
   program / CC 7 / CC 10 v prvním `Update`, další nota přesně v čase), posun zpět
   (reset ovladačů, stav od začátku, SysEx se neopakuje), posun vpřed přes SysEx
   (pošle se), posun v pauze a v zastaveném stavu, `Stop` / `Resume`, smyčka
   (`GetLoopCount`, první nota 0,5 s po konci), posun za konec, `PlayFile` přes FatFs
   (i chybějící soubor), posun ve všech useknutých délkách souboru.
2. **`CPlayerCore` do WAV** přes OPL3 a SNES (`out/midiplayer/player_OPL3.wav`,
   `player_SNES.wav`): špička 15295 / 16167, RMS 2852 / 2328, 3 s po konci ticho
   (špička 0 / 1 – žádná visící nota), po posunu na 15 s a smyčce zase hraje. Bez
   enginu skladba běží a výstup je ticho. Výměna enginu a banky za hraní: hraje dál.
3. **Všech 16 enginů**: inicializace, 16 s skladby, pak druhé vytvoření a zrušení
   každého enginu (destruktory).

Zátěž renderu, 2026-12-31, Intel Core i5-3570 3,4 GHz (Docker, 4 jádra), 48 kHz,
data uživatele z `out\win` připojená jen ke čtení. **CPU %** = čas CPU procesu na
sekundu zvuku (`std::clock`, 100 % = jedno jádro); je nezávislý na vytížení stroje.
Čas na hodinách a nejdelší blok test také vypisuje, ale stroj při měření zatěžovaly
jiné buildy (čas na hodinách vyšel 1,3–3× vyšší), proto tu nejsou.

| Engine | Stav | CPU % | Špička | Varianta (počet), poznámka |
|---|---|---|---|---|
| SoundFont | ok | 2,8 | 6096 | 8MBGSFX E-mu Rev B (13) |
| OPL3 | ok | 4,0 | 15295 | DMXOPL3 (42) |
| OPL4 | ok | 4,2 | 3837 | bez variant; tichý proti ostatním |
| SC-55 | ok | **122,5** | 10940 | SC-55mk2 (5); start emulace 7–11 s |
| SC-88 | ok | **156,8** | 20211 | SC-88Pro (2); start emulace 20 s |
| XG | ok | 24,0 | 31317 | DB50XG (3); těsně pod ořezem |
| TG100 | ok | 28,8 | **32764** | bez variant; ořezává (plný rozsah s16) |
| AWE32 | chybí | – | – | `Missing AWE32.RAW` (uživatel nemá data v `awe32/`) – neměřeno |
| GUS | ok | 1,3 | 13821 | crude (4); načtení patchů 15–70 s (přes Docker) |
| AudioPCI | ok | 0,6 | 30199 | eapci8m (3) |
| GZ-70SP | ok | 20,1 | 19890 | bez variant |
| SoundScape | ok | 7,0 | 20796 | bez variant |
| SNES | ok | 1,8 | 16167 | Built-in (64) |
| MT-32 | ok | 10,9 | 7744 | MT-32 (old) (2); skladba je GM, nástroje neodpovídají |
| AMY | ok | 1,1 | 21122 | Juno-6 (2) |
| JV-880 | ok | 27,3 | 4509 | Performance (2); jen build `JV880=1` |

Závěr: SC-55 a SC-88 potřebují na tomto stroji víc než jedno jádro – render je
jednovláknový, takže **v reálném čase nestíhají** (i5-3570; na Core 2 a Atomu
retro86 tím spíš). Ostatní enginy mají velkou rezervu. Bez ROM (jen `sdcard/`)
se inicializují OPL3, SNES a AMY, ostatní vypíší důvod a co nahrát.

Neověřeno: AWE32 (chybí data), zátěž na cílových strojích retro86, Windows build.

## 2026-12-31 11-40-00 player_app_test – obrazovka a klávesy
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: MIDIPLAYER, MIDIAPP, OBRAZOVKA, KLÁVESY, ACRCOMP

`tests/midiplayer/player_app_test.cpp` (fáze 2): `CMidiApp` nad `acr::Video`
v textovém režimu 80×25, smyčka jako v okně (klávesy, `Render` 20 ms, `Draw`).
Test si vytvoří složku se třemi skladbami, vadným souborem a souborem jiného typu.
Kontroluje buňky obrazovky a stav aplikace:

- start: hláška `Loading OPL3 ...`, engine se vytvoří až po prvním `Draw`;
  prohlížeč s filtrem `MID;MIDI;RMI;KAR`, Tab = všechny soubory;
- Enter: přehrávač, seznam 4 skladeb, hlavička `PLAY 1/4`, řádky Title / Engine /
  Bank / čas, časová osa, kanály `01 Grand Piano`, `02 Finger Bass`, `03 Strings 1`,
  `04 Flute` s notou `G-5`, `10 Drums`;
- mezera (pauza), `+` `-` (hlasitost), `L` (smyčka off / track / list), šipky a Home
  (posun o 5 s přesně), `E` / Shift+`E` (engine se jen objedná, vymění po `Draw`,
  skladba hraje dál), `E` přes všech 16 enginů dokola, `B` / Shift+`B` (banka);
- nedostupný engine: řádek Engine ukáže důvod a co nahrát a celé se vejde na 80 sloupců
  (první verze textu přetekla – test to zachytil, text zkrácen);
- seznam: `N`, šipka + Enter na vadný soubor (`Not a MIDI file`, stop), PgDn, konec
  skladby se smyčkou seznamu (pokračuje první), `P` před první skladbou (stop), `S`;
- F1 (help, hudba hraje dál), F10 (menu), podmenu Engine a výběr SNES, Esc zpět na
  soubory, Esc v prohlížeči aplikaci neukončí, `Open()` se souborem a se složkou,
  Quit player z menu;
- načítání enginu ve vlákně (doplněno 2026-12-31 odpoledne): po `E` první `Render`
  spustí vlákno a vrátí ticho, `IsLoading` platí až do dalšího `Render` po konci
  vlákna, Esc se během načítání zahodí, `Open()` se souborem se odloží a skladba se
  spustí až po načtení. Smyčka testu po každém `Render` volá `WaitLoad()`, aby
  počty snímků zůstaly dané.

Běhy: bez ROM (`sdcard/`, 3 enginy z 16 dostupné) i s daty uživatele (15 z 16;
s vláknem načítání a bankami AWE32 16 z 16).
Snímky: `out/midiplayer/app_*.txt` (buňky jako text) a `app_*.ppm` (720×400, převod
řádků přes `Video::renderLine` a paletu jako `Win32Display`); `ppm2png.py` je převede
na PNG. Prohlédnuto: prohlížeč, přehrávač (OPL3, SNES), chybějící engine, vadný
soubor, help, menu a seznam enginů – rozvržení a barvy odpovídají ACRVgm.

Neověřeno: skutečné okno a klávesnice (`Win32Display`), úrovně kanálů v čase
(v testu běží render rychleji než hodiny `CMIDIMonitor`).

## 2026-12-31 11-45-00 check_player_win – překlad MinGW
- Stav: **ČÁSTEČNĚ** · Opakovat: ano · Prostředí: Docker · Klíče: MIDIPLAYER, WINDOWS, MINGW, PŘEKLAD

`tests/midiplayer/check_player_win.sh` (`mt32pi-win`, svazek jen ke čtení, objekty do
`/tmp`): pravidly `player/Makefile` (`PLATFORM=win`) přeloží `enginehost`,
`playercore`, `uistubs`, `midiapp`, `main_win`, `win/shim/winshim`, zkopírované
`FileSys`, `UiCanvas`, `FileBrowser`, `OsdMenu`, `TextViewer`, `Win32Display`
a změněné `src/midiplayer.cpp`, `soundfontsynth.cpp`, `sc88synth.cpp`. Pak `make -n`
ověří, že každý z 96 objektů aplikace má pravidlo. Vše se přeložilo.

Nález: `Win32Display.cpp` volá `SetProcessDPIAware`, kterou MinGW deklaruje až od
`_WIN32_WINNT=0x0600` → Makefile překládá kód přehrávače s `-D_WIN32_WINNT=0x0601`
(zkopírovaný soubor beze změny).

**Neověřeno: linkování a běh `ACRMidiPlayer.exe`** (build celé aplikace dělá jen
hlavní session). Po buildu změnit stav na OK nebo CHYBA.

## 2026-12-31 11-20-00 regrese ACRSynth po změně CMIDIPlayer
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: MIDIPLAYER, SMF, PANEL, INFOSCREEN, AARCH64

Po rozšíření `CMIDIPlayer` a úpravě `win/shim`:

- `tests/midiplayer/build_midiplayer_test.sh` (ASan + UBSan): `midiplayer_test: OK (0)`
  – chování pro `CPanel` beze změny;
- `tests/infoscreen/build_infoscreen_test.sh`: OK (infoscreen i controllermap);
- `tests/midiplayer/check_aarch64.sh`: `midiplayer`, `panel`, `mt32pi` se přeloží pro Pi;
- `tests/midiplayer/check_win.sh`: `midiplayer`, `panel`, `hat`, `main_win` MinGW.

(První dva spuštěny s pracovní složkou v `/tmp`, aby nepřepsaly výstupy hlavní session.)

## 2026-12-31 10-10-00 testsong.h, ppm2png.py – pomocné nástroje
- Stav: **NÁSTROJ** · Opakovat: ano · Prostředí: Docker, Win · Klíče: MIDIPLAYER, MIDI, GENERÁTOR, SNÍMKY

- `tests/midiplayer/testsong.h` – skládá testovací skladbu General MIDI v paměti
  (formát 1, 480 tiků, 120 BPM, 16 s; klavír, basa, smyčce, flétna s pitch bendem,
  bicí; GM System On). Používají ji oba host testy; žádný MIDI soubor není
  v repozitáři. Časy not, na které se testy odkazují, jsou v komentářích testů.
- `tests/midiplayer/ppm2png.py` – převod snímků `app_*.ppm` na PNG (Anaconda, PIL):
  `python.exe -I tests\midiplayer\ppm2png.py out\midiplayer <cíl>`. Použit k prohlédnutí
  obrazovek fáze 2.
- `tests/midiplayer/build_player_test.sh` – překlad a spuštění host testů (viz výše).
