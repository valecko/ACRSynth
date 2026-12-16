# TODO – XG (Yamaha DB50XG / MU10 / MU50; H8/300H + SWP00 z MAME)

## bugs / neověřeno
- (2026-12-11) **Pi 3 neověřeno** (kernel se nestavěl, jen `tests/xg/check_aarch64.sh`):
  start s ROM v `SD:xg/` (log „<model> running from … (boot N ms …)“), **zátěž**
  z logu („Render load …“ každých 10 s). Na PC ~90 ms bez not, ~135–160 ms se 16
  notami; Pi 3 je zhruba 5–10× pomalejší → odhad 50–100 % jádra, **může nestíhat**.
  Dál zvuk, OLED (program, model, hlasy), varianta (model) a preset tlačítky,
  SysEx `F0 7D 03 23 F7`, knoby K1–K8 a táhla F1–F9.
- (2026-12-11) **Náběh MU50 7,4 s emulovaného času** (na PC 0,76 s, na Pi 3 odhad
  4–8 s): blokuje start ACRSynth i přepnutí varianty. Zjistit, na co firmware čeká
  (úvodní obrazovka / zpožďovací smyčka / tlačítko), a případně náběh zkrátit
  (např. přeskočit smyčku) nebo MU50 startovat až při výběru.
- (2026-12-11) Bez ROM: v menu `Missing XG ROMs` / `XG ROMs -> xg/` – ověřeno jen
  překladem a host testem jádra, ne v aplikaci (Windows ani Pi).
- (2026-12-11) ~~**Windows:** `ACRSynth 2026-12-11 18-43.exe` nespuštěn.~~
  **Zrealizováno 2026-12-11:** uživatel ověřil, že XG ve Windows hraje.
- (2026-12-11) **Poslech:** `out/xg/xg_demo_<model>.wav` nikdo neposlouchal; host test
  měří ladění, bicí, pan a doznění. Srovnat s MAME (`mu50`, `mu10`, `db50xg`).
- (2026-12-11) Úroveň výstupu: jedna nota ~0,03, demo 0,12–0,16 před ziskem →
  `gain` 4,0. Srovnat hlasitost s GZ-70SP a SC-55 na desce.
- (2026-12-11) SCI je zjednodušené na bajty (bez bitového časování): ověřit husté
  MIDI a dlouhé SysEx XG (bulk dump) – počítadlo přetečení je v jádře
  (`GetMIDIOverruns`).
- (2026-12-11) DMA se neemuluje (firmware ho v testech nepoužil, 0 zápisů). Pokud
  se objeví zápisy DMA (`GetDMAWrites`), doplnit `h8_dma`.

## new features
- (2026-12-11) Displej MU50 (LCD 2 × 16 / grafika) a tlačítka panelu: LCD je jen
  pahýl, který drží text (`GetLCDLine`). Šlo by ukázat text MU50 na informačním
  displeji.
- (2026-12-11) MU50 v1.04 (`yamaha_mu50.bin` v sadě MAME) jako další varianta –
  zatím jen v1.05 (`xr174c0.ic7`).
- (2026-12-11) Další stroje MAME na SWP00 / SWP30 (MU80, MU90, MU100, MU128) –
  SWP30 je jiný čip, samostatná práce.

## recommended
- (2026-12-11) Oprava souběhu obálky SWP00 (`decay_level_w`, viz `README_XG.md`)
  je kandidát na hlášení / PR do MAME.

## optimalization
- (2026-12-11) Pokud Pi 3 nestíhá: profil (gprof jako u GZ-70SP), rychlá cesta
  fetch z ROM, větší dávky CPU než 64 vzorků, levnější převzorkovač (32 odboček),
  přeskakování neaktivních hlasů SWP00.
