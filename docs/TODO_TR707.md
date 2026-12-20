# TODO – TR707 (Roland TR-707, obvody z MAME)

## bugs / neověřeno
- (2026-12-20) **Bez ROM neposlechnuto:** host test hraje jen syntetické
  vzorky (sinus). Po nahrání ROM do `archive\roms\tr707\` (jména z
  `sdcard/tr707/README.txt`) spustit `tests\tr707\run_tr707_test.ps1
  D:\Sources\CPP\ACRSynth\archive\roms\tr707` – část 3 ověří CRC a zapíše
  `out\tr707\tr707_roms.wav` (všech 15 zvuků); poslechnout a porovnat
  s nahrávkami TR-707 (hlasitosti, délka hi-hatu, akcent).
- (2026-12-20) **Virbl:** pásmová propust z MAME má střed ~28,6 kHz (nad
  Nyquistem 24 kHz). Použita bilineární transformace bez předzkreslení
  (prakticky horní propust, zisk 0,94). S ROM ověřit, že virbl nezní ostře;
  případně vzorkovat filtr dvojnásobně nebo použít analogový tvar jen pod fs/2.
- (2026-12-20) **Spouštěcí impuls 1 ms** (`TriggerSeconds`) je odhad –
  firmware HD6303 se neemuluje. Délka impulsu ovlivňuje náběh obálek a start
  činelů. Ověřit podle firmwaru (smyčka spouštění v `os_rom_firmware.ic13`)
  nebo poslechem.
- (2026-12-20) Nabíjení obálek přes společný R79 se počítá zvlášť pro každý
  hlas (MAME počítá dělič přes všechny spuštěné hlasy) – při současném úderu
  více hlasů může být originál o něco tišší.
- (2026-12-20) **Pi 3 neověřeno:** zvuk, OLED (kit, poslední zvuk, hlasy),
  „Missing TR-707 ROMs“ a hint `CPanel::NeedFor`, zátěž z logu „Render load …“
  (odhad 12–30 % jádra při všech hlasech).
- (2026-12-20) Windows exe nepřeloženo ani neposlechnuto – build dělá hlavní session ze sloučené `main`.
- (2026-12-20) **Úroveň:** jeden plný bas ~1,1 (jako MAME), RZ-1 ~0,39 –
  hlasitosti enginů srovnat v hlavní session (`[tr707] gain`).

## new features
- (2026-12-20) **TR-727** (latinské perkuse, stejný hardware, jiné ROM): MAME
  má ROM jako NO_DUMP – až bude dump, přidat jako variantu (jiné ROM hlasů,
  jiná mapa not).
- (2026-12-20) Sekvencer / firmware TR-707 (vzory, tempo, MIDI sync) – jen
  pokud by se emuloval HD6303; teď MIDI vrstva hraje zvuky přímo.
- (2026-12-20) Vlastní panorama a uložení táhel v kitu (teď pevná panorama
  originálu nebo mono).

## recommended
- (2026-12-20) Porovnat výstup s MAME `tr707` (s ROM nahrát WAV v MAME a
  srovnat hlasitosti skupin a obálky).
- (2026-12-20) Lineární interpolace DAC místo zero-order hold mírně utlumí
  výšky – pokud bude zvuk „tupý“, zkusit hold + převzorkování.

## optimalization
- (2026-12-20) Mix (10 pásmových propustí, dolní propusti, DC blok) běží pro
  každý vzorek i u tichých hlasů – přeskakovat hlasy, jejichž obálka a filtry
  jsou pod prahem.
