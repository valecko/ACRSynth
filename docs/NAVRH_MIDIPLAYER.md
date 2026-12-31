# ACRMidiPlayer – návrh samostatného přehrávače MIDI souborů

Návrh z 2026-12-31. Stav: **schválený plán, implementace nezačala.**

## Cíl

Samostatná aplikace, která přehrává MIDI soubory (SMF) enginy ACRSynth určenými pro
General MIDI. Vzhled a ovládání podle přehrávače VGM z ACRComp (`ACRVgm`).

- Windows: `ACRMidiPlayer.exe`.
- Linux na PC: program `acrmidiplayer` pro projekt retro86 (`D:\Sources\CPP\retro86`).
- Zatím **ne** pro Raspberry Pi.

## Rozhodnutí uživatele (2026-12-31)

| Otázka | Rozhodnutí |
|---|---|
| Název | `ACRMidiPlayer` |
| Enginy navíc ke GM | MT-32, AMY a JV-880 ano |
| Kód rozhraní | zkopírovat z ACRComp do ACRSynth |
| Platformní vrstvy | dvě: Win32 a SDL2 |

## Z čeho se vychází

- `CMIDIPlayer` (`src/midiplayer.cpp`): načtení SMF, přehrávání, pauza, znovuposlání
  programů po změně enginu. Chybí posun v čase, smyčka, seznam skladeb a načtení
  z libovolné cesty; je vázaný na složku `midi/` a FatFs.
- `win/hat.cpp` vytváří všech 60 enginů najednou, `win/main_win.cpp` má okno,
  `waveOut` a MIDI vstup, náhrady Circle jsou ve `win/shim`.
- ACRComp `ACRVgm`: textová obrazovka 80×25, font 9×16. Jádro `src/vgm/VgmApp`
  nezávisí na platformě (`key`, `render`, `draw`). Součásti rozhraní:
  `core/Video`, `core/osd/UiCanvas`, `FileBrowser`, `OsdMenu`, `TextViewer`,
  `platform/win32/Win32Display`, `Win32Audio`.
- retro86: image z Buildrootu, x86_64 glibc, Core 2 a Atom, bez X serveru. SDL2
  (KMS/DRM nebo framebuffer) a ALSA jsou v základním profilu a v profilu mac-sun,
  ostatní profily nejsou ověřené. Qt a Wayland přehrávač používat nesmí. Vlastní
  programy jsou balíčky v `external/package/<název>/`, spouštějí se z menu
  (`etc/retro/emulators.sh`), data uživatele jsou v `/data`.

## Návrh

**Umístění.** Složka `player/` v repozitáři ACRSynth. Enginy se překládají ze
stejného `src/` jako ACRSynth. Zkopírovaný kód z ACRComp patří do
`player/acrcomp/` (beze změn, úpravy s anglickým komentářem `ACRSynth:`), původ a
commit zapsat do `docs/THIRD_PARTY.md`.

**Vzhled podle ACRVgm.** Hlavička se stavem a zátěží CPU; název skladby, engine a
banka; čas a časová osa; 16 řádků kanálů (program, úroveň, nota); vpravo seznam
skladeb; dole řádek nápovědy. Klávesy jako v ACRVgm (mezera, S, šipky, N/P, L,
+/−, F1, F10), navíc E = engine a B = banka / SoundFont.

**Enginy (16).** Vytváří se jen vybraný engine.

- General MIDI / GS / XG: SoundFont, OPL3, OPL4, SC-55, SC-88, XG, TG100, AWE32,
  GUS, AudioPCI, GZ-70SP, SoundScape, SNES.
- Navíc: MT-32 (vlastní rozložení nástrojů), AMY (GM jen bicí), JV-880 (ve Windows
  volitelně `JV880=1`).

Engine bez ROM zůstane v seznamu s důvodem (`GetInitError`, `CPanel::NeedFor`),
chybějící volitelná ROM se ukáže přes `GetOptionalRomNote`.

**Jádro přehrávače.** `CMIDIPlayer` rozšířit o posun v čase, smyčku, délku skladby
a načtení souboru z libovolné cesty. Zůstává společný s ACRSynth.

**Platformy.**

- Windows: okno a `waveOut` jako v ACRVgm, build v Dockeru (`mt32pi-win`).
- Linux: SDL2 pro obraz, klávesy i zvuk; jedna textura, bez OpenGL. Build
  `player/Makefile` bez Dockeru a MinGW, aby ho mohl volat Buildroot.

**Cesty.** Windows: ROM, banky a skladby vedle exe jako dnes. retro86:
`/data/acrmidiplayer/<engine>/` a `/data/midi/`, obojí nastavitelné parametrem.

**Výkon.** Core 2 a Atom jsou slabé; enginy emulující celý přístroj (SC-55, SC-88,
XG, TG100) na nich nemusí běžet v reálném čase. Změřit zátěž každého enginu a
ukazovat ji v hlavičce.

## Fáze a ověření

1. **Jádro bez okna** (Linux i Windows): `CMIDIPlayer` s posunem a smyčkou,
   vytvoření jednoho enginu. Ověření: host test vyrenderuje MIDI do WAV (OPL3,
   SoundFont) a změří zátěž všech 16 enginů.
2. **Obrazovka:** `MidiApp` podle ACRVgm. Ověření: snímek obrazovky do souboru.
3. **Windows aplikace:** okno, zvuk, klávesy, přetažení souboru. Ověření: Windows
   build (hlavní session po souhlasu) a ruční zkouška.
4. **Linux:** vrstva SDL2 a `player/Makefile`. Ověření: překlad a běh bez okna
   v Dockeru.
5. **Předání session retro86:** balíček `external/package/acrmidiplayer`, položka
   menu, zkouška v QEMU a na skutečném stroji. Do retro86 zapisuje jen jeho session.
6. **Dokumentace:** `docs/README_MIDIPLAYER.md`, `docs/TODO_MIDIPLAYER.md`,
   `docs/TESTS_MIDIPLAYER.md`, `ACRSynth_internals.md`.

Fáze 1–3 patří do jedné podsession ve vlastním worktree. Fáze 4 až po nich.

## Otevřené body

- Licence ACRComp není v tomto návrhu ověřená; kód je vlastníka projektu, který
  kopii do ACRSynth (GPLv3) schválil.
- Přenositelnost `win/shim` na Linux je ověřená jen po částech (host testy);
  `winshim.cpp` (soubory, čas, vlákna) se ověří ve fázi 1.
- Které profily retro86 přehrávač dostanou, rozhodne session retro86.
