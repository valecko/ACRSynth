# TODO – RZ1 (Casio RZ-1, uPD934G z MAME)

## bugs / neověřeno
- (2026-12-20) **Adresy zvuků bez ROM neověřené:** tabulka `Samples`
  (`src/synth/rz1/rz1audio.cpp`) je podle R-Massive
  (https://zine.r-massive.com/casio-rz-1-pcm-sound-rom-hacking/). Po nahrání
  ROM do `archive\roms\rz1\` spustit `tests\rz1\run_rz1_test.ps1
  D:\Sources\CPP\ACRSynth\archive\roms\rz1` – část 3 ověří CRC, vypíše první
  bajty každého zvuku (má začínat u nuly, ne uprostřed vlny) a zapíše
  `out\rz1\rz1_roms.wav`. Případně adresy ověřit z firmwaru `program.bin`
  (zápisy `write(1..3)` do čipů).
- (2026-12-20) **Takt čipů:** MAME má takty 1,333 a 1,28 MHz, ale stream
  20 kHz pro oba – engine hraje oba 20 kHz. Pokud by čip pg0 v originále hrál
  jinou rychlostí (tleskání, ride, zvon, crash, vzorky), bude výška jiná –
  ověřit poslechem s ROM.
- (2026-12-20) **Pi 3 neověřeno:** zvuk, OLED, „Missing RZ-1 ROMs“, načtení
  `sample1–4.wav` z SD, zátěž (odhad 3–9 % jádra).
- (2026-12-20) Windows exe nepřeloženo ani neposlechnuto – build dělá hlavní session ze sloučené `main`.
- (2026-12-20) **Úroveň:** plný vzorek s akcentem ~0,39 (TR-707 ~1,1) –
  srovnat hlasitosti enginů v hlavní session (`[rz1] gain`).

## new features
- (2026-12-20) **Sampling ze vstupu** (RZ-1 nahrává 4 × 0,2 s z mikrofonu /
  linky): Pi s MT32 hatem nemá audio vstup → teď jen WAV ze SD. Šlo by
  doplnit nahrávání přes USB audio nebo SysEx dump vzorku.
- (2026-12-20) Klik metronomu (ROM A 31108–31615) – zahrnut v tabulce, ale
  bez noty; přidat na notu (např. 33 GM Metronome Click), pokud bude zájem.
- (2026-12-20) Načtení vzorků RZ-1 z kazety / SysEx formátu originálu.

## recommended
- (2026-12-20) Výstupní filtry RZ-1 (za DAC čipů) v MAME nejsou – engine je
  také nemá. S originální nahrávkou porovnat jas zvuku.
- (2026-12-20) Dekodér WAV sdílet s enginem Granular / Sampler.

## optimalization
- (2026-12-20) Nic zásadního – 8 kanálů 0,4–0,6 % jádra PC.
