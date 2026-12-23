# TODO – PHYSICAL (Elements + Rings + Warps + Tides)

## recommended

- **Zátěž na Pi 3** (navrženo 2026-12-07): přečíst „Render load“ v logu při 4
  hlasech u Reed Brass / Bowed (nejdražší); podle toho výchozí `polyphony`.
- **Doladění presetů poslechem** (navrženo 2026-12-07): hodnoty budičů a
  rezonátoru jsou odhad podle kódu Elements, ne podle sluchu.
- **Velocity u Rings** (navrženo 2026-12-07): Rings nemá vstup síly drnknutí;
  šlo by modulovat jas nebo úroveň budiče pro každou strunu.

- **Warps a Tides poslechem** (navrženo 2026-12-23): presety 13–36 jsou
  nastavené podle kódu a měření v host testu (špička, RMS, ladění), ne podle
  sluchu – doladit úrovně (`Gain` v tabulkách presetů), časy obálek a vyvážení
  výstupů Tides (`OutputGain`, `OutputPan` v `tidesvoice.cpp`).
- **Zátěž Warps / Tides na Pi 3** (navrženo 2026-12-23): vocoder Warps je
  nejdražší; podle logu „Render load“ upravit výchozí `warps_polyphony` (4) a
  `tides_polyphony` (6).
- **Warps na 96 kHz?** (navrženo 2026-12-23): vocoder má pásma o oktávu níž
  (tabulka filtrů pro 96 kHz). Pokud to bude znít špatně, přepočítat tabulku
  `filter_bank_table` pro 48 kHz (skript `warps/resources/lookup_tables.py`)
  nebo hlas počítat na 96 kHz s decimací (2× CPU).

## optional

- Více modelů Elements (např. „Bowed Glass“, „Blown Bottle“, struny `STRINGS`
  s akordem), easter egg Elements (OminousVoice) a Rings (String Synth).
- Warps: easter egg modulu (frekvenční posuv / „Parasites“ mode) jako další
  algoritmy; vstup nosné z Tides (Tides → Warps v jednom hlasu). (2026-12-23)
- Tides: režim one-shot oscilátoru (AD v rozsahu audio – „drum“ zvuky),
  synchronizace obálky na takt MIDI clock. (2026-12-23)
- Velikost: `elements/resources.cc` 1,6 MB (vzorky pro úder) – kernel 2,7 MB.

- 2026-12-07: engine vytvořen (12 modelů, host test, kernel, Windows).
- 2026-12-23: přidány moduly Warps (modely 13–24) a Tides 2 (25–36), moduly jsou varianty enginu, vlastní profily knobů.
- 2026-12-23: opraveno: Elements `Tube` bez inicializace (hlasy ve vynulované paměti), Warps fold mimo tabulku po přepnutí tvaru nosné (reinicializace modulátoru), ladění nosné Warps (+12 půltónů při 48 kHz).
