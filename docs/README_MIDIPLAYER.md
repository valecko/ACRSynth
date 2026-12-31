# ACRMidiPlayer – samostatný přehrávač MIDI souborů

Aplikace přehrává MIDI soubory (SMF 0 a 1, `.mid`, `.midi`, `.rmi`, `.kar`) enginy
ACRSynth určenými pro General MIDI. Vzhled a ovládání má podle přehrávače VGM
z projektu ACRComp (`ACRVgm`): textová obrazovka 80×25, font 9×16.

- **Windows:** `ACRMidiPlayer.exe` (hotové fáze 1–3, build a zkouška v okně čekají
  na hlavní session, viz `TODO_MIDIPLAYER.md`).
- **Linux na PC** (projekt retro86, SDL2): zatím jen jádro bez okna (host testy);
  vrstva SDL2 je fáze 4.
- Raspberry Pi: ne.

Návrh a rozhodnutí: `docs/NAVRH_MIDIPLAYER.md`.

## Enginy

Na rozdíl od ACRSynth se vytváří **vždy jen jeden engine**; při výměně se starý zruší
a nový inicializuje (u SoundFontů a emulací přístrojů to trvá sekundy). Skladba při
výměně hraje dál: nový engine dostane programy a ovladače kanálů.

| # | Engine | Data vedle programu | Poznámka |
|---|---|---|---|
| 1 | SoundFont | `soundfonts/*.sf2` (i v podsložkách) | banka = SoundFont |
| 2 | OPL3 | – (vestavěné banky, další v `opl3/`) | banka = sada nástrojů / čip |
| 3 | OPL4 | `opl4/yrw801.rom` | |
| 4 | SC-55 | `sc55/` | emulace přístroje |
| 5 | SC-88 | `sc88/` | emulace přístroje, jen na PC |
| 6 | XG | `xg/` | emulace přístroje |
| 7 | TG100 | `tg100/` | emulace přístroje |
| 8 | AWE32 | `awe32/` (`.sf2`, `AWE32.RAW`) | |
| 9 | GUS | `gus/` (`.pat` a `.cfg`) | |
| 10 | AudioPCI | `audiopci/*.ecw` | |
| 11 | GZ-70SP | `gz70sp/romsxgm.bin` | |
| 12 | SoundScape | `soundscape/` | |
| 13 | SNES | – (vestavěná banka, další `.sf2` v `snes/`) | |
| 14 | MT-32 | `mt32/` | vlastní rozložení nástrojů (ne GM) |
| 15 | AMY | – | GM jen bicí |
| 16 | JV-880 | `jv880/` | jen v buildu s `JV880=1` (nesmí se šířit) |

Engine, kterému chybí ROM nebo banka, **zůstává v seznamu**: řádek *Engine* ukáže
červeně důvod (`GetInitError`) a co kam nahrát, výstup je ticho. Chybějící volitelnou ROM
ukazuje řádek *Bank* (`GetOptionalRomNote`). Složky a `mt32-pi.cfg` jsou stejné jako
u `ACRSynth.exe`, obě aplikace mohou ležet ve stejné složce. ROM se nikdy nešíří.

## Obrazovka a klávesy

```
 ACR MIDI Player                                              CPU 12%  PLAY 1/4
 Title   Alpha
 Engine  OPL3 (2/16)
 Bank    DMXOPL3 (1/3)
 00:03 / 00:16  Loop off  Vol 100%
 ████████████████░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░
 (stav / chyba)
 01 Grand Piano      ██████········ C-5  List: D:\midi
 02 Finger Bass      █████········· C-2  >  1 Alpha
 ...                                         2 beta
 Space pause  S stop  ←→ seek  N/P track  E engine  B bank  L loop  +/- vol  F1
```

| Klávesa | Akce |
|---|---|
| mezera | pauza / pokračovat (po stop od začátku) |
| S | stop |
| ← → | posun o 5 s, Home = začátek |
| N, P (PgDn, PgUp) | další / předchozí skladba |
| ↑ ↓, Enter | výběr v seznamu, hrát vybranou |
| E / Shift+E | další / předchozí engine |
| B / Shift+B | další / předchozí banka (varianta enginu); u SoundFontu po posledním souboru další skupina |
| L | smyčka: vypnuto / skladba / seznam |
| + − | hlasitost (po 5 %) |
| Esc, Backspace | zpět na soubory (v prohlížeči o úroveň výš) |
| F1, H | help |
| F10, M | menu: help, seznam enginů, banka, smyčka, soubory, **Quit player** |

Esc aplikaci neukončí; konec je jen v menu (nebo zavřením okna). Na konci skladby se
hraje další ze seznamu (soubory téže složky podle abecedy). Soubor nebo složku lze
přetáhnout do okna.

Kanály: číslo, název programu General MIDI (kanál 10 „Drums“, u MT-32 jen číslo
programu), úroveň z `CMIDIMonitor` a nejvyšší znějící nota.

## Windows

```
ACRMidiPlayer.exe [soubor.mid | složka] [--engine=NAME]
```

- `--engine=NAME` – první engine (`OPL3`, `SC-55`, `SoundFont` …). Výchozí je
  SoundFont; když první engine nemá data, vybere se první další dostupný.
- Bez parametru začne prohlížeč ve složce `midi\` vedle exe (pokud existuje).
- Zvuk: 16 bitů stereo přes `waveOut`, vzorkovací frekvence z `mt32-pi.cfg`
  (`[audio] sample_rate`, výchozí 48000 Hz), 50 snímků za sekundu.
- Log: `ACRMidiPlayer.log` vedle exe.
- Titulek okna ukáže `AUDIO underruns …`, když render nestíhá.

Build (jen hlavní session, po `win/build_win.sh`, sdílí jeho objekty enginů):

```
docker run --rm -v mt32pi-work:/work -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\out:/out" mt32pi-win sh /src/player/build_player_win.sh
```

Výstup `out\win\ACRMidiPlayer.exe`.

## Struktura

| Soubor | Obsah |
|---|---|
| `src/midiplayer.cpp` | `CMIDIPlayer` společný s ACRSynth; pro přehrávač přibyl posun (`Seek`), smyčka (`SetLoop`), `Stop` / `Resume`, `PlayFile` (cesta FatFs) a `PlayData` (obsah souboru z paměti), délka a pozice v µs |
| `player/enginehost.*` | `CEngineHost`: seznam 16 enginů, vytvoření a výměna jednoho, důvod nedostupnosti, krok banky |
| `player/playercore.*` | `CPlayerCore`: `CMIDIPlayer` + `CEngineHost` + render; čas skladby běží podle vyrobených vzorků (kousky 128 vzorků), stav kanálů pro obrazovku |
| `player/midiapp.*` | `CMidiApp`: obrazovka a klávesy (`Key` / `Render` / `Draw`), bez závislosti na platformě |
| `player/uistubs.cpp` | prázdné metody `CUserInterface` (přehrávač nemá OLED) |
| `player/acrcomp/` | zkopírované rozhraní z ACRComp (`core/Video`, `Keyboard`, `FileSys`, `osd/UiCanvas`, `FileBrowser`, `OsdMenu`, `TextViewer`, `platform/win32/Win32Display`), beze změn |
| `player/main_win.cpp` | Windows: okno, `waveOut`, přetažení souboru |
| `player/posix/posixshim.cpp` | náhrada `win/shim/winshim.cpp` bez Windows (čas, log, `CString`, FatFs nad složkou, jména bez ohledu na velikost písmen) – host testy a budoucí Linux |
| `player/Makefile` | `PLATFORM=win` (MinGW, exe) nebo `PLATFORM=posix` (host testy); seznamy souborů enginů shodné s `win/Makefile` |
| `player/build_player_win.sh` | Windows build v `mt32pi-win` |
| `tests/midiplayer/` | host testy a skripty (`TESTS_MIDIPLAYER.md`) |

Jádro (`CPlayerCore`, `CMidiApp`) nevolá nic z Windows; platforma dodává jen okno,
klávesy, zvukový výstup a tempo snímků.

Výměna enginu a banky běží ve vlastním vlákně (`std::thread` v `CMidiApp`), aby okno
při načítání SoundFontu nebo startu emulace nezamrzlo. Během načítání je na obrazovce
`Loading ...`, zvuk je ticho a klávesy fungují jen v prohlížeči souborů; vybraný
soubor se spustí po načtení.

## Zátěž enginů

Změřené hodnoty jsou v `TESTS_MIDIPLAYER.md` (host test `player_core_test`). Emulace
celých přístrojů (SC-55, SC-88, XG, TG100) jsou řádově náročnější než ostatní; na
Core 2 a Atomu (retro86) nemusí běžet v reálném čase. Hlavička obrazovky ukazuje
zátěž zvuku a kreslení v procentech času snímku.

## Omezení

- Posun v čase posílá enginu jen stav kanálů (banka, program, CC 1, 5, 7, 10, 11,
  64, 65, 91, 93, pitch bend) a při posunu vpřed SysEx z přeskočeného úseku; RPN
  (rozsah pitch bendu) a ostatní CC z přeskočeného úseku ne.
- Výměna enginu a banky blokuje okno i zvuk, dokud se engine nenačte.
- MIDI formát 2 a soubory nad 8 MB se nehrají.
