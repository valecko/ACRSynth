# TODO – FM Chips (FM čipy Yamaha přes ymfm)

## bugs / neověřeno
- (2026-12-09) **Pi 3 neověřeno** (kernel se nestavěl, jen `tests/fmchips/check_aarch64.sh`):
  zátěž z logu („Render load …“, odhad 5–20 % jádra, nejvíc YM2608), zvuk všech
  7 čipů, OLED, přepínání čipů tlačítkem 1, SysEx `F0 7D 03 1A F7`.
- (2026-12-09) **Poslech:** host test měří ladění, úrovně, bicí a ticho; barvu
  nástrojů a bicích poslechem neověřil nikdo (WAV `out/fmchips_*.wav` z
  `tests/fmchips`, `out\win\selftest\*_FM Chips*.wav`). Patche jsou napsané
  „od stolu“ – po poslechu doladit (hlavně FM bicí a Y8950).

- (2026-12-18) **Rytmus YM2608 se skutečnou ROM neověřen** – *2026-12-20: host test se
  skutečnou ROM prošel (CRC32 23C9E0D8, 6 nástrojů, celý test YM2608), zbývá poslech
  a deska.* Původně (ROM v `archive/roms/fmchips/` zatím nebyla): dodat `ym2608_adpcm_rom.bin`, spustit
  `tests/fmchips/build_fmchips_test.sh` (načte ji sám, zkontroluje CRC32, 6
  nástrojů, celý test YM2608 s ROM, WAV `fmchips_YM2608_rhythm.wav`) a poslechem
  doladit `AdpcmTotalLevel` (0x38, odhad ze syntetické ROM) proti FM melodii. Na
  desce: ROM do `fmchips/` na SD, varianta YM2608, kanál 10, log
  „YM2608 rhythm ROM loaded“, zátěž.

- (2026-12-20) **YM2610 a YM3526 na desce neověřeny** (Pi kernel nestavěn, jen
  `check_aarch64.sh`): zvuk, přepínání variant 8 a 9, zátěž (odhad nižší než YM2608),
  bicí YM2610 se sadou `fmchips/ym2610_adpcma.bin` a s ROM YM2608 (log
  „YM2610 ADPCM-A drum set loaded“ / „No … YM2610 drums use the YM2608 rhythm ROM“).
- (2026-12-20) **Poslech YM2610 s převedenou ROM YM2608:** TOM a RIM jsou
  převzorkované 2× lineárně – ověřit, že zní jako na YM2608 (`fmchips_YM2610_rhythm.wav`
  proti `fmchips_YM2608_rhythm.wav`).

- (2026-12-23) **YMF271 na desce a poslechem neověřen** (Pi kernel nestavěn, jen
  `check_aarch64.sh`): zvuk variant (WAV `out/fmchips_YMF271_*.wav` z `tests/fmchips`),
  zátěž na Pi (odhad ~35 % jádra při 12 hlasech 4op; PC 52 ms na 1 s), přepínání na
  variantu 10. Patche jsou napsané „od stolu“ – po poslechu doladit (Fuzz Bass, Clav,
  Choir Pad, vlnové tvary 1–5 jsou v MAME podle odhadu, ne podle nahrávek HW).

## recommended
- (2026-12-23) YMF271: PCM část čipu (vlna 7, banka 5, 12 slotů skupin 0/4/8) je
  vyříznutá – bez wave ROM. Šlo by ji vrátit z MAME (`pcm_step`, `pcm_word`,
  `pcm_sample`, End flagy) s ROM vzorků ze SD (např. `fmchips/ymf271.bin`), ale ROM
  her (Seibu SPI, Jaleco) nemají pevné rozložení nástrojů – nenavrhováno bez mapy.
- (2026-12-23) YMF271: využít režimy 2×2op (sync 1, 24 hlasů 2op) a 3op (sync 2)
  pro patche s větší polyfonií; nyní všech 12 skupin ve 4op.
- (2026-12-23) YMF271: výstupy DO2 (CH2/3) a EXT (CH4–7) se nepoužívají, jen DO1
  stereo; pan CC 10 plynule přes úrovně L/P (0–13).
- ~~(2026-12-09) YM2608: rytmus ADPCM-A čipu z vnitřní ROM (`ym2608_adpcm_rom.bin`)
  přes `ymfm_external_read` (`ACCESS_ADPCM_A`); bez ROM zůstanou FM + SSG.~~
  **Hotovo 2026-12-18** (ROM ze `SD:fmchips/`, mapování GM → 6 nástrojů v
  `fmchipspatches.cpp`, host test se syntetickou ROM; se skutečnou ROM viz výše).
- (2026-12-18) Rytmus YM2608: otevřený hi-hat (46) zní jako zavřený a tomy mají
  jednu výšku (omezení ROM čipu). Šlo by: 46 → TOP nebo hi-hat přes SSG šum s delší
  obálkou; tomy 41–50 FM (ROM jen pro BD/SD/HH/TOP/RIM). Rozhodnout po poslechu.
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
- ~~(2026-12-09) Další čipy ymfm: YM2610 (Neo Geo), YM3526 (OPL)~~ **hotovo
  2026-12-20** (varianty 8 a 9). Zbývá: YM2610B (6 FM), YM2164 (OPP), YMF288
  (OPN3); dva čipy najednou (2× YM2151 jako v arkádách, YM2612 + SN76489 jako Mega Drive s enginem Chips).
- (2026-12-09) YM2612 DAC (kanál 6) pro vzorky bicích jako v hrách Mega Drive.

- (2026-12-20) YM2610 ADPCM-B (1 kanál, proměnná výška delta-N): melodický preset
  ze vzorku (např. 7. vzorek v `ym2610_adpcma.bin`, hlavička by dostala ADPCM-B
  oblast) – zatím nepoužito.
- (2026-12-20) YM2610: více než 6 bicích ADPCM-A (sada s mapou GM nota → vzorek,
  6 kanálů jako hlasy) – zatím pevně 6 nástrojů jako rytmus YM2608.
- (2026-12-20) YM2610: vzorky ROM her Neo Geo (V-ROM) nemají pevné rozložení bicích
  – podpora jen s ručně zadanou mapou adres (nenavrhováno).

## optimalization
- (2026-12-23) YMF271 je nejdražší čip enginu (PC 52 ms na 1 s při 12 hlasech, odhad
  ~35 % jádra Pi 3). Možnosti: přeskočit sloty s útlumem ≥ 0x3FF dřív (před op),
  LFO počítat jen u slotů s PMS/AMS, `lfo_period` cachovat, nebo omezit polyfonii
  (cfg). Cache fázového inkrementu bez LFO PM už je (ušetřila ~6 %).
- (2026-12-09) Na PC 7–28 ms CPU na 1 s (všechny kanály). YM2608 a YM2203 běží
  s `OPN_FIDELITY_MIN` (takt/48 resp. /24 ≈ 166 kHz kvůli SSG) – kdyby bylo
  na Pi těsno, SSG vypnout (presety bez SSG) nebo převzorkovat jinak.

## deník

- 2026-12-23: varianta 10 YMF271 (OPX) – port FM části z MAME (`ymf271.cpp`, commit
  148ff819, BSD-3) bez frameworku MAME, PCM / časovače / externí paměť vyříznuty;
  12 hlasů 4op, 16 algoritmů, 13 vlastních nástrojů s vlnovými tvary OPX, FM bicí;
  host test rozšířen – větev `claude/fmchips-ymf271-354a10`.

- 2026-12-20: varianty YM2610 (Neo Geo, 4 FM + 3 SSG, bicí ADPCM-A z vlastní sady
  nebo ROM YM2608) a YM3526 (OPL) – větev `claude/fmchips-2610-3526-d45020`,
  nástroj `tests/fmchips/wav2adpcma.py`, host test rozšířen.

- 2026-12-09: sloučeno s AudioPCI do main (zástupná položka a prázdný profil 25 nahrazeny).
- 2026-12-09: engine vytvořen (varianty, presety, bicí, knoby, host test,
  aarch64 překlad, Windows build a selftest).
