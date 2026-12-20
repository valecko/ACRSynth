# TODO – Speech (zpívající řečové čipy)

## bugs / neověřeno
- (2026-12-20) **Pi 3 neověřeno:** zvuk všech pěti čipů, OLED (preset, čip,
  slabika, nota), načtení ROM ze SD, zátěž z logu („Render load …“; odhad
  z PC × 15: Votrax ~28 % jádra, ostatní do 20 %).
- (2026-12-20) Windows exe (`out\builds\ACRSynth 2026-12-20 13-45.exe`, build OK) neposlechnuto (GUI se v podsession nespouští; ROM SP0256/Votrax do `out\win\speech\` je třeba nakopírovat ručně) –
  poslech jen přes WAV z host testu (`out\speech\`).
- (2026-12-20) Plný build kernelu Pi v podsession neběžel (zakázáno zadáním) –
  překlad ověřen jen host testem (g++ `-Werror`) a Windows buildem. Ověřit
  `docker/build_hammond.sh` po sloučení (newlib: žádné `std::lround` apod.).

## new features
- (2026-12-20) **SAM / reciter** (převod anglického textu na fonémy) – SAM
  nemá licenci, proto vynechán. Náhrada: vlastní pravidla nebo jiný projekt
  s licencí (např. pravidla NRL, public domain).
- (2026-12-20) Další čipy z ACRComp / MAME: TMS5200, TMS5110A, SP0250,
  S14001A (Bigtrak), LPC ze Speak & Spell ROM (slova z ROM místo fonémů).
- (2026-12-20) Polyfonie (víc instancí čipu, např. akordy „chór“) – teď mono.
- (2026-12-20) Text delší než 255 znaků, víc vlastních textů (SysEx do slotů),
  uložení textu do cfg (`[speech] text = …`).
- (2026-12-20) Volba „věrné výšky“: čip jen s vlastní tabulkou výšek (bez
  dorovnání převzorkováním) – zvuk blíž originálu, ale rozladěný.

## recommended
- (2026-12-20) Votrax potřebuje nejvíc výkonu (40 kHz, analogové filtry) –
  pokud bude na Pi 3 zátěž vysoká, počítat filtry jen při změně fonému
  (`filters_commit`) a interpolovat.
- (2026-12-20) Formantová tabulka (TMS, MEA) je obecná pro americkou
  angličtinu (Peterson–Barney); doladit podle poslechu.
