# ADPCM – arkádový lo-fi sampler (engine 58)

Engine hraje **vzorkové ROM arkádových automatů** na ADPCM / PCM čipech
portovaných z MAME (commit `148ff819`, BSD-3-Clause). Číslo enginu **58**
(`TSynth::Adpcm`, SysEx `F0 7D 03 3A F7`); 57 je Geonkick.

## Čipy

| `chip=` | Čip | Tabulka v ROM | Hlasů na instanci | Kmitočet | Z MAME |
|---|---|---|---|---|---|
| `okim6295` | OKI MSM6295 | fráze (8 B na frázi, 0x000–0x3FF), okno 256 KB | 4 | takt / 132 (`pin7=high`) nebo / 165 | `okim6295.cpp`, `okiadpcm.cpp` |
| `upd7759` | NEC uPD7759 (stand-alone) | hlavička `nn 5A A5 69 55` + offsety / 2, okno 128 KB | 1 | takt 640 kHz, rychlost v hlavičkách bloků | `upd7759.cpp` |
| `msm5205` | OKI MSM5205 / MSM6585 | ne (proud) | 1 | `rate` (8000) | `msm5205.cpp` (12bit dekódování, DAC `bits` 10) |
| `msm6258` | OKI MSM6258 | ne | 1 | `rate` (15625) | `okim6258.cpp` (ořez 10 / 12 bitů, nízký půlbajt první) |
| `ymz280b` | Yamaha YMZ280B (ADPCM) | ne | 1 | `rate` (16000) | `ymz280b.cpp` (`generate_adpcm`) |
| `k053260` / `k053260pcm` | Konami K053260 | ne | 1 | `rate` (16000) | `k053260.cpp` (`KDSC_Voice::play`, s8 akumulátor) |
| `segapcm` | Sega PCM | ne | 1 | `rate` (15625) | `segapcm.cpp` (8bit bez znaménka) |

Porty (`src/synth/adpcm/adpcmchips.cpp`, `include/synth/adpcm/adpcmchips.h`)
jsou bez frameworku MAME (`device_t`, `sound_stream`, `device_rom_interface`):
každý čip dává jeden vzorek na volání ve svém kmitočtu, čtení ROM je
s kontrolou mezí a s oknem banky. Dekódování je beze změny, úpravy jsou
označené `ACRSynth:`. uPD7759 je jen v režimu stand-alone (slave režim
s FIFO od CPU nemá z MIDI smysl).

## Sada ROM

Složka `adpcm/<sada>/` (`[adpcm] path`) – každá podsložka je jedna sada
(varianta enginu). ROM soubory se spojí podle abecedy, nebo v pořadí řádků
`rom=` v `set.txt`. Max. 32 MB na sadu, 64 sad.

`set.txt` (vše volitelné): `chip`, `name`, `clock`, `pin7` (high / low),
`rate`, `bits`, `nibble` (high / low), `rom`. Bez `chip=` se čip pozná z ROM:

1. hlavička uPD7759 → `upd7759`,
2. existuje `samples.txt` → `msm5205`,
3. aspoň polovina nenulových položek tabulky MSM6295 je platná (start
   ≥ 0x400, stop v ROM) → `okim6295`,
4. jinak `msm5205` s úseky mezi výplní.

`samples.txt` (čipy bez tabulky): řádek `offset délka [nota] [kmitočet]
[název…]`, čísla desítkově nebo `0x…`, `-` = výchozí. Bez `samples.txt` se
ROM rozdělí podle výplně: běh ≥ 256 stejných bajtů je mezera, úseky kratší
než 32 B se zahodí (max. 256 vzorků).

Banky: MSM6295 adresuje 256 KB, uPD7759 128 KB. Větší ROM se dělí na okna
(banky), každé s vlastní tabulkou; banku volí CC 103 (jako přepínání bank
ve hrách, které čip po přepnutí resetují – hrající fráze se zastaví).

## Hraní

Presety (mapa not):

| # | Název | Mapování |
|---|---|---|
| 1 | Phrases from C1 | C1 (nota 24) = první fráze: MSM6295 fráze 1 (fráze 0 bývá prázdná), uPD7759 vzorek 0, vzorek 0 ze `samples.txt`; další klávesy další čísla |
| 2 | Phrase = note | číslo fráze = číslo noty |
| 3 | Pitched phrase | jedna fráze (CC 104 = index mezi platnými frázemi) chromaticky, C4 = originální výška |
| 4 | Sample map | noty ze `samples.txt` (jen když tam jsou) |

CC 102 posouvá čísla frází (64 = 0). Neplatná fráze nehraje.

- **Polyfonie** = víc instancí čipu (`voices`, 1–32): MSM6295 hlasy 0–3 jsou
  čip 0, 4–7 čip 1… Start fráze posílá příkazy jako CPU hry: stop hlasu
  (`0x08 << v`), `0x80 | fráze`, `(0x10 << v) | útlum`. uPD7759: reset, port,
  START. Stejná nota znovu = stejný hlas; jinak volný, jinak nejstarší.
- **Velocity:** MSM6295 útlum čipu `round(-40 log10(v/127) / 3)` (0–8 kroků
  po ~3 dB), ostatní čipy zesílení `(v/127)²`.
- **One-shot:** Note Off se ignoruje (fráze dohraje), pokud není release
  (CC 72 / `release`) > 0 nebo preset Pitched (release min. 10 ms).
- **Převzorkování:** každý hlas má vlastní fázi (kmitočet čipu × poměr
  výšky / taktu / pitch bendu ÷ 48 kHz); výstup čipu se drží (bez filtru =
  aliasing DAC), `interpolate = 1` lineárně. uPD7759 běží přímo v taktech
  (`render(krok)` = smyčka `sound_stream_update` z MAME pro jeden vzorek).
- Za mixem (mono, do obou kanálů): **bit crush** CC 77 (12 → 4 bity),
  **filtr** CC 74 (SVF 2 póly Q 0,707, 100 Hz – 18 kHz, 127 = vypnutý,
  výchozí `filter` v Hz), soft limiter obalu.

| Knob | CC | | Táhlo | CC |
|---|---|---|---|---|
| K1 | 74 filtr | | F1 | 7 hlasitost |
| K2 | 76 takt čipu (64 = originál, ±1 oktáva) | | F2 | 11 expression |
| K3 | 77 bit crush | | | |
| K4 | 72 release (0 = one-shot) | | | |
| K5 | 73 attack | | | |
| K6 | 102 posun frází | | | |
| K7 | 103 banka ROM | | | |
| K8 | 104 fráze presetu Pitched | | | |

Dál: program change = preset, pitch bend ±2 půltóny, CC 120 / 123 vypnutí,
CC 121 reset ovladačů, GM / GS reset.

## Displej

OLED: řádek 1 mapa not (preset), řádek 2 čip, poslední fráze a hrající /
všechny hlasy (`OKIM6295 # 12  3/8`). Varianta = název sady (`name=` nebo
složka). Informační displej je společný (engine, varianta, preset, úroveň).
Chybí-li sady: `No ADPCM ROM sets`, v menu `ROM -> adpcm/<set>/`.

## Nastavení `[adpcm]`

`gain` (1,0), `path` (`adpcm`), `set` (podsložka po startu, prázdné = první),
`preset` (1–4), `voices` (1–32, 8), `channel` (0 = všechny), `interpolate`
(0), `filter` (Hz, 0 = vypnutý), `release` (0–127, 0 = one-shot).

## Zátěž

PC (host test, 1 jádro): 32 hlasů 1,7–3 % (MSM6295, uPD7759, YMZ280B, držení
i lineárně, filtr zapnutý). Odhad Pi 3 (~10× pomalejší): ~5 % při 8 hlasech,
~20 % při 32. Ověřit z logu „Render load“.

## Stav (2026-12-23)

Ověřeno host testem `tests/adpcm` na syntetických ROM (viz `TESTS_ADPCM.md`)
a překladem pro Pi (`tests/adpcm/check_aarch64.sh`). **Neověřeno:** skutečné
ROM her, poslech, Windows exe, Raspberry Pi 3 (viz `TODO_ADPCM.md`).
