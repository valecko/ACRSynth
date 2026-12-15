# TODO – SC-88 (Roland SC-88 / SC-88Pro; H8/510 + XP + LSP z MAME)

## blokující
- (2026-12-15) **ROM nejsou k dispozici.** Engine nikdy neběžel s firmwarem.
  Potřeba sady MAME `sc88` a `sc88pro` (seznam a CRC32 v `sdcard/sc88/README.txt`),
  stažení schvaluje uživatel; (schváleno 2026-12-15 jen pro `sc88.zip` a `sc88pro.zip`). **Hledání
  2026-12-15:** na archive.org je nemá žádná sada MAME – `mame-0.264-roms-non-merged`,
  `mame-roms-non-merged-latest_202609` (= 0.264) i `mame-roms-non-merged` (0.289 +
  aktualizace 0.281–0.289, úplný `files.xml`) mají jen `sc88vl.zip` (180 815 B,
  SHA1 `f19e2072…`, jen firmware VL bez vlnových ROM). Ovladače `sc88` / `sc88pro`
  přibyly v MAME až po 0.289 (commit `148ff819`); počkat na sadu 0.290+ na
  archive.org. Neúplná `mame-0.289-roms-non-merged` (2026-11) má jen 100 souborů. archivovat do `archive/roms/sc88/` s README (nikdy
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
  (`Too slow for Pi 3`, rozhodnutí koordinátora 2026-12-15). Měření a tabulka
  odhadů (Pi 3 / Pi 4 / Pi 5, jedno a dvě jádra) jsou v `README_SC88.md`, „Zátěž“.
  Možnosti: vynechat nečinné hlasy XP (`m_run_mask`, 1,5–3× na smyčce hlasů),
  smyčka hlasů přes NEON (1,5–2×), DSP s pevnou řádovou čárkou (~1,3×) nebo volba
  bez efektů (−180 ms), běh na dvou jádrech (H8 + hlasy / DSP + LSP, ~1,6×).
  Celkem 2–3× na jednom jádře, 3–5× na dvou – na Pi 3 hranice, na Pi 4/5 reálné.
  Nejdřív změřit s ROM (host test) a teprve pak přehodnotit.
- (2026-12-15) **Náběh na vlákně audia:** `Start()` (5 s emulace max.) a přepnutí
  varianty běží pod zámkem, audio na tu dobu stojí (jako Home Keys). Ve Windows
  krátké (~1 s), ale lepší je rozjet stroj mimo zámek a jen vyměnit ukazatel.

## bugs / neověřeno
- (2026-12-15) **Windows:** `ACRSynth.exe` se SC-88 nespuštěn (GUI jen se svolením
  uživatele). Bez ROM má menu ukázat `Missing SC-88 ROMs` / `SC-88 ROMs -> sc88/`.
- (2026-12-15) **Pi 3:** ověřit jen, že engine je v menu jako `Too slow for Pi 3`.
- (2026-12-15) **`roland_lsp.cpp` `run_once()`** (krok LSP na vzorek) je odhad
  sémantiky MAME `execute_run`, s ROM SC-88Pro ověřit inzertní efekty.
