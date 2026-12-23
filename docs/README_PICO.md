# Pico – nástroje PicoVintageSynthCollection (D-50, M1, Solina, Prophet VS, JV-880)

Engine **51** (`TSynth::Pico`, `default_synth = pico`, SysEx `F0 7D 03 33 F7`).
Jeden engine s nástroji kolekce
[PicoVintageSynthCollection](https://github.com/Michi71/PicoVintageSynthCollection)
(Michael Fischer / Michi71, GPL-3.0-or-later): **Roland D-50** (PicoFaceD5),
**Korg M1** (PicoFaceM1), **ARP / Eminent Solina String Ensemble** (PicoFaceSM)
a od 2026-12-22 **Sequential Prophet VS** (PicoFaceVS) a **Roland JV-880**
(PicoFaceJV, lehčí alternativa k emulaci v enginu JV-880); oba přidány postupem
z oddílu „Přidání nástroje“. Od 2026-12-23 **Yamaha reface DX** (PicoFaceDX,
oddíl „reface DX“ na konci).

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

- **Varianta = nástroj** v pořadí tabulky (D-50, M1, Solina, Prophet VS, JV-880, reface DX). **Vybraný
  nástroj je rozvinutý** do svých dosavadních variant: při hrající Solině jsou
  varianty „D-50“, „M1“, „Solina“, „Solina String Machine“, „Solina Phaser“,
  „Solina Mono 1974“, „Prophet VS“; po výběru M1 „D-50“, „M1 Factory“,
  „M1 <banka .syx>“…, „Solina“, „Prophet VS“; po výběru VS „Prophet VS ACRSynth“
  a „Prophet VS <soubor .syx>“…; po výběru JV-880 „JV-880 Preset A“, „JV-880 Preset B“,
  „JV-880 Internal“. Název je „<nástroj> <varianta nástroje>“, bez zdvojení („Solina
  Phaser“, ne „Solina Solina Phaser“).
- **Proč takto:** nástroje × jejich varianty jako pevný seznam by vyžadoval
  znát banky D-50 a M1 bez inicializace (čtení SD karty a ROM všech nástrojů při
  startu). Samotné nástroje bez variant by zase ztratily výběr bank D-50 / M1
  a charakteru Soliny z panelu. Rozvinutí jen vybraného nástroje zachová vše,
  co nástroje uměly, a nevyžaduje nic načítat dopředu. Počet variant se po
  přepnutí nástroje změní (panel ho čte pokaždé znovu).
- **Preset = program vybraného nástroje** (patch D-50 1–64, program / kombinace
  M1 P00–P99 / C00–C99, registrace Soliny 1–10, program VS „NN NAME“, patch
  JV-880 „A11 A.Piano 1“).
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
tabulka „Knoby a táhla MIDI klávesnice“ (řádky Pico: D-50 / M1 / Solina / Prophet VS / JV-880 / reface DX).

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
| `instrument` | `solina` | nástroj po startu: `solina`, `d50`, `m1`, `prophetvs`, `jv880`, `refacedx` |
| `d50_gain`, `d50_path`, `d50_channel`, `d50_voices` | 1,0 / `d50` / 0 / 16 | D-50 (dříve `[d50]`) |
| `m1_gain`, `m1_path`, `m1_voices` | 1,0 / `m1` / 16 | M1 (dříve `[m1]`) |
| `solina_gain`, `solina_channel`, `solina_variant`, `solina_preset` | 1,0 / 0 / 1 / 3 | Solina (dříve `[solina]`) |
| `prophetvs_gain`, `prophetvs_path` | 1,0 / `prophetvs` | Prophet VS (omni, banky `.syx` ve složce) |
| `jv880_gain`, `jv880_path`, `jv880_voices` | 1,0 / `jv880` / 28 | JV-880 (omni, ROM ze stejné složky jako engine JV-880) |
| `refacedx_gain`, `refacedx_path` | 1,0 / `refacedx` | reface DX (omni, hlasy `.syx` ve složce) |

Staré sekce `[d50]`, `[m1]`, `[solina]` se **nečtou** (jednodušší než záložní
čtení; uživatel je neměl v `config\mt32-pi.cfg` změněné). `default_synth = d50 |
m1 | solina` funguje dál: vybere Pico s tím nástrojem (`[pico] instrument`
uvedený v souboru později má přednost). Data na SD kartě zůstala kvůli
zpětné kompatibilitě, kde byla: `d50/` (PCM ROM, banky `.syx`), `m1/`
(`m1rom.bin`, banky `.syx`), `prophetvs/` (volitelné banky `.syx` VS), `jv880/`
(ROM JV-880, sdílené s enginem JV-880); Solina žádná nepotřebuje.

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
  `src/synth/jvpicosynth.cpp` + `src/synth/jvpico/`, `src/synth/refacedxsynth.cpp` +
  `src/synth/refacedx/`.
- Testy: `tests/pico/` (Pico, i se skutečným Prophet VS a JV-880), `tests/d50/`, `tests/m1/`,
  `tests/solina/`, `tests/prophetvs/`, `tests/jvpico/` (jádra nástrojů), deník `docs/TESTS_PICO.md`.

## Stav (2026-12-22)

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
