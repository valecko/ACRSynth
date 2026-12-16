# Home Keys (engine 39) – levné domácí klávesy 1983–2000

Engine emuluje levné domácí klávesy Casio s čipem **GT913** (CPU H8/300 + 24hlasé
přehrávání vzorků DPCM na jednom čipu) s jejich vlastním firmwarem, port z MAME
(`casio/ctk551.cpp`, Devin Acker, BSD-3). Jádro GT913 je **společné s enginem
GZ-70SP** (`src/synth/gz70sp/gt913*.cpp`), Home Keys ho jen konfiguruje (velikost ROM
a RAM, SCI pro MIDI, takt, porty, klávesnicový řadič, NMI).

Od 2026-12-15 umí i tři levné klávesy **Yamaha bez MIDI** (porty z MAME, BSD-3):
**PSR-11** a **PSS-170** (CPU HD6301Y0 + FM čip YM3812 / YM2413 z ymfm, které už
v projektu je) a **PSR-150** (čip GEW7 = jádro W65C02 + 12hlasé PCM na jednom
čipu), k němu stejná rodina GEW7: **PSR-110, PSR-75, PSR-180, PSR-76, PSS-12,
PSS-6, PSR-190 a PSR-78**. MIDI u nich převádí engine na stisky emulované klávesové matice a tlačítek
panelu (viz „Yamaha: MIDI přes klávesovou matici“).

- **Varianta** (tlačítko 1) = model, pro který je na SD ROM.
- **Preset** = hlas (tone) na MIDI kanálu 1; program change přepíná hlas,
  čísla mimo rozsah se zabalí (modulo počet hlasů modelu).
- SysEx `F0 7D 03 27 F7` přepne na tento engine.
- Klávesy Casio přijímají MIDI na všech kanálech (multitimbrálně), MIDI jde jako
  u originálu do sériového vstupu GT913 a zpracuje ho firmware.

## Modely

| Model | Rok | Takt (xtal) | ROM (název jako v MAME) | Velikost | CRC32 | MIDI | Stav |
|---|---|---|---|---|---|---|---|
| CTK-551 | 2000 | 30 MHz | `msm538002e-t6gs.lsi2` (MAME 0.264: `ctk551.lsi2`) | 1 MB | `66fc34cd` | ano (SCI0) | **hraje** (host test), 100 hlasů s názvy |
| CTK-601 | 1997 | 30 MHz | `mx23c1610mc-12ca62.lsi3` (`ctk601.lsi3`) | 2 MB | `23ae6ab1` | ano | **hraje**, 128 hlasů GM s názvy (MAME: imperfect sound, chybí DSP) |
| CTK-630 | 1995 | 20 MHz | `mx23c1610mc-12ca20.lsi104` (`ctk630.lsi104`) | 2 MB | `69ebc7e5` | ano | **hraje**, 100 hlasů (bez názvů v ROM → `Tone NNN`; ROM z MAME 0.290; MAME: imperfect sound) |
| CTK-530 | 1995 | 20 MHz | `mx23c8100pc-12ca19.lsi102` (`ctk530.lsi102`) | 1 MB | `961bff85` | ano | **hraje**, přes MIDI 64 hlasů (bez názvů v ROM → `Tone NNN`); zašifrované adresy i data |
| AP-10 (Celviano) | 1995 | 24 MHz | `mx23c8100mc-12ca17.lsi303` (`ap10.lsi303`) | 1 MB | `39caa214` | ano | **hraje**, 5 hlasů (bez názvů → `Tone NNN`; MAME: imperfect sound) |
| Yamaha PSR-11 | 1986 | 3,58 MHz (HD6301Y0 + YM3812) | `yamaha6301y0a72.ic1` | 16 KB | `83937c8a` | ne (matice) | **hraje** (host test s ROM, A4 440,00 Hz, 8 hlasů, program change); 16 hlasů s názvy (tlačítka panelu), 49 kláves C2–C6 = MIDI 36–84 |
| Yamaha PSS-170 | 1986 | 4 MHz (HD6301Y0 + YM2413) | `xc194a0_31y0b61p.ic1` | 16 KB | `b7601a8f` | ne (matice) | **ROM chybí** (sada nestažena); se syntetickou ROM hraje; 100 hlasů 00–99 (dvě číslice), 49 kláves = MIDI 36–84 |
| Yamaha PSR-150 | 1992 | 8 MHz (GEW7: W65C02 + PCM) | `xl561a00.ic4` | 512 KB | `ccb11ccf` | ne (matice) | **hraje** (host test s ROM, A4 439,95 Hz, 8 not, číselník mění hlas); 100 hlasů 00–99 (bez názvů), 61 kláves = MIDI 36–96 |
| Yamaha PSR-110 | 1993 | 8 MHz (GEW7) | `xm041a00.ic2` | 512 KB | `b2db9672` | ne (matice) | **hraje** (A4 439,95 Hz, 8 not, číselník); 100 hlasů 00–99 (počet neověřen), 49 kláves = MIDI 36–84 |
| Yamaha PSR-75 | 1992 | 8 MHz (GEW7) | `xl437a00.ic4` | 256 KB | `75fba08f` | ne (matice) | **hraje** (A4 439,95 Hz, 8 not, číselník); 100 hlasů (počet neověřen), 49 kláves = MIDI 36–84; bity PF 6–7 = model PSR-75 |
| Yamaha PSR-180 | 1994 | 8 MHz (GEW7) | `xp687a00.ic6` | 512 KB | `df3a568d` | ne (matice) | **hraje** (A4 439,95 Hz, 8 not, Voice + číselník); 100 hlasů, 61 kláves = MIDI 36–96 |
| Yamaha PSR-76 | 1994 | 8 MHz (GEW7) | `xp686a00.ic6` | 512 KB | `0d5299fc` | ne (matice) | **hraje** (A4 439,95 Hz, 8 not, Voice + číselník); 100 hlasů, 49 kláves = MIDI 36–84, mono |
| Yamaha PSS-12 | 1994 | 8 MHz (GEW7) | `xp598a00.ic2` | 256 KB | `7e05f1cb` | ne (matice) | **hraje** (A4 439,95 Hz, 8 not, tlačítka hlasů); 6 hlasů = tlačítka Voice/Song 1–6 (variace a další stránka ne), 32 kláves = MIDI 53–84, mono |
| Yamaha PSS-6 | 1994 | 8 MHz (GEW7) | `xp733a00.ic2` | 128 KB | `5a7ad160` | ne (matice) | **hraje** (A4 439,95 Hz, 8 not, tlačítka hlasů); 6 hlasů jako PSS-12, 32 kláves = MIDI 53–84, mono |
| Yamaha PSR-190 | 1996 | 8 MHz (GEW7) | `xr814100.ic6` | 512 KB | `91743a1d` | ne (matice) | **hraje** (A4 439,90 Hz, 8 not, Voice + číselník); 100 hlasů, 61 kláves = MIDI 36–96 |
| Yamaha PSR-78 | 1996 | 8 MHz (GEW7) | `xr813100.ic6` | 512 KB | `cf1b959c` | ne (matice) | **hraje** (A4 439,90 Hz, 8 not, Voice + číselník); 100 hlasů, 49 kláves = MIDI 36–84, mono |

Vzorkovací kmitočet čipu je xtal / 208 (30 MHz → 144,2 kHz, 20 MHz → 96,2 kHz),
výstup se převzorkuje polyfázovým windowed-sinc (64 odboček, 128 fází, Kaiser 8),
stejně jako GZ-70SP. Yamaha: PSR-11 / PSS-170 běží na kmitočtu ymfm 49 716 Hz
(3,58 MHz / 72), modely GEW7 na 8 MHz / 72 = 111 111 Hz a mají navíc horní propust
16 Hz (střídavá vazba výstupu jako v MAME, firmware v klidu drží stejnosměrný
posun).

### Průzkum dalších kandidátů (2026-12-15)

| Rodina | CPU / zvuk | MIDI | ROM (MAME) | Verdikt |
|---|---|---|---|---|
| Yamaha PSR-150 / PSR-110 / PSR-75 / DD-9 / PSR-180 / PSR-76 / PSS-12 / PSS-6 / PSR-190 / PSR-78 (`yamaha/ympsr150.cpp`) | GEW7 = jádro 6502 se zvukem na čipu, 8 MHz | **ne** | např. `xl561a00.ic4` 512 KB `ccb11ccf` (PSR-150) | **PSR-150 přidán 2026-12-15**, k němu PSR-110, PSR-75, PSR-180, PSR-76, PSS-12, PSS-6, PSR-190, PSR-78 (zapojení z tabulek MAME); DD-9 (bicí automat, pady mimo matici) a PSS-11 / 21 / 31 (ROM PSR-75) → TODO |
| Yamaha PSS-170 / PSR-11 | HD6301Y0 + YM2413 / YM3812 | **ne** | `xc194a0_31y0b61p.ic1` 16 KB `b7601a8f`, `yamaha6301y0a72.ic1` 16 KB `83937c8a` | **přidány 2026-12-15** (jádro HD6301 z MAME, FM z ymfm) |
| Casio WK-1800 / WK-1600 | H8/3048 + GT155 | ano | `hd6433048sa89f.lsi9` 128 KB + 2 × 4 MB | → TODO: H8/300H je (z XG), chybí nový čip GT155 |
| Casio CT-8000 / FK-1 | i8049 + uPD931 + BBD | přes adaptér | `upd8049c-364.bin` 2 KB + `ct8000_2732.bin` 4 KB | → TODO: analogová část (BBD), malý přínos |

Jeden společný engine pro GT913 dává smysl (stejné jádro, stejné MIDI, liší se jen
mapa paměti a vstupy). Rodiny GEW7 a HD6301 mají vlastní jádro, ale s MIDI vrstvou
(vstřikování do matice) jdou do téhož enginu: engine drží jeden „stroj“
(`CHomeKeysMachine`) a převzorkování, obal a menu zůstávají společné.

## Yamaha: MIDI přes klávesovou matici

Klávesy Yamaha PSR-11, PSS-170 a rodina GEW7 (PSR-150 a další) nemají MIDI. Engine
(`CKeyMatrixMachine`) proto:

- **Note on / off** převádí na stisk / uvolnění klávesy v emulované matici;
  firmware ji čte sám jako na originálu. Nejnižší klávesa = MIDI 36 (C2 podle
  MAME); noty mimo rozsah se přenesou o celé oktávy dovnitř.
- **Bez dynamiky:** klávesy originálu nejsou citlivé na úhoz, velocity se
  ignoruje (každá nota zní stejně hlasitě).
- **Jeden zvuk na všech kanálech:** klávesa hraje jedním hlasem, MIDI kanál se
  nerozlišuje (kromě filtru `channel`).
- **Polyfonie** je taková, jakou dovolí firmware (PSR-11 a PSS-170 podle FM čipu,
  GEW7 nejvýš 12 hlasů, část si bere firmware); přebývající stisknuté klávesy nezní. Stisk i
  uvolnění trvá nejméně 12 ms, aby je firmware při čtení matice zachytil;
  opakovaná nota = uvolnění a nový stisk.
- **Program change** = stisk tlačítek panelu: PSR-11 jedno ze 16 tlačítek
  hlasů, PSS-170, PSR-150, PSR-110 a PSR-75 dvě číslice 00–99, PSR-180, PSR-76,
  PSR-190 a PSR-78 tlačítko Voice a dvě číslice, PSS-12 a PSS-6 jedno z tlačítek
  Voice/Song 1–6 (stisk 60 ms). Vyšší číslo se bere modulo počet hlasů.
- CC, pitch bend a SysEx se zahazují (knoby a táhla na Yamaha nefungují kromě
  zisku enginu). Rytmy a doprovod zatím ne.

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
| `model` | `auto` | model po startu: `auto`, `ctk551`, `ctk601`, `ctk630`, `ctk530`, `ap10`, `psr11`, `pss170`, `psr150`, `psr110`, `psr75`, `psr180`, `psr76`, `pss12`, `pss6`, `psr190`, `psr78` |
| `rom_path` | `homekeys` | složka s ROM na SD |

Bez ROM zůstává engine v menu s hláškou `No Home Keys ROM` a návodem
`ROMs -> homekeys/`. ROM nejsou šiřitelné: nikdy do commitu ani do `out\sdcard\`.

## Implementace

- `src/synth/homekeys/homekeyscore.cpp` – `CHomeKeysCore`: tabulka modelů, výběr
  stroje podle modelu, převzorkování. Rozhraní stroje je
  `include/synth/homekeys/homekeysmachine.h` (`CHomeKeysMachine`, MIDI vrstva bez
  MIDI `CKeyMatrixMachine` v `homekeysmatrix.cpp`).
- `src/synth/homekeys/homekeysgt913.cpp` – stroj Casio (odvozený z `gt913_device`:
  dekódování ROM `init_ap10` / `init_ctk530`, vstupy portů, ADC, DSP port na
  0x380000, spínač režimu CTK-551, tlačítko napájení = NMI, náběh firmwaru do
  povolení příjmu SCI, max. 10 s emulovaného času).
- `src/synth/homekeys/hd6301emu.cpp` + `6800ops.hxx` – jádro HD6301Y0 (MAME
  `m6800` / `m6801` / `hd6301x`): instrukce, porty 1–7, časovač, SCI bez použití.
  `homekeyshd6301.cpp` – stroje PSR-11 (YM3812 na 0x1ffe/f, matice přes port 2) a
  PSS-170 (YM2413 přes porty 3 a 7, matice přes porty 4–6), FM z ymfm.
- `src/synth/homekeys/gew7emu.cpp` + `w65c02ops.hxx` – GEW7: jádro W65C02 (MAME
  `m6502` / `w65c02`, instrukce generuje `tests/homekeys/gen_w65c02.py`),
  časovače, banky, porty, PCM (`gew.cpp` + `sound/gew7.cpp`).
  `homekeysgew7.cpp` – obecný stroj GEW7 pro 9 modelů: napodobuje porty MAME
  (ioport: pole aktivní v 0 invertovaná, `port_pullup_w`, vynucené bity PF).
  Zapojení portů, matice a tlačítek každého modelu je v tabulkách
  `include/synth/homekeys/gew7models.hxx`, které generuje
  `tests/homekeys/gen_gew7_models.py` z bloků `INPUT_PORTS` v `ympsr150.cpp`
  (zapojení callbacků portů a výstupní kanál jsou v generátoru ručně, v MAME jde
  o kód). Ioport dostává celý latch portu bez masky DDR (s maskou firmware
  PSR-180 / PSR-76 viděl falešné stisky).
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
- MAME `yamaha/ympsr150.cpp`, `cpu/m6502/gew7.cpp`, `sound/gew7.cpp` –
  BSD-3-Clause, Devin Acker; `sound/gew.cpp` (Miguel Angel Horna);
  `cpu/m6502/m6502.cpp`, `w65c02.cpp` (Olivier Galibert); `yamaha/ympsr11.cpp`,
  `ympss170.cpp` (Carl); `cpu/m6800/` (Aaron Giles) – vše BSD-3-Clause.
- ymfm (YM3812, YM2413) – BSD-3-Clause, Aaron Giles (už v projektu).
- Jádro GT913 / H8 (převzato už pro GZ-70SP) – BSD-3-Clause, Olivier Galibert,
  Devin Acker.
- Vlastní kód ACRSynth – GPLv3+.

## Stav

- Host test s ROM (2026-12-15): **všech 5 modelů hraje z MIDI** (CTK-551,
  CTK-601, CTK-630, CTK-530, AP-10) – náběh firmwaru 127–489 ms emulovaného času,
  A4 439,65–440,10 Hz, 8 hlasů a ticho po doznění. Zátěž na PC 71–111 ms CPU na
  1 s zvuku (GZ-70SP 112–121 ms),
  na Pi 3 odhad 40–100 % jádra – **neověřeno**.
- Yamaha s ROM (2026-12-15): **PSR-11 a všech 9 modelů GEW7 hraje s vlastním
  firmwarem** (PSR-150, PSR-110, PSR-75, PSR-180, PSR-76, PSS-12, PSS-6,
  PSR-190, PSR-78) – A4 439,90–440,00 Hz (zapojení matice a nota 36 = C2 sedí),
  program change přes tlačítka / číselník mění hlas, 8 not zní, po uvolnění
  ticho. Zátěž na PC PSR-11 27–30 ms, GEW7 64–89 ms CPU na 1 s zvuku. Novější
  modely (PSR-180 a výš) mají špičky až 1,0 – čip GEW7 sám ořezává na 16 bitů
  (stejně jako MAME). PSS-170 bez ROM (sada se nestahovala); DD-9 vynechán (viz
  TODO).
- Yamaha bez ROM: syntetické ROM (`tests/homekeys/yamaha_synth_test.cpp`) ověřily
  jádra, porty, matici, FM / PCM i časovač GEW7: všechny tři modely zní po stisku
  C6 a utichnou po uvolnění. Zátěž na PC se syntetickou ROM: PSR-11 / PSS-170
  ~40 ms, PSR-150 ~58 ms CPU na 1 s zvuku (s firmwarem bude vyšší).
- Host test bez ROM, `tests\infoscreen`, kontrola překladu aarch64 a Windows build
  prošly. Pi 3 neověřeno (kernel se nestavěl). Viz
  `TODO_HOMEKEYS.md` a `TESTS_HOMEKEYS.md`.
