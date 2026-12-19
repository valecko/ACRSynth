# TODO – AWE32 (Creative Sound Blaster AWE32 / AWE64, EMU8000 z 86Boxu)

## bugs / neověřeno
- (2026-12-18) **Skutečná ROM neověřena:** uživatel zatím nemá `AWE32.RAW`
  (1 MB) ani `SYNTHGM.SF2` z ovladače. Až budou: dát do `archive\roms\awe32\`,
  spustit `tests\awe32\run_awe32_test.ps1` (část 3), poslechem srovnat s 86Boxem
  (AWE32) – hlavně úroveň, filtr, obálky a dozvuk; Windows `out\win\awe32\`.
- (2026-12-18) **Pi 3 neověřeno:** zátěž z logu („Render load …“, každých 10 s),
  odhad 55–80 % jádra pro 32 hlasů; zvuk, OLED, načtení banky (28 MB banka =
  28 MB RAM čipu + soubor při načítání).
- (2026-12-18) Windows exe neposlechnuto (GUI se v podsession nespouští).

## recommended
- (2026-12-18) Převod jednotek SF2 → registry EMU8000 je odvozený z toho, jak
  registry vykládá emulace 86Boxu, a z pořadí zápisů ovladače Linuxu (souhrn v
  hlavičce `awe32core.cpp`), ne z dokumentace Creative; ověřit s ROM bankou
  (obálka filtru, `modEnvToPitch`, LFO), případně srovnat s nahrávkou karty.
- (2026-12-18) Modulátory SF2 (`pmod`/`imod`) se ignorují, platí výchozí
  modulátory (velocity → útlum, CC 1 → vibrato). Doplnit aspoň velocity → filtr.
- (2026-12-18) Smyčka typu 3 (smyčka do uvolnění, pak do konce vzorku) hraje jako
  běžná smyčka.
- (2026-12-18) Tabulka názvů programů GM je další kopie (OPL4, AudioPCI) – sloučit.

## new features
- (2026-12-18) SoundFont 1 (`*.SBK` prvních ovladačů AWE32) – teď nutno převést.
- (2026-12-18) Načíst víc bank najednou (ovladač uměl ROM GM + uživatelskou
  banku v RAM pro vybrané programy).
- (2026-12-18) Typ reverbu / chorusu přes NRPN / SysEx AWE (jako ovladač), teď
  jen `[awe32] reverb` / `chorus`.

## optimalization
- (2026-12-18) Po měření na Pi: reverb, chorus a EQ 86Boxu počítají v `double`
  pro každý vzorek i bez hlasů; zvážit `float` nebo vynechání při nulových
  sendech. Resampler BSPLINE4 lze přepnout na lineární, pokud bude zátěž vysoká.
- (2026-12-18) Čip běží na 44 100 Hz a výstup se lineárně převzorkuje na
  `sample_rate` – při 44 100 Hz výstupu odpadá.

## deník
- (2026-12-18) Engine hotový v podsession: čip, přehrávač SF2, integrace, host
  testy, Windows a Pi build (viz `TESTS_AWE32.md`).
