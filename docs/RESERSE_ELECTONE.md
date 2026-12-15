# Rešerše: emulace varhan Yamaha Electone

Stav: 2026-12-14. Souvisí s enginem 38 · Combo (tranzistorové combo varhany).

## Závěr

Open source emulace Electone neexistuje v žádné generaci. MAME žádný ovladač
Electone nemá. Prakticky dosažitelné jsou jen tyto cesty:

- **Tranzistorové Electone (60.–70. léta):** varianta „Yamaha“ v enginu Combo. Až
  uživatel dodá schémata, zpřesní se.
- **FM Electone (80. léta):** jen přiblížení varhanními FM hlasy v enginech TX81Z
  nebo DX7, případně patche Pd.
- **Electone EL (90. léta, AWM + FM):** zatím nic. Firmware ani ROM nejsou veřejně
  dostupné.

## MAME

Prošel jsem `src/mame/yamaha` u commitu `148ff819fe7d13dde7a208f65566f4e747b5f3c5`
(stejný jako u portů XG a TG100). Je tam 42 souborů a žádný Electone. Nejbližší
příbuzné ovladače:

| Ovladač | Souvislost s Electone | Stav v MAME |
|---|---|---|
| `ymdx9.cpp`, `ymdx7.cpp` | čip OPS / EGS z doby FM Electone | `MACHINE_NO_SOUND`, OPS se neemuluje |
| `ympsr60.cpp` (PSR-60 / PSR-70) | domácí klávesy s FM | `MACHINE_IMPERFECT_SOUND` |
| `ymtx81z.cpp`, `ymdx100.cpp` | 4operátorové FM YM2414 (základ HX-1) | `MACHINE_IMPERFECT_SOUND`; ACRSynth má vlastní engine TX81Z (ymfm) |
| `ympss170`, `ympsr11`, `ympsr150` | levné FM klávesy | fungují, s varhanami nesouvisí |

Seznam souborů a stavové řádky jsem získal z GitHub API a raw souborů daného
commitu.

## Mimo MAME

- **HX-1** (1987): 16operátorové FM na zákaznických čipech odvozených od YM2414.
  Fanouškovský web nabízí editor hlasů UserVoiceX (zdrojový kód) a MDR Eliminator
  (emulace disketové mechaniky MDR), emulace zvukových čipů ale není.
- **GX-1:** existuje jen fanouškovský nástroj pro Kontakt (vzorky).
- **Komerční modely:** Yamaha YC61 a reface YC mají model „Y“ (tranzistorové
  varhany Yamaha z roku 1972) a vedle něj V (Vox), F (Farfisa) a A (Ace Tone),
  stejnou řadu jako engine Combo.

## Zdroje

- https://github.com/mamedev/mame/tree/148ff819fe7d13dde7a208f65566f4e747b5f3c5/src/mame/yamaha
- https://www.yamahahx.com/hxplugins/index.html
- https://www.yamahahx.com/hxprogramming/index.html
- https://www.evilturtle.nl/projects/electone-hx-1
- https://organforum.com/forums/forum/electronic-organs-midi/midi-devices-software/44995-yamaha-hx-1-other-electone-software
- https://imoose.nl/electone/details/el-90.htm
- https://en.wikipedia.org/wiki/Electone
