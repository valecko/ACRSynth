# TODO – Chips (8bitové zvukové čipy z ACRComp)

## bugs / neověřeno
- (2026-12-09) **Pi 3 neověřeno** (kernel se nestavěl): překlad toolchainem
  aarch64-none-elf (čipy používají `std::vector` – POKEY, NES), zátěž z logu
  („Render load …“), zvuk všech 9 čipů, OLED, přepínání čipů tlačítkem 1.
- (2026-12-09) **Poslech:** host test měří ladění, úrovně a ticho; barvu zvuku,
  bicí a arpeggia poslechem neověřil nikdo (WAV `out/chips/chips_*.wav` z
  `tests/chips`, `out\win\selftest\*_Chips*.wav`).

## recommended
- (2026-12-09) Game Boy: hlasitost pulzů a šumu jde jen obálkou čipu při úderu,
  CC 7 / 11 během tónu se neprojeví a sustain presetů (0,7) se nedá napodobit
  (obálka klesá až k nule) – presety s `sustain >= 0,5` hrají bez poklesu. Šlo by
  využít „zombie mode“ (zápis NRx2 bez spuštění), ten ale emulace ChipGbDmg nemá.
- (2026-12-09) SN76489: tóny pod A2 (110 Hz) se hrají o oktávu výš. Bas jako na
  Sega Master System by šel přes periodický šum s periodou kanálu 3 (o 1/15
  níž, kanál 3 pak mlčí).
- (2026-12-09) SCC: vlny přes port SCC+ (5 vlastních); věrný K051649 (kanály 4 a 5
  se společnou vlnou) by potřeboval omezit alokaci na kanálu 5 podle barvy.
- (2026-12-09) Pitch bend má pevný rozsah ±2 půltóny (RPN 0 se nezpracuje).
- (2026-12-09) Program change mimo rozsah presetů čipu se ignoruje; pro hraní
  GM souborů by se hodilo mapování rodin GM na presety.

- (2026-12-15) Presety *HW* (obálka čipu AY / SAA / NES): poslechem neověřeno;
  na AY a NES bez dynamiky (obálka čipu jede vždy z plné hlasitosti). Šlo by
  doplnit obálku SAA jako tremolo (opakovaný trojúhelník) a NES sweep čipu
  místo softwarového (*Laser Zap*).

## new features
- (2026-12-09) Další čipy z ACRComp: FM (ChipFm/ymfm: YM2413, YM2612, YM2151…) a
  řečové (TMS5220, SP0256, Votrax) – zatím mimo zadání. FM čipy zrealizovány
  samostatným enginem 26 FM Chips (2026-12-09, `TODO_FMCHIPS.md`).
- (2026-12-09) Dva čipy najednou (2× AY = 6 hlasů jako Turbo Sound, AY + SCC jako
  MSX) – SoundChip nemá globální stav, instancí může být víc.
- (2026-12-09) Parametry nástroje z MIDI (CC 72/73/75 release / attack / decay,
  CC 76/77 vibrato) a knoby K5–K8 na ně.
- (2026-12-09) Stereo i u dalších čipů: AY ABC / ACB (pevné rozložení kanálů),
  Game Boy NR51 (tvrdé L / P podle CC 10), SN76489 Game Gear.
- (2026-12-09) HuC6280 DDA a SCC vzorky bicích (PCM jako v PC Engine hrách).

## optimalization
- (2026-12-09) Na PC 2–6 ms CPU na 1 s; nejdražší SAA1099 a HuC6280 (6 kanálů,
  průměrování po taktech). Na Pi 3 odhad do 10 %, změřit.

## deník

- 2026-12-09: sloučeno s větví SID do main (zástupné `TSynth::Sid` a prázdný profil nahrazeny).
