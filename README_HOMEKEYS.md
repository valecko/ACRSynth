# Home Keys (engine 39) – levné domácí klávesy 1983–2000

Engine emuluje levné domácí klávesy Casio s čipem **GT913** (CPU H8/300 + 24hlasé
přehrávání vzorků DPCM na jednom čipu) s jejich vlastním firmwarem, port z MAME
(`casio/ctk551.cpp`, Devin Acker, BSD-3). Jádro GT913 je **společné s enginem
GZ-70SP** (`src/synth/gz70sp/gt913*.cpp`), Home Keys ho jen konfiguruje (velikost ROM
a RAM, SCI pro MIDI, takt, porty, klávesnicový řadič, NMI).

- **Varianta** (tlačítko 1) = model, pro který je na SD ROM.
- **Preset** = hlas (tone) na MIDI kanálu 1; program change přepíná hlas,
  čísla mimo rozsah se zabalí (modulo počet hlasů modelu).
- SysEx `F0 7D 03 27 F7` přepne na tento engine.
- Klávesy přijímají MIDI na všech kanálech (multitimbrálně), MIDI jde jako u
  originálu do sériového vstupu GT913 a zpracuje ho firmware.

## Modely

| Model | Rok | Takt (xtal) | ROM (název jako v MAME) | Velikost | CRC32 | MIDI | Stav |
|---|---|---|---|---|---|---|---|
| CTK-551 | 2000 | 30 MHz | `msm538002e-t6gs.lsi2` (MAME 0.264: `ctk551.lsi2`) | 1 MB | `66fc34cd` | ano (SCI0) | **hraje** (host test), 100 hlasů s názvy |
| CTK-601 | 1997 | 30 MHz | `mx23c1610mc-12ca62.lsi3` (`ctk601.lsi3`) | 2 MB | `23ae6ab1` | ano | **hraje**, 128 hlasů GM s názvy (MAME: imperfect sound, chybí DSP) |
| CTK-630 | 1995 | 20 MHz | `mx23c1610mc-12ca20.lsi104` (`ctk630.lsi104`) | 2 MB | `69ebc7e5` | ano | implementováno, **neověřeno** (ROM není v sadě MAME 0.264; MAME: imperfect sound) |
| CTK-530 | 1995 | 20 MHz | `mx23c8100pc-12ca19.lsi102` (`ctk530.lsi102`) | 1 MB | `961bff85` | ano | **hraje**, přes MIDI 64 hlasů (bez názvů v ROM → `Tone NNN`); zašifrované adresy i data |
| AP-10 (Celviano) | 1995 | 24 MHz | `mx23c8100mc-12ca17.lsi303` (`ap10.lsi303`) | 1 MB | `39caa214` | ano | **hraje**, 5 hlasů (bez názvů → `Tone NNN`; MAME: imperfect sound) |

Vzorkovací kmitočet čipu je xtal / 208 (30 MHz → 144,2 kHz, 20 MHz → 96,2 kHz),
výstup se převzorkuje polyfázovým windowed-sinc (64 odboček, 128 fází, Kaiser 8),
stejně jako GZ-70SP.

### Průzkum dalších kandidátů (2026-12-15)

| Rodina | CPU / zvuk | MIDI | ROM (MAME) | Verdikt |
|---|---|---|---|---|
| Yamaha PSR-150 / PSR-110 / PSR-75 / DD-9 / PSR-180 / PSR-76 / PSS-12 / PSS-6 / PSR-190 / PSR-78 (`yamaha/ympsr150.cpp`) | GEW7 = jádro 6502 se zvukem na čipu, 8 MHz | **ne** | např. `xl561a00.ic4` 512 KB `ccb11ccf` (PSR-150) | → TODO: chybí port m6502 + GEW7, hrát by se muselo přes klávesovou matici a hlasy volit tlačítky panelu |
| Yamaha PSS-170 / PSR-11 | HD6301Y0 + YM2413 / YM3812 | **ne** | `xc194a0_31y0b61p.ic1` 16 KB `b7601a8f`, `yamaha6301y0a72.ic1` 16 KB `83937c8a` | → TODO: chybí jádro HD6301 (OPLL/OPL v ymfm jsou), vstup přes matici |
| Casio WK-1800 / WK-1600 | H8/3048 + GT155 | ano | `hd6433048sa89f.lsi9` 128 KB + 2 × 4 MB | → TODO: H8/300H je (z XG), chybí nový čip GT155 |
| Casio CT-8000 / FK-1 | i8049 + uPD931 + BBD | přes adaptér | `upd8049c-364.bin` 2 KB + `ct8000_2732.bin` 4 KB | → TODO: analogová část (BBD), malý přínos |

Jeden společný engine pro GT913 dává smysl (stejné jádro, stejné MIDI, liší se jen
mapa paměti a vstupy). Další rodiny (GEW7, HD6301) by měly vlastní jádro i jiné
ovládání (bez MIDI) – pokud se budou dělat, navrhuji je přidat jako další modely
téhož enginu jen tehdy, když dostanou MIDI vrstvu (vstřikování do matice);
jinak samostatný engine.

## Ovládání

- Knoby K1–K6: modulace (CC 1), pan (10), expression (11), sustain (64),
  dozvuk (91), chorus (93); K7–K8 nepoužité.
- Táhla F1–F8: hlasitost kanálů 1–8 (CC 7), F9: hlasitost (CC 7) na příchozím kanálu.
- Zda firmware jednotlivé CC přijímá, zatím ověřeno není (TODO).
- OLED: řádek 1 číslo a název hlasu, řádek 2 model a počet znějících hlasů čipu,
  vpravo úroveň výstupu. Informační displej je obecný (engine, preset, varianta,
  zátěž).

## Nastavení (`[homekeys]` v `mt32-pi.cfg`)

| Klíč | Výchozí | Význam |
|---|---|---|
| `gain` | 2.0 | zisk před limiterem |
| `channel` | 0 | 0 = všechny kanály beze změny, 1–16 = jen ten kanál (hraje jako kanál 1) |
| `model` | `auto` | model po startu: `auto`, `ctk551`, `ctk601`, `ctk630`, `ctk530`, `ap10` |
| `rom_path` | `homekeys` | složka s ROM na SD |

Bez ROM zůstává engine v menu s hláškou `No Home Keys ROM` a návodem
`ROMs -> homekeys/`. ROM nejsou šiřitelné: nikdy do commitu ani do `out\sdcard\`.

## Implementace

- `src/synth/homekeys/homekeyscore.cpp` – `CHomeKeysCore`: tabulka modelů,
  dekódování ROM (`init_ap10` pro AP-10 a CTK-630, `init_ctk530` pro CTK-530),
  stroj `CHomeKeysMachine` (odvozený z `gt913_device`: vstupy portů, ADC, DSP port
  na 0x380000, spínač režimu CTK-551 přes klávesnicový řadič, tlačítko napájení =
  NMI), náběh firmwaru (do povolení příjmu SCI, max. 10 s emulovaného času),
  převzorkování.
- `src/synth/homekeys/homekeysnames.cpp` – názvy hlasů CTK-551 a CTK-601 z tabulek
  LCD ve firmwaru (`tests/homekeys/extract_names.py`); CTK-530, CTK-630 a AP-10
  názvy v ROM nemají, ukazuje se `Tone NNN`. Počty hlasů přes MIDI zjistil host
  test (`HOMEKEYS_PROBE=1`).
- `src/synth/homekeyssynth.cpp` – obal `CHomeKeysSynth` (výběr modelu, načtení
  ROM, filtr kanálu, limiter, zátěž, OLED).
- Úpravy sdíleného `gt913_device` (`include/synth/gz70sp/gt913emu.h`): konfigurace
  `gt913_config` (ROM, RAM, SCI pro MIDI, takt), virtuální háčky pro porty / ADC /
  externí sběrnici, FIFO klávesnicového řadiče, vstup NMI. GZ-70SP se chová beze
  změny (regresní host test OK).

## Licence

- MAME `casio/ctk551.cpp` – BSD-3-Clause, Devin Acker.
- Jádro GT913 / H8 (převzato už pro GZ-70SP) – BSD-3-Clause, Olivier Galibert,
  Devin Acker.
- Vlastní kód ACRSynth – GPLv3+.

## Stav

- Host test s ROM (2026-12-15): **CTK-551, CTK-601, CTK-530 a AP-10 hrají z MIDI**
  – náběh firmwaru 127–489 ms emulovaného času, A4 439,65–440,10 Hz, 8 hlasů a
  ticho po doznění. Zátěž na PC 71–111 ms CPU na 1 s zvuku (GZ-70SP 112–121 ms),
  na Pi 3 odhad 40–100 % jádra – **neověřeno**.
- Host test bez ROM, `tests\infoscreen`, kontrola překladu aarch64 a Windows build
  prošly. CTK-630 neověřen (chybí ROM), Pi 3 neověřeno (kernel se nestavěl). Viz
  `TODO_HOMEKEYS.md` a `TESTS_HOMEKEYS.md`.
