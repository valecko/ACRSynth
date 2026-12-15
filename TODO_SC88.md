# TODO – SC-88 (Roland SC-88 / SC-88Pro; H8/510 + XP + LSP z MAME)

## hotovo
- (2026-12-15) ROM dodal uživatel (`archive/roms/sc88/`, sady MAME `sc88.zip`,
  `sc88pro.zip`, firmware VL). Host test s ROM: všech 6 firmwarů nabíhá a hraje,
  A4 440,1 Hz. **Kritérium náběhu opraveno:** firmware nezapisuje IPC mode 0xd8,
  konec náběhu = první sken tlačítek panelu + 500 ms (0,54–0,71 s).

## bugs / neověřeno
- (2026-12-15) **Poslech:** `out/sc88/sc88_104_demo.wav` a `sc88pro_104_demo.wav`
  (host test) nikdo neposlouchal. Srovnat s MAME nebo nahrávkami: dozvuk / chorus
  (DSP XP), obálky, úroveň (špička dema 0,16–0,19 při `gain` 2,0 – asi zvýšit na
  ~4,0, srovnat s TG100 / XG ve Windows).
- (2026-12-15) **Port D na SC-88Pro** (LSP): neověřeno, zda nedubluje port C;
  inzertní efekty Pro (`roland_lsp.cpp` `run_once()` je odhad sémantiky MAME)
  ověřit GS SysExem EFX.
- (2026-12-15) **Zátěž Windows:** s firmwarem SC-88 0,36–0,45 s, Pro 0,6–0,7 s CPU
  na 1 s zvuku (nejnižší hodnoty; při vytíženém PC až 1,3 / 1,9 s = nestíhá).
  Ověřit ve Windows (podtečení bufferu). Případně optimalizace níže i pro Windows.
- (2026-12-15) **LCD:** po startu ~2 s úvodní obrazovky; v hraní ukazuje řádek 1
  `A01    Mode 1 …` a `GetLCDInstrument` název nástroje GS (`081 Square Wave`).
  Zatím se preset jmenuje podle tabulky GM; zvážit názvy z LCD (GS názvy, jen pro
  právě zvolený program).

## new features
- (2026-12-15) **default_synth = sc88:** `TSynth::SC88 = 41`, ale `ENUM` výchozího
  enginu v `include/config.h` jde podle pořadí a číslo 40 (Ensoniq) je v souběžné
  větvi. Po sloučení Ensoniq přidat `ENUM(SC88, sc88)` za něj, do
  `CMT32Pi` větev `TSystemDefaultSynth::SC88` a `sc88` do seznamu hodnot
  `default_synth` v `sdcard/mt32-pi.cfg`. Zároveň nahradit zástupný řádek 40
  v `src/controllermap.cpp` a „(Ensoniq)“ v `tests/infoscreen/controllermap_test.cpp`.
- (2026-12-15) **Uložení NVRAM** (64 KB, nastavení uživatele, user tones /
  drums) na SD; zatím startuje vždy prázdná (výchozí stav po resetu).

## optimalization
- (2026-12-15) **Zátěž pro Pi 3:** odhad SC-88 150–270 %, Pro 240–420 % jádra, engine je na Pi vypnutý
  (`Too slow for Pi 3`, rozhodnutí koordinátora 2026-12-15). Měření a tabulka
  odhadů (Pi 3 / Pi 4 / Pi 5, jedno a dvě jádra) jsou v `README_SC88.md`, „Zátěž“.
  Možnosti: vynechat nečinné hlasy XP (`m_run_mask`, 1,5–3× na smyčce hlasů),
  smyčka hlasů přes NEON (1,5–2×), DSP s pevnou řádovou čárkou (~1,3×) nebo volba
  bez efektů (−180 ms), běh na dvou jádrech (H8 + hlasy / DSP + LSP, ~1,6×).
  Celkem 2–3× na jednom jádře, 3–5× na dvou – na Pi 3 hranice, na Pi 4/5 reálné.
  Při přehodnocení změřit host testem s ROM (`build_sc88_test.sh /rom sc88pro`).
- (2026-12-15) **Náběh na vlákně audia:** `Start()` (5 s emulace max.) a přepnutí
  varianty běží pod zámkem, audio na tu dobu stojí (jako Home Keys). Ve Windows
  krátké (~1 s), ale lepší je rozjet stroj mimo zámek a jen vyměnit ukazatel.

## neověřeno na cílech
- (2026-12-15) **Windows:** `ACRSynth.exe` se SC-88 nespuštěn (GUI jen se svolením
  uživatele). S ROM v `sc88/` hrát, přepnout variantu SC-88 ↔ Pro; bez ROM má menu ukázat `Missing SC-88 ROMs` / `SC-88 ROMs -> sc88/`.
- (2026-12-15) **Pi 3:** ověřit jen, že engine je v menu jako `Too slow for Pi 3`.
