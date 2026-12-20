# TODO – MKS-20 (Roland SA piano, librdpiano)

## bugs / neověřeno
- (2026-12-20) **Nic neověřeno s ROM** – uživatel je zatím nedodal. Až budou
  v `archive\roms\mks20\`: spustit `tests\mks20\run_mks20_test.ps1` (A4 ±15
  centů pro všech 8 zvuků, polyfonie 16 not, sustain, NaN / clipping, zátěž
  akordu), poslechnout `out\mks20\mks20_<model>_demo.wav`, zapsat CRC32 do
  `sdcard\mks20\README.txt` a do `TESTS_MKS20.md`.
- (2026-12-20) **Pi 3 neověřeno:** zvuk, OLED (zvuk, model, Cho/Trm, 20k/32k),
  doba startu (dekódování vln + reset firmwaru, na PC 112 ms), **zátěž z logu
  „Render load … while sounding“** – viz optimalization.
- (2026-12-20) Windows build ani build kernelu Pi v podsession neproběhl (dělá je hlavní session po sloučení do main); exe neposlechnuto. Ověřen jen překlad objektů aarch64 (`tests/mks20/check_aarch64.sh`).
- (2026-12-20) MK-80: rdpiano ho podporuje, ale bez ROM nejde ověřit, že tóny
  (offsety v IC18) a sada vln sedí. Varianta B vln = A (MK-80 má jednu sadu).
- (2026-12-20) Firmware čte MIDI přes „hack“ rdpiano (adresy PC `E12B`,
  `E15E`, `E168`, `E15A`) – funguje **jen s `RD200_B.bin`**. Jiný dump programu
  CPU-B nebude hrát (žádná chyba, jen ticho).

## optimalization
- (2026-12-20) **Zátěž čipu SA v nejhorším případě přesahuje jedno jádro Pi 3**
  (PC 0,28–0,69 s CPU na 1 s zvuku pro 160 aktivních částí, odhad Pi 1,7–4 s).
  Návrhy podle přínosu:
  1. **Změřit skutečné hraní s ROM** (akordy + sustain): nečinné části
     (`env_value == 0 && env_dest == 0`) se přeskakují, typická zátěž může být
     zlomek nejhoršího případu.
  2. **Rozdělit čip na dvě jádra:** hlasy 0–7 a 8–15 počítat paralelně
     (Circle multicore, jádra 2 a 3 – ověřit, co mt32-pi na jádrech dělá).
     `SoundChip::update()` je po hlasech nezávislý, výsledky se sečtou.
  3. **Datové struktury:** `samples_exp`, `samples_exp_sign`, `samples_delta`,
     `samples_delta_sign` sloučit do jednoho `uint32_t[0x20000]` (512 kB místo
     768 kB, jeden cache miss místo čtyř). Regresní kontrola: checksum v části 3
     host testu musí zůstat stejný.
  4. Omezit polyfonii firmwaru (méně hlasů čipu) – mění zvuk, jen jako volba.
  5. Zdrojový kmitočet 32 kHz (Harpsichord, Clavi, E-Piano 2) stojí 1,6× víc
     než 20 kHz; rdpiano má i tyto tóny jen na 32 kHz.
- (2026-12-20) Emulace CPU běží pořád (100 instrukcí na vzorek), i v tichu.
  Lze ji uspat po delším tichu bez MIDI – ověřit, že firmware nepotřebuje čas
  (časovač, obálky).

## new features
- (2026-12-20) Ladění (master tune): rdpiano posílá při resetu 0xE0 + 2 bajty
  ladění; teď 0/0. Klíč `[mks20] tune` a případně RPN 1.
- (2026-12-20) Další modely z rdpiana / PicoVintage (RD-200, MKS-10?), pokud
  budou známé ROM a offsety tónů.
- (2026-12-20) Výběr výchozího modelu v cfg (`[mks20] model`), teď je první
  MKS-20, pokud má ROM.

## recommended
- (2026-12-20) Úrovně: hlasitost výstupu podle rdpiana (× 0,5 / 2^22); po
  poslechu s ROM zkontrolovat proti ostatním pianům (Piano, ePiano) a upravit
  `[mks20] gain` výchozí.
- (2026-12-20) Jas (CC 74) je vlastní doplněk (dolní propust 800 Hz – 19 kHz),
  originál nic takového nemá; po poslechu zvážit rozsah.
