# TODO – ACRMidiPlayer

Stav 2026-12-31: fáze 1–3 návrhu (`NAVRH_MIDIPLAYER.md`) napsané ve větvi
`claude/acrmidiplayer-30683c`. Ověřeno host testy (jádro, obrazovka) a překladem
jednotlivých souborů MinGW; **Windows exe ještě nikdo nesestavil ani nespustil.**

## Neověřeno (udělá hlavní session po sloučení)

- 2026-12-31: **Windows build** `player/build_player_win.sh` (po `win/build_win.sh`).
  Neověřené je linkování: seznam objektů enginů v `player/Makefile` je stejný jako
  u nativního host testu (ten se slinkoval), ale MinGW ho ještě nelinkoval. Knihovny
  `-lwinmm -lgdi32 -lshell32 -lws2_32` jsou odhad podle `win/Makefile` a toho, co
  volá `Win32Display.cpp` (`DragQueryFileW` → shell32).
- 2026-12-31: **Zkouška v okně** (jen se souhlasem uživatele, okno na druhé obrazovce):
  zvuk a jeho zpoždění (`CWaveOut`: cíl 100 ms, strop 300 ms), klávesy podle README,
  přetažení souboru a složky, názvy s diakritikou (cesty jdou v UTF-8 přes `acr::fs`,
  na obrazovce `?`), zavření okna za hraní, zátěž v hlavičce proti titulku
  `AUDIO underruns`, výměna enginu za hraní u každého enginu s daty.
- 2026-12-31: Sdílení složky objektů s ACRSynth (`OBJ=/work/win/obj`): pravidla a
  přepínače jsou opsané z `win/Makefile`, ale společný běh obou buildů po sobě
  neověřen (při rozdílu by `make` soubor jen přeložil znovu; oba buildy nepouštět
  současně).
- 2026-12-31: Engine JV-880 v přehrávači (jen `JV880=1`); v host testu se přeložil
  a slinkoval, s ROM viz deník.
- 2026-12-31: `ACRSynth.exe` po změně `win/shim/winshim.cpp` (jméno logu) a
  `src/midiplayer.cpp`: `tests/midiplayer/build_midiplayer_test.sh` a
  `tests/infoscreen` prošly, `check_win.sh` přeložil `hat.cpp` a `main_win.cpp`;
  chování v aplikaci neověřeno.

## New features (odloženo)

- 2026-12-31: **Fáze 4 – Linux, vrstva SDL2** (`player/main_sdl.cpp`): okno / KMS
  přes SDL2 (jedna textura 720×400 z `acr::Video::renderLine`, bez OpenGL), klávesy
  na `acr::KeyEvent`, zvuk `SDL_QueueAudio` nebo callback, stereo s16. `player/Makefile`
  dostane `PLATFORM=sdl` (bez Dockeru a MinGW, aby ho volal Buildroot: `CXX`, `CC`,
  `SRC`, `EXT`, `MUNT`, `FLUIDSYNTH` z prostředí). Vzor: ACRComp má rozpracované
  `src/platform/sdl2/main_acrcomp.cpp` a `src/platform/posix/` (v době kopie
  necommitnuté, proto nepřevzaté). Jádro je připravené: `PLATFORM=posix` se překládá
  a testuje nativně (`tests/midiplayer/build_player_test.sh`).
- 2026-12-31: **Fáze 5 – retro86:** balíček `external/package/acrmidiplayer`, položka
  menu, data v `/data/acrmidiplayer/<engine>/` a `/data/midi/` (kořen dat jde do
  `ACR_SetRootDirectory`, složka skladeb do `CMidiApp::TConfig::StartDir`; oba
  parametry příkazové řádky doplnit do `main_sdl.cpp`). Do retro86 zapisuje jen jeho
  session. Zdroje enginů (`external/` submoduly, 86Box, Nuked-SC55, Munt, FluidSynth
  se záplatou `patches/fluidsynth-2.3.1-circle.patch`) musí Buildroot dostat jako
  archiv – dnes je klonují skripty `docker/`.
- 2026-12-31: Seznam skladeb z více složek, náhodné pořadí, zapamatování poslední
  složky, enginu a hlasitosti (teď se nic neukládá).
- 2026-12-31: Texty skladby (karaoke `.kar`, meta události 0x01 / 0x05) a název
  skladby z meta 0x03 v řádku *Title* (teď jméno souboru).
- 2026-12-31: Zobrazení názvů programů podle enginu (MT-32 má vlastní nástroje, teď
  jen číslo; GS / XG varianty podle banky).

## Co ve `win/shim` brání linuxovému překladu

- 2026-12-31: `win/shim/winshim.cpp` je celý pro Win32: `<windows.h>`,
  `FindFirstFileA` / `FindNextFileA` (FatFs `f_findfirst`), `_strnicmp`,
  `_fseeki64` / `_ftelli64`, `OutputDebugStringA`, cesty s `\`, makro `boolean`.
  **Vyřešeno náhradou:** `player/posix/posixshim.cpp` (stejné rozhraní, C++17
  `std::filesystem`, jména souborů bez ohledu na velikost písmen, vzory `*` a
  `*.ext`). Hlavičky `win/shim/circle/*.h` a `fatfs/ff.h` jsou přenositelné a
  používají se beze změny.
- 2026-12-31: Enginy měly podmínku `_WIN32` tam, kde šlo o „hostitelský build“:
  `soundfontsynth.cpp` (halda C místo zónového alokátoru, mapování cesty `SD:` pro
  FluidSynth) a `sc88synth.cpp` (engine vypnutý mimo Windows). **Opraveno** makrem
  `ACR_HOST_FATFS` z `win/shim/fatfs/ff.h`. Ostatních 14 enginů se nativně přeložilo
  a (s daty) inicializovalo bez úprav; další `_WIN32` jsou jen v enginech mimo
  přehrávač (Pd, Csound, Faust, Demoscene, Aeolus).
- 2026-12-31: FluidSynth pro Linux se staví bez `patches/fluidsynth-2.3.1-win.patch`
  (jen záplata kernelu), Munt běžným CMake; obojí dělá
  `tests/soundfont/build_render_test.sh` a `tests/midiplayer/build_player_test.sh`.

## Bugs / omezení

- 2026-12-31: Posun (`CMIDIPlayer::Seek`) neposílá RPN / NRPN a CC mimo seznam
  `ChaseCCs` z přeskočeného úseku (rozsah pitch bendu, CC 71–74, 94). Úplnější by
  bylo přehrát přeskočené ne-notové události; u emulací přístrojů by ale dávka
  tisíců zpráv mohla přeplnit jejich vstupní frontu MIDI.
- 2026-12-31: Smyčka skladby začíná až o jeden kousek renderu (128 vzorků, 2,7 ms)
  později, konec se pozná na hranici kousku.
- 2026-12-31: Úrovně kanálů (`CMIDIMonitor`) běží podle hodin, ne podle vyrobeného
  zvuku: při renderu do souboru (testy) neodpovídají času skladby. V okně nevadí.
- 2026-12-31: Engine při zániku: destruktory 16 enginů prošly dvojím vytvořením a
  zrušením v host testu, ale ne pod sanitizerem (ASan s emulacemi je pomalý).

- 2026-12-31: Hlasitost enginů není v přehrávači srovnaná: s testovací skladbou má
  TG100 špičku 32764 (ořez), XG 31317, AudioPCI 30199, proti tomu OPL4 3837 a JV-880
  4509 (`TESTS_MIDIPLAYER.md`). Zisky enginů jsou společné s ACRSynth (`mt32-pi.cfg`);
  přehrávač nemá vlastní srovnání ani omezovač.
- 2026-12-31: Engine AWE32 v přehrávači neměřen a nezkoušen (uživatel nemá data
  v `awe32/`); přeložil se a bez dat správně hlásí, co chybí.
- 2026-12-31: SC-55 a SC-88 na i5-3570 nestíhají reálný čas (122 % a 157 % jednoho
  jádra); v okně se to projeví trháním zvuku a údajem CPU nad 100 %.

## Recommended

- 2026-12-31: Licence ACRComp není v repozitáři ACRComp zapsaná (žádný `LICENSE`);
  kopii do ACRSynth (GPLv3) schválil vlastník. Před zveřejněním binárky doplnit
  licenci do ACRComp nebo hlaviček v `player/acrcomp/`.
- 2026-12-31: Při změně seznamu souborů enginu ve `win/Makefile` upravit i
  `player/Makefile` (seznamy jsou opsané). Šlo by je vyčlenit do společného `.mk`.
- 2026-12-31: `player/acrcomp/` aktualizovat jen celou kopií z ACRComp (soubory jsou
  beze změn); commit je v `docs/THIRD_PARTY.md`.

## Optimalization

- 2026-12-31: Emulace přístrojů na slabém CPU (Core 2, Atom): změřit na cílovém
  stroji retro86 a enginy nad 100 % v seznamu označit (teď jen údaj CPU v hlavičce).

## Deník

- 2026-12-31: **Výměna enginu a banky ve vlákně** (okno při načítání enginu hlásilo
  „Neodpovídá“). `CMidiApp::DoPending` pouští `SelectEngine` / `StepVariant` ve
  `std::thread`; dokud běží (`IsLoading`), `Render` dává ticho, `Draw` kreslí jen
  stav, klávesy jdou jen do prohlížeče souborů a soubor vybraný nebo přetažený během
  načítání se otevře až po něm. Host test `player_app_test` prošel (16 enginů z 16),
  překlad MinGW prošel. **Neověřeno v okně** (čeká na Windows build).

- 2026-12-31: Fáze 1 (jádro bez okna), 2 (obrazovka) a 3 (Windows vrstva, Makefile)
  napsané; host testy `player_core_test` a `player_app_test` procházejí, soubory se
  přeloží MinGW. Dokumentace: `README_MIDIPLAYER.md`, `TESTS_MIDIPLAYER.md`.
