# TODO – Chips (8bitové zvukové čipy z ACRComp)

## bugs / neověřeno
- (2026-12-23) **Arkádové čipy (MSM5232, X1-010, ES5503 DOC, RF5C164, K005289) neověřeny
  na Pi 3 ani poslechem** (WAV `out\chips-test\chips_*.wav` ve worktree); zátěž MSM5232
  na PC ~15 ms CPU na 1 s → odhad Pi 3 až ~20 % jádra, změřit.
- (2026-12-09) **Pi 3 neověřeno** (kernel se nestavěl): překlad toolchainem
  aarch64-none-elf (čipy používají `std::vector` – POKEY, NES), zátěž z logu
  („Render load …“), zvuk všech 9 čipů, OLED, přepínání čipů tlačítkem 1.
- (2026-12-09) **Poslech:** host test měří ladění, úrovně a ticho; barvu zvuku,
  bicí a arpeggia poslechem neověřil nikdo (WAV `out/chips/chips_*.wav` z
  `tests/chips`, `out\win\selftest\*_Chips*.wav`).

- (2026-12-20) **Nové čipy (VRC6, N163, FDS, MMC5, WonderSwan, Virtual Boy,
  Lynx) na Pi 3 neověřeny:** zvuk, zátěž z logu, přepínání tlačítkem 1 (varianty
  10–16). Poslechem neověřeny (WAV `out\chips-test\chips_*.wav` ve worktree).
- (2026-12-20) **Virtual Boy (VSU) a Atari Lynx (Mikey) napsány bez dokumentace**
  (planetvb.com a atarilynxdeveloper / Handy nešly stáhnout), podle známého
  chování emulátorů Mednafen / Handy: ověřit registry (VSU šum – odbočky EV1,
  amplituda `(env*lrv)>>3 + 1`; Lynx odbočky zpětné vazby, prescaler, útlum
  0x20–0x23, MPAN / MSTEREO) proti dokumentaci nebo nahrávkám.

## recommended
- (2026-12-20) Neemulováno u nových čipů: WonderSwan sweep a hlas (PCM kanálu 2),
  VSU krokování obálky, sweep a modulace kanálu 5, Lynx režim integrate, FDS
  obálky hlasitosti a modulace (jen přímý gain), MMC5 obálka / délka / PCM,
  VRC6 násobiče kmitočtu v $9003. MIDI vrstva je nepotřebuje (softwarová obálka).
- (2026-12-20) N163: kanály se sčítají, ne multiplexují – chybí typické pískání
  při 8 kanálech (15 taktů × 8 = 13,4 kHz). Šlo by doplnit volbou.
- (2026-12-20) FDS: perioda 12 bitů → nejvyšší tón ~1 750 Hz (vyšší noty se
  ořežou). Šlo by hrát o oktávu níž jako SN76489 obráceně.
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
- ~~(2026-12-21) Další čipy podle vgmrips (`docs/RESERSE_DALSI_ENGINY.md`, oddíl 3a): MSM5232
  (8 hlasů, varhanní stopy, bez ROM), X1-010 v režimu vlnové tabulky (vgsound_emu / MAME), ES5503
  (vlny z RAM), RF5C68/RF5C164 (8 kanálů PCM, vzorky z SF2/WAV do 64 KB RAM jako u SNES), K005289.
  OKIM6295, uPD7759 a další ADPCM čipy patří do samostatného enginu „arkádový sampler“.~~
  **Zrealizováno 2026-12-23** (varianty MSM5232, X1-010, ES5503 DOC, RF5C164, K005289; RF5C164
  zatím s vygenerovanými smyčkami vln, ne vzorky z SF2 / WAV).
- (2026-12-23) RF5C164: vlastní vzorky (SF2 / WAV převedené při načtení do 64 KB RAM,
  znaménko + velikost, smyčky) jako u SNES – teď jen vygenerované vlny a šum.
- (2026-12-23) X1-010 režim PCM a ES5503 delší vlny / vzorky (Mirage) – potřebují data;
  ES5503 lineární hlasitost místo měřené křivky IIGS (MAME 3.1), bez režimu sync / AM.
- (2026-12-23) MSM5232: dynamika (velocity) by šla jen přes výběr registrace nebo
  externí útlum skupin (na deskách Taito odpory / VCA); výška jen po půltónech.

## optimalization
- (2026-12-23) MSM5232 počítá obálky a stopy na takt / 16 (132 kHz) jako MAME; šlo by
  počítat obálky jen každý 16. vzorek nebo tóny po událostech (jako ostatní čipy).
- (2026-12-09) Na PC 2–6 ms CPU na 1 s; nejdražší SAA1099 a HuC6280 (6 kanálů,
  průměrování po taktech). Na Pi 3 odhad do 10 %, změřit.

## deník

- 2026-12-23: přidáno 5 arkádových čipů bez ROM podle MAME (MSM5232, X1-010, ES5503 DOC,
  RF5C164, K005289), položka z 2026-12-21 zrealizována.
- 2026-12-20: přidáno 7 čipů bez ROM (NES+VRC6, NES+N163, NES+FDS, NES+MMC5,
  WonderSwan, Virtual Boy, Atari Lynx), větev `claude/chips-more-470279`.
- 2026-12-09: sloučeno s větví SID do main (zástupné `TSynth::Sid` a prázdný profil nahrazeny).
