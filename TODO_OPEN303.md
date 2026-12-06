# TODO – OPEN303 (engine TB-303 / Open303)

## new features

- **Sekvencer** (navrženo 2026-12-06): Open303 má vestavěný `AcidSequencer`
  (vzory 16 kroků s accent/slide, transpozice podle hrané klávesy). Chybí tempo
  (MIDI clock), ukládání vzorů a ovládání.
- **Vlastní presety ze SD** (navrženo 2026-12-06): dnes 6 vestavěných.
- **Interní parametry** (navrženo 2026-12-06): VST skrývá tanh shaper, horní
  propusti a fázi čtverce (`SHOW_INTERNAL_PARAMETERS`); šlo by je zpřístupnit přes
  NRPN nebo presety.

## recommended

- **Ověření na Pi 3** (navrženo 2026-12-06): zvuk a zátěž CPU. Viz `TESTS_OPEN303.md`.

## deník

- 2026-12-06: engine Open303 (`313bf0d`, MIT) zapojen jako 7. engine
  (`default_synth = open303`, sekce `[open303]`), build v Dockeru OK, test na PC OK.
