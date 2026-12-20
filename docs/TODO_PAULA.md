# TODO – Paula (Amiga 8364, vzorky z modulů MOD)

## bugs / neověřeno
- (2026-12-20) **Pi 3 neověřeno:** zvuk, OLED (název vzorku, složka, LED),
  doba načtení složky ze SD, zátěž z logu („Render load …“, odhad < 5 % jádra
  pro 16 hlasů).
- (2026-12-20) Windows exe neposlechnuto (GUI se v podsession nespouští);
  testovací moduly jsou v `out\win\paula\demo\`. Poslech jen přes WAV
  `out\paula\paula_demo.wav` z host testu.
- (2026-12-20) `SetVariant` maže starou banku po výměně pod zámkem, ale
  `GetPresetName` z UI jádra čte banku bez zámku (stejně jako GUS) – teoreticky
  souběh při přepnutí varianty. Ověřit na desce, případně držet starou banku
  do dalšího přepnutí.

## new features
- (2026-12-20) Volba modelu: A1200 / A4000 nemají RC dolní propust 4,4 kHz
  (jen ~34 kHz) – `[paula] model = a500 | a1200`.
- (2026-12-20) Formát FLT8 (StarTrekker, vzory po dvojicích 4kanálových) –
  teď se přeskočí. Případně i jiné formáty Amigy se vzorky (MED/OctaMED,
  Oktalyzer) – ty už nejsou Paula + MOD.
- (2026-12-20) Mod wheel jako vibrato ProTrackeru (sinus 4xy na periodu) a
  portamento (CC 5) – jednoduché úpravy periody po blocích.
- (2026-12-20) Volitelně krátké utlumení při note off (proti cvaknutí) –
  neautentické, jen jako volba.

## recommended
- (2026-12-20) Perioda pod 124 se omezí (limit DMA podle HRM, jako ACRComp);
  ProTracker používá až 113 (B-3) a většina Amig to zahraje. Zvážit limit 113.
- (2026-12-20) Výchozí `voices = 4` je věrné, ale pro hraní akordů na
  klaviatuře se hodí 8; rozhodne uživatel po poslechu.

## optimalization
- (2026-12-20) Načtení složky drží v RAM starou i novou banku (vektor roste
  zdvojováním až do 16 MB + stará banka). Pro Pi 3 bez problému; lze
  předalokovat podle součtu velikostí souborů.
