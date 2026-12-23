# TODO – Geonkick (perkusní syntéza, engine 57)

## Ověřit (bugs / neověřeno)

- (2026-12-23) **Pi 3:** změřit čas renderu kitů z logu (`Geonkick: kit … rendered
  in … ms`; odhad 1–5 s, Geonkick Bells nejdéle) a zátěž přehrávání
  („Render load“, odhad 10–15 % jádra při 30 hlasech). Ověřit, že první nota
  po přepnutí na engine (render) nezpůsobí výpadek MIDI ani zvuku jiného jádra.
- (2026-12-23) **Paměť na Pi:** po vyrenderování všech 9 kitů ~18 MB v cache –
  ověřit, že se vejde vedle ostatních enginů (všechny se inicializují při startu).
- (2026-12-23) **Poslech** ve Windows exe a na desce: hlasitost vůči ostatním
  enginům, výběr zvuků GM Kitu (tomy = jeden HiSurdo v 6 laděních, činely
  z Unfa Cymbal a DS Ride v laděních – rozhodnuto bez poslechu), špičky kitů
  Digital Samba (1,99) a Unfa (1,40) jdou do limiteru.
- (2026-12-23) Porovnat render s originálním Geonkickem (export WAV z aplikace
  pro několik presetů) – převod JSON napodobuje GUI, ale nebyl porovnán
  vzorek po vzorku.

## New features

- (2026-12-23) **Render na pozadí:** render kitu po částech na jádře UI
  (nebo v nečinné smyčce), aby první nota po přepnutí nečekala; případně
  předrenderovat výchozí kit při startu.
- (2026-12-23) Ladění podle not (`tuned_output` Geonkicku, chromatický režim
  jednoho zvuku na celé klávesnici) – teď je ladění jen knobem.
- (2026-12-23) Režimy přehrávání Geonkicku (note off ukončí zvuk), kompresor
  a humanizer výstupu – teď se ignorují.
- (2026-12-23) Úprava parametrů syntézy z MIDI (obálky, frekvence oscilátorů)
  s novým renderem perkuse – teď knoby působí jen při přehrávání.
- (2026-12-23) Další balíky presetů (nové verze Geonkicku, komunita); AVL-Drumkit
  vynechán (16 MB vzorků).

## Optimalization

- (2026-12-23) Render: profil ukazuje `envelope_get_value` (binární hledání
  v Bézierových křivkách), posun fáze a filtr. Možná cache segmentu obálky
  mezi vzorky (patch převzatého kódu).
- (2026-12-23) Tabulky jako `int16_t` místo `float` (poloviční paměť, ~9 MB).
