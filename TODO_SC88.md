# TODO – SC-88 (Roland SC-88 / SC-88Pro; H8/510 + XP + LSP z MAME)

## blokující
- (2026-12-15) **ROM nejsou k dispozici.** Engine nikdy neběžel s firmwarem.
  Potřeba sady MAME `sc88` a `sc88pro` (seznam a CRC32 v `sdcard/sc88/README.txt`),
  stažení schvaluje uživatel; archivovat do `archive/roms/sc88/` s README (nikdy
  do commitu ani `out/sdcard/`). Pak spustit host test s ROM
  (`tests/sc88/build_sc88_test.sh /rom sc88` a `… sc88pro`) a doladit:
  - **kritérium náběhu** (zápis IPC mode 0xd8 + 300 ms, limit 5 s) – ověřit, že
    firmware opravdu začne přijímat MIDI, a změřit dobu náběhu;
  - **nenamapované přístupy** (host test je vypíše) – doplnit mapu paměti;
  - **ladění A4** (rámec XP 32 kHz a poměr hodin 512/625 jsou z MAME, neověřeno),
    **úroveň výstupu** (měřítko 1/2^23 a `gain` 2,0 jsou odhad);
  - **port D na SC-88Pro** (LSP): jestli nedubluje port C (dvojnásobná hlasitost);
  - **zátěž s firmwarem** (host test ji změří) – doplnit do `README_SC88.md`.
- (2026-12-15) **LCD:** port drží jen paměť znaků HD44780 (2 × 40, adresy 00–27 a
  40–67). Rozložení obrazovky SC-88 neznám: `CSC88Core::GetLCDInstrument` (řádek 1,
  sloupce 4–19) je odhad. S ROM zjistit a pak brát název presetu z LCD (název
  nástroje GS včetně variací) místo tabulky GM.

## new features
- (2026-12-15) **default_synth = sc88:** `TSynth::SC88 = 41`, ale `ENUM` výchozího
  enginu v `include/config.h` jde podle pořadí a číslo 40 (Ensoniq) je v souběžné
  větvi. Po sloučení Ensoniq přidat `ENUM(SC88, sc88)` za něj, do
  `CMT32Pi` větev `TSystemDefaultSynth::SC88` a `sc88` do seznamu hodnot
  `default_synth` v `sdcard/mt32-pi.cfg`. Zároveň nahradit zástupný řádek 40
  v `src/controllermap.cpp` a „(Ensoniq)“ v `tests/infoscreen/controllermap_test.cpp`.
- (2026-12-15) **Uložení NVRAM** (64 KB, nastavení uživatele, user tones /
  drums) na SD; zatím startuje vždy prázdná (výchozí stav po resetu).
- (2026-12-15) **SC-88 VL** (firmware `roland_sc88_vl-1.04.ic29` je v tabulce ROM,
  stejný stroj) – ověřit s ROM.

## optimalization
- (2026-12-15) **Zátěž pro Pi 3:** odhad 150–400 % jádra, engine je na Pi vypnutý
  (`Too slow for Pi 3`). Možnosti (odhadem 2–3× celkem, na Pi 3 asi nestačí):
  vynechat nečinné hlasy XP (`m_run_mask`), smyčku hlasů přes NEON, DSP s pevnou
  řádovou čárkou, větší dávky CPU. Případně zkusit Pi 4/5 (není cílový hardware).
- (2026-12-15) **Náběh na vlákně audia:** `Start()` (5 s emulace max.) a přepnutí
  varianty běží pod zámkem, audio na tu dobu stojí (jako Home Keys). Ve Windows
  krátké (~1 s), ale lepší je rozjet stroj mimo zámek a jen vyměnit ukazatel.

## bugs / neověřeno
- (2026-12-15) **Windows:** `ACRSynth.exe` se SC-88 nespuštěn (GUI jen se svolením
  uživatele). Bez ROM má menu ukázat `Missing SC-88 ROMs` / `SC-88 ROMs -> sc88/`.
- (2026-12-15) **Pi 3:** ověřit jen, že engine je v menu jako `Too slow for Pi 3`.
- (2026-12-15) **`roland_lsp.cpp` `run_once()`** (krok LSP na vzorek) je odhad
  sémantiky MAME `execute_run`, s ROM SC-88Pro ověřit inzertní efekty.
