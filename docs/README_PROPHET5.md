# Prophet-5 – analogové hlasy Sequential Circuits z MAME (engine 56)

Engine `prophet5` (`TSynth::Prophet5`, SysEx `F0 7D 03 38 F7`) hraje hlasy
**Sequential Circuits Prophet-5 rev 3** (1980) a **Six-Trak** (1984) podle
ovladačů MAME (`src/mame/sequential/prophet5.cpp`, `sixtrak.cpp`, autor
m1macrophage, BSD-3) a jejich zvukových zařízení (CEM3340, CEM3320, CEM3310,
CEM3394, CA3280 / `va_ops`, `va_vcf`, `va_vco`). Uživatelský popis je
v `docs/README_ACRSynth.md`, kapitola 56; tady je návrh, zapojení a stav.

## Co MAME emuluje a co engine převzal

MAME emuluje celý nástroj: procesor Z80 s firmwarem (čte panel a klávesnici,
přes DAC a multiplexované S/H nastavuje CV hlasů) a analogovou část hlasů jako
síť zařízení. Oba ovladače mají `MACHINE_IMPERFECT_SOUND` (autotune,
nepřesné poměry součástek). Engine **firmware neemuluje** – CV (napětí a
proudy do obvodů) počítá sám z MIDI a patche. Firmware ani ROM proto nejsou
potřeba.

**Prophet-5 rev 3** (5 hlasů, převzaté zapojení a konstanty):
- 2 × **VCO CEM3340** na hlas: exponenciální převodník f = A·exp(−c0 + c1·I)
  s konstantami součástek z MAME (RS 1,8k, rt 5,62k, rz 29,8k při trimru 0,62),
  pila, pulz s PWM, trojúhelník osc B, tvrdý **sync** A na B, osc B v režimu
  **lo-freq** (posun −75 µA) a bez klávesnice.
- Mixer s OTA **CA3280** (tanh, škála výstupního proudu 0,82), šum (MM5837
  nahrazen bílým šumem).
- **Filtr CEM3320**, 4 póly (TPT ladder): vstup 1/5, R_EQ 90,9k, fc z řídicího
  napětí exp(−Vc / 0,0252), křivka rezonance z `cem3320.cpp`; součtový
  zesilovač CV filtru s RC dolní propustí ~940 Hz a ofsetovou sítí (trimry
  scale 0,14 a offset 0,82 jako v MAME).
- 2 × **obálka CEM3310** (RC nabíjení k 6,5 V, přepnutí na 5 V, časy
  R = Rx·exp(−cv / VT) z křivek `eg_rate_cv` / `eg_sustain_cv`).
- **VCA CA3280** (linearizovaný) a hlasitost hlasu z `update_voice_volume`,
  master VCA × 0,1.
- **Poly-mod** (obálka filtru a osc B → frekvence A / 301k, PW A / 30,1k,
  filtr / 54,9k), **LFO** (CEM3340, 0,1 µF, rz 30,1k; pila, trojúhelník,
  čtverec), **wheel-mod** (směs LFO ↔ šum, rozsah kolečka 0,1) na frekvence,
  PW a filtr.
- Tabulka rozptylu součástek hlasů z MAME (každý hlas zní trochu jinak).

**Six-Trak** (6 hlasů):
- Čip **CEM3394** (VCO + VCF + VCA v jednom) podle `cem3394.cpp`: pila,
  trojúhelník a pulz z trojúhelníku s kompenzací DC, křivky balance mixeru
  v dB, 4pólový filtr (`va_lpf4`, drive 1, kompenzace zisku 0,2,
  fc = 4,3e-5 / C · 2^(−cv / 0,375)), **modulace filtru trojúhelníkem VCO**,
  AC vazba 11k / 10 µF, VCA `compute_db_volume`, výstup 200 µA · 4,7k · 1,4.
- Vyhlazení S/H ~1 ms. **Obálky a LFO** počítal firmware – engine je počítá
  vlastní obálkou ADSR a LFO (tvar podle originálu, časy odhadnuté).

**Zjednodušení:** ideální autotune (ladění přesné, rozptyl jen z tabulky
v centech pro unison), ideální vyvážení OTA, polyBLEP pila a pulz,
trojúhelník bez BLAMP, sync = reset fáze bez BLEP, řídicí veličiny (LFO,
wheel-mod, glide, proudy VCO) každých 16 vzorků, koeficienty filtru každé
4 vzorky (při audio FM filtru každý vzorek), rychlé aproximace exp / tanh /
tan, bez velocity (originál ji nemá), pitch bend ±2 půltóny.

## Návrh

- **Varianta = model** (Prophet-5, Six-Trak), **preset = patch** modelu
  (Prophet-5: 11, Six-Trak: 9; vlastní patche podle typických zvuků, ne
  z továrních bank) – tlačítka nebo MIDI program change.
- Monotimbrální jako originál: **všechny MIDI kanály** hrají stejný part.
- Přidělování hlasů round-robin s krádeží nejstaršího, **unison** (všechny
  hlasy na jedné notě, zásobník not s legatem), glide, sustain.
- CC posouvají hodnoty knobů patche (střed = patch), viz tabulka v README
  a `include/synth/prophet5/prophet5core.h`.
- **Převzorkování** `[prophet5] oversample` 1 (výchozí) nebo 2 (31tapový
  půlpásmový decimátor Blackman).

## Soubory

| Soubor | Obsah |
|---|---|
| `include/synth/prophet5/prophet5core.h`, `src/synth/prophet5/prophet5core.cpp` | jádro (`CProphet5Core`): modely hlasů, patche, MIDI, render |
| `include/synth/prophet5synth.h`, `src/synth/prophet5synth.cpp` | `CProphet5Synth : CSynthBase` (cfg, varianty, presety, LCD, limiter, log zátěže) |
| `tests/prophet5/` | host test WAV (`run_prophet5_test.ps1`), kontrola aarch64 |

## Zátěž a polyfonie

Host test (`tests/prophet5`, jedno jádro PC, 48 kHz, všechny hlasy):

| Model | 1× | 2× | odhad Pi 3 (×7–12) 1× | 2× |
|---|---|---|---|---|
| Prophet-5, 5 hlasů | 2,5–3,0 % | 5,2–5,5 % | 18–36 % | 36–66 % |
| Six-Trak, 6 hlasů | 1,25 % | 2,6–3,0 % | 9–15 % | 18–36 % |

Polyfonie podle originálu (5 a 6), výchozí převzorkování 1×. Skutečná zátěž
na desce se vypíše do logu („Render load“) – **neověřeno na Pi 3**.

## Stav (2026-12-22)

Ověřeno host testem `tests/prophet5` (ladění ≤ 2–3,3 centu v rozsahu A1–A7,
filtr a samooscilace, časy obálek, polyfonie 5 / 6, unison s legatem, všechny
presety bez NaN a přebuzení, zátěž), kontrolou překladu pro aarch64 a testem
`tests/infoscreen` (profil knobů). **Neověřeno: poslech ve Windows exe, Pi 3
(zátěž, zvuk), věrnost patchů originálu.** Návrhy v `TODO_PROPHET5.md`.
