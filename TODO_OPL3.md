# TODO – OPL3 (engine Yamaha YMF262 / ymfm)

## new features

- **4operátorové nástroje** (navrženo 2026-12-06): dnes jen 2op hlasy (18), banka
  DMX GENMIDI 4op nezná. Formát WOPL (libADLMIDI, OPL3 Bank Editor) umí 4op i
  více bank (GS/XG varianty DMXOPL jsou ve WOPL).
- **Bank select / GS drum sety** (navrženo 2026-12-06): banka má jen 128 melodických
  nástrojů a jednu sadu bicích (noty 35–81).
- **Modulace** (navrženo 2026-12-06): mod wheel (CC 1) a aftertouch se ignorují;
  šlo by mapovat na vibrato/tremolo bity operátorů nebo softwarové LFO.
- **Více čipů** (navrženo 2026-12-06): 2× OPL3 = 36 hlasů (méně kradení not při
  husté hudbě), pokud to Pi 3 výkonově zvládne – nejdřív změřit jeden čip.

## recommended

- **Ověření na Pi 3** (navrženo 2026-12-06): zvuk, zátěž CPU (18 hlasů), LCD,
  vlastní banka ze SD. Viz `TESTS_OPL3.md`, oddíl Neověřeno.
- **Křivka hlasitosti** (navrženo 2026-12-06): použita GM křivka 40·log10 přičtená
  k úrovni nosiče z banky. DMX (Doom) úroveň nosiče z banky ignoruje – porovnat
  poslechem s DOSBoxem/ZDoomem, případně přidat volbu.

## optimalization

- **Převzorkování** (2026-12-06): lineární interpolace z 49 716 Hz na 48 kHz;
  stačí pro OPL, kvalitnější filtr jen když bude slyšet aliasing.

## deník

- 2026-12-06: engine OPL3 (ymfm `81aec25`, banka DMXOPL3 `e83c144` vložená do
  kernelu) zapojen jako 5. engine (`default_synth = opl3`, sekce `[opl3]`), build
  v Dockeru OK, test renderu OK.
