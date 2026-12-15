# TODO – Home Keys (engine 39, klávesy Casio GT913 z MAME)

## bugs / neověřeno
- (2026-12-15) ~~S ROM neověřeno~~ **Zrealizováno 2026-12-15:** CTK-551, CTK-601,
  CTK-530 a AP-10 hrají v host testu (dekódování AP-10 / CTK-530 opraveno, stisk
  tlačítka napájení drží 150 ms).
- (2026-12-15) **CTK-630 neověřen:** ROM `ctk630.zip` v sadě MAME 0.264 není.
  Model přibyl do MAME až 2026-08-31 (commit `d0a0159e`, tedy MAME 0.290+);
  na archive.org žádná sada 0.290+ není (hledáno 2026-12-15: 0.272 complete,
  0.278 / 0.279 merged, „non-merged latest_202609“ = obsah 0.264, 0.289 vydaná
  31. 7. 2026 je starší a její položka je neúplná). `ctk630.zip` (1,5 MiB, update
  0.289 → 0.290) je na bda.retroroms.info/downloads/mame/update/, ale jen pro
  přihlášené členy (bez přihlášení 403). Čekat na sadu 0.290+ na archive.org,
  nebo ji uživatel stáhne sám do `archive/roms/homekeys/`
  (`mx23c1610mc-12ca20.lsi104`, 2 MB, CRC `69ebc7e5`).
  Dekódování je stejné jako AP-10 (ověřené), mapa paměti a vstupy podle MAME;
  ověřit s ROM z novější sady MAME a zjistit počet hlasů přes MIDI
  (`HOMEKEYS_PROBE=1`), zatím 100.
- (2026-12-15) **Názvy hlasů CTK-530 (64 přes MIDI) a AP-10 (5)** v ROM nejsou –
  doplnit z manuálů (revenant1.net/casio/manuals), zatím `Tone NNN`. CTK-551 a
  CTK-601 mají názvy z ROM (zrealizováno 2026-12-15).
- (2026-12-15) CTK-601 má víc hlasů než 128 GM (další na panelu, User 01–32, bicí
  sady) – přes MIDI zatím jen PC 0–127; zjistit, zda firmware přijímá bank select.
- (2026-12-15) **Pi 3 neověřeno** (kernel se nestavěl): start s ROM v `SD:homekeys/`,
  zátěž z logu („Render load …“ každých 10 s), OLED, tlačítka, SysEx
  `F0 7D 03 27 F7`, knoby a táhla.
- (2026-12-15) **Windows:** `ACRSynth 2026-12-15 09-57.exe` nespuštěn (GUI se
  v podsession nespouští), totéž `ACRSynth 2026-12-15 10-23.exe` (s ROM ověřeným
  jádrem). Při buildu byl `out\win\ACRSynth.exe` zamčený spuštěnou aplikací, exe je
  proto v `out\win_homekeys\` (+ archiv v `out\builds\`); hlavní session ho má
  přestavět do `out\win\`.
- (2026-12-15) Které MIDI CC firmware přijímá (91 / 93 / 64 / 11) – ověřit s ROM a
  případně upravit profil v `controllermap.cpp`.

## new features
- (2026-12-15) **DSP / dozvuk** CTK-601, CTK-630, AP-10 (v MAME chybí, „imperfect
  sound“).
- (2026-12-15) Rytmy a doprovod kláves (volba přes tlačítka panelu / klávesovou
  matici) – zatím jen MIDI.
- (2026-12-15) **Yamaha PSR-150 rodina** (`ympsr150.cpp`, GEW7 = 6502 se zvukem,
  8 MHz, bez MIDI): port m6502 + GEW7, vstup přes klávesovou matici, volba hlasu
  tlačítky. ROM např. `xl561a00.ic4` (`ccb11ccf`).
- (2026-12-15) **Yamaha PSS-170 / PSR-11** (HD6301Y0 + YM2413 / YM3812, bez MIDI):
  chybí jádro HD6301; zvuk lze z ymfm. ROM `xc194a0_31y0b61p.ic1` (`b7601a8f`),
  `yamaha6301y0a72.ic1` (`83937c8a`).
- (2026-12-15) **Casio WK-1800 / WK-1600** (H8/3048 + GT155, MIDI): H8/300H je
  z XG, chybí čip GT155. ROM `hd6433048sa89f.lsi9` + `lhmn5kpn.lsi2` + `lhmn5kpp.lsi1`.
- (2026-12-15) **Casio CT-8000 / FK-1** (i8049 + uPD931 + BBD, MIDI přes adaptér):
  nízká priorita.

## optimalization
- (2026-12-15) Emulace běží stále (i v tichu) na nativním kmitočtu čipu
  (až 144 kHz pro 30 MHz modely). Zátěž na PC 71–111 ms CPU na 1 s zvuku (20 MHz
  modely ~75, 30 MHz ~110); na Pi 3 změřit, při nedostatku výkonu zvážit úsporný
  režim (CPU ve SLEEP přeskočit) nebo levnější převzorkování.
