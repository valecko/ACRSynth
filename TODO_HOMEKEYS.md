# TODO – Home Keys (engine 39, klávesy Casio GT913 a Yamaha z MAME)

## bugs / neověřeno
- (2026-12-15) ~~S ROM neověřeno~~ **Zrealizováno 2026-12-15:** CTK-551, CTK-601,
  CTK-530 a AP-10 hrají v host testu (dekódování AP-10 / CTK-530 opraveno, stisk
  tlačítka napájení drží 150 ms).
- (2026-12-15) ~~CTK-630 neověřen (ROM chybí)~~ **Zrealizováno 2026-12-15:** ROM
  z aktualizace MAME 0.290 stáhl uživatel, host test ALL OK, 100 hlasů přes MIDI
  (sonda: PC 99 zní jako PC 98 – buď 99 hlasů, nebo tone 99 je na A4 stejný;
  ověřit podle manuálu `manual_CTK630_OM_CASIO_EN` na archive.org).
- (2026-12-15) **Názvy hlasů CTK-630 (100), CTK-530 (64 přes MIDI) a AP-10 (5)** v ROM nejsou –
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
- (2026-12-15) **Windows s Yamaha:** `ACRSynth 2026-12-15 12-01.exe`
  (`out\win_homekeys\`) nespuštěn; i ten má hlavní session přestavět do `out\win\`.
- (2026-12-15) ~~Yamaha PSR-11, PSR-150: firmware neověřen~~ **Zrealizováno
  2026-12-15:** ROM staženy, host test s ROM ALL OK (A4, program change, 8 not,
  ticho). Zbývá: náběh nemá kritérium (Boot hlásí OK vždy – doplnit např. první
  zápis do FM / PCM); ověřit pořadí 16 tlačítek PSR-11 proti názvům (zatím jen
  „hlas 0 ≠ hlas 10“); PSR-150 po 8 notách hlásí 9 hlasů a po uvolnění 1 hlas
  (doznívající / jednorázový slot?, ticho na výstupu je); názvy hlasů PSR-150
  00–99 z manuálu; PSR-150 program 50 ladí 436,75 Hz (rozladěný hlas?).
- (2026-12-15) **PSS-170: chybí ROM** – sada `pss170` se nestahovala (souhlas
  uživatele nezahrnul). Model je v enginu, ověřený jen syntetickou ROM; bez ROM
  se ve variantách neukáže. Stažení jen po novém schválení.
- (2026-12-15) **Windows s rodinou GEW7:** `ACRSynth 2026-12-15 13-17.exe`
  (`out\win_homekeys\`) nespuštěn; hlavní session ho má přestavět do `out\win\`.
- (2026-12-15) **Rodina GEW7 – počty hlasů neověřené:** PSR-110 / PSR-75 /
  PSR-180 / PSR-76 / PSR-190 / PSR-78 mají v enginu 100 hlasů (00–99 přes
  číselník, u části s tlačítkem Voice) – skutečný počet podle manuálů nebo sondou
  (`HOMEKEYS_PROBE=1`) doplnit do `homekeysnames.h`. PSS-12 / PSS-6: jen 6 hlasů
  (tlačítka Voice/Song 1–6); variace (tlačítko 6 / Variation) a „Mode Select“ se
  nepoužívají – zjistit, kolik hlasů model skutečně má a jak je vybrat.
- (2026-12-15) Ioport GEW7 dostává celý latch portu bez masky DDR – zvoleno
  empiricky (s maskou PSR-180 / PSR-76 viděly falešné stisky bicích padů /
  Start). Ověřit proti MAME `emu/devcb.h` (`ioport_builder`), zdroj `emu/` není
  v archivu.

## new features
- (2026-12-15) **DSP / dozvuk** CTK-601, CTK-630, AP-10 (v MAME chybí, „imperfect
  sound“).
- (2026-12-15) Rytmy a doprovod kláves (volba přes tlačítka panelu / klávesovou
  matici) – zatím jen MIDI.
- (2026-12-15) ~~Yamaha PSR-150 rodina: port m6502 + GEW7~~ **Zrealizováno
  2026-12-15** pro PSR-150 a pak (týž den) i PSR-110, PSR-75, PSR-180, PSR-76,
  PSS-12, PSS-6, PSR-190, PSR-78: obecný stroj GEW7 s tabulkami zapojení
  generovanými z MAME (`tests/homekeys/gen_gew7_models.py`).
- (2026-12-15) **Yamaha DD-9** (bicí automat GEW7, ROM `xp170b00.ic2` je
  v archivu): nepřidán – pady nejsou v klávesové matici (tlačítka aktivní v 0 na
  PF + otočný ovladač `dial_r`), MIDI by se muselo mapovat na pady jinak než
  přes `CKeyMatrixMachine`. Výstup kanál 1, bez střídavé vazby.
- (2026-12-15) **Yamaha PSS-11 / PSS-21 / PSS-31**: v MAME používají ROM PSR-75
  (`xl437a00.ic4`), liší se vynucenými bity PF 6–7 (0x00 / 0x40 / 0x80) a
  zapojením (PSS-21 / 31 jako PSR-150, PSS-11 vlastní). Přidat jako řádky
  `MACHINES` v generátoru + modely v `homekeyscore`, ROM se nestahuje.
- (2026-12-15) ~~Yamaha PSS-170 / PSR-11: jádro HD6301~~ **Zrealizováno
  2026-12-15** (HD6301Y0 z MAME, FM z ymfm, MIDI přes matici).
- (2026-12-15) Yamaha: rytmy a doprovod (tlačítka panelu), sustain (CC 64) jako
  podržení kláves v matici, pitch bend / modulace nelze (firmware je nemá).
- (2026-12-15) Yamaha: OLED / informační displej – počet znějících hlasů funguje,
  název hlasu jen u PSR-11; zvážit zrcadlení LED / displeje panelu.
- (2026-12-15) **Casio WK-1800 / WK-1600** (H8/3048 + GT155, MIDI): H8/300H je
  z XG, chybí čip GT155. ROM `hd6433048sa89f.lsi9` + `lhmn5kpn.lsi2` + `lhmn5kpp.lsi1`.
- (2026-12-15) **Casio CT-8000 / FK-1** (i8049 + uPD931 + BBD, MIDI přes adaptér):
  nízká priorita.

## optimalization
- (2026-12-15) Modely GEW7 generují PCM na 111 kHz a převzorkovává; GEW7 je 12hlasý
  s 2× převzorkováním (MAME) – pokud bude Pi 3 přetížený, generovat na 55,5 kHz.
- (2026-12-15) Emulace běží stále (i v tichu) na nativním kmitočtu čipu
  (až 144 kHz pro 30 MHz modely). Zátěž na PC 71–111 ms CPU na 1 s zvuku (20 MHz
  modely ~75, 30 MHz ~110); na Pi 3 změřit, při nedostatku výkonu zvážit úsporný
  režim (CPU ve SLEEP přeskočit) nebo levnější převzorkování.
