# TODO – PLAITS (engine Mutable Instruments Plaits)

## new features

- **Modulace** (navrženo 2026-12-06): Plaits má vstupy FM / TIMBRE / MORPH a
  vnitřní obálku s nastavitelnou hloubkou (`*_modulation_amount`); dnes nulové.
  Napojit na aftertouch / mod wheel / velocity.
- **AUX výstup** (navrženo 2026-12-06): každý model má druhý výstup (sub-osc,
  surový signál, jiná varianta); dnes se používá jen OUT. Možnost OUT vlevo /
  AUX vpravo nebo mix.
- **Vlastní FM banky** (navrženo 2026-12-06): modely Six-op FM používají tovární
  banky; Plaits umí nahrát DX7 `.syx` (user data) – načítat ze SD.
- **Multitimbrální režim** (navrženo 2026-12-06): jiný model na každém MIDI kanálu.

## recommended

- **Změřit zátěž na Pi 3** (navrženo 2026-12-06) pro každý model a podle toho
  upravit stropy hlasů (`MaxVoicesForEngine`) i výchozí `polyphony` (4).

## deník

- 2026-12-06: engine Plaits (eurorack `f4cfa76`, stmlib `e3bd7c9`) zapojen jako
  8. engine (`default_synth = plaits`, sekce `[plaits]`), build v Dockeru OK,
  test na PC OK.
