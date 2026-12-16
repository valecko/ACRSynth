# TODO – PHYSICAL (Elements + Rings)

## recommended

- **Zátěž na Pi 3** (navrženo 2026-12-07): přečíst „Render load“ v logu při 4
  hlasech u Reed Brass / Bowed (nejdražší); podle toho výchozí `polyphony`.
- **Doladění presetů poslechem** (navrženo 2026-12-07): hodnoty budičů a
  rezonátoru jsou odhad podle kódu Elements, ne podle sluchu.
- **Velocity u Rings** (navrženo 2026-12-07): Rings nemá vstup síly drnknutí;
  šlo by modulovat jas nebo úroveň budiče pro každou strunu.

## optional

- Více modelů Elements (např. „Bowed Glass“, „Blown Bottle“, struny `STRINGS`
  s akordem), easter egg Elements (OminousVoice) a Rings (String Synth).
- Velikost: `elements/resources.cc` 1,6 MB (vzorky pro úder) – kernel 2,7 MB.

- 2026-12-07: engine vytvořen (12 modelů, host test, kernel, Windows).
