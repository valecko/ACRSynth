# TODO – PIANO (akustické piano podle mda Piano)

## recommended

- **Poslech na desce a doladění programů 9–10** (Bright Piano, Wide Grand) a
  úrovní programů (`TProgram::Level`, nastavené jen podle špičky akordu)
  (navrženo 2026-12-08).
- **Kradení hlasu bez lupnutí** (navrženo 2026-12-08): ukradený hlas (nejtišší)
  se přeruší okamžitě; při malé polyfonii a pedálu může lupnout. Řešení: krátké
  doznění kradeného hlasu (jako opakovaný úhoz, ~10 ms) v rezervním slotu.

## new features

- **Rezonance strun / sympatické struny** při sešlápnutém pedálu (navrženo
  2026-12-08): mda Piano ji nemá; jednoduchá náhrada je trochu dozvuku nebo
  hřebenového filtru při sešlápnutém pedálu.
- **Křivka velocity z cfg** (navrženo 2026-12-08): dnes jen parametr programu
  Vel Curve (CC není).
- **Vrstvy síly úhozu**: originál má jednu vrstvu vzorků; pro lepší piano viz
  `docs/RESERSE_PIANO_GM_MODULY.md` (SoundFont Upright Piano KW).

## optimalization

- Zátěž na Pi 3 neověřena (na PC ~0,45 ms CPU na hlas a 1 s, 64 hlasů ~25 ms).

## bugs

- Ladění nejnižších kláves (A0–B1, transponovaná skupina C2) měří host test až
  −3,7 centu – může jít o nepřesnost měření (slabá základní harmonická).

## deník

- 2026-12-08: engine vytvořen (8 programů mda Piano + 2 vlastní, damper /
  sostenuto / soft pedál, korekce ladění skupin kláves, host test, kernel,
  Windows selftest).
