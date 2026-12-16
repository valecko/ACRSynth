# TODO – MINISYNTH (engine MiniSynth Pi, virtuální analog)

## new features

- **Pitch bend a mod wheel** (navrženo 2026-12-06): MiniSynth Pi je nezná
  (`CVoice` nemá ladění za běhu). Bend by šel přidat přes `COscillator::SetFrequency`
  u živých hlasů – zásah do převzatého kódu, nebo podtřída.
- **Ukládání patchů** (navrženo 2026-12-06): změny přes CC platí jen v RAM;
  `CPatch::Save()` existuje, chybí ovládání (menu).
- **Mapa CC a křivka dynamiky ze SD** (navrženo 2026-12-06): dnes pevná mapa
  podle `config/midi-cc.txt` a lineární dynamika; MiniSynth umí `midi-cc.txt` a
  `velocity.txt` – načíst ze `SD:minisynth`.
- **Víc hlasů přes další jádro** (navrženo 2026-12-06): když engine dostane celý
  Pi (výběr z menu), šlo by hlasy rozložit na volná jádra jako v MiniSynth Pi.

## recommended

- **Změřit zátěž na Pi 3** (navrženo 2026-12-06) a podle toho upravit výchozí
  `polyphony` (dnes 8). Viz `TESTS_MINISYNTH.md`.
- **Výchozí patche** (navrženo 2026-12-06): jen 6 ukázkových, ostatní čísla mají
  výchozí parametry. Doplnit sadu vlastních patchů.

## deník

- 2026-12-06: engine MiniSynth (moduly MiniSynth Pi `b8bfff3` beze změny, vlastní
  správce hlasů na jednom jádře) zapojen jako 6. engine (`default_synth =
  minisynth`, sekce `[minisynth]`), build v Dockeru OK, test renderu OK.
