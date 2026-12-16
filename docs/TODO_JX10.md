# TODO – JX10 (virtuální analog podle mda JX10)

## recommended

- **Ověřit na Pi 3** (navrženo 2026-12-08): zvuk, displej, tlačítko 2, zátěž
  (na PC 1–11 ms CPU / 1 s, 8 hlasů ~5 ms; na A53 odhad 10× víc).
- **Vyrovnat hlasitost programů** (navrženo 2026-12-08): akord 6 not má špičku
  0,03–0,59 (Helicopter / mono basy tiché, Bubble a Whistler hlasité). Originál
  hlasitost programů nevyrovnává; možná tabulka zisku podle programu jako
  u Open303 nebo Aeolus.
- **CC 74 obousměrně** (navrženo 2026-12-08): podle mda JX10 CC 74 filtr jen
  otevírá (0 = program), zavírání je CC 3. Ovladače se středem 64 by chtěly
  obousměrnou křivku.

## optional

- Ladění A4 nízkých programů (A110, A55) měří host test jen s přesností
  ±10 centů (krátké okno Goertzelu); změřit delším oknem.
- Nastavení dalších parametrů programu z CC (OSC Mix, Tune, Noise, filtr
  Attack/Decay/Sustain/Release) – dnes jen podle `README_ACRSynth.md`, kap. 14.
- Ukládání upravených programů (originál má 64 slotů, 12 prázdných).

## deník

- 2026-12-08: engine vytvořen (52 programů, polyfonie 8–16, host test, kernel,
  Windows selftest). Na desce neověřeno.
