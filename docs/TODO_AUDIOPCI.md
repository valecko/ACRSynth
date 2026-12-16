# TODO – AudioPCI (banky ECW ovladače Ensoniq AudioPCI / Creative SB PCI64 / SB128)

Banky uživatele: `out\win\audiopci\eapci2m.ecw`, `Eapci4m.ecw`, `eapci8m.ecw`
(originály `archive\banks\audiopci\`), mimo git, nikdy do `out\sdcard\` ani `sdcard\`.

## bugs / neověřeno
- (2026-12-09) **Pi 3 neověřeno** (kernel se nestavěl): překlad toolchainem
  aarch64-none-elf (wrapper `audiopcisynth.cpp` se zatím překládal jen MinGW s `-w`),
  zátěž z logu („Render load …“), zvuk, OLED, načtení 8 MB banky ze SD (doba
  startu, přepnutí varianty), paměť (banka celá v RAM, při přepnutí krátce 2 banky).
- (2026-12-09) **Srovnání s originálním ovladačem chybí.** Nahrát stejnou GM skladbu
  přes ovladač AudioPCI (Windows 98 ve VM s emulovanou kartou ES1370 / ES1371, např.
  86Box nebo PCem) a porovnat s `tests/audiopci` (WAV): hlasitosti nástrojů, délky
  obálek, vibrato, rovnováhu bicích. Teprve pak doladit odhady níže.
- (2026-12-09) **Jednotky obálek ECW jsou odhad** (`audiopcicore.cpp`, konstanty
  nahoře): úroveň 0,75 dB / krok, čas 12 ms·2^(t/8), vliv noty na časy (32 =
  poloviční časy o oktávu), velocity (40·log10 při citlivosti 40), vibrato
  (centy, 0,1 Hz / krok, mod wheel · citlivost · 5 centů), obálka výšky
  (hloubka·úroveň/(127·4) půltónů). Ověřit proti ovladači (viz výše).
- (2026-12-09) Výška tónu: konstanta 134,81 půltónu je z měření (rozptyl ±0,07);
  piano a Saw Lead vycházejí o 7–13 centů výš (strečové ladění vzorků nebo
  odchylka měření) – ověřit proti ovladači.

## new features
- (2026-12-09) **Reverb a chorus** (CC 91 / 93): ověřit, zda je softwarový
  syntezátor ovladače AudioPCI měl (konfigurátor ENSCFG32); teď se CC jen ignorují. Levná varianta:
  společný Schroeder / Freeverb reverb a modulovaná zpožďovací linka pro chorus
  (sdílet s jiným enginem, pokud vznikne společná knihovna efektů).
- (2026-12-09) **Wavetable obálka** (bajty patche 0x2A–0x37): mění rámec smyčky
  u vzorků s rámci (flag ≥ 129; EP, kytary, sawtooth). Teď vzorek přehraje rámce
  přirozeně a smyčka hraje poslední (nejtmavší). Zjistit význam úrovní (spec.: při
  zpoždění hraje „poslední wavetable“) a vybírat rámec podle obálky.
- (2026-12-09) GS: druhý bicí kanál (SysEx Use for Rhythm Part), NRPN (vibrato,
  filtr, ADSR podle GS), CC 66 / 67, aftertouch, kanálový pressure – jen pokud je
  ovladač podporoval (ověřit).
- (2026-12-09) Neznámé bajty ECW: patch 0x03–0x0A (např. 0x04 = 60/65/70 u
  rámcových vzorků), 0x0D–0x0E, 0x44 („vliv na náběh“), bajt vrstvy 8
  (tremolo smyčce, bicí) – pochopit a případně použít.

## recommended
- (2026-12-09) Tabulka názvů programů GM je potřetí zkopírovaná (OPL4,
  SoundScape, AudioPCI) – sloučit do společné tabulky GM.
- (2026-12-09) Bicí sady: název presetu na kanálu 10 (Standard, Room, Power,
  Electronic, TR-808, Jazz, Brush, Orchestra, SFX podle mapy banky 8M) – teď se
  ukazuje jen program kanálu 1.

## optimalization
- (2026-12-09) Zátěž je malá (~10–13 ms CPU / 1 s při 32 hlasech na PC, lineární
  interpolace). Na Pi 3 změřit; případně `exp2`/`pow` na řídicí frekvenci nahradit
  tabulkou.
- (2026-12-09) Paměť: banka se načítá celá (8,3 MB). Mapy a hlavičky by stačilo
  parsovat a vzorky číst líně, ale při 1 GB RAM to není potřeba.

## deník
- (2026-12-09) Engine vytvořen (podsession): parser ECW, GM přehrávač, 3 banky jako
  varianty, host test `tests/audiopci`, Windows build a selftest.
