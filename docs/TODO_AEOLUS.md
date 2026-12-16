# TODO – Aeolus (píšťalové varhany)

## recommended

- **Ověření na Pi 3** (navrženo 2026-12-08): čas výpočtu tabulek při startu (log
  „pipe waves in … ms“; na PC 0,6 s, na Pi odhad několik sekund – prodlužuje start
  všem, protože se inicializují všechny enginy), volná paměť (~18 MB tabulek),
  zátěž CPU s plnými varhanami a mnoha klávesami, zvuk, LCD, tlačítko 2. Viz
  `TESTS_AEOLUS.md`.
- **Poslech a doladění** (navrženo 2026-12-08): výběr rejstříků a registrací,
  vyrovnání hlasitosti (`TRegistration::nGain` je podle špiček, ne podle sluchu),
  výchozí dozvuk (Aeolus 0,32 ≈ CC 91 = 41), poloha výstupu (`StereoPosition`).

## new features

- **Druhý manuál** (navrženo 2026-12-08): Aeolus má tři manuály (Hauptwerk I,
  Positiv II, Swell III) s dalšími rejstříky (Quintadena, Suabile, Sifflet,
  Sesquialtera, Septime, Nasard, Melodia, Celesta, Tibia, Bombarde 32'…). Kanálové
  dělení jako u Hammondu (upper / lower / pedal), spojky II+I. Paměť +1 MB na
  rejstřík manuálu.
- **Rejstříky z SD karty** (navrženo 2026-12-08): volitelný soubor definice
  (`aeolus/definition` ve formátu Aeolus) a `*.ae0` na SD kartě místo pevné
  tabulky v kódu.
- **Ladění A4 a transpozice** (navrženo 2026-12-08): klíč `tuning` (Aeolus
  `/tuning 440.0`), posun not mimo C2–C7 o oktávy.
- **Velikost a doba dozvuku** (navrženo 2026-12-08): Aeolus má REVSIZE / REVTIME
  (0,075 / 4 s) a polohu / šířku stereo; zatím jen CC 91 = množství.

## optimalization

- **Rychlejší start** (navrženo 2026-12-08): pokud bude výpočet tabulek na Pi 3
  dlouhý: počítat je až při prvním přepnutí na Aeolus (se zprávou na LCD), nebo
  je uložit na SD kartu jako Aeolus `*.ae1` (~18 MB) a příště jen načíst, nebo
  rozdělit výpočet na víc jader.
- **Paměť tabulek** (navrženo 2026-12-08): 17,9 MB float; `int16` by ji zmenšilo
  na polovinu (přehrávání `Pipewave::play` by se muselo upravit).

## deník

- 2026-12-08: engine vytvořen (manuál + pedál, 18 rejstříků, 11 registrací,
  zrychlené generování tabulek, host test, kernel, Windows).
