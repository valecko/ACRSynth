# TODO – OB-Xd (Oberheim OB-X / OB-Xa, OB-Xd 2.10)

## recommended

- **Ověřit na Pi 3** (navrženo 2026-12-08): zvuk, displej, tlačítko 2 a hlavně
  **zátěž** – engine při hře každých 10 s loguje „Render load X% (max Y%),
  program N, V voices“. Odhad pro 6 hlasů 30–50 % jádra (PC ~50 ms / 1 s × 7–10).
  Při přetížení (lupance, max > 90 %) snížit výchozí `polyphony` (cfg) a upravit
  README / cfg; při rezervě zvážit výchozí 8.
- **Poslech programů** (navrženo 2026-12-08): převod OB-Xf → OB-Xd je inverze
  importéru OB-Xf; ověřené je jen ladění, úroveň a běh. Porovnat s OB-Xf
  (plugin) – hlavně unison leady (OB-Xf stack po skupinách vs. OB-Xd mono) a
  attack (OB-Xf má náběh 3× kratší při stejné hodnotě – převedeno).
- **Selftest: DX7 bank 38, JX10 bank 47 (Helicopter) „TICHO“** (navrženo
  2026-12-08): po opravě selftestu (note-off snare, viz `TESTS_OBXD.md`) už pomalé
  zvuky nemaskuje držená snare. Buď v selftestu delší akord / jiný práh pro tyto
  banky, nebo přijmout. Týká se hlavní session (`win/main_win.cpp`).

## optimalization

- **Zrychlit DSP** (navrženo 2026-12-08): ~885 instrukcí na hlas a vzorek.
  Rezervy bez změny zvuku: per-sample `Tuning`/MTS volání a `tunedMidiNote` jako
  double, `double` v `tptpc`/`tptlpupw` (dělení na A53 pomalé), 3× `Random` na
  hlas a vzorek, zpožďovací linky (`DelayLine::feedReturn` ~9 %). Vyžaduje
  upravenou kopii hlaviček enginu (jednotlivou hlavičku nejde podstrčit, viz
  `ACRSynth_internals.md`) – nejdřív změřit na desce, jestli je potřeba.
- Oversampling (`FILTER_WARM`, HQ) je vypnutý (2× CPU); patche OB-Xf s HQ
  (73 z 621) hrají bez něj.

## new features

- Další programy (navrženo 2026-12-08): převoditelných je 170 z 621 patchů OB-Xf
  (`tests/obxd/scan_patches.py`), program change ale adresuje jen 128; případně
  banky (CC 0/32) nebo načítání `.fxp` OB-Xd / OB-Xf ze SD.
- Synchronizace LFO s tempem (MIDI clock) – patche OB-Xf s tempo sync (66) se teď
  nepřevádějí.
- Více CC: oscilátory (pitch, mix, PW), filtr multimode / 4 pole, obálka filtru
  ADSR, unison, legato režim.
- Mikroladění (MTS-ESP / MIDI Tuning Standard SysEx) – `Tuning.h` je napojený na
  prázdné funkce.

## deník

- 2026-12-08: engine vytvořen (OB-Xd 2.10 DSP beze změny, 64 programů z OB-Xf,
  polyfonie 6 max 8, rychlá matematika, host test, kernel, Windows selftest).
  Na desce neověřeno.
