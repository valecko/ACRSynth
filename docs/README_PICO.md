# Pico – nástroje PicoVintageSynthCollection (D-50, M1, Solina, Prophet VS, JV-880, Juno-60, reface DX, reface CP, OB-X, reface YC, Mellotron, RD, Minimoog)

Engine **51** (`TSynth::Pico`, `default_synth = pico`, SysEx `F0 7D 03 33 F7`).
Jeden engine s nástroji kolekce
[PicoVintageSynthCollection](https://github.com/Michi71/PicoVintageSynthCollection)
(Michael Fischer / Michi71, GPL-3.0-or-later): **Roland D-50** (PicoFaceD5),
**Korg M1** (PicoFaceM1), **ARP / Eminent Solina String Ensemble** (PicoFaceSM)
a od 2026-12-22 **Sequential Prophet VS** (PicoFaceVS) a **Roland JV-880**
(PicoFaceJV, lehčí alternativa k emulaci v enginu JV-880) a od 2026-12-23
**Roland Juno-60** (PicoFaceJ6), **Yamaha reface DX** (PicoFaceDX), **Yamaha reface CP** (PicoFaceCP), **Oberheim OB-X**
(PicoFaceOB, port OB-Xf), **Yamaha reface YC** (PicoFaceYC), **Mellotron M400S** (PicoFaceMT, pásky
ze stejných sad WAV jako engine Tape) **Roland MKS-20 / MK-80** (PicoFaceRD, ROM ze složky enginu MKS-20) a **Moog Minimoog
Model D** (PicoFaceMD); přidány postupem z oddílu „Přidání nástroje“.

Do 2026-12-21 to byly samostatné enginy D-50 (51), M1 (56) a Solina (57).
Rozhodnutí uživatele 2026-12-21: jeden engine, souvislé přečíslování – Pico
zabírá 51, TR-707 52, RZ-1 53, MKS-20 54, MIDIverb 55 zůstaly, 56 a 57 zmizely
(`LastSynth = MIDIverb`). SysEx `38` a `39` už nic nevyberou.

## Návrh

- **`CPicoSynth : CSynthBase`** (`src/synth/picosynth.cpp`) drží vždy jen
  **jeden nástroj** – vybraný. Nástroje jsou velké (D-50 dekóduje PCM ROM do
  512 kB, M1 má 4,3 MB `m1rom.bin`) a na Pi 3 by spolu zbytečně zabíraly RAM
  i čas startu. Přepnutí na jiný nástroj nejdřív starý **uvolní**, pak nový
  vytvoří a inicializuje (načte ROM ze SD karty); mezitím engine hraje ticho.
- Nástroj je obyčejná třída `CSynthBase` – dosavadní `CD50Synth`, `CM1Synth`
  a `CSolinaSynth` zůstaly beze změny (jen klíče cfg). Pico jim předává MIDI,
  SysEx, Render, hlasitost, displej, varianty a presety.
- Ukazatel na nástroj mění jen `SelectInstrument()` (vlákno tlačítek / hlavní
  jádro) pod `m_Lock`; zvuk (Render), UI (Get…, UpdateLCD) a MIDI ho čtou jen
  pod `m_Lock`. Varianta a preset téhož nástroje se mění bez zámku Pico (načtení
  banky M1 nezdrží zvuk víc než dřív).

### Varianty a presety

- **Varianta = nástroj** v pořadí tabulky (D-50, M1, Solina, Prophet VS, JV-880, Juno-60, reface DX, reface CP, OB-X, reface YC, Mellotron, RD, Minimoog). **Vybraný
  nástroj je rozvinutý** do svých dosavadních variant: při hrající Solině jsou
  varianty „D-50“, „M1“, „Solina“, „Solina String Machine“, „Solina Phaser“,
  „Solina Mono 1974“, „Prophet VS“; po výběru M1 „D-50“, „M1 Factory“,
  „M1 <banka .syx>“…, „Solina“, „Prophet VS“; po výběru VS „Prophet VS ACRSynth“
  a „Prophet VS <soubor .syx>“…; po výběru JV-880 „JV-880 Preset A“, „JV-880 Preset B“,
  „JV-880 Internal“; Juno-60, reface CP, reface YC, Mellotron, RD a Minimoog nemají podvarianty (reface DX: banky „reface DX Factory“ a „reface DX <soubor .syx>“) (jediná varianta „Juno-60“ / „reface CP“ / „reface YC“ / „Mellotron“ / „RD“ / „Minimoog“); po výběru OB-X
  „OB-X Atmospheres“ … „OB-X Winds“ (18 kategorií továrních patchů OB-Xf). Název je „<nástroj> <varianta nástroje>“, bez zdvojení („Solina
  Phaser“, ne „Solina Solina Phaser“).
- **Proč takto:** nástroje × jejich varianty jako pevný seznam by vyžadoval
  znát banky D-50 a M1 bez inicializace (čtení SD karty a ROM všech nástrojů při
  startu). Samotné nástroje bez variant by zase ztratily výběr bank D-50 / M1
  a charakteru Soliny z panelu. Rozvinutí jen vybraného nástroje zachová vše,
  co nástroje uměly, a nevyžaduje nic načítat dopředu. Počet variant se po
  přepnutí nástroje změní (panel ho čte pokaždé znovu).
- **Preset = program vybraného nástroje** (patch D-50 1–64, program / kombinace
  M1 P00–P99 / C00–C99, registrace Soliny 1–10, program VS „NN NAME“, patch
  JV-880 „A11 A.Piano 1“, patch Juno-60 „11 Strings 1“, typ piana nebo kombinace efektů
  reface CP „Rd I“ / „Wurli Trem“, patch OB-X „Brass Stabs“, registrace reface YC „H Jazz 888“, pásek Mellotronu na stopě A „MKII Flute“).
- Návrat k dříve hranému nástroji obnoví jeho **poslední variantu a preset**
  (jen do dalšího startu).
- **Nedostupný nástroj** (chybí ROM) zůstává ve variantách: po výběru hraje
  ticho, varianta je „D-50 N/A“ / „M1 N/A“ a jediný preset ukáže, co nahrát
  a kam („PCM ROMs -> d50/“, „m1rom.bin -> m1/“) – OLED tak řekne totéž, co
  `CPanel::NeedFor` u nedostupného enginu. Při dalším výběru se nástroj zkusí
  znovu. Důvod (init error nástroje, např. „Missing D-50 PCM ROMs“) je v logu.
- **Start:** nástroj z `[pico] instrument` (výchozí `solina`). Když se
  nepovede, hraje první nástroj bez dat na SD kartě (Solina), potom ostatní.
  Engine Pico tak hraje vždy; selže jen, když nejde žádný nástroj (Solina nad
  48 kHz a bez ROM D-50 / M1) – pak `CPanel::NeedFor(Pico)` = „ROMs -> d50/ or m1/“.

### Knoby a táhla

Profil knobů K1–K8 a táhel F1–F9 je **podle nástroje**:
`CSynthBase::GetControllerProfile()` (Pico vrací `TPicoInstrument`), host ho
předá `CControllerMap::Translate(engine, zpráva, profil)`. Profily nástrojů
jsou v `controllermap.cpp` v poli `PicoProfiles` (static_assert na
`PicoInstrumentCount`), hlavní tabulka má dál jeden profil na `TSynth`
(static_assert na `LastSynth + 1`); profil enginu Pico (obecné CC syntezátoru)
platí jen pro nástroj bez vlastního řádku. Přiřazení je v `README_ACRSynth.md`,
tabulka „Knoby a táhla MIDI klávesnice“ (řádky Pico: D-50 / M1 / Solina / Prophet VS / JV-880 / Juno-60 / reface DX / reface CP / OB-X / reface YC / Mellotron / RD / Minimoog).

## Rozhraní nástroje

Nástroj = třída odvozená z `CSynthBase` (vlastní `Initialize()`, MIDI, Render,
varianty, presety, `m_pInitError`) + řádek v tabulce:

```cpp
// include/synth/picosynth.h
struct TPicoInstrumentInfo
{
	const char* pName; // název na OLED a v názvu varianty ("D-50")
	const char* pKey;  // hodnota [pico] instrument a default_synth ("d50")
	const char* pNeed; // co nahrát a kam, max. 21 znaků; nullptr = bez dat
	CSynthBase* (*pCreate)(unsigned nSampleRate);
};

// src/synth/picoinstruments.cpp – pořadí = TPicoInstrument
const TPicoInstrumentInfo PicoInstruments[PicoInstrumentCount] = {
	{"D-50", "d50", "PCM ROMs -> d50/", Create<CD50Synth>},
	{"M1", "m1", "m1rom.bin -> m1/", Create<CM1Synth>},
	{"Solina", "solina", nullptr, Create<CSolinaSynth>},
	{"Prophet VS", "prophetvs", nullptr, Create<CProphetVSSynth>},
	{"JV-880", "jv880", "JV-880 ROMs -> jv880/", Create<CJVPicoSynth>},
	{"Juno-60", "juno60", nullptr, Create<CJuno60Synth>},
	{"reface DX", "refacedx", nullptr, Create<CRefaceDXSynth>},
};
```

Pravidla pro nástroj:
- `Initialize()` čte svá nastavení z `CConfig` (klíče `[pico] <prefix>_…`),
  při chybě nastaví `m_pInitError` (max. 21 znaků) a vrátí false; Pico nástroj
  smaže a ukáže `pNeed`.
- Uvolní vše v destruktoru (Pico ho volá při každém přepnutí).
- `SetUserInterface()` dostane od Pico až před `ReportStatus()`.
- Nástroj nesmí počítat s tím, že běží od startu (inicializuje se až při
  výběru, i několikrát za běh).

### Přidání nástroje

Takto byl 2026-12-22 přidán Prophet VS (`prophetvs` = klíč nástroje):


1. Třída `CProphetVSSynth : CSynthBase` ve vlastních souborech
   (`src/synth/prophetvssynth.cpp`, jádro v `src/synth/prophetvs/`) – bez
   vlastního `TSynth`.
2. `include/synth/picoinstrument.h`: `ProphetVS` na konec `TPicoInstrument`
   (před `Count`).
3. `src/synth/picoinstruments.cpp`: řádek
   `{"Prophet VS", "prophetvs", "<co> -> prophetvs/", Create<CProphetVSSynth>}`
   (bez dat na SD: `nullptr`).
4. `src/controllermap.cpp`: profil v `PicoProfiles` s
   `static_cast<int>(TPicoInstrument::ProphetVS)`; `tests/infoscreen/controllermap_test.cpp`:
   název do `PicoInstrumentNames`; řádek „Pico: Prophet VS“ v tabulce knobů
   `README_ACRSynth.md`.
5. `include/config.def`, sekce `[pico]`: klíče `prophetvs_…` (gain, cesta),
   popis v `sdcard/mt32-pi.cfg`, `instrument` doplnit o `prophetvs`; složka
   na SD `sdcard/prophetvs/README.txt` (+ `.gitignore`, `win/build_win.sh`).
6. Objekty do `Kernel.mk` / `win/Makefile`, dokumentace sem (oddíl Prophet VS),
   `ACRSynth_changes.md`, `THIRD_PARTY.md`, web (`site/data/engines/pico.json`).

Static_asserty hlídají počet řádků tabulky nástrojů (pole má velikost
`PicoInstrumentCount`) a profilů knobů. `TSynth`, `default_synth`, panel ani
`mt32pi.cpp` / `win/hat.cpp` se nemění. Host test `tests/pico/pico_test.cpp`
má tabulku falešných nástrojů jen pro první tři; nový nástroj dostane test se
skutečnou třídou jako `tests/pico/pico_vs_test.cpp` (přepnutí, presety,
uvolnění paměti).

## Nastavení `[pico]`

| Klíč | Výchozí | Význam |
|---|---|---|
| `instrument` | `solina` | nástroj po startu: `solina`, `d50`, `m1`, `prophetvs`, `jv880`, `juno60`, `refacedx`, `refacecp`, `obx`, `refaceyc` |
| `d50_gain`, `d50_path`, `d50_channel`, `d50_voices` | 1,0 / `d50` / 0 / 16 | D-50 (dříve `[d50]`) |
| `m1_gain`, `m1_path`, `m1_voices` | 1,0 / `m1` / 16 | M1 (dříve `[m1]`) |
| `solina_gain`, `solina_channel`, `solina_variant`, `solina_preset` | 1,0 / 0 / 1 / 3 | Solina (dříve `[solina]`) |
| `prophetvs_gain`, `prophetvs_path` | 1,0 / `prophetvs` | Prophet VS (omni, banky `.syx` ve složce) |
| `jv880_gain`, `jv880_path`, `jv880_voices` | 1,0 / `jv880` / 28 | JV-880 (omni, ROM ze stejné složky jako engine JV-880) |
| `juno60_gain` | 1,0 | Juno-60 (omni, 6 hlasů, bez dat na SD) |
| `refacedx_gain`, `refacedx_path` | 1,0 / `refacedx` | reface DX (omni, hlasy `.syx` ve složce) |
| `refacecp_gain`, `refacecp_path`, `refacecp_voices` | 1,0 / `refacecp` / 64 | reface CP (omni, sady vzorků Rd II–CP ve složce, bez nich jen Rd I) |
| `obx_gain` | 1,0 | OB-X (omni, 8 hlasů, bez dat na SD) |
| `refaceyc_gain` | 1,0 | reface YC (omni, 16 hlasů, bez dat na SD) |
| `mellotron_gain`, `mellotron_path` | 1,0 / `tape` | Mellotron (omni, 16 hlasů, pásky = sady WAV enginu Tape ve stejné složce) |
| `rd_gain`, `rd_path` | 1,0 / `mks20` | RD (omni, 16 / 10 hlasů, ROM MKS-20 / MK-80 enginu MKS-20 ve stejné složce) |
| `minimoog_gain` | 1,0 | Minimoog (omni, mono, bez dat na SD) |

Staré sekce `[d50]`, `[m1]`, `[solina]` se **nečtou** (jednodušší než záložní
čtení; uživatel je neměl v `config\mt32-pi.cfg` změněné). `default_synth = d50 |
m1 | solina` funguje dál: vybere Pico s tím nástrojem (`[pico] instrument`
uvedený v souboru později má přednost). Data na SD kartě zůstala kvůli
zpětné kompatibilitě, kde byla: `d50/` (PCM ROM, banky `.syx`), `m1/`
(`m1rom.bin`, banky `.syx`), `prophetvs/` (volitelné banky `.syx` VS), `jv880/`
(ROM JV-880, sdílené s enginem JV-880), `refacecp/` (sady vzorků reface CP, ze
snapshotu kolekce je tam dá `tools/install_banks.py`), `tape/` (pásky Mellotronu, tytéž sady
jako engine Tape, `tools/install_banks.py`), `mks20/` (ROM MKS-20 / MK-80 pro RD, sdílené s enginem MKS-20); Solina, Juno-60, OB-X, reface YC a Minimoog žádná nepotřebují.

## Soubory

- `include/synth/picoinstrument.h` – výčet `TPicoInstrument` (lehký, pro
  `controllermap.cpp`).
- `include/synth/picosynth.h`, `src/synth/picosynth.cpp` – `CPicoSynth` (bez
  závislosti na nástrojích a `CConfig`, host test).
- `src/synth/picoinstruments.cpp` – tabulka nástrojů a konstruktor s `[pico]
  instrument`.
- Nástroje: `src/synth/d50synth.cpp` + `src/synth/d50/`, `src/synth/m1synth.cpp`
  + `src/synth/m1/`, `src/synth/solinasynth.cpp` + `src/synth/solina/`,
  `src/synth/prophetvssynth.cpp` + `src/synth/prophetvs/`,
  `src/synth/jvpicosynth.cpp` + `src/synth/jvpico/`, `src/synth/juno60synth.cpp`
  + `src/synth/juno60/picofacej6/` (engine), `src/synth/refacedxsynth.cpp` + `src/synth/refacedx/`,
  `src/synth/refacecpsynth.cpp`
  + `src/synth/refacecp/picofacecp/` (engine a efekty), `src/synth/obxpicosynth.cpp`
  + `src/synth/obx/picofaceob/` (engine), `src/synth/refaceycsynth.cpp`
  + `src/synth/refaceyc/picofaceyc/` (engine, header-only), `src/synth/mellotronsynth.cpp`
  + `src/synth/mellotron/picofacemt/` (engine, cvaknutí klávesy; pásky ze SD),
  `src/synth/rdpicosynth.cpp` + `src/synth/rdpicodata.cpp` (převod ROM) + `src/synth/rd/picofacerd/`
  (engine a efekty), referenční skripty převodu `tools/rd_extract/`, `src/synth/minimoogsynth.cpp`
  + `src/synth/minimoog/picofacemd/` (engine).
- Testy: `tests/pico/` (Pico, i se skutečným Prophet VS, JV-880, Juno-60, reface DX, reface CP, OB-X, reface YC, Mellotron, RD a Minimoog), `tests/d50/`, `tests/refacedx/`, `tests/m1/`,
  `tests/solina/`, `tests/prophetvs/`, `tests/jvpico/` (jádra nástrojů), deník `docs/TESTS_PICO.md`.

## Stav (2026-12-23)

2026-12-23 přidán Minimoog (PicoFaceMD): host test `tests/pico/pico_minimoog_test.cpp`
(Pico, 25 presetů, ladění přes převzorkování, sledování kláves, mono s prioritou nejnižší
noty, bend, sustain, CC, úrovně, WAV, zátěž), aarch64 + newlib, `controllermap_test`.
**Neověřeno:** poslech (proti Bristolu), Windows a Pi build, zátěž na Pi 3.

2026-12-23 přidán RD (PicoFaceRD): host test `tests/pico/pico_rd_test.cpp` (bez ROM
nedostupný nástroj; se syntetickou sadou z `tests/pico/make_rd_fake_roms.py` převod
v C++ shodný bajt po bajtu se skripty `tools/rd_extract`, presety, jen MK-80, kmitočty
a limit hlasů, MIDI, pedál, chorus, WAV, zátěž), aarch64 + newlib, `controllermap_test`.
**Neověřeno:** se skutečnými ROM (zvuk, úrovně), Windows a Pi build, zátěž na Pi 3.

2026-12-23 přidán Mellotron: host test `tests/pico/pico_mellotron_test.cpp` (skutečný
`CMellotronSynth` v Pico bez pásek i se sadami z `tests/tape/make_ccby_sets.py`:
načtení, shoda s bankou PicoFaceMT, ladění, volič stop, CC, hlasy, sustain, úrovně,
WAV, zátěž), aarch64, `controllermap_test` s profilem Mellotronu.
**Neověřeno:** Windows a Pi build, poslech (proti enginu Tape), doba načtení 7,8 MB
pásek ze SD a zátěž na Pi 3.

2026-12-23 přidán reface YC: host test `tests/pico/pico_refaceyc_test.cpp` (skutečný
`CRefaceYCSynth` v Pico: přepnutí, registrace, uvolnění paměti; nástroj přímo:
ladění po převzorkování 44,1 → 48 kHz, pitch bend, kvantování CC jako reface YC,
stopy a vlna mění spektrum, rotary dává stereo, 16 hlasů, sustain, expression,
program change, úrovně registrací, WAV, zátěž 16/32/64 hlasů), aarch64,
`controllermap_test` s profilem reface YC.
**Neověřeno:** Windows a Pi build, poslech (proti Hammondu a Combu), zátěž na Pi 3.

2026-12-23 přidán OB-X: host test `tests/pico/pico_obx_test.cpp` (skutečný
`CObxPicoSynth` v Pico: přepnutí, 18 kategorií = varianty, 351 patchů, uvolnění
paměti; nástroj přímo: ladění, pitch bend, 8 hlasů, sustain, knoby, banka + program,
úrovně všech patchů, WAV, zátěž 6/8/12/16 hlasů), aarch64 (C++17, newlib),
`controllermap_test` s profilem OB-X.
**Neověřeno:** Windows a Pi build, poslech (proti enginu OB-Xd), zátěž na Pi 3.

2026-12-23 přidán reface CP: host test `tests/pico/pico_refacecp_test.cpp` bez sad
na kartě (jen Rd I) i se sadami z archivu (skutečný `CRefaceCPSynth` v Pico:
přepnutí, 16 presetů, uvolnění paměti; nástroj přímo: typy piana, ladění,
64 hlasů, velocity, sustain, všechny efekty, úrovně, WAV, zátěž), aarch64
(C++17, newlib), `controllermap_test` s profilem reface CP.
**Neověřeno:** Windows a Pi build, poslech (proti enginu ePiano), zátěž na Pi 3.

2026-12-23 přidán Juno-60: host test `tests/pico/pico_juno_test.cpp` (skutečný
`CJuno60Synth` v Pico: přepnutí, 56 presetů, uvolnění paměti; nástroj přímo:
ladění, 6 hlasů, knoby, chorus, úrovně všech patchů, WAV, zátěž), aarch64
(C++17, matematika newlib), `controllermap_test` s profilem Juno-60.
**Neověřeno:** Windows a Pi build, poslech (proti Bristolu a AMY), zátěž na Pi 3.

2026-12-22 přidán JV-880: host test `tests/pico/pico_jv_test.cpp` (skutečný
`CJVPicoSynth` v Pico: bez ROM „JV-880 N/A“ a nic v paměti; s ROM přepnutí na
JV-880 a zpět, 3 banky × 64 patchů s názvy, nota, profil knobů, návrat banky
a presetu, halda zpět na výchozí hodnotu), `tests/jvpico` (WAV, knoby, sustain,
program change, úrovně 192 patchů, zátěž), aarch64 (obal, jádro, engine; matematika
newlib), `controllermap_test` s profilem JV-880. **Neověřeno:** Windows a Pi build,
poslech proti enginu JV-880, zátěž na Pi 3.

2026-12-22 přidán Prophet VS: host test `tests/pico/pico_vs_test.cpp` (skutečný
`CProphetVSSynth` v Pico: přepnutí na VS a zpět, 16 presetů, nota, profil knobů,
návrat presetu, halda po opuštění VS i po zrušení enginu zpět na výchozí
hodnotu), `tests/prophetvs` OK, aarch64 (`prophetvssynth.cpp`, jádro, engine),
`controllermap_test` s profilem VS. **Neověřeno:** Windows a Pi build, poslech,
banky `.syx` ze SD karty.

Stav 2026-12-21:

Ověřeno host testem `tests/pico` (falešné nástroje: start bez ROM → Solina,
nejvýš jeden nástroj v paměti, rozvinuté varianty, N/A a text „co nahrát“,
návrat varianty a presetu, nový pokus po doplnění dat), host testy jader
D-50 / M1 / Solina beze změny OK, `controllermap_test` s profily nástrojů,
kontrola překladu pro aarch64 (Pico, nástroje, panel, config, controllermap,
`mt32pi.cpp`). **Neověřeno:** Windows build a exe (přepínání nástrojů tlačítky,
OLED), Pi 3 (doba přepnutí na D-50 / M1 = načtení ROM ze SD, paměť po
opakovaném přepínání), skutečné ROM D-50 a M1.

## D-50 – Roland D-50 (LA syntéza, PicoFaceD5)

Nástroj **D-50** enginu Pico (dříve engine 51 `d50`). Roland D-50 (1987) z MIDI:
lineární aritmetická syntéza – každý hlas má 4 parciály (2 horního a 2 dolního
tónu), parciál je buď **syntetický** (pila / obdélník s PWM, filtr TVF
s rezonancí, obálky TVA/TVF/TVP, LFO), nebo **PCM** (útok nebo smyčka ze
vzorků D-50). Parciály tónu se kombinují v jedné ze 7 **struktur** (S+S,
S*S, P+S, P*S, S*P, P+P, P*P; `*` = kruhový modulátor), za tím je EQ, chorus
(8 typů) a reverb (32 typů D-50).

### Základ

- **PicoFaceD5** z [PicoVintageSynthCollection](https://github.com/Michi71/PicoVintageSynthCollection)
  (Michael Fischer, GPL-3.0-or-later), commit `523cf0d` (2026-12-07). Originál
  ZIP je v `archive\src\picovintage\` (s README).
- Převzato **beze změny** do `src/synth/d50/picofaced5/`: hlavičky DSP jádra
  `d5_engine/*.h` (C++17, float, bez Pico SDK), `d5_presets.h` (8 vlastních
  presetů autora) a `d5_sample_table.json` (začátky, délky a smyčky 100 vzorků
  PCM – autor je změřil ze zvuku, **neobsahuje data ROM**).
- `d5_pcm_table.h` je vygenerovaná z JSON nástrojem `tests/d50/make_pcm_table.py`.
- Vlastní kód místo `D5_Bridge.cpp` / `D5_Midi.cpp` (ty závisí na Pico SDK):
  `CD50Core` (`src/synth/d50/d50core.cpp`, bez Circle, host test) a obal
  `CD50Synth` (`src/synth/d50synth.cpp`).

### Potřebuje

PCM ROM vlastního D-50 ve složce `d50/` na SD kartě (`[pico] d50_path`), soubory se
poznají podle obsahu (CRC32), název je libovolný:

| Čip | Velikost | CRC32 |
|---|---|---|
| IC30 PCM A | 256 kB | `1461C0FB` |
| IC29 PCM B | 256 kB | `E50599BF` |
| nebo obě za sebou (pozdější desky) | 512 kB | `E2AED2D9` |

Zdvojené výpisy (stejná data dvakrát, např. čtené jako 27C040) se složí.
**Programová EPROM není potřeba** (PicoFaceD5 z ní bere jen názvy vzorků,
ACRSynth je má z tabulky). Bez ROM zůstane D-50 ve variantách Pico jako
„D-50 N/A“ s presetem „PCM ROMs -> d50/“ (v logu „Missing D-50 PCM ROMs“). ROM nejsou šiřitelné –
nikdy do gitu, `sdcard\` ani `out\sdcard\`. Ve Windows patří do `out\win\d50\`.

Dekódování ROM (podle `d5_rom_convert.py`): slova 16 bitů big-endian,
přeházené bity (`reorder_bits`), znaménko + 15bitová logaritmická velikost
`2^((mag − 32767) / 2048)` → 16bitové vzorky, čip A pak B, 262 144 slov
(512 kB v RAM). Dekóduje se při startu (na PC ~10 ms).

### Banky a presety

- **Varianta = banka patchů:** soubory `*.syx` ve složce `d50/` (bulk dump 64
  patchů, zprávy DT1 do paměti patchů od adresy 02-00-00, 448 B na patch),
  řazené podle názvu, nejvýš 32. Název banky = název souboru bez přípony.
  Kontroluje se kontrolní součet a rozsahy parametrů (jako
  `d5_syx_to_patches.py`); soubor s chybou se přeskočí (log).
- **Bez bank:** jedna varianta „Presets“ s 8 vestavěnými presety PicoFaceD5
  (Fantasia, Glass Voices, Soft Pad, Bell Ring, Steel Pluck, Breath Choir,
  Digital Bass, Sweep Lead) – vlastní zvuky autora, **ne tovární patche
  Rolandu**. Bez ROM by PCM parciály mlčely (Steel Pluck a Breath Choir jsou
  bez ROM tiché), proto engine bez ROM nestartuje.
- **Preset = patch 1–64** (u presetů 1–8), název z patche (18 znaků).
- MIDI: bank select (CC 0) vybere banku, program change patch.

### Hraní

- **Kanál:** `[pico] d50_channel` 0 = všechny (omni), 1–16. D-50 je monotimbrální.
- **Hlasy:** `[pico] d50_voices` (výchozí 16) not u struktury s jedním tónem
  (whole), jinak polovina na tón (jako D-50: 16 / 8). Při plném počtu se
  ukončí nejstarší držená nota.
- **Governor** (z `D5_Bridge`): nad 92 % zátěže bloku se v každém bloku ukončí
  nejdéle doznívající uvolněný hlas, nad 86 % jednou za 6 bloků. Držené
  klávesy se neruší. Počet ukončených hlasů je v logu se zátěží.
- Engine počítá na **32 kHz** (efekty PicoFaceD5 mají délky zpožďovacích linek
  pro 32 kHz, vzorky D-50 jsou 32 kHz) a výstup se převzorkuje (Hermite) na
  kmitočet výstupu. Za tím soft limiter a `[pico] d50_gain`.

**MIDI:** note on/off s velocity, pitch bend (RPN 0, výchozí ±2, max 12),
channel aftertouch, program change, bank select (CC 0), CC 1 modulace, 5 doba
portamenta, 7 hlasitost, 8 balance horní / dolní tón, 11 expression, 12 typ
reverbu (0–127 → 32 typů), 64 sustain, 65 portamento, 71 rezonance (64 =
patch), 74 cutoff (64 = patch), 76 rychlost chorusu, 91 reverb, 93 chorus,
100/101/6 RPN, 120, 121, 123, system reset (FF).

**SysEx D-50** (`F0 41 dev 14 12 aa bb cc data sum F7`, DT1, libovolné
device ID): zápis do dočasné oblasti (00-00-00, 448 B) změní hraný patch
(i název), zápis do paměti patchů (02-00-00 …) změní patch banky v RAM – do
dalšího startu, na SD se neukládá. Požadavky RQ1 se nepodporují (ACRSynth
nemá MIDI výstup).

### Knoby a táhla

| Knoby K1–K8 | Táhla F1–F9 |
|---|---|
| cutoff (CC 74), rezonance (CC 71), balance U/L (CC 8), chorus (CC 93), reverb (CC 91), typ reverbu (CC 12), portamento (CC 5), rychlost chorusu (CC 76) | hlasitost (CC 7), expression (CC 11), modulace (CC 1) |

### Displej

OLED: řádek 1 název patche, řádek 2 banka, struktura horního tónu a hlasy
(znějící / max), vpravo úroveň výstupu. Log: načtené ROM, banky, a co 10 s
hraní „Render load x % (max y %) with voices active, n voices shed“.

### Nastavení (`[pico]`, klíče `d50_…`)

`gain` (1,0), `path` (`d50`), `channel` (0 = omni), `voices` (1–16, 16).

### Co PicoFaceD5 neumí (proti D-50)

- Tovární patche Rolandu nejsou (nešiřitelné) – banky `.syx` dodá uživatel.
- Vzorky PCM jsou podle tabulky změřené ze zvuku (začátky / smyčky přibližné),
  ne podle tabulky z EPROM.
- Bez režimů Dual / Split / Separate klávesnice v reálném čase jen to, co
  umí patch (key mode z patche), bez joysticku (balance přes CC 8).
- Bez RQ1 (čtení dat), bez uložení editací na SD.
- Float DSP, ne bitově věrná emulace čipů LA32 (jako Munt u MT-32).

### Stav

Viz `TESTS_PICO.md` a `TODO_PICO.md`. Host test (bez ROM, s falešnou ROM
a syntetickými bankami) a kontrola překladu pro aarch64 prošly; Windows
build v podsession neproběhl (dělá ho hlavní session po sloučení).
**Neověřeno: Windows build a exe, Pi 3 (zátěž!), skutečná ROM D-50 a
skutečné banky**.

## M1 – Korg M1 (PicoFaceM1)

Nástroj **M1** enginu Pico (dříve engine 56 `m1`, SysEx `38`).
Uživatelský popis je v `README_ACRSynth.md`, kapitola „51 · Pico“, oddíl M1; tady je
technika, původ a stav.

### Původ

- **PicoVintageSynthCollection** (Michi71, https://github.com/Michi71/PicoVintageSynthCollection),
  commit `523cf0d3807b00a039381f55cfd3e8a229b8ca28` (7. 12. 2026), nástroj
  `instruments/PicoFaceM1`. Archiv (ZIP z GitHubu) je v hlavní složce
  `archive\src\picovintage\` (stejný snapshot jako engine D-50).
- **Licence:** engine (`m1_engine.*`, `m1_fx.*`) GPL-3.0-or-later (SPDX hlavičky
  v každém souboru, © 2026 Michi71), konvertor `tools/m1_extract/*.py` MIT.
  ACRSynth je GPL-3.0 → kompatibilní.
- **Co je převzato beze změn:**
  - `src/synth/m1/picofacem1/m1_engine/m1_engine.{h,cpp}`, `m1_fx.{h,cpp}` –
    hlasy, obálky, MG, VDF/VDA, alokace, programy a kombinace, 33 efektů.
    Žádná závislost na Pico SDK, `core/` ani `lib/` kolekce (jen `<math.h>`,
    `<string.h>`, `<new>`); překládá se jako C++14.
  - `tools/m1_extract/m1_rom.py`, `m1_fx_tables.py`, `m1_make_blob.py` –
    čtení ROM a tabulek z OS (s kontrolami obsahu).
- **Nevzato:** `M1_Bridge` / `M1_Controller` / `M1_Midi` / `M1_SysEx` /
  `m1_memory` / `m1_params` (UI s OLED a enkodéry, flash, USB, edit stránky) –
  nahrazeno `CM1Core` (MIDI, banky, SysEx dumpy, převzorkování).

### Soubory

| Soubor | Co dělá |
|---|---|
| `tools/m1_extract/m1_make_sd.py` | vlastní: ROM set → `m1rom.bin` (volá původní konvertor), `--synthetic` = testovací obraz bez ROM |
| `src/synth/m1/m1rom.cpp`, `include/synth/m1/m1rom.h` | `CM1Rom`: načte `m1rom.bin` do `m1::RomTables` (kontrola hlavičky, délky, koncové značky a adres) |
| `src/synth/m1/m1core.cpp`, `include/synth/m1/m1core.h` | `CM1Core`: paměť M1 (100 programů, 100 kombinací, 4 bicí sady, global), banky `.syx`, MIDI, SysEx Korg, knoby, převzorkování 31 250 Hz → výstup |
| `src/synth/m1synth.cpp`, `include/synth/m1synth.h` | `CM1Synth : CSynthBase`: SD karta, varianty / presety, LCD, zátěž, limiter |

### Soubor m1rom.bin

Engine potřebuje tabulky, které konvertor PicoFaceM1 dekóduje z OS M1
(efektové tabulky se dopočítávají aritmetikou firmwaru z kódu kompilátoru
efektů, `m1_fx_tables.py`, ~25 kB Pythonu). Místo přepisu do C++ (bez ROM
neověřitelného) se převod dělá **jednou na PC původním konvertorem** a výsledek
se uloží jako binární obraz:

```
"ACRM1ROM", u32 verze (1), u32 počet zón, u32 počet bicích zvuků
PCM 2 M × i16 (IC36–39 dolní, IC40–43 horní bajty, prokládané)
100 × multisample (u16 první zóna, u8 počet, u8 DWGS, 11 B název)
zóny (u32 start, loop, end, i16 tune128, u8 top, pan, root, flags, i8 tune, level, cutoff, decay)
bicí zvuky (položka 0 prázdná; u32 start, loop, end, i16 tune128, u8 flags)
jádro IC30 32 kB, VDF k1/k2 (u16 × 4096), T0 1/2 (i16 × 4096)
u16 tabulky: EG rise/fall, velocity, MG freq/delay/int P/int F, pitch S/F, pan reg, pan101, delay start
i8 × 12 stupnice (pure major)
m1::FxTables pole po poli (f32 / i16 / i32 v pořadí deklarace m1_fx.h, 7 832 hodnot)
paměť M1 v pořadí ALL DATA: global 21, kity 840, kombinace 12 400, programy 14 300 B
"M1ROMEND"
```

Vše little-endian bez zarovnání, ~4,3 MB. Loader odmítne soubor s jinou
délkou (každé posunutí pole se projeví na koncové značce). Rozložení
efektových tabulek hlídá host test (značky = pořadové číslo hodnoty, pozice
spočtené nezávisle z `m1_fx.h`).

### Zvuk a MIDI

- Engine: 16 hlasů (`[pico] m1_voices`), 31 250 Hz, aktualizace hlasu po 650
  vzorcích (20,8 ms) s lineární rampou cutoff / amplitudy, VDF 4 póly 2× na
  vzorek, efekty v 2 × 32 K slov paměti zpoždění (128 kB).
- Převzorkování: okno Kaiser (β 7), 32 bodů, 256 fází s lineární interpolací,
  mezní kmitočet 0,45 × 31 250 Hz (~14 kHz), jako engine CZ-101.
- Výstup × 2 (jako PicoFaceM1: jeden hlas M1 má špičku ~−12 dBFS) × `gain` ×
  hlasitost, měkký limiter ACRSynth.
- MIDI: omni → globální kanál enginu (0). Program change, CC 0 (0 programy /
  1 kombinace), CC 1/2 joystick ±Y, 7, 64, 65 (rotary), 71–74 knoby, 120,
  121, 123–127, pitch bend, channel aftertouch, System Reset.
- **Knoby:** program hraje z kopie (`m_ProgramEdit`), engine ji čte živě
  (cutoff a EG intensity od další aktualizace, časy obálky od další noty);
  posun je relativní k uloženému programu (`m_ProgramOrig`).
- **SysEx Korg M1:** 40h program a 49h kombinace do editačního bufferu (hraje
  se hned), 4Ch / 4Dh / 50h / 51h do paměti (jen interní banka, 7bitové
  balení Korg). Odpovědi (load OK / error) se neposílají – ACRSynth nemá
  MIDI výstup enginu.

### Co PicoFaceM1 umí / neumí (podle README a ENGINE.md kolekce)

Umí: multisamply 0–99 (PCM i DWGS), zóny, NT, ladění; jádro IC30, VDF, VDA a
EG odpovídají referenci analýzy (2,6·10⁻³ špičky na všech 26 single továrních
programech); Single, Double, Mono, Hold, zpožděný start OSC 2; Drums (3
tovární sady); kombinace 8 timbrů (rozsahy kláves a velocity, transpozice,
detune, úroveň, pan); alokace hlasů jako OS; 33 typů efektů sériově /
paralelně, balance, panoramy Out 3/4; stupnice (Equal Temp 1/2, Pure
Major/Minor, User). Na RP2350 32 % jádra při 16 hlasech.

Neumí / odhad: Out 3/4 jako samostatné výstupy (paralelní efekt 2 je slyšet
jen přes panoramy Out 3/4); tvar hardwarové rampy VDF/VDA a topologie VDF
(4 póly ze 2 tabulek) jsou odhad; Symphonic Ensemble má odhadnuté hodnoty
(slyšitelný rozdíl, chybí nahrávka M1); několik konstant efektů doplňuje
konvertor odhadem (`fill_assumed`, vypíše je); M1 Plus+1 OS není podporován;
per-timbre MIDI kanály kombinací se nepoužívají (vše globální kanál);
sekvencer M1 ne. Srovnání se skutečným M1 jen dvě nahrávky MP3.

### Stav

Viz `TESTS_PICO.md` a `TODO_PICO.md`. Bez ROM ověřeno host testem se syntetickým
obrazem; s ROM, na Pi 3 a poslechem ve Windows **neověřeno**.

## Solina – ARP / Eminent Solina String Ensemble (PicoFaceSM)

Nástroj Solina enginu Pico (dříve engine `solina`, TSynth 57, SysEx `39`) hraje z MIDI smyčcový
„string machine“ **ARP Solina String Ensemble** (Eminent, 1974). Bez ROM a souborů.
Ovládání a nastavení pro uživatele: `README_ACRSynth.md`, kapitola 51 · Pico, oddíl Solina.

### Zdroj a volba

- **DSP:** `instruments/PicoFaceSM` z kolekce **PicoVintageSynthCollection**
  (Michi71, GPL-3.0-or-later, commit `523cf0d`, archiv `archive/src/picovintage/`,
  stažený už pro D-50 a M1). Převzaty jen soubory `include/solina/*.h` a
  `src/solina/*.cpp` → `src/synth/solina/picofacesm/solina/`. Bez Pico SDK,
  TinyUSB, OLED, enkodérů (`SM_*.cpp`) i hostitelského testu kolekce.
- Modely filtrů (one-pole, biquad), asymetrického tvarovače a ensemble (tři
  zpožďovací linky, dvojité LFO 3 fáze) převzal PicoFaceSM ze
  **string-machine** (Jean Pierre Cimalando, **Boost Software License 1.0**;
  slučitelná s GPL-3, licence přiložena v
  `src/synth/solina/picofacesm/LICENSE_BSL-1.0.txt`).
- **Proč PicoFaceSM a ne přímo string-machine:** string-machine je plugin DPF
  (LV2/VST) se zvukem generovaným z Faustu (`.dsp` → C++), GUI a emulací BBD
  `bbd_line.cpp`, která počítá dva filtry 5. řádu v `std::complex<double>` na
  vnitřním taktu 74 kHz na linku (~16 M operací double za sekundu). PicoFaceSM
  je čisté C++ v jednoduché přesnosti (~1 700 řádků, bez závislostí kromě
  `<math.h>`), strukturou podle schémat ARP (dělička, 5 skupin kláves s filtry
  jako v Gate Output Circuit, basová sekce s prioritou nejnižšího tónu,
  rekonstrukční filtr podle Modulator Circuit), s osmi programy a změřenými
  kalibracemi. Je tedy **jednodušší** (žádný Faust ani DPF) a ve struktuře
  **věrnější** obvodu; z string-machine si bere tytéž modely. Kalibraci
  string-machine nabízí ACRSynth jako variantu „String Machine“.

### Struktura

```
MIDI → CSolinaSynth (src/synth/solinasynth.cpp: zámek, kanál, gain, limiter, LCD)
     → CSolinaCore  (src/synth/solina/solinacore.cpp: varianty, presety, CC → parametry)
     → Solina       (PicoFaceSM: dělička → klávesy a obálky → registry → DC blok
                     → ensemble → phaser → korekční filtr → soft limiter)
```

- Dělička: 12 fázových akumulátorů, oktávy posunem; pila 8′ a 4′ s polyBLEP.
- Klávesy: 49 bran (víc kláves najednou nezní, jako originál), obálka RC
  crescendo / sustain, sběrnice po 5 skupinách kláves (filtry na skupinu, ne na
  notu). Basová sekce (Cello, Contrabass): jen nejnižší držená klávesa C2–B3.
- Ensemble: 3 linky 5 ms ± 1 ms, tremolo 3–9 Hz a chorus 0,3–0,9 Hz po 120°,
  výstup mid/side (mono součet = originál, šíře nastavitelná).

### Varianty a presety

| Varianta | Tremolo | Rekonstrukční filtr | Šíře | Phaser |
|---|---|---|---|---|
| Solina | 0,10 (≈ 6 centů) | 0,20 (7,7 / 3,9 kHz) | 0,7 | ne |
| String Machine | 0,3071 (≈ 19 centů, string-machine) | 0,50 (podle schématu) | 1,0 | ne |
| Solina Phaser | 0,10 | 0,20 | 0,7 | ano (remake Behringer) |
| Mono 1974 | 0,10 | 0,20 | 0 (mono) | ne |

Pozn.: „String Machine“ přebírá kalibraci string-machine (tremolo, filtr,
šíře), výstupní matice zůstává mid/side PicoFaceSM (string-machine má
`L = d1+d2−d3`, `R = d1−d2−d3`, které podle měření PicoFaceSM pumpuje až o 10 dB).

Presety 1–8 = programy PicoFaceSM (Violin, Viola+Violin, Full Strings,
Cello+Viola, Brass, Strings+Brass, Contrabass, Slow Swell), 9 Cello+Bass a
10 Viola+Horn doplněné v ACRSynth. Preset nastaví přední panel (registry, Bass
Volume, Crescendo, Sustain, Volume, Tune) a vrátí kalibraci varianty.

### Úpravy převzatého kódu (označené `ACRSynth:`)

- `solina_registers.h/.cpp`: přepínače registrů jsou **úrovně 0..1** (táhla
  klávesnice); 1 = původní sepnutý spínač, zvuk presetů beze změny.
- `solina.cpp`: předává úroveň registru místo `value != 0`;
  `SOLINA_OUTPUT_SCALE` 0,115 → 0,23 (+6 dB, úroveň jako ostatní enginy;
  husté clustery dál chytá soft limiter PicoFaceSM).
- `solina.h`, `solina_keyboard.h`: `getActiveKeys()` / `isSounding()` pro
  displej.
- Překlad s `-DSOLINA_HOST_BUILD -DSAMPLES_PER_BUFFER=64` (místo
  `audio_subsystem.h` z Pico SDK), include kořen `src/synth/solina/picofacesm`.

### Omezení

- Vzorkovací kmitočet nejvýš 48 kHz (buffer linek ensemble v PicoFaceSM je na
  48 kHz) – při vyšším engine hlásí „Sample rate > 48 kHz“.
- Pitch bend pevně ±2 půltóny (PicoFaceSM).
- Bez dynamiky (záměrně, jako originál).
- Emulace BBD (string-machine) není – digitální zpožďovací linky (viz výše).

### Testy

`docs/TESTS_PICO.md`; host test `tests/solina/build_solina_test.sh`,
kontrola překladu aarch64 `tests/solina/check_aarch64.sh`.

## Prophet VS – Sequential Prophet VS (PicoFaceVS)

Nástroj Prophet VS enginu Pico (od 2026-12-22; dříve samostatná větev jádra,
README_PROPHETVS.md) hraje Sequential Prophet VS (1986) enginem **PicoFaceVS**
(Michi71, GPL-3.0-or-later, commit `523cf0d`). Nepotřebuje ROM. Vlastní engine
**Vector** (24, „ve stylu VS a Wavestation“) zůstává beze změny.

Obal `CProphetVSSynth` (`src/synth/prophetvssynth.cpp`, převzatý ze zálohy
samostatného enginu `backup/prophetvs-standalone`, commit `a4552b8`, a
přepsaný na nové rozhraní jádra: `Initialize(rate)`, `Render(L, R, n)`)
dělá varianty = banky (vlastní „ACRSynth“ + soubory `*.syx` ze složky
`[pico] prophetvs_path`, seřazené, max. 64), presety = programy, gain
`[pico] prophetvs_gain` + soft limiter, zátěž do logu po 10 s hraní. MIDI je
omni (kanál se nekontroluje).

### Rozhraní jádra (`include/synth/prophetvs/prophetvscore.h`)

```cpp
CProphetVSCore Core;                         // bez alokace; engine až v Initialize
const char* e = Core.Initialize(48000);      // nullptr = OK, jinak krátký důvod ("Out of memory")
Core.NoteOn(60, 100); Core.NoteOff(60);
Core.ControlChange(74, 90);                  // CC viz níže
Core.PitchBend(8192);                        // 0..16383, rozsah z programu
Core.ChannelPressure(64); Core.ProgramChange(5);
Core.ShortMessage(0x903C64);                 // celá zpráva (stav | d1 << 8 | d2 << 16), kanál se ignoruje
Core.SysEx(pData, nSize);                    // F0 01 0A nn / 64 / 7F (program, banka, vlny)
Core.AllSoundOff();
Core.Render(pLeft, pRight, nFrames);         // float, libovolná délka (uvnitř po 64 vzorcích)
```

| Metoda | Popis |
|---|---|
| `Initialize(nSampleRate)` | vytvoří `provs::Engine` (`new (std::nothrow)`, ~55 kB BSS je statických), nahraje vlastní banku |
| `LoadFactory()` | vlastních 16 programů (varianta „ACRSynth“), smaže uživatelské vlny |
| `LoadBank(pData, nSize)` | obsah souboru `.syx` (banka, programy, vlny); nullptr = OK, jinak „No Prophet VS programs“ a zpět vlastní banka |
| `GetPresetCount()`, `GetPreset()`, `SelectPreset(n)`, `GetPresetName(n, buf, size)` | presety aktuální banky, název „NN NAME“ |
| `GetActiveVoices()` | počet znějících hlasů (0–8) |
| `GetJoystickX/Y()` | poloha joysticku −1..+1 (pro informační displej) |
| `GetFactoryCount()` | statická, počet vlastních programů (16) |

Jádro je jednovláknové: volání MIDI a `Render` musí být ze stejného vlákna
(nebo pod zámkem obalu). `Render` zapíná flush-to-zero (aarch64 FPCR, x86
MXCSR). Výstup je bez gainu obalu: akord 4 not má špičku 0,21–0,61; obal má
přidat gain (navrženo 1,0) a soft limiter jako ostatní enginy.

### Navržený profil knobů a táhel

Pro řádek enginu Pico v `controllermap.cpp` (nástroj Prophet VS):

| Ovladač | CC | Parametr |
|---|---|---|
| K1 | 16 | vektor X (joystick, A ↔ C) |
| K2 | 17 | vektor Y (joystick, B ↔ D) |
| K3 | 74 | cutoff |
| K4 | 71 | rezonance |
| K5 | 79 | hloubka obálky filtru |
| K6 | 73 | náběh (rate 1 zesilovače) |
| K7 | 72 | doznění (rate 4 zesilovače i filtru) |
| K8 | 18 | rychlost obálky mixu (rates 1–3) |
| F1 | 7 | hlasitost |
| F2 | 1 | mod wheel (cíle podle programu) |
| F3 | 93 | chorus |
| F4 | 76 | rychlost LFO 1 a 2 |
| F5 | 5 | glide |
| F6–F9 | – | volné |

Další CC, která jádro přijímá: 2 pressure (jako channel pressure), 4 = mod
wheel (VS), 64 a 66 hold, 69 alternativní doznění VS, 120 / 123 all sound /
notes off, 121 reset ovladačů (pitch bend, wheel, pressure, hold, joystick na
střed; knoby zůstávají).

Banky `.syx` načítá obal ze své složky na SD (u samostatného enginu to byla
`prophetvs/`, seřazené, max. 64) a předá obsah do `LoadBank`. Dump přes MIDI
funguje pro jednotlivé programy (`F0 01 0A nn`, 172 B); banka (16 405 B) a vlny
(12 293 B) jsou větší než buffer SysExu mt32-pi (6 400 B), viz TODO.

### Architektura VS a co z ní engine dělá

| Část | PicoFaceVS | Původ |
|---|---|---|
| 4 oscilátory na hlas | vlny 0–127 VS, coarse 0–24 půltónů, fine 0–99 centů, výška v celých centech jako firmware (@0x5D12), A4 = 440 Hz | firmware |
| Vlny 32–126 | 128 vzorků, 12 bitů; v ACRSynth **přepočítané z harmonické tabulky** (`tools/vs_data/vs_wave_harmonics.txt`, velikosti po 0,5 dB, fáze po 90°) + 3 pásmově omezené mip úrovně (31 / 15 / 7 harmonických) | tabulka je odvozená z vln ROM; autor uvádí v A/B testu 138 zvuků max. 0,46 dB úrovně a 1,32 dB barvy |
| Vlny 0–31 | uživatelská RAM VS: prázdné, dokud je nenahraje dump `F0 01 0A 7F` | firmware (@0x73E4) |
| Vlna 127 | šum | firmware |
| Vektorový mix | kosočtverec A (X = −1), C (X = +1), B (Y = −1), D (Y = +1); 5bodová obálka mixu se smyčkami (loop 1–3 skok, 4–6 tam a zpět, repeat), joystick, LFO, velocity, klávesnice, pressure | firmware (ISR @0xABA) |
| Filtr | 4pólová dolní propust podle schématu a CEM3379 (CV → Hz exponenciálně, 37 Hz – 71 kHz), rezonance, obálka, klávesnice, LFO | schéma SD2400-4, datasheet |
| Obálky | 5bodové (L0 → L1 → L2 → L3 drží, doznění exponenciálně k L4), rates 1–4 a 4A, smyčky | tabulky z pravidel firmwaru |
| Modulace | 2 LFO (5 tvarů), velocity, klávesnice, obálka filtru, mod wheel, pressure přes bitové masky cílů | ISR @0x8DC |
| Hlasy | 8, Split / Double (2. program na hlasech 5–8), unison, glide | firmware |
| Arpeggiátor | Up / Down / Up-Down / Assign / Reverse / Random, oktávy, latch | firmware (ACRSynth ho zatím neovládá) |
| Chorus | model chorusu VS (BBD) zvlášť vlevo a vpravo | schéma |

Programy VS jsou 116 polí (bitově balených do 82 bajtů, v dumpu 164 nibblů);
rozpis polí je v `src/synth/prophetvs/picofacevs/provs/preset_map.h`.

### Soubory

| Soubor | Co dělá |
|---|---|
| `src/synth/prophetvs/picofacevs/provs_engine.cpp`, `provs/*.h` | engine PicoFaceVS (převzatý, patch `ACRSynth:` – `exp2f` / `lroundf` pro newlib) |
| `src/synth/prophetvs/picofacevs/provs/gen/*.h` | data vygenerovaná `gen_data.py --no-rom` (vlny, tabulky, init program) |
| `src/synth/prophetvs/picofacevs/LICENSE` | GPL-3.0 kolekce |
| `src/synth/prophetvs/prophetvscore.cpp`, `include/synth/prophetvs/prophetvscore.h` | `CProphetVSCore`: banky, MIDI, knoby, SysEx VS, vlastní programy (bez Circle, host test) |
| `tools/vs_data/gen_data.py`, `vs_wave_harmonics.txt`, `make_wave_harmonics.py` | generátor dat PicoFaceVS (Python 3 + numpy) a harmonická tabulka |
| `tests/prophetvs/` | host test, kontrola překladu aarch64, přehled vln |

Data se přegenerují (a mají dát stejné hlavičky) takto:

```powershell
C:\ProgramData\anaconda3\python.exe -I tools\vs_data\gen_data.py --no-rom --out src\synth\prophetvs\picofacevs\provs\gen --roms out\prophetvs\noroms
```

`gen_pvm.py` (části Behringer Pro VS Mini) se nepoužívá; `provs/gen/pvm_state.h`
je jeho výstup bez dat (`PROVS_HAS_PVM 0`).

### Banky a programy

- Vlastní banka **„ACRSynth“** (`LoadFactory`): 16 vlastních programů (`prophetvscore.cpp`,
  tabulka `Programs`), každý jako změny init programu enginu. Vlny vybrané
  podle přehledu `tests/prophetvs/vs_wave_survey.py` (těžiště spektra, liché
  harmonické): VS Brass, VectPad (obálka mixu krouží A → B → C → D tam a zpět),
  Glass, SynBass, Strings, Organ, E Piano, Sweeper (dvě LFO na osy mixu),
  Choir, Pluck, SoloLead (unison 4, glide), WaveSeq (rychlá smyčka obálky
  mixu se skokem), TubeBell, Wind (šum, rezonance, LFO na filtr), Harpsi, Init.
- Další banky = soubory `*.syx`, které obal předá do `LoadBank`.
  Banka se načte do statické banky enginu (`Engine::loadVsSysex`); jednotlivé
  programy `F0 01 0A nn` doplní sloty (prázdné sloty před nimi = init
  program). Dump vln `F0 01 0A 7F` ve stejném souboru nahraje vlny 0–31 a hned
  spočítá jejich mip úrovně. Soubor bez programů VS → chyba v logu a zpět
  vlastní banka.
- Linked program Split / Double (pole 61) se bere z aktuální banky.

### Knoby

Program se hraje z kopie polí; knob mění kopii relativně k uloženému programu
(`(hodnota − 64) · 99 / 63`, omezeno 0–99) a `Engine::setVsProgram` ji
přemapuje bez přerušení hlasů. Program change knoby vrátí na 64.

| CC | Pole programu |
|---|---|
| 74 / 71 / 79 | cutoff (12) / rezonance (13) / hloubka obálky filtru (14) |
| 73 | rate 1 obálky zesilovače (19) |
| 72 | rate 4 zesilovače (22) i filtru (33) |
| 18 | rates 1–3 obálky mixu (42–44) |
| 76 | rychlost LFO 1 a 2 (17, 18) |
| 93 | hloubka chorusu (68); nad středem zapne chorus (66 = 3), pokud byl vypnutý |
| 5 | glide (65) |

Joystick (CC 16 / 17) jde přímo do `Engine::setJoystick` a přičítá se k obálce
mixu (není součástí programu, jako panel VS).

### Úrovně a zátěž

- Výstup enginu (gain 0,7 jako PicoFaceVS při hlasitosti 80) je bez dalšího
  zesílení: akord 4 not ve vlastních programech má špičku −4 až −14 dBFS,
  `CC 7` = 100 (výchozí) dává × 100/127. Gain, master volume a soft limiter
  přidává obal.
- 8 hlasů: 2,5–4,5 % reálného času na PC (48 kHz, host test). PicoFaceVS na
  RP2350 (Cortex-M33, 150 MHz) uvádí 67 % při 44,1 kHz. **Odhad Pi 3: 25–40 %
  jednoho jádra** – neověřeno.
- Flush-to-zero v `Render` (doznívající filtry vyráběly denormály).

### Rozdíly proti PicoFaceVS / VS

- Ovládání: místo panelu Pico (enkodéry, OLED, menu) MIDI a knoby. Editace programů, zápis do paměti, cartridge, Edit Waveform, MIDI režimy
  3/4, overflow, NRPN parametrů a odesílání dumpů ACRSynth nemá.
- **CC 64 = hold** (sustain pedál klávesnice); alternativní doznění VS (CC 64
  na VS) je jen na CC 69.
- Arpeggiátor engine umí, ale ACRSynth ho nezapíná (`Engine::setArp`) – TODO.
- Patche Behringer Pro VS Mini (`F0 00 20 32`) a vlny 0–31 Mini nejsou
  (potřebují firmware Mini).
- Vlny z ROM VS (přesné místo harmonické tabulky) – TODO, volitelně.

## JV-880 – Roland JV-880 (PicoFaceJV)

Nástroj `jv880` (2026-12-22). Roland JV-880 (1992, ROMpler: 4 MB PCM, 28 hlasů,
patche ze 4 tónů s TVF / TVA / LFO, chorus a dozvuk / delay) jako **vlastní engine
nad originálními daty ROM** – PicoFaceJV (Michi71, GPL-3.0-or-later): sekvenční
dekódování DPCM, výška, TVF, TVA, obálky, dvě LFO, modulační matice, FXM,
portamento / solo, chorus a dozvuk / delay, kalibrované proti emulátoru (README
PicoFaceJV). **Není to emulace CPU** jako engine JV-880 (12, Mini-JV880 nad
Nuked-SC55): proto je mnohem lehčí, překládá se v každém kernelu (GPL-3, ne jen
`JV880=1`) a engine JV-880 zůstává beze změny vedle něj.

### Soubory a ROM

- Převzatý kód: `instruments/PicoFaceJV/{src,include}/jv_engine/jv_engine.*` a
  `tools/jv_extract/jv_calibration.h`, `jv_tone_map.h` (commit `523cf0d`) →
  `src/synth/jvpico/picofacejv/` (include root `jv_engine/…`, LICENSE GPL-3).
  Jediná úprava: `kMaxVoices` 24 → **28** (jako JV-880; PicoFaceJV na RP2350 má 24).
- Jádro `CJVPicoCore` (`include/synth/jvpico/jvpicocore.h`, bez Circle): drží ROM,
  rozšifruje wave ROM (permutace adresních a datových bitů jako
  `tools/jv_extract/jv_rom.py`, dvě 10bitové tabulky – 4 MB za ~10 ms na PC),
  MIDI, knoby a převzorkování **32 kHz → výstup** (Kaiser 32 tapů jako M1).
  Engine běží na 32 kHz, protože koeficienty filtru i délky dozvuku jsou
  kalibrované ve vzorcích 32 kHz.
- Obal `CJVPicoSynth` (`src/synth/jvpicosynth.cpp`) čte ze složky
  `[pico] jv880_path` (výchozí `jv880` = **stejná složka jako engine JV-880**,
  ROM se nekopírují dvakrát): `jv880_rom2.bin` (256 kB, 1.0.0 i 1.0.1 – tabulky
  jsou na stejném místě, ověřeno názvy 192 patchů) a `jv880_waverom1.bin` +
  `jv880_waverom2.bin` (2× 2 MB, zašifrované jako originál). `jv880_rom1.bin`
  a NVRAM nepotřebuje. Chybí-li ROM: `Missing JV-880 ROMs`, varianta
  „JV-880 N/A“ a text „JV-880 ROMs -> jv880/“; neznámá rom2: `Unknown jv880_rom2`.

### Banky a patche

- **Varianty:** Preset A, Preset B (tovární presety), Internal (tovární obsah
  vnitřní paměti z rom2, banka „User“ PicoFaceJV). Patch = preset 0–63, název
  „A11 A.Piano 1“ (skupina a číslo 11–88 jako na JV-880).
- MIDI (omni): program change 0–63 = Preset A, 64–127 = Preset B; po `CC 0 = 80`
  vnitřní banka 0–63 (jako PicoFaceJV a JV-880).
- Performance (8 partů, multitimbrál), karty a SysEx JV-880 nejsou (engine je
  jednotimbrální) – TODO.

### Hraní a knoby

- Noty, pitch bend s **rozsahem z patche** (nahoru a dolů zvlášť, RPN 0 ho
  přepíše), RPN 1/2 jemné / hrubé ladění, aftertouch, `CC 1` modulace, `5` /
  `65` portamento, `7` hlasitost (zákon úrovně JV-880), `10` panorama
  (konstantní výkon), `11` expression, `64` sustain, `91` / `93` podíl dozvuku /
  chorusu patche (127 = jak je v patchi), `120`/`123` všechny noty, `121` reset
  ovladačů, `126` / `127` mono (SOLO) / poly.
- **Knoby K1–K5** = posun parametrů **všech tónů** patche kolem uložené hodnoty
  (64 = beze změny, platí **od další noty**): `CC 74` cutoff (+52), `71`
  rezonance (+53, bit režimu zůstane), `73` náběh TVA (T1, +74), `75` pokles TVA
  (T2, +76), `72` doznění TVA (T4, +80). Upravují se bajty patche přímo v kopii
  rom2 v RAM (engine je čte při note-on), při změně patche se vrátí originál –
  dozvuk a chorus se tím neresetují. K6/K7 = `CC 91` / `93`, K8 = `CC 5` čas
  portamenta; táhla F1–F3 = hlasitost, expression, modulace.

### Úrovně

Akord 4 not (vel. 100, 1 s) přes všech 192 patchů: medián špičky 0,35, 90 %
0,70, nejhlasitější plochy (I86 Arctic Winds, B33 Arasian Morn) přes 2. Obal
proto dává **−6 dB** (`OutputGain` 0,5) a měkký limiter (koleno 0,75);
`jv880_gain` dorovná. Jedna nota A11 při 0,5: špička 0,07.

### Zátěž a RAM – srovnání s enginem JV-880 (12)

Měřeno na stejném PC (host testy v kontejneru, výstup 48 kHz):

| | Pico JV-880 (PicoFaceJV) | engine JV-880 (Mini-JV880) |
|---|---|---|
| CPU na 1 s zvuku, ticho | 0,004 s | 0,19 s (emulace běží stále) |
| CPU, 1 nota (4 hlasy) | 0,009 s | 0,19 s |
| CPU, plná polyfonie 28 hlasů | **0,028 s** | 0,19 s |
| na hlas | ~0,0009 s | – |
| **odhad Pi 3** (A53 1,2 GHz ≈ 10× pomalejší než PC, jako u ostatních nástrojů Pico) | **~4 % naprázdno, ~1 % na hlas, ~30 % jednoho jádra při 28 hlasech** | ~190 % jednoho jádra – Mini-JV880 dělí MCU a PCM na dvě jádra |
| RAM | 4,63 MB (wave 4 MB rozšifrovaná, rom2 256 kB, engine 140 kB, jádro 35 kB); při načítání navíc 2 MB jedné zašifrované wave ROM | ~4,3 MB ROM (rom1 32 kB, rom2 256 kB, 2× wave 2 MB) + NVRAM 32 kB a stav emulátoru |
| start | načtení 4,3 MB ze SD + rozšifrování (~10 ms na PC) | načtení ROM + boot firmwaru JV-880 |

Odhad Pi 3 sedí s měřením PicoFaceJV na RP2350 (444 MHz Cortex-M33: 24 hlasů
69 % špičky, ~2,7 % na hlas, tj. ~12 M cyklů/s na hlas). Hlas stojí víc ve
vysokých polohách (víc kroků DPCM na výstupní vzorek, ±15 %). RAM obou enginů
je zhruba stejná (obě drží celou wave ROM); rozdíl je v CPU – **asi 7× méně
při plné polyfonii a ~50× naprázdno**. Zátěž na Pi 3 **neověřena**.

### Rozdíly proti JV-880 / PicoFaceJV

- Proti JV-880: jen patche (ne performance), bez karet a rozšiřujících desek,
  bez SysEx a editace, dozvuk je Schroederova síť nastavená na změřenou délku
  (ne topologie čipu), drobné odchylky v citlivosti na rychlost úhozu (README
  PicoFaceJV, „Open“).
- Proti PicoFaceJV: 28 hlasů místo 24, ovládání MIDI a knoby místo panelu
  (bez stránek VELO / TUNE / VOICES – hlasy z cfg `jv880_voices`), ROM ze SD
  karty místo `.incbin` ve firmwaru, výstup převzorkovaný na 48 kHz.

## Juno-60 – Roland Juno-60 (PicoFaceJ6)

Nástroj `juno60` (2026-12-23). Roland **Juno-60** (1982) je **Juno-6** (1982)
s pamětí 56 patchů a stejnými obvody: 6 hlasů, na hlas DCO (pila, obdélník
s PWM, sub-oscilátor, šum), filtr IR3109 s rezonancí, VCA a obálka ADSR (IR3201);
společné LFO se zpožděním, horní propust (HPF, 4 polohy) za součtem hlasů
a chorus se dvěma linkami BBD (I / II / I+II), arpeggiator. Zadání znělo
„Juno-6“; PicoFaceJ6 emuluje Juno-60 (tovární patche jsou z paměti Juno-60),
zvukově jsou oba stejné.

### Soubory a původ

- Engine: `src/synth/juno60/picofacej6/juno/` – PicoFaceJ6 z
  PicoVintageSynthCollection (Michi71, GPL-3.0-or-later, commit 523cf0d), soubory
  `instruments/PicoFaceJ6/{include,src}/juno/` (bez obalu pro Pico SDK,
  ovladače panelu, úložiště patchů a MIDI firmwaru). **Tabulka patchů a část
  škálování parametrů** pochází z [junox](https://github.com/dzannotti/junox)
  (GPL-3.0), patche ověřené autorem kolekce proti tabulce v manuálu Juno-60;
  časy obálek, chorus a HPF podle měření projektu
  [Juno60](https://github.com/pendragon-andyh/Juno60) (MIT). Všechny převzaté
  soubory mají hlavičku `SPDX-License-Identifier: GPL-3.0-or-later`.
- Úpravy (označené `ACRSynth:`): `juno_defs.h` vždy „host build“ (bez
  `audio_subsystem.h` Pico SDK), `juno_fx.h` délka linek chorusu pro 96 kHz
  (místo `SAMPLING_RATE` 44,1 kHz; zpoždění se jinak ořízne). Kmitočet se
  nastavuje za běhu (`Juno::setSampleRate`), engine běží přímo na výstupním
  kmitočtu, bez převzorkování.
- Engine potřebuje **C++17** (inline statické proměnné v `juno_filter.h`):
  engine i obal se překládají s `-std=gnu++17` (`Kernel.mk`, `win/Makefile`).
- Obal: `include/synth/juno60synth.h`, `src/synth/juno60synth.cpp`
  (`CJuno60Synth`, engine přes ukazatel, hlavička bez závislosti na PicoFaceJ6).

### Presety a hraní

- **Bez variant**, preset = jeden z **56 továrních patchů** „11 Strings 1“ …
  „78 Synth Drum“ (banka 1–7 a číslo 1–8 jako paměti Juno-60), program change
  0–55. Juno-60 (ani Juno-6) nemá SysEx, nástroj ho ignoruje.
- **Omni**, 6 hlasů (round robin, krade se nejtišší uvolněný, pak nejstarší),
  velocity se ignoruje (klaviatura Juno dává jen gate), pitch bend ±2 půltóny
  (CC 20 = rozsah páky), CC 64 sustain, CC 7 hlasitost (master Juna, ne VCA patche),
  CC 11 expression obalu, CC 120 / 121 / 123.
- Ostatní ovladače panelu mají CC z tabulky PicoFaceJ6 (`juno_params.cpp`): LFO
  rate 3, delay 9; DCO range 21, LFO 22, PWM 23, PWM mode 24, saw 25, pulse 26,
  sub 27, sub level 28, noise 29; HPF 30; VCF cutoff 74, resonance 71, env 31,
  polarita 102, LFO 85, key 86; VCA level 106, mode 103; ENV attack 73, decay 75,
  sustain 76, release 72; chorus 93 (0–31 vypnuto, 32–63 I, 64–95 II, 96–127
  I+II); arpeggio 107–110, HOLD 69; ladění 87, transpozice 105, LFO trigger 104.
  Patch změnou programu přepíše jen svou polovinu (arpeggio a hlasitost zůstanou).

### Knoby a táhla

K1 cutoff (74), K2 rezonance (71), K3 obálka VCF (31), K4–K7 attack / decay /
sustain / release (73 / 75 / 76 / 72), K8 chorus (93); táhla F1 LFO rate (3),
F2 LFO delay (9), F3 DCO LFO (22), F4 PWM (23), F5 sub (28), F6 šum (29),
F7 VCF LFO (85), F8 HPF (30), F9 hlasitost (7). Hodnota knobu nastaví ovladač
přímo (jako táhlo Juna), ne posun proti patchi.

### Úrovně, zátěž a RAM

- Akord C-E-G-C všech 56 patchů: špičky 0,044–0,701 (medián 0,251), bez
  clippingu; engine má vlastní limiter, obal měkký limiter nad 0,75, `juno60_gain` 1,0.
  Výstup Juna obsahuje šum (`JUNO_HISS_LEVEL` 3e-5), ticho pro `IsActive` je proto pod −80 dB.
- RAM: **8,5 kB** (objekt `Juno`, linky chorusu), žádná data na SD.
- CPU na PC (s na 1 s zvuku, 48 kHz, chorus I+II): ticho 0,003, 1 hlas 0,006,
  **6 hlasů 0,016–0,023**; odhad Pi 3 (×10) **~20 % jádra** při plné polyfonii.
  Autor kolekce naměřil na RP2350 (444 MHz) nejvýš 30 % jádra. Víc hlasů by CPU
  dovolilo (viz `TODO_PICO.md`), ale engine má 6 pevně jako originál.

### Rozdíly proti Juno-60 / PicoFaceJ6

- Proti Juno-60: bez zapisovatelných pamětí (jen 56 továrních patchů), bez
  vstupu ARPEGGIO CLOCK, klaviatura přes celý rozsah MIDI, pitch bend místo páky
  s LFO. Odchylky autora kolekce (Piano 1 a Clavichord 1 bez vibrata, rychlost
  LFO 0,3–22 Hz podle servisního manuálu) zůstaly.
- Proti PicoFaceJ6: bez menu, displeje a úložiště pamětí firmwaru; ovládání MIDI
  a knoby, výstup na kmitočtu hostitele (48 kHz) místo 44,1 kHz.
- **Při poslechu porovnat** s Junem v enginu **Bristol** (Juno-60) a **AMY**
  (Juno-6) – viz `TODO_PICO.md`.

## reface DX – Yamaha reface DX (PicoFaceDX)

Nástroj `refacedx` (2026-12-23). Yamaha reface DX (2015): 4operátorová FM se
**12 algoritmy**, **zpětnou vazbou na každém operátoru** (kladná = pila, záporná =
obdélník), pitch EG, LFO, mono / poly / legato, 8 hlasů a dva sloty efektů
(distortion, touch wah, chorus, flanger, phaser, delay, reverb). Engine
**PicoFaceDX** (Michi71) bez ROM; tovární banka 32 hlasů je jeho součástí.
TX81Z (engine 28, ymfm OPZ) reface DX neumí – jiné algoritmy a zpětná vazba.

### Původ a licence

- PicoFaceDX je port projektu
  [copych/RDX-Reface-DX-emu](https://github.com/copych/RDX-Reface-DX-emu) (ESP32 /
  Arduino, commit `c37c7f7` z 21. 9. 2026). **Ten projekt nemá žádnou licenci**
  (GitHub `license: null`, bez `LICENSE`, soubory bez hlaviček; ověřeno 2026-12-23).
  PicoFaceDX ho vydává pod GPL-3.0-or-later s poznámkou „copyright is shared with
  its authors“ a v tabulce licencí kolekce uvádí „see that project“.
- 32 továrních hlasů (`presets.cpp`) jsou tovární hlasy Yamaha převedené
  z továrních `.syx` referenčního projektu.
- **Rozhodnutí uživatele 2026-12-23:** převzít i s presety přes nejasnou licenci
  (riziko zapsané v `THIRD_PARTY.md` a `TODO_PICO.md`).

### Soubory

| Soubor | Co dělá |
|---|---|
| `src/synth/refacedx/picofacedx/dx_engine/*.h`, `ram_hot.h` | engine PicoFaceDX (header-only, C++17; `RDX_Synth`, `RDX_Voice`, `RDX_Operator`, obálky, LFO, `DX_FXHost` a `fx_*.h`) |
| `src/synth/refacedx/picofacedx/presets.{h,cpp}` | tabulka 32 továrních hlasů |
| `src/synth/refacedx/picofacedx/LICENSE` | GPL-3.0 kolekce |
| `src/synth/refacedx/refacedxcore.cpp`, `include/synth/refacedx/refacedxcore.h` | `CRefaceDXCore`: engine a efekty, banky `.syx`, MIDI, převzorkování 44,1 kHz → výstup (bez Circle, host test) |
| `src/synth/refacedxsynth.cpp`, `include/synth/refacedxsynth.h` | `CRefaceDXSynth`: obal pro Pico (varianty, presety, gain, limiter, OLED, zátěž do logu) |
| `sdcard/refacedx/README.txt` | složka na hlasy `.syx` uživatele |
| `tests/refacedx/`, `tests/pico/pico_dx_test.cpp` | host test jádra (WAV), kontrola aarch64, test v enginu Pico |

Úpravy převzatého kódu (anotované `ACRSynth:`): v `RDX_Constants.h` odstraněné
atributy sekcí `.time_critical.*` (RP2350, RAM místo flash), v `presets.{h,cpp}`
odstraněné funkce IPC firmwaru (`preset_apply`, `preset_stage` …). Ostatní
(GUI, ovladač, IPC, persistence, `DX_Synth_Bridge`) se nepřebírá.

Překlad: jádro a `presets.cpp` s `-std=gnu++17 -isystem src/synth/refacedx/picofacedx`;
na Pi navíc **`-fbuiltin`** – tabulky `RDX_Constants.h` jsou `constexpr` nad
`powf` / `expf` a `-ffreestanding` z Circle by je nespočítal při překladu.
Obal je C++14 bez hlaviček enginu.

### Jádro

- Engine je pevně na **44,1 kHz** (`SAMPLE_RATE`, `DIV_SAMPLE_RATE` v konstantách,
  bloky po 64 vzorcích kvůli LFO), proto se nemění: jádro ho volá po blocích 64
  (`updateCache`, `renderAudioBlock`, `DX_FXHost::process` jako
  `DX_Synth_Bridge::fill_buffer_i32`) a **převzorkuje 44,1 kHz → výstup** (Kaiser
  32 tapů jako JV-880 Pico). Soft clip a hlasitost dělá obal.
- Stav enginu je globální (`RDX_State::getState()` – jeden nástroj v paměti, jak to
  Pico dělá); `Initialize` vrátí ovladače (sustain, pitch bend, hlasitost) na výchozí.
- Flush-to-zero na vlákně renderu (PicoFaceDX ho zapíná při startu RP2350).
- Halda ~260 kB (efekty 2 × 96 kB, banka 128 hlasů, převzorkovač).

### Banky a presety

- **Varianty:** „Factory“ (32 továrních hlasů, PC 0–31) a každý soubor `*.syx` ze
  složky `[pico] refacedx_path` (seřazeně, max. 64). Soubor = bulk dump hlasů
  reface DX (hlavička `05 0E`, common `05 30` 38 B, operátory `05 31 0–3` 28 B,
  patička `05 0F`), jeden nebo víc hlasů (max. 128); hlas platí jen s common
  a všemi 4 operátory, zprávy se špatným kontrolním součtem se přeskočí. Soubor
  bez platného hlasu → chyba v logu a banka zůstane. Uložené hlasy ze Soundmonda
  tak jdou přímo.
- **Preset** = hlas, název „1-1 DigiChord“ (banka-číslo jako na reface DX,
  po 8). Program change vybírá hlas aktuální banky.
- SysEx po MIDI (editor, Soundmondo) se zatím nepřijímá – TODO.

### MIDI a knoby

- Omni. Noty, pitch bend (rozsah z hlasu), program change a CC reface DX přímo
  do `RDX_Synth::processCC`: `1` mod wheel (vibrato), `5` / `65` portamento, `7`
  hlasitost, `11` expression, `64` sustain, `80` algoritmus (0–127 → 1–12), `85–90`
  / `102–107` / `108–113` / `114–119` úroveň, zpětná vazba, typ, režim, hrubé a
  jemné ladění OP1–4 (hodnoty jako v Data List), `120`, `123`; `121` reset
  ovladačů (jako `midi_reface.cpp`). Brána „MIDI control“ reface DX se nepoužívá
  (CC operátorů platí vždy).
- CC ACRSynth pro knoby klávesnice: **12–15** zpětná vazba OP1–4 jako táhlo
  reface DX (64 = žádná, nahoru pila 0–127, dolů obdélník), **16–19** hrubé
  ladění OP1–4 přes celý rozsah knobu (0–127 → poměr 0,5 / 1–31). Ladění se
  projeví od další noty (engine počítá frekvenci při note-on).
- Profil: knoby **K1–K4 = úroveň OP1–4** (`CC 85 / 102 / 108 / 114`), **K5–K8 =
  zpětná vazba OP1–4 ±** (`CC 12–15`); táhla F1 hlasitost, F2 expression, F3 mod
  wheel, **F4 algoritmus** (`CC 80`), F5 čas portamenta, **F6–F9 ladění OP1–4**
  (`CC 16–19`). Odpovídá čtyřem táhlům reface DX (frekvence, úroveň, zpětná vazba)
  a volbě algoritmu.

### Úrovně a zátěž (host test `tests/refacedx`, PC, výstup 48 kHz)

- Akord 4 not (velocity 100) přes 32 továrních hlasů: špička 0,20–1,39 (FM se
  zpětnou vazbou a velocity jde nad 1, jako v PicoFaceDX, který má soft clip
  od 0,9). Obal dává **`OutputGain` 0,7** a měkký limiter (koleno 0,75).
- CPU na 1 s výstupu: 8 hlasů × 4 operátory ~0,033 s, naprázdno 0,003–0,004 s
  (převzorkování), jeden efekt ~0,001 s; tovární hlasy s 8 notami průměrně
  0,028 s, nejvíc ~0,04 s. **Odhad Pi 3 (×10): ~35–40 % jednoho jádra při 8
  hlasech** – neověřeno.

### Rozdíly proti reface DX / PicoFaceDX

- Bez panelu (enkodéry, OLED, menu), bez persistence, bez SysEx (parametry,
  bulk dump, identity), bez master tune / transpose ze SYSTEM bloku.
- Výstup převzorkovaný z 44,1 kHz; omezovač obalu místo soft clipu PicoFaceDX.
- Vysoké tóny se silnou zpětnou vazbou šumí (aliasing FM bez omezení pásma) –
  stejně jako PicoFaceDX a referenční projekt.

## reface CP – Yamaha reface CP (PicoFaceCP)

Nástroj `refacecp` (2026-12-23). Yamaha **reface CP** (2015) je malé stage piano
se šesti typy (Rd I, Rd II, Wr, Clv, Toy, CP) a řetězcem efektů s přepínači:
DRIVE, TREMOLO / WAH, CHORUS / PHASER, D.DELAY / A.DELAY, REVERB. PicoFaceCP
ho napodobuje vzorkovým enginem **mda-EPiano** (Paul Kellett, David Robillard)
s šesti sadami vzorků a vlastním řetězcem efektů podle manuálu reface CP.

### Soubory a původ

- Engine: `src/synth/refacecp/picofacecp/` – PicoFaceCP z PicoVintageSynthCollection
  (Michi71, GPL-3.0-or-later, commit 523cf0d): `src/mdaEPiano.cpp`,
  `include/mdaEPiano.h` (port mda-EPiano, GPL-3.0-or-later), `effects/*.h`
  (řetězec efektů, `RefaceCpChain`), `include/presets.h` (struktura presetu);
  bez UI, MIDI vrstvy reface, IPC, úložiště a sad vzorků.
- **Vzorky:** jen **Rd I** jsou vzorky mda-EPiano. Bere se originál
  `mdaEPianoData.h` z **mda-lv2** (stejný jako engine ePiano, `-idirafter`
  kvůli jinému `mdaEPiano.h` v mda-lv2), ne „předpečená“ kopie PicoFaceCP:
  ta je jen originál + crossfade smyček mda (ověřeno `tests/pico/check_refacecp_data.py`,
  2 vzorky ±1 LSB), crossfade proto dělá konstruktor jako mda-lv2.
- **Sady Rd II, Wr, Clv, Piano a CP** (`*Data.h`, `*Keygroups.h`, celkem 3 MB)
  autor kolekce vyrobil z nahrávek, jejichž **původ nezná** (volně dostupné
  zdroje z internetu, část nahraná z emulátoru, `tools/cp_sampleprep/README.md`)
  a nahrávky nešíří; hlavičky nesou SPDX GPL-3.0-or-later. **Do gitu ani do
  releasu se nedávají:** `tests/pico/make_refacecp_sets.py` je ze ZIPu snapshotu
  (`archive\src\picovintage\`) převede beze změny do souborů `Rd_II.bin`,
  `Wr.bin`, `Clv.bin`, `Pno.bin`, `CP.bin` (hlavička `RCPS`, tabulka keygroup,
  int16 32 kHz) a `tools/install_banks.py` je zapíše do `out\sdcard\refacecp\`
  a `out\win\refacecp\` (popis `sdcard/refacecp/README.txt`). Chybějící sada
  hraje Rd I (log: „n of 5 sample sets found“).
- Úpravy (označené `ACRSynth:`): `mdaEPiano.h` vždy „host build“ (bez Pico SDK)
  a `getActiveVoices()`; `mdaEPiano.cpp` crossfade dat mda-lv2, uvolnění hlasů
  v destruktoru, nenačtená sada → Rd I; `mdaEPianoInstruments.h` tabulka typů
  bez dat (plní ji obal z karty); `reface_cp_fx.h` a `dsp_reverb.h` délky
  bufferů chorusu, delaye a dozvuku pro 96 kHz (byly pro 44,1 kHz); efekty
  v **`namespace picofacecp`** – Aeolus má globální `class Reverb` s neinline
  metodami stejných jmen (`Reverb::init(float)`), linker by jinak mohl spojit
  špatnou funkci (ODR).
- Engine potřebuje **C++17** (statické `constexpr` pole v `dsp_reverb.h`).
- Obal: `include/synth/refacecpsynth.h`, `src/synth/refacecpsynth.cpp`
  (`CRefaceCPSynth`; engine počítá bloky po 16 vzorcích na výstupním kmitočtu,
  int16 → float → řetězec efektů → hlasitost a měkký limiter).

### Presety a hraní

- **Bez variant**, 16 presetů (program change 0–15): **typy piana** Rd I, Rd II,
  Wr, Clv, Piano, CP (efekty vypnuté, dozvuk 15 %), **7 továrních presetů
  PicoFaceCP** (Rd II Chorus, Phaser Rd, Wurli Trem, Funky Clv, Piano Hall,
  CP Delay, Space Rd; reface CP presety nemá) a **3 kombinace navíc** (Rd I Pan
  Trem – stereo tremolo suitcase, Wr Drive, Clv Phaser). Preset nastaví typ,
  parametry mda a celý řetězec efektů.
- **Piano místo Toy:** šestý typ PicoFaceCP je akustické piano (Pno), reface CP
  má Toy piano. Displej ukazuje skutečně hraný typ („CP Rd I“ při chybějící sadě).
- **Omni**, velocity (3 vrstvy vzorků, hranice 48 / 80), 64 hlasů (`refacecp_voices`,
  1–96; krade se nejtišší), pitch bend ±2 půltóny, CC 64 / 66 sustain, CC 67
  soft pedál (velocity × 3/4), CC 7 hlasitost, CC 11 expression, CC 1 = hloubka
  tremola / wah (jako reface CP), CC 120 / 121 / 123.
- CC podle reface CP (Data List): 80 typ (6 zón), 81 drive, 17 / 85 / 88
  přepínače trem-wah / chorus-phaser / delay (0–42 vypnuto, 43–85 A, 86–127 B),
  18 / 19 hloubka / rychlost trem-wah, 86 / 87 hloubka / rychlost chorus-phaser,
  89 / 90 hloubka / čas delaye, 91 dozvuk. Navíc (ACRSynth) parametry mda:
  74 treble, 71 hardness, 75 decay, 72 release. SysEx reface CP (blok TG) obal
  nepodporuje; tremolo je jako u reface CP podle typu auto-pan (Rd, CP) nebo
  amplitudové (Wr, Clv, Piano).

### Knoby a táhla

K1 typ (80), K2 drive (81), K3 / K4 hloubka / rychlost trem-wah (18 / 19),
K5 / K6 hloubka / rychlost chorus-phaser (86 / 87), K7 hloubka delaye (89),
K8 dozvuk (91); táhla F1 / F2 / F3 přepínače trem-wah / chorus-phaser / delay
(17 / 85 / 88, dole vypnuto, uprostřed A, nahoře B), F4 čas delaye (90),
F5 treble (74), F6 hardness (71), F7 decay (75), F8 release (72), F9 hlasitost (7).

### Úrovně, zátěž a RAM

- Akord C-E-G-C (velocity 100) všech 16 presetů se sadami: špičky 0,165–0,931
  (medián 0,349; Wr Drive 0,93), bez clippingu; jen Rd I: 0,216–0,925.
  Ladění A4 všech typů −3 až −10 centů (mda náhodné rozladění 0,146 a nahrávky).
  Vzorky clavinetu (A3, A4, D5…) mají silnou složku o **oktávu níž** – v datech
  PicoFaceCP (`check_refacecp_data.py`), ověřit poslechem.
- RAM: řetězec efektů **345 kB** (delay 500 ms a dozvuk pro 96 kHz), hlasy
  a programy ~7 kB, sady z karty **3,0 MB**; data Rd I (845 kB) jsou v kernelu.
- CPU na PC (s na 1 s zvuku, 48 kHz, Space Rd: chorus, delay, dozvuk): ticho
  0,0045, 1 hlas 0,005, **64 hlasů 0,033**; odhad Pi 3 (×10, jako u Juna)
  **~35 % jádra** při plné polyfonii, běžné hraní (do 16 hlasů) kolem 10 %.

### Rozdíly proti reface CP / PicoFaceCP

- Proti reface CP: vzorky místo modelování (Yamaha SCM), Piano místo Toy,
  128 → 64 hlasů (nastavitelné do 96), bez looperu, bez SysEx a oktávového
  přepínače (transpozice je na klávesnici), presety navíc.
- Proti PicoFaceCP: bez menu, displeje a úložiště nastavení; ovládání MIDI
  a knoby, sady vzorků z karty místo firmwaru, výstup na kmitočtu hostitele
  (48 kHz) místo 44,1 kHz, předzesílení (pre-gain) zůstává 1,0.
- **Při poslechu porovnat** s enginem **ePiano** (mda-EPiano, Rd I jsou stejné
  vzorky) – viz `TODO_PICO.md`.

## OB-X – Oberheim OB-X (PicoFaceOB, OB-Xf)

Nástroj `obx` (2026-12-23). Oberheim **OB-X** (1979) je polyfonní analogový
syntezátor se 4, 6 nebo 8 hlasovými kartami: na hlas dva oscilátory (pila,
obdélník s PWM, sync, křížová modulace), 2pólový filtr (stavová proměnná),
obálky filtru a VCA, společné LFO a „slop“ – rozptyl ladění a parametrů mezi
hlasy. PicoFaceOB je port hlasu **OB-Xf** (Surge Synth Team, nástupce OB-Xd)
s vlastní alokací hlasů a parametry podle `SynthEngine` OB-Xf. Engine **OB-Xd**
(22) zůstává samostatný a beze změny.

### Soubory a původ

- Engine: `src/synth/obx/picofaceob/` – PicoFaceOB z PicoVintageSynthCollection
  (Michi71, GPL-3.0-or-later, commit 523cf0d): `include/obxf/*.h` (soubory OB-Xf
  s původní hlavičkou © Surge Synth Team / OB-Xd, GPL-3.0-or-later, a blokem
  „PORTED FOR PicoFaceOB“), `ObxfPort.h` (náhrady JUCE a rychlé `tan` / `atan` /
  `exp2`), `OB_Engine.h/.cpp` (alokace hlasů, parametry, render), `ob_params.h`
  (49 parametrů s CC), `ob_presets.h` (351 továrních patchů); bez UI, IPC a úložiště.
- **Patche:** `ob_presets.h` vygeneroval autor kolekce nástrojem
  `tools/ob_fxp_to_presets/` z továrních patchů OB-Xf (`.fxp` v repozitáři OB-Xf;
  podle hlavičky „largely CC0“, autor a licence u každého patche v `.fxp`); 137
  z 488 vynechal (dvě LFO, ladění, transpozice). Šíří se jako součást GPL kolekce,
  jednotlivé licence `.fxp` neověřeny (OB-Xf nestažen, viz `TODO_PICO.md`).
- Úpravy (označené `ACRSynth:`): vše v **`namespace picofaceob`** – OB-Xd má
  vlastní `juce::Random`, `juce::jmax` a třídy hlasu stejných jmen, linker by
  jinak spojil cizí inline funkce (ODR); `MAX_VOICES` z makra
  `PICOFACEOB_MAX_VOICES`, výchozí **8** (PicoFaceOB 6).
- Engine potřebuje **C++17** (inline proměnné v `ob_params.h` / `ob_presets.h`).
- Obal: `include/synth/obxpicosynth.h`, `src/synth/obxpicosynth.cpp`
  (`CObxPicoSynth`; engine běží přímo na výstupním kmitočtu, mono výstup na oba
  kanály, zeslabení 0,4, měkký limiter).

### Varianty, presety a hraní

- **Varianta = kategorie** továrních patchů OB-Xf (18: Atmospheres, Basses, Bells,
  Brass, Drums, FX, Guitars, Keys, Leads, Mallets, Organs, Pads, Percussion,
  Plucks, Soundscapes, Strings, Voices, Winds), **preset = patch** (název až 15
  znaků z OB-Xf). Start: první patch kategorie Brass („Accented“).
- Program change jako PicoFaceOB: patch = banka (CC 32) × 128 + program v celé
  tabulce 351 patchů (CC 0 se ignoruje), kategorie se nastaví podle patche.
- **Omni**, velocity, 8 hlasů (kradení nejtiššího uvolněného, jinak round robin),
  pitch bend ±2 (CC 85 přepne na ±12, jako přepínač Narrow / Broad), CC 1 vibrato
  navíc k LFO, CC 64 sustain, CC 7 hlasitost a CC 11 expression obalu, CC 120 /
  121 / 123. Ostatní CC podle tabulky `ob_params.h`: osc 102–113, 70, 84, 24, 25,
  75; filtr 74, 71, 114–118, 27–29; obálka filtru 76–79, 20–23; VCA 73, 80, 81, 72;
  LFO 92–95, 119, 26; portamento 5, slop 86, hlasitost patche 87. SysEx ne.

### Knoby a táhla

K1 cutoff (74), K2 rezonance (71), K3 obálka filtru (115, střed = 0, bipolární),
K4 decay filtru (77), K5 attack (73), K6 release (72), K7 rozladění osc 2 (104),
K8 rychlost LFO (92); táhla F1 / F2 úroveň osc 1 / 2 (102 / 103), F3 šum (111),
F4 šířka pulzu (70), F5 multimode (117), F6 LFO → výška (94), F7 LFO → cutoff
(119), F8 portamento (5), F9 hlasitost (7).

### Úrovně, zátěž a RAM

- Akord C-E-G-C (velocity 100, 2 s) všech 351 patchů: patche OB-Xf jsou hlasité
  (bez zeslabení medián špiček 0,85, řada v limiteru) → obal ×0,4: medián 0,36,
  max 1,0 v limiteru (Expanded), min 0,008 (JX E. Piano 1); bez NaN.
- RAM: objekt engine **43 kB** (8 hlasů), tabulka patchů 69 kB v kernelu.
- CPU na PC (s na 1 s zvuku, 48 kHz, Accented): ticho 0,001, 1 hlas 0,007–0,010,
  **6 hlasů 0,035, 8 hlasů 0,048**, 12 hlasů 0,079, 16 hlasů 0,14; odhad Pi 3 (×10)
  **~50 % jádra** při 8 hlasech. PicoFaceOB naměřil na RP2350 74 % při 6 hlasech
  (44,1 kHz). Při přetížení na Pi snížit `PICOFACEOB_MAX_VOICES` na 6.

### Rozdíly proti OB-X / PicoFaceOB / OB-Xf

- Proti OB-X: mono výstup (originál má panoramu hlasů), bez programátoru
  a pamětí OB-X (tovární patche OB-Xf), filtr navíc 4pólový / Xpander (OB-Xa / OB-8).
- Proti PicoFaceOB: 8 hlasů místo 6, ovládání MIDI a knoby místo enkodérů,
  výstup na kmitočtu hostitele (48 kHz) místo 44,1 kHz, kategorie jako varianty.
- Proti OB-Xf: bez modulační matice, unisona, panoramy, druhého LFO, MPE,
  převzorkování a ladicích tabulek (viz README PicoFaceOB).
- **Při poslechu porovnat** s enginem **OB-Xd** (22; předchůdce OB-Xf, 6–8 hlasů,
  vlastní programy) – viz `TODO_PICO.md`.

## reface YC – Yamaha reface YC (PicoFaceYC)

Nástroj `refaceyc` (2026-12-23). Yamaha **reface YC** (2015) jsou malé „combo“
varhany: devět stop (páček) 16' … 1' v 7 polohách (0–6) a pět typů varhan –
**H** (tónová kola, Hammond), **V** (Vox Continental), **F** (Farfisa), **A** (Ace
Tone) a **Y** (Yamaha YC) – k tomu perkuse (2. / 3. harmonická, délka), vibrato /
chorus, zkreslení, rotační reproduktor (vyp., stop, pomalu, rychle) a dozvuk.
PicoFaceYC je vlastní engine autora kolekce napsaný podle konceptů setBfree /
OpenB3, bez převzatého kódu.

### Soubory a původ

- Engine: `src/synth/refaceyc/picofaceyc/` – PicoFaceYC z PicoVintageSynthCollection
  (Michi71, GPL-3.0-or-later, commit 523cf0d), header-only: `include/yc_engine/`
  (`yc_core` stav a parametry, `yc_tonegen` hlasy se 9 stopami nad jednou
  wavetable, `yc_wavetable` + `yc_lut_data` 5 tvarů vln a tabulky, `yc_percussion`,
  `yc_vibrato`, `yc_fx` zkreslení, `yc_rotary`, `yc_reverb` Freeverb-like,
  `yc_engine` API), `effects/ram_hot.h`, `LICENSE`. Bez UI, MIDI a USB vrstvy
  (`midi_reface.cpp` a `YC_Synth_Bridge` jsou přepsané v obalu).
- Úprava (označená `ACRSynth:`): `YC_MAX_VOICES` z makra `PICOFACEYC_MAX_VOICES`
  (výchozí 16 jako PicoFaceYC; host test měří 32 / 64).
- Engine potřebuje **C++17** (inline proměnné tabulek), v obalu se vkládá přes
  `-isystem` (převzatý kód bez varování). Jména `yc_*` v projektu nekolidují.
- Obal: `include/synth/refaceycsynth.h`, `src/synth/refaceycsynth.cpp`
  (`CRefaceYCSynth`). Engine počítá **pevně na 44,1 kHz** (`YC_SAMPLE_RATE`
  v konstantách rotary, perkuse, délkách linek) → obal ho nechává na 44,1 kHz
  a převzorkuje na výstup Hermitem (4 body); bloky po 64 vzorcích, stereo
  z rotary, ×0,5 a měkký limiter.

### Varianty, presety a hraní

- Bez variant. reface YC **nemá paměti** – presety jsou **registrace ACRSynth**
  (vlna, stopy, perkuse, vibrato / chorus, rotary, zkreslení, dozvuk; 14):
  H Jazz 888, H Full Organ, H Gospel, H Ballad, H Rock Drive, H Perc 2nd,
  H Mellow Flute, V Combo, V Bright Combo, F Lead, F Full, A Transistor, Y Combo,
  Y Spacey. Program change 0–13 = registrace (originál program change nemá).
- **Omni**, 16 hlasů (nejstarší se krade), pitch bend ±2. Velocity mění hlasitost
  hlasu (vlastnost PicoFaceYC; skutečný reface YC je bez dynamiky, viz TODO).
- CC jako Data List reface YC (`midi_reface.cpp`): 80 vlna (5 rozsahů), 102–110
  stopy 16' … 1' (7 rozsahů), 111 perkuse zap., 112 typ, 113 délka, 79 vibrato /
  chorus, 77 hloubka, 18 zkreslení, 19 rotary (≤ 32 vyp., ≤ 64 stop, ≤ 95 pomalu,
  jinak rychle), 91 dozvuk; CC 1 ≥ 64 rotary rychle, jinak pomalu (jako modulační
  kolo reface YC); 7, 11, 64; 120 / 123 / 126 / 127 noty vyp.; 121 bend na střed,
  expression naplno, sustain vyp. SysEx (blok TG reface YC) zatím ne.

### Knoby a táhla

Táhla **F1–F9 = stopy 16', 5 1/3', 8', 4', 2 2/3', 2', 1 3/5', 1 1/3', 1'** (CC
102–110, jako u Hammondu: nahoře naplno). Knoby: K1 vlna (80), K2 vibrato /
chorus (79), K3 jeho hloubka (77), K4 perkuse zap. (111), K5 typ perkuse (112),
K6 rotary (19), K7 zkreslení (18), K8 dozvuk (91).

### Úrovně, zátěž a RAM

- Akord C-E-G-C (velocity 100, 2 s) 14 registrací: bez zeslabení medián špiček
  0,89 (plné registrace v limiteru) → obal ×0,5: min 0,15, medián 0,46, max 0,55.
- RAM: objekt engine **27 kB** (16 hlasů; vibrato 2 kB, dozvuk 23 kB), tabulky
  vln a LUT 188 kB v kernelu, aktivní vlna 8 kB.
- CPU na PC (s na 1 s zvuku, 48 kHz, H Full Organ = 9 stop, rotary, zkreslení,
  dozvuk, včetně převzorkování): 1 hlas 0,005–0,007, **16 hlasů 0,030**, 32 hlasů
  0,058, 64 hlasů 0,11; odhad Pi 3 (×10) **~30 % jádra** při 16 hlasech.
  Proto zůstává 16 hlasů (reface YC má 128); víc jen překladem s
  `PICOFACEYC_MAX_VOICES`.

### Rozdíly proti reface YC / PicoFaceYC

- Proti reface YC: 16 hlasů místo 128, bez looperu / efektů paměti (YC nemá),
  velocity mění hlasitost, bez SysEx a bez přepínače octave na panelu (parametr
  `YC_PARAM_OCTAVE` je v enginu, CC nemá).
- Proti PicoFaceYC: ovládání MIDI a knoby místo enkodérů a GUI, registrace jako
  presety, převzorkování 44,1 → 48 kHz.
- **Při poslechu porovnat** s enginy **Hammond** (17, setBfree: tónová kola,
  Leslie, perkuse) a **Combo** (16, Vox / Farfisa) – viz `TODO_PICO.md`.

## Mellotron – Mellotron M400S (PicoFaceMT)

Nástroj `mellotron` (2026-12-23). **Mellotron** (od 1963, M400 od 1970) jsou
klávesy, kde každá klávesa pouští vlastní pásek s nahrávkou (asi 8 s); M400S má
tři stopy vedle sebe (A / B / C) a volič mezi nimi. PicoFaceMT je vlastní engine
autora kolekce: smyčkované pásky, společný capstan (wow a flutter), tah pásku při
stisku, omezená délka pásku s návratem pružinou, cvaknutí klávesy, saturace pásku
a tónový filtr; mono.

### Soubory a původ

- Engine: `src/synth/mellotron/picofacemt/` – PicoFaceMT z PicoVintageSynthCollection
  (Michi71, GPL-3.0-or-later, commit 523cf0d): `include/mello/engine.h`, `bank.h`,
  `src/engine.cpp`, `src/mello_click.cpp` (nahrávka cvaknutí klávesy, 3,5 kB,
  CC BY 4.0 jako pásky), `LICENSE`. Adaptér `MT_Instrument.cpp` (MIDI, GUI)
  je přepsaný v obalu.
- **Pásky nejsou v gitu ani v kernelu:** 10 pásků Mellotronu M400S (nahrávky
  **Taijiguy**, **CC BY 4.0**) se čte za běhu z **týchž sad WAV jako engine Tape**
  (`tape/<pásek>/<nota>.wav`, 16 bitů mono 22 050 Hz, kořenová nota a smyčka
  v bloku `smpl`, `CREDITS.txt` s atribucí), které na kartu dává
  `tools/install_banks.py` (`tests/tape/make_ccby_sets.py` ze snapshotu kolekce).
  Engine Tape se nemění; obě složky jsou jedna (`[pico] mellotron_path` =
  `[tape] path` = `tape`).
- Úprava (označená `ACRSynth:`): `kBank` / `kBankSize` v `bank.h` jsou
  ukazatel a počet, které obal nastaví po načtení pásek (místo generované tabulky
  `mello_bank.cpp` a dat `mello_*.cpp` 22 MB zdrojáku).
- Obal: `include/synth/mellotronsynth.h`, `src/synth/mellotronsynth.cpp`
  (`CMellotronSynth`). Načítání: pro každý pásek (pořadí a názvy jako PicoFaceMT)
  nahrávky G2 … G5 podle kořene, ze souboru jen data do konce smyčky + 1 vzorek
  (rozvinutá smyčka sady Tape se dál nečte), rozsahy kláves po třech od G2 jako
  PicoFaceMT (horní mez F5). Chybí-li sady, je nástroj „Mellotron N/A“ s textem
  „Tapes WAV -> tape/“. Engine běží na kmitočtu výstupu (bez převzorkování),
  ×0,6 a měkký limiter, mono na oba kanály.

### Varianty, presety a hraní

- Bez variant. **Preset = pásek na stopě A** (10: Gc3 Brass, M300A Violins,
  M300B Violin, M400 Cello, M400 Cmb Choir, M400 String Section, M400 Woodwind2,
  MKII 3 Violins, MKII Brass, MKII Flute); výběr presetu dá volič na A. Po startu
  rámeček M400: A MKII Flute, B MKII 3 Violins, C M400 Cello.
- **Omni**, 16 hlasů (volič mezi dvěma stopami = 2 hlasy na klávesu), klávesy
  G2–F5 (43–77), pitch bend ±2, program change 0–9 = pásek na stopě A.
- CC jako PicoFaceMT: 3 volič stop (A, A+B, B, B+C, C), 7 hlasitost, 12 / 13 wow /
  flutter, 71 saturace, 72 / 73 doznění / náběh, 74 tón, 64 sustain, 120 / 123.
  Navíc ACRSynth (v PicoFaceMT jen v GUI): 14 / 15 / 16 pásek na stopě A / B / C
  (0–127 rozdělené na 10 pásek), 75 cvaknutí, 76 tah pásku, 77 citlivost na
  velocity, 78 omezení délky pásku (≥ 64 = 8 s), 79 návrat pásku, 121 bend a sustain.

### Knoby a táhla

Knoby: K1 volič stop (3), K2 tón (74), K3 saturace (71), K4 wow (12), K5 flutter
(13), K6 náběh (73), K7 doznění (72), K8 cvaknutí (75). Táhla: F1–F3 pásek na
stopě A / B / C (14–16), F4 tah pásku (76), F5 velocity (77), F6 návrat (79),
F7 délka pásku (78), F9 hlasitost (7).

### Úrovně, zátěž a RAM

- Akord C-E-G-C (velocity 100, 2 s) 10 pásek: bez zeslabení medián špiček 0,65
  → obal ×0,6: min 0,36, medián 0,39, max 0,43.
- RAM: **7,8 MB** (10 pásek po 0,72–0,78 MB) + engine několik kB; načítá se při
  výběru nástroje (jako sady reface CP).
- CPU na PC (s na 1 s zvuku, 48 kHz, volič A+B): 1 klávesa (2 hlasy) 0,0013,
  **8 kláves (16 hlasů) 0,0033**; odhad Pi 3 (×10) **~3–4 % jádra**.

### Porovnání s enginem Tape

- **Tape** (vlastní engine ACRSynth) hraje celé sady (každá klávesa vlastní
  vzorek, max. 12 s, i jiné sady než Mellotron), s šumem pásku a rozladěním kláves;
  smyčky nezná (proto `make_ccby_sets.py` smyčku rozvine do 12 s).
- **Mellotron (PicoFaceMT)** čte tytéž soubory, ale hraje **smyčky** ze `smpl`
  (nekonečně dlouhý tón, nebo 8 s s CC 78), má **tři stopy a volič** (prolínání
  dvou pásek), tah pásku, návrat pružinou, cvaknutí klávesy a nahrávky jen
  po třech klávesách (transpozice nejvýš ±2 půltóny).
- **Při poslechu porovnat** oba enginy se stejnými pásky – viz `TODO_PICO.md`.

## RD – Roland MKS-20 / MK-80 (PicoFaceRD)

Nástroj `rd` (2026-12-23). **Roland MKS-20** (1986, pianový modul, zvuk RD-1000 /
RD-300) a **Rhodes MK-80** mají syntézu **SA**: vzorky v ROM se přehrávají po
částech (10 na hlas) s obálkami, které čip počítá po rozích. PicoFaceRD (Michi71)
firmware neemuluje: z ROM si předem vytáhne pro každou notu popis částí (balíček
`.rdp`) a hraje ho vlastním přehrávačem s aritmetikou obálek a interpolací čipu
(odvozeno z rdpiana a MAME, jen jako reference). Za ním efekty „vintage“: stupeň
DAC, basy / výšky, BBD chorus, phaser a tremolo.

### Soubory a původ

- Engine: `src/synth/rd/picofacerd/` – PicoFaceRD z PicoVintageSynthCollection
  (Michi71, GPL-3.0-or-later, commit 523cf0d): `include/rd_engine/rd_new_engine.h`,
  `rd_types.h`, `rom_tables.h`, `include/rd_effects.h`, `rd_params.h`, `rd_cc_map.h`,
  `src/rd_new_engine.cpp`, `src/rd_effects.cpp`, `effects/ram_hot.h`, `LICENSE`.
  Most `RD_Synth_Bridge_v2.cpp` a `RD_Midi.cpp` jsou přepsané v obalu.
- Úprava (označená `ACRSynth:`): tabulky čipu a banky vzorků v `rom_tables.h` jsou
  ukazatele (v kolekci pole v blobu ROM přilinkovaném do firmwaru).
- **ROM uživatele, ne v gitu ani na SD:** tytéž soubory jako engine **MKS-20 (54)**
  ve stejné složce (`[pico] rd_path` = `[mks20] path` = `mks20`, seznam
  v `mks20/README.txt`). Stačí jedna kompletní sada (MKS-20 nebo MK-80).
- **Převod za běhu** (`include/synth/rdpicodata.h`, `src/synth/rdpicodata.cpp`,
  `CRDPicoData`, bez Circle) místo offline skriptů `tools/rd_extract/` (převzaté
  beze změny jako reference, viz jejich README): rozházení adres a dat programové
  ROM a IC18 (tabulky z `rd_descramble.py`), banky vzorků po 4 B (exp, delta,
  znaménka) z dekódování vln **SoundChipu enginu 54** (nové gettery `ACRSynth:`
  v `include/synth/mks20/sound_chip.h`) a jeho tabulky phase_exp / samples_exp
  (totéž, co `rd_chip_tables.bin.xz`), balíček `.rdp` patche při jeho výběru
  (`rd_make_packs.py` + `rd_parse.py`). Nic se nezapisuje na kartu.
- Obal: `include/synth/rdpicosynth.h`, `src/synth/rdpicosynth.cpp` (`CRDPicoSynth`).
  Chybí-li ROM, je nástroj „RD N/A“ s textem „MKS-20 ROMs -> mks20/“.

### Varianty, presety a hraní

- Bez variant. **Preset = patch** nalezených modelů: MKS-20 Piano 1–3, Harpsichord,
  Clavi, Vibraphone, E-Piano 1–2; MK-80 Classic, Special, Blend, Contemporary,
  A.Piano 1–2, Clavi, Vibraphone (8 nebo 16). Program change 0–15 (mod 16; patch
  chybějícího modelu se ignoruje).
- Patch běží na svém kmitočtu **20 kHz (16 hlasů) nebo 32 kHz (10 hlasů)** jako
  čip SA, efekty na stejném kmitočtu, pak převzorkování na výstup (Hermite).
- **Omni**, noty mimo 21–108 se přeloží o oktávy, pitch bend ±2 půltóny, CC 64
  sustain (puštěné klávesy se odloží jako v mostu PicoFaceRD).
- CC podle `rd_cc_map.h`: 92 / 93 / 95 tremolo / chorus / phaser zap. (≥ 64),
  102 / 103 chorus rychlost / hloubka, 104 / 105 tremolo, 106 / 107 basy / výšky,
  108 hlasitost, 109 filtr DAC, 110 / 111 phaser, 94 ladění ±50 centů; navíc
  ACRSynth CC 7 hlasitost (jako 108), 120; 121 sustain a bend na střed, 123.

### Knoby a táhla

Knoby: K1 basy (106), K2 výšky (107), K3 chorus zap. (93), K4 / K5 rychlost /
hloubka chorusu (102 / 103), K6 tremolo zap. (92), K7 / K8 rychlost / hloubka
tremola (104 / 105). Táhla: F1 phaser zap. (95), F2 / F3 rychlost / hloubka
phaseru (110 / 111), F4 filtr DAC (109), F5 ladění (94), F9 hlasitost (7).

### Ověření, zátěž a RAM

- **ROM nejsou k dispozici** (ani u enginu 54). Převod ověřuje host test na
  syntetické sadě ROM (`tests/pico/make_rd_fake_roms.py`: náhodná data se
  strukturou, kterou čte `rd_parse.py`, zapsaná rozházeně): **všech 16 balíčků
  `.rdp`, 3 banky a obě tabulky čipu jsou bajt po bajtu shodné** s originálními
  skripty `tools/rd_extract`.
- RAM: **2,1 MB** dat (program 8 kB, 2× IC18 128 kB, 3 banky po 512 kB, tabulky
  320 kB) + balíček vybraného patche (30–55 kB) + engine; celkem 2,3 MB na haldě.
  Jen MK-80: 1 MB. Při načtení se dočasně navíc alokuje SoundChip (~1,1 MB).
- CPU na PC (s na 1 s zvuku, 48 kHz, náhodná data – plné řetězce částí):
  20 kHz patch 16 hlasů **0,025**, 32 kHz patch 10 hlasů **0,026**; odhad Pi 3
  (×10) **~25 % jádra**.
- Úrovně: s náhodnými daty bez vypovídací hodnoty; trim 0,5 jako most PicoFaceRD,
  `OutputGain` 1,0 – **doladit s ROM** (TODO).

### Porovnání s enginem MKS-20 (54)

- **MKS-20 (54)** emuluje celý přístroj: procesor HD63701 s **originálním
  firmwarem** a čip SA podle křemíku (librdpiano). Věrnost nejvyšší (firmware
  sám přiděluje hlasy, počítá velocity a sustain), ale **odhad Pi 3 víc než jedno
  jádro** při plné polyfonii. Efekty: SpaceD chorus a tremolo jednotky, jas.
- **RD (PicoFaceRD)** firmware neemuluje: popisy not se vytáhnou z ROM předem
  a přehrávač je hraje s aritmetikou čipu; je **asi 10–20× lehčí** (~25 % jádra),
  přidává vlastní efekty (phaser, basy / výšky, stupeň DAC) a ladění. Odchylky
  od originálu mohou být v přidělování hlasů a v detailech obálek.
- Oba čtou **tytéž ROM ze stejné složky** `mks20/`; engine 54 zůstává beze změny
  (jen čtecí gettery v jeho `SoundChip`).
- **S ROM porovnat poslechem** a změřit zátěž na desce – viz `TODO_PICO.md`.

## Minimoog – Moog Minimoog Model D (PicoFaceMD)

Nástroj `minimoog` (2026-12-23). **Moog Minimoog Model D** (1970) je monofonní
analogový syntezátor. PicoFaceMD (Michi71) ho skládá podle manuálu a schématu
po sekcích panelu: tři oscilátory (rozsah LO–2', 6 tvarů, polyBLEP), šum bílý /
růžový, **přebuzený mixér** s cestou zpětné vazby (výstup zpět na vstup jako
u originálu), **tranzistorový ladder** 24 dB/okt (Krajeski / Huovilainen, saturace
uvnitř smyčky), dva generátory kontury (attack / decay / sustain, přepínač Decay),
glide, modulační mix osc 3 ↔ šum, drift, výstupní stupeň a tón A-440. Navíc
volitelné efekty (chorus, delay, reverb; tovární presety je mají vypnuté).

### Soubory a původ

- Engine: `src/synth/minimoog/picofacemd/` – PicoFaceMD z PicoVintageSynthCollection
  (Michi71, GPL-3.0-or-later, commit 523cf0d): `include/moog/*.h` (osc, ladder, env,
  dsp, voice, params, presets, fx, defs) a `src/moog.cpp`, `moog_voice.cpp`,
  `moog_params.cpp`, `moog_presets.cpp`, `moog_fx.cpp`, `LICENSE`. Ladder je
  z BelaMiniMoogEmulation (autor bez autorských práv). Beze změny; most
  `MD_Synth_Bridge.cpp` a `MD_Midi.cpp` jsou přepsané v obalu, GUI nepřevzato.
- Překlad s `-DMOOG_HOST_BUILD -DSAMPLES_PER_BUFFER=64` (jako Solina), C++17, `-w`.
- Obal: `include/synth/minimoogsynth.h`, `src/synth/minimoogsynth.cpp`
  (`CMinimoogSynth`). Engine běží na **44,1 kHz** (zpožďovací linky efektů jsou
  dimenzované na `SAMPLING_RATE`), převzorkování na výstup Hermite jako reface YC.
  Žádná data na SD.

### Varianty, presety a hraní

- Bez variant. **Preset = panel** (25 továrních: Fat Bass, Lead Solo, Taurus Bass,
  Brass, Funk Bass, Flute, Whistle, String Pad, Hard Lead, Wobble Bass, Vibrato Lead,
  Percussion, Snare, Wind, Organ, Clav, Sub Bass, Growl Bass, Reso Sweep, Bell, Space
  Drone, Trumpet, Detune Stack, Sixth Source, Shine On); program change mod 25.
- **Omni, mono:** zní **nejnižší** držená klávesa, kontury se při legatu znovu
  nespouštějí (single trigger, jako originál); velocity se ignoruje (gate).
  Celý rozsah MIDI not. Pitch bend v rozsahu ovladače Bend (výchozí ±2).
- CC = tabulka panelu PicoFaceMD (`moog_params.cpp`): 3 tune, 5 glide, 65 glide
  zap., 9 mod mix, 1 mod kolo, 14 osc mod, 15 osc 3 kbd, 20 bend; 21–28 rozsahy,
  tvary a ladění osc 1–3; 29 / 30 / 31 / 85 / 86 hlasitosti osc 1–3, šumu a zpětné
  vazby, 102–107 jejich zapnutí a barva šumu; 74 cutoff, 71 emphasis, 87 contour,
  108–110 modulace filtru a sledování klávesnice, 88–90 kontura filtru, 73 / 75 / 76
  kontura hlasitosti, 111 decay; 7 hlasitost, 112 A-440; 70 drive, 77 drift, 78 tón,
  113–115 priorita, trigger, oktáva; 116 / 117 sloty efektů, 12 / 13 / 93 / 16
  chorus, 17 / 18 / 19 / 79 delay, 80 / 81 / 91 / 82 reverb. 64 sustain, 120 / 123,
  121 reset ovladačů.

### Knoby a táhla

Knoby: K1 cutoff (74), K2 emphasis (71), K3 contour (87), K4–K6 kontura filtru
attack / decay / sustain (88–90), K7 glide (5), K8 drive (70). Táhla: F1–F3
hlasitost osc 1–3 (29–31), F4 šum (85), F5–F7 kontura hlasitosti attack / decay /
sustain (73 / 75 / 76), F8 mod mix (9), F9 hlasitost (7).

### Úrovně, zátěž a RAM

- Nota C3 1 s všech 25 presetů: min 0,14 (Sixth Source), **medián 0,44**, max 0,60
  bez zeslabení (výstupní stupeň enginu už omezuje) → `OutputGain` 1,0.
- RAM: **259 kB** (objekt `Moog` s linkami efektů), žádná data.
- CPU na PC (s na 1 s zvuku, 48 kHz, dva běhy): Fat Bass 0,011–0,015, Shine On (s efekty) 0,015–0,016;
  engine běží stále (jeden hlas, 2× převzorkování uvnitř), klid ≈ nota. Odhad Pi 3
  (×10) **~10–15 % jádra**.

### Porovnání s Minimoogem v Bristolu (18)

- **Bristol** (engine 18, varianta Minimoog): převzaté jádro Bristolu (oscilátory,
  filtr Huovilainen, obálky) a jeho panel; 60 pamětí bez jmen (`Mini 0`–`Mini 99`),
  priorita **vyšší** noty a nové spuštění obálek u každé noty, velocity,
  CC jen pro hlavní ovladače (cutoff, rezonance, kontura, obálka VCA, osc 3, glide).
  Zátěž mono 7–16 ms na 1 s zvuku na PC.
- **Minimoog (PicoFaceMD)**: novější model podle manuálu – priorita **nejnižší**
  noty a single trigger jako originál, přebuzený mixér a zpětná vazba, saturace ve
  smyčce ladderu, drift, 25 pojmenovaných presetů, **každý ovladač panelu na
  vlastním CC**, volitelné efekty. Zátěž podobná (~11–16 ms).
- **Při poslechu porovnat** oba – viz `TODO_PICO.md`.


