# D-50 – Roland D-50 (LA syntéza, PicoFaceD5)

Engine **51** (`d50`, SysEx `F0 7D 03 33 F7`). Roland D-50 (1987) z MIDI:
lineární aritmetická syntéza – každý hlas má 4 parciály (2 horního a 2 dolního
tónu), parciál je buď **syntetický** (pila / obdélník s PWM, filtr TVF
s rezonancí, obálky TVA/TVF/TVP, LFO), nebo **PCM** (útok nebo smyčka ze
vzorků D-50). Parciály tónu se kombinují v jedné ze 7 **struktur** (S+S,
S*S, P+S, P*S, S*P, P+P, P*P; `*` = kruhový modulátor), za tím je EQ, chorus
(8 typů) a reverb (32 typů D-50).

## Základ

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

## Potřebuje

PCM ROM vlastního D-50 ve složce `d50/` na SD kartě (`[d50] path`), soubory se
poznají podle obsahu (CRC32), název je libovolný:

| Čip | Velikost | CRC32 |
|---|---|---|
| IC30 PCM A | 256 kB | `1461C0FB` |
| IC29 PCM B | 256 kB | `E50599BF` |
| nebo obě za sebou (pozdější desky) | 512 kB | `E2AED2D9` |

Zdvojené výpisy (stejná data dvakrát, např. čtené jako 27C040) se složí.
**Programová EPROM není potřeba** (PicoFaceD5 z ní bere jen názvy vzorků,
ACRSynth je má z tabulky). Bez ROM zůstane engine v menu jako
„Missing D-50 PCM ROMs“, hint „PCM ROMs -> d50/“. ROM nejsou šiřitelné –
nikdy do gitu, `sdcard\` ani `out\sdcard\`. Ve Windows patří do `out\win\d50\`.

Dekódování ROM (podle `d5_rom_convert.py`): slova 16 bitů big-endian,
přeházené bity (`reorder_bits`), znaménko + 15bitová logaritmická velikost
`2^((mag − 32767) / 2048)` → 16bitové vzorky, čip A pak B, 262 144 slov
(512 kB v RAM). Dekóduje se při startu (na PC ~10 ms).

## Banky a presety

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

## Hraní

- **Kanál:** `[d50] channel` 0 = všechny (omni), 1–16. D-50 je monotimbrální.
- **Hlasy:** `[d50] voices` (výchozí 16) not u struktury s jedním tónem
  (whole), jinak polovina na tón (jako D-50: 16 / 8). Při plném počtu se
  ukončí nejstarší držená nota.
- **Governor** (z `D5_Bridge`): nad 92 % zátěže bloku se v každém bloku ukončí
  nejdéle doznívající uvolněný hlas, nad 86 % jednou za 6 bloků. Držené
  klávesy se neruší. Počet ukončených hlasů je v logu se zátěží.
- Engine počítá na **32 kHz** (efekty PicoFaceD5 mají délky zpožďovacích linek
  pro 32 kHz, vzorky D-50 jsou 32 kHz) a výstup se převzorkuje (Hermite) na
  kmitočet výstupu. Za tím soft limiter a `[d50] gain`.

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

## Knoby a táhla

| Knoby K1–K8 | Táhla F1–F9 |
|---|---|
| cutoff (CC 74), rezonance (CC 71), balance U/L (CC 8), chorus (CC 93), reverb (CC 91), typ reverbu (CC 12), portamento (CC 5), rychlost chorusu (CC 76) | hlasitost (CC 7), expression (CC 11), modulace (CC 1) |

## Displej

OLED: řádek 1 název patche, řádek 2 banka, struktura horního tónu a hlasy
(znějící / max), vpravo úroveň výstupu. Log: načtené ROM, banky, a co 10 s
hraní „Render load x % (max y %) with voices active, n voices shed“.

## Nastavení `[d50]`

`gain` (1,0), `path` (`d50`), `channel` (0 = omni), `voices` (1–16, 16).

## Co PicoFaceD5 neumí (proti D-50)

- Tovární patche Rolandu nejsou (nešiřitelné) – banky `.syx` dodá uživatel.
- Vzorky PCM jsou podle tabulky změřené ze zvuku (začátky / smyčky přibližné),
  ne podle tabulky z EPROM.
- Bez režimů Dual / Split / Separate klávesnice v reálném čase jen to, co
  umí patch (key mode z patche), bez joysticku (balance přes CC 8).
- Bez RQ1 (čtení dat), bez uložení editací na SD.
- Float DSP, ne bitově věrná emulace čipů LA32 (jako Munt u MT-32).

## Stav

Viz `TESTS_D50.md` a `TODO_D50.md`. Host test (bez ROM, s falešnou ROM
a syntetickými bankami) a kontrola překladu pro aarch64 prošly; Windows
build v podsession neproběhl (dělá ho hlavní session po sloučení).
**Neověřeno: Windows build a exe, Pi 3 (zátěž!), skutečná ROM D-50 a
skutečné banky**.
