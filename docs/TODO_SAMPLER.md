# TODO – Sampler (Akai S1000/S3000, E-mu EIII / EIV)

Engine č. 24 (`F0 7D 03 18 F7`), kód `src/synth/samplersynth.cpp` a
`src/synth/sampler/`, popis `README_ACRSynth.md` kapitola 24, testy `TESTS_SAMPLER.md`.

## Ověření (2026-12-09)

- [ ] **Skutečná sample CD** Akai S1000 / S3000 a E-mu EOS / EIII (obrazy od
  uživatele do `out\win\sampler\`, host test je projde: `build_sampler_test.sh`
  s `-v …\out\win\sampler:/real:ro`). Ověřeno jen se syntetickými obrazy.
- [ ] **Pi 3:** zvuk, OLED (program / svazek), doba načtení programu ze SD,
  zátěž 32 hlasů (log „Render load“ každých 10 s hraní). Na PC 55–60 ms CPU / 1 s.
- [ ] Obraz > 2 GB na Pi (FatFs Circle: `FSIZE_t`, FAT32 max. 4 GB); ve Windows
  shim čte přes `_fseeki64`.

## Věrnost (priorita uživatele)

- [ ] **Akai filtr S1000 / S3000:** S1000 = tři jednopólové stupně podle tabulky
  ConvertWithMoss (-3 dB body při 44,1 kHz), S3000 = Chamberlin čipu L7A1045
  (MAME). Mapování nastavení 0–99 → kmitočet čipu (registr 16 bitů) a rezonance
  0–15 neověřeno proti přístroji / firmwaru; modulace filtru (ENV2, velocity,
  klávesa) přepočtena přes průměrný krok tabulky (0,1 okt.). (2026-12-09)
- [ ] **Akai obálky:** časy a sustain podle tabulek z firmwaru (ConvertWithMoss),
  citlivosti VEL>ATTACK, VEL>RELEASE, OFF VEL>RELEASE, KEY>DECAY/RELEASE jen
  přibližně (násobek času 2^x); polarita podle ConvertWithMoss neověřena. (2026-12-09)
- [ ] Akai: **více smyček** vzorku (8 smyček s časem opakování, HOLD 9999) –
  hraje se jen první aktivní smyčka. (2026-12-09)
- [ ] Akai: **křížové prolínání** velocity zón (VEL XFADE) a keygroup (KG XFADE),
  BEAT DETUNE, HOLD ATTACK UNTIL LOOP, VEL>SAMPLE START, AUX výstupy, teplotní
  ladění (temperament), legato, transpozice S3000, soft pedál – nečte se. (2026-12-09)
- [ ] Akai: přiřaditelné modulace S3000 – zpracované jen zdroje LFO1 / LFO2 a mod
  wheel → hloubka LFO1; ostatní zdroje (rychlost, aftertouch, obálky, klávesa)
  ne. Hloubky LFO (12 dB, 4 okt.) a rychlost LFO (5 Hz × 5^…) jsou odhady
  ConvertWithMoss. (2026-12-09)
- [ ] Akai: pan zákon (nyní lineární „balance“, střed 0 dB) a výstupní úrovně
  (VOICE OUTPUT SCALE, STEREO OUTPUT SCALE) neověřeny. (2026-12-09)
- [ ] Akai: efektová karta EB16 (S3000) a S1100 (DSP56001) – žádné efekty. (2026-12-09)
- [ ] **E-mu Z-plane filtry** (EOS: morph, phaser, flanger, vokální formanty, EQ)
  → náhrada LP 4 póly; ESI efektové filtry (index ≥ 8) → bez filtru. Viz
  rešerše D5 bod 4 (Z-plane jen přibližně). (2026-12-09)
- [ ] E-mu LP 6 pólů (0x02, ESI 2) hraje jako LP 4; HP 4 / BP 4 jako 2 póly;
  band-reject (0x12, ESI 7) jako pásmová propust. (2026-12-09)
- [ ] E-mu EOS kabely: zpracované rychlost → hlasitost / filtr, klávesa → filtr,
  filtrová obálka → filtr, aux obálka → výška, pitch wheel → výška, LFO1/2 →
  výška / filtr / hlasitost (mod wheel přes „amount of cord“). Ostatní (MIDI A–P,
  aftertouch, key gate, noise, LFO → pan, obálky → hlasitost …) ne. LFO jen
  z prvního hlasu presetu. (2026-12-09)
- [ ] E-mu: úrovně obálky hlasitosti EOS hrají lineárně (zisk = úroveň/127) –
  ověřit křivku (dB?). Fade zóny (klávesy / rychlost), velocity křivky, chorus
  zóny EIII (příznak 0x08), alternující smyčky EIII (typ 2), reverse, note-on
  delay, transpozice EIII. (2026-12-09)
- [ ] E-mu: EIIIX / ESI sady disket (1,44 MB, big-endian) – nečtou se. Oprava
  indexů vzorků z knihovních CD (ConvertWithMoss `Emulator3SampleIndexRepair`)
  není. (2026-12-09)
- [ ] E-mu: efekty EOS (reverb / delay), multimapa E4Ma (performance s více
  presety na kanálech) – ne. (2026-12-09)

## new features

- [ ] **Cesta 2: emulace celého Akai S3000 z MAME** (`archive/src/sampler/mame`,
  `src/mame/akai/s3000.cpp`, BSD-3): V53 (DMA, časovače, sériová linka), SCSI
  MB89352 + CD-ROM z obrazu na SD, disketa, LCD, L7A1045. Hraje originální CD
  přesně jako přístroj; potřebuje ROM se systémem od uživatele (S3000 v1.50 / 2.0,
  S3000XL, S2000), ovládání přes emulovaný panel, nejistá zátěž na Pi 3 (V53
  32 MHz + 32 hlasů sinc). Viz `docs/RESERSE_PIANO_GM_MODULY.md`, E3 bod 2.
  (2026-12-09)
- [ ] Akai: diskety S1000 / S3000 (`.img` 800 KB / 1,6 MB, jiný formát bez
  oddílů), S900 / S950, S5000/S6000 (`.akp`), samostatné soubory `.p` / `.s`.
  Svazky jen se vzorky (bez programů) – program z jednotlivých vzorků. (2026-12-09)
- [ ] Akai multi (S3000 „multi“ = více programů na kanálech) a program podle
  MIDI kanálu programu; nyní jeden program omni / na `midi_channel`. (2026-12-09)
- [ ] Další formáty z ConvertWithMoss: Emax, Emulator I / II, Roland S-700,
  Ensoniq EPS / ASR, Kurzweil. (2026-12-09)
- [ ] Načítání programu na pozadí (nyní blokuje tlačítka / MIDI po dobu čtení ze
  SD) a zobrazení „Loading…“ na OLED. (2026-12-09)
- [ ] Přímé čtení `.bin` / `.cue` se sektory 2352 B (nyní jen ISO 2048 B). (2026-12-09)

## bugs

- [ ] `GetVariantName/GetPresetName` z UI jádra čtou seznam presetů, který
  `SelectVariant` na hlavním jádře vyměňuje (`std::vector::swap`) – teoretický
  souběh při přepnutí svazku. (2026-12-09)
- [ ] Program change načítá vzorky v MIDI vlákně; dlouhé načtení zdrží další MIDI
  (noty během načtení se zpracují až potom). (2026-12-09)

## optimalization

- [ ] Interpolace: float koeficienty 4096 × 8 (128 KB) – na Pi 3 mimo L1; zvážit
  1024 fází nebo int16 / NEON. Filtr SVF 2× převzorkovaný. Změřit na Pi 3. (2026-12-09)
- [ ] Akai soubory se čtou souvisle od počátečního bloku (jako ConvertWithMoss /
  libgig); fragmentované soubory na HD obrazech by vyžadovaly řetěz FAT. (2026-12-09)

## Deník

- 2026-12-09: první verze (podsession eng-sampler): Akai S1000/S3000, E-mu EIII /
  EIIIX / ESI / EOS, syntetické obrazy, host test OK, Windows build a selftest.
