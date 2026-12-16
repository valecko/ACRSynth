# TODO – STK (Synthesis ToolKit in C++)

## recommended

- **Ověření na Pi 3** (navrženo 2026-12-08): zvuk, zátěž CPU („Render load“ v logu)
  hlavně u FM nástrojů, Tibetan Bowl a Bowed při 8 hlasech, start kernelu (statické
  objekty `<iostream>` / `std::ostringstream` STK), LCD, tlačítko 2. Podle zátěže
  případně snížit výchozí `polyphony`. Viz `TESTS_STK.md`.
- **Poslech a doladění** (navrženo 2026-12-08): zisky jsou podle špiček akordu,
  ne podle sluchu; výchozí hodnoty CC 70–72 jednotlivých nástrojů; Flute A5
  (+19 c), Mandolin A3/A5 (+9/+17 c), Blow Bottle A3 (+33 c).
- **Dozvuk** (navrženo 2026-12-08): ukázky STK hrají s dozvukem (`JCRev`, `NRev`,
  `FreeVerb` jsou ve STK); suchý výstup zní u dechů a strun chudě. Návrh: CC 91 =
  množství dozvuku, stereo výstup.

## new features

- **Brass** (navrženo 2026-12-08): STK `Brass` při 48 kHz pod A4 nezní
  (`tests/stk/stk_explore.cpp`). Prozkoumat rezonanci `lipFilter_` (BiQuad 0,997)
  a vztah ke vzorkovacímu kmitočtu, případně vlastní kopie třídy.
- **Další nástroje** (navrženo 2026-12-08): `Recorder`, `Whistle`, `Guitar`
  (vícestrunná), `VoicForm` (zpěv), `ModalBar` presety Agogo / Wood, `BandedWG`
  se smyčcem (Glass Harmonica – náběh > 1 s, po uvolnění zní dál), `Drummer`
  (vzorky bicích z rawwaves, ~200 KB).
- **Smyčec / dech z CC 2 bez velocity** (navrženo 2026-12-08): režim, kdy
  breath controller řídí i začátek tónu.

## optimalization

- **Změna programu bez rázu** (navrženo 2026-12-08): hlasy nového nástroje se
  vytvářejí pod zámkem syntezátoru (audio jádro čeká). Vytvořit je mimo zámek a
  jen prohodit ukazatele.
- **double → float** (navrženo 2026-12-08): STK počítá v `double` (`StkFloat`);
  `typedef float StkFloat` by vyžadoval úpravu `Stk.h` – změřit přínos na Pi.
- `<iostream>` z `Stk.h` přidává do kernelu ~0,5 MB (statické inicializace).

## deník

- 2026-12-08: engine vytvořen (20 nástrojů, korekce ladění, host test, kernel,
  Windows).
