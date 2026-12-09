# TODO – FM Chips (FM čipy Yamaha přes ymfm)

## bugs / neověřeno
- (2026-12-09) **Pi 3 neověřeno** (kernel se nestavěl, jen `tests/fmchips/check_aarch64.sh`):
  zátěž z logu („Render load …“, odhad 5–20 % jádra, nejvíc YM2608), zvuk všech
  7 čipů, OLED, přepínání čipů tlačítkem 1, SysEx `F0 7D 03 1A F7`.
- (2026-12-09) **Poslech:** host test měří ladění, úrovně, bicí a ticho; barvu
  nástrojů a bicích poslechem neověřil nikdo (WAV `out/fmchips_*.wav` z
  `tests/fmchips`, `out\win\selftest\*_FM Chips*.wav`). Patche jsou napsané
  „od stolu“ – po poslechu doladit (hlavně FM bicí a Y8950).
- (2026-12-09) **Slučování s AudioPCI:** `TSynth::AudioPCI` (25), `ENUM(AudioPCI,
  audiopci)` a prázdný profil 25 v `controllermap.cpp` jsou v této větvi jen kvůli
  číslování – nahradit verzí z větve AudioPCI.

## recommended
- (2026-12-09) YM2608: rytmus ADPCM-A čipu (kopák, snare, činel, hi-hat, tom,
  rimshot) potřebuje vnitřní ROM čipu (8 KB, `ym2608_adpcm_rom.bin`, Yamaha – není
  volně šiřitelná). Volitelně načíst ze SD (`fmchips/`) přes `ymfm_external_read`
  (`ACCESS_ADPCM_A`) a bicí YM2608 pak hrát rytmem; bez ROM zůstanou FM + SSG.
- (2026-12-09) Pitch bend má pevný rozsah ±2 půltóny (RPN 0 se nezpracuje).
- (2026-12-09) Program change bere preset modulo počet presetů; pro GM soubory by
  se hodilo mapování rodin GM na presety.
- (2026-12-09) Vibrato je softwarové (výška 240× za sekundu, ±0,5 půltónu);
  LFO čipu (OPN2 / OPNA / OPM PMS, OPL VIB) se používá jen pro AM v patchích
  (zatím žádný patch AM nemá).
- (2026-12-09) YM2413 a Y8950 jsou trvale v rytmickém režimu (6 melodických
  kanálů); bez bicích by šlo 9 kanálů – přepínat podle toho, zda přišla nota na
  kanál 10.

## new features
- (2026-12-09) Načítání patchů ze souborů (TFI / DMP / OPM / VGI pro 4op, OPLL
  user instrument) ze SD karty – zatím jen vestavěné nástroje (vlastní, bez
  převzatých bank).
- (2026-12-09) YM2413: uživatelský nástroj (registry 0x00–0x07; jeden pro všechny
  kanály) jako další presety.
- (2026-12-09) Další čipy ymfm: YM2610 / YM2610B (Neo Geo, ADPCM ze vzorků),
  YM2164 (OPP), YMF288 (OPN3), YM3526 (OPL); dva čipy najednou (2× YM2151 jako
  v arkádách, YM2612 + SN76489 jako Mega Drive s enginem Chips).
- (2026-12-09) YM2612 DAC (kanál 6) pro vzorky bicích jako v hrách Mega Drive.

## optimalization
- (2026-12-09) Na PC 7–28 ms CPU na 1 s (všechny kanály). YM2608 a YM2203 běží
  s `OPN_FIDELITY_MIN` (takt/48 resp. /24 ≈ 166 kHz kvůli SSG) – kdyby bylo
  na Pi těsno, SSG vypnout (presety bez SSG) nebo převzorkovat jinak.

## deník
- 2026-12-09: engine vytvořen (varianty, presety, bicí, knoby, host test,
  aarch64 překlad, Windows build a selftest).
