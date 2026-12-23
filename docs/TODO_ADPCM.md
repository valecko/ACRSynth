# TODO – ADPCM (arkádový lo-fi sampler, engine 58)

## Ověřit (bugs / neověřeno)

- (2026-12-23) **Skutečné ROM her** (uživatel dodá do `adpcm/<sada>/`):
  MSM6295 (např. CPS1), uPD7759 (Sega System 16, TMNT), MSM5205 (Double
  Dragon se `samples.txt`) – autodetekce čipu, počet frází, banky, výška.
- (2026-12-23) **Poslech** ve Windows exe a na desce: hlasitost vůči ostatním
  enginům (`gain`), aliasing držením vzorku, filtr, bit crush.
- (2026-12-23) **Pi 3:** zátěž z logu („Render load“) při 8 a 32 hlasech
  (odhad 5 / 20 % jádra), doba načtení velké sady (YMZ280B až 16 MB).
- (2026-12-23) Po sloučení s Geonkickem (57) ověřit, že `TSynth::Adpcm` = 58
  a SysEx `F0 7D 03 3A F7` vybere ADPCM (ve větvi ADPCM je dočasně 57).

## New features

- (2026-12-23) Vlastní vzorky: WAV / SF2 zakódovat při načtení do formátu
  čipu (OKI ADPCM, uPD7759) jako v rešerši 3a b – enkodéry už jsou v
  `tests/adpcm/adpcm_wav_test.cpp` (hladový výběr půlbajtu).
- (2026-12-23) Další čipy: K007232, C140 / C219 (Namco), GA20 (Irem),
  RF5C68 (RAM) – stejný `CAdpcmStream`.
- (2026-12-23) GM bicí mapa pro známé sady (soubor `notes.txt` nebo
  `samples.txt` s notami i pro čipy s tabulkou).
- (2026-12-23) Smyčky (YMZ280B loop, SegaPCM loop, K053260 loop) –
  `samples.txt` sloupec loop; teď jen jednorázové přehrání.
- (2026-12-23) Panorama (K053260 a SegaPCM jsou stereo), CC 10.
- (2026-12-23) Hledání úseků MSM5205 podle ticha v dekódovaném signálu
  (teď jen podle výplně stejných bajtů).

## Recommended (věrnost)

- (2026-12-23) Výstupní filtr podle desky (RC / op-amp za DAC, MSM6585 má
  vlastní filtr fs / 2,5) jako předvolba v `set.txt`.
- (2026-12-23) MSM6295: hlasy jednoho čipu sdílí takt – v presetu Pitched
  hraje každý hlas vlastní fází (odchylka od čipu, záměr).
- (2026-12-23) YMZ280B 8/16bit PCM režimy (teď jen ADPCM).

## Optimalization

- (2026-12-23) Mix mono a kopie do pravého kanálu; při 32 hlasech je zátěž na
  PC ~2 %, optimalizace zatím netřeba.

## Deník

- (2026-12-23) Zrealizováno: engine 58 ADPCM (MSM6295, uPD7759, MSM5205,
  MSM6258, YMZ280B, K053260, SegaPCM), host test, integrace, dokumentace.
