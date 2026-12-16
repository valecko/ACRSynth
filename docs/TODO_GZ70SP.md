# TODO – GZ-70SP (GM modul Casio; GT913 z MAME)

## bugs / neověřeno
- (2026-12-11) **Pi 3 neověřeno** (kernel se nestavěl, jen `tests/gz70sp/check_aarch64.sh`):
  start s `SD:gz70sp/romsxgm.bin` (log „GZ-70SP running from … (boot N ms …)“),
  **zátěž** z logu („Render load …“ každých 10 s). Na PC ~120 ms CPU / 1 s
  (třetina SC-55 mk2); Pi 3 je zhruba 5–10× pomalejší než PC → odhad 60–100 %
  jádra, **může nestíhat** (praskání). Dál zvuk, OLED (program, hlasy), preset
  tlačítky, SysEx `F0 7D 03 22 F7`, knoby K1–K4 a táhla F1–F9.
- (2026-12-11) Bez ROM: v menu `Missing gz70sp rom` / `romsxgm.bin -> gz70sp/` –
  ověřeno jen překladem a host testem jádra, ne v aplikaci (Windows ani Pi).
- (2026-12-11) **Windows:** `ACRSynth.exe` (build 2026-12-11 16-26) nespuštěn.
  ROM pro test zkopírovat do `out\win\gz70sp\romsxgm.bin` (jen lokálně).
- (2026-12-11) **Poslech:** `out/gz70sp/gz70sp_demo.wav` nikdo neposlouchal; host
  test měří ladění (A4 438,65 / 439,85 Hz), bicí a pan. Srovnat s MAME `gz70sp`.
- (2026-12-11) SCI je zjednodušené na bajty (bez bitového časování z BRR): MIDI
  přichází rychlostí 31 250 Bd, ale firmware nemůže poznat chyby rámce / přetečení.
  Při hustém MIDI (SysEx, rychlé sekvence) ověřit, že se nic neztrácí.
- (2026-12-11) Úroveň výstupu: jedna nota ~0,07, demo ~0,22 před ziskem →
  `gain` 2,0. Srovnat hlasitost s ostatními GM enginy (SC-55, OPL4, AudioPCI) na desce.

## optimalization
- (2026-12-11) Pokud Pi 3 nestíhá: (1) nevirtuální přístup k datům / RAM
  (`program_read8/16` přes switch místo virtuální funkce), (2) `mix_sample` – 24
  hlasů × 144 kHz, přeskočit neaktivní hlasy dřív, (3) převzorkovač: sinc 64
  odboček z 144 kHz je drahý, zkusit 32 odboček nebo dvoustupňově (÷3 polovičním
  pásmem), (4) běh CPU ve větších dávkách než 64 vzorků (latence MIDI).
- (2026-12-11) Emulace běží i v tichu (časovače firmwaru): uspání CPU, když
  nehraje žádný hlas a fronta MIDI je prázdná, by ušetřilo zátěž v klidu – ale
  firmware musí dál obsluhovat časovače; jen s měřením.

## recommended
- (2026-12-11) Varianty: MAME má na GT913 i klávesy CTK-530/551 (jiné ROM); jako
  další varianta by šla jen s ROM, kterou uživatel nemá – zatím ne.
