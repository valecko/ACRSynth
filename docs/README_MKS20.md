# MKS-20 – Roland SA piano (MKS-20 / RD-1000, Rhodes MK-80) v ACRSynth

Engine 54 (`default_synth = mks20`, SysEx `F0 7D 03 36 F7`). Emuluje pianový
modul **Roland MKS-20** (1986, syntéza SA – „Structured Adaptive“, stejný zvuk
jako stage piana RD-1000 / RD-300) a **Rhodes MK-80** z originálních ROM.
Uživatelská dokumentace je v `README_ACRSynth.md`, kapitola 54.

## Soubory

| Soubor | Co to je |
|---|---|
| `src/synth/mks20synth.cpp`, `include/synth/mks20synth.h` | `CMKS20Synth : CSynthBase` – ROM z FatFs, varianty, presety, OLED, limiter, zátěž |
| `src/synth/mks20/mks20core.cpp`, `include/synth/mks20/mks20core.h` | `CMKS20Core` (bez Circle): MIDI, tabulka zvuků, efekty, převzorkování; `CMKS20RomSet` – názvy a načtení ROM |
| `src/synth/mks20/mcu.cpp`, `mcu_ops.h`, `mcu.h` | librdpiano: HD63701 (z MAME m6800) s firmwarem CPU-B |
| `src/synth/mks20/sound_chip.cpp`, `sound_chip.h` | librdpiano: zvukový čip SA (16 hlasů × 10 částí), podle křemíku |
| `include/synth/mks20/mame_utils.h` | MAME (BSD-3): `BIT`, `bitswap` (verze pro C++14) |
| `src/synth/mks20/spaced.cpp`, `spaced.h` | chorus SpaceD z pluginu rdpiano (CRLF jako upstream) |
| `tests/mks20/` | host test (`run_mks20_test.ps1`), kontrola překladu aarch64 |
| `sdcard/mks20/README.txt` | seznam ROM pro uživatele |

## Původ kódu a volba zdroje

**giulioz/rdpiano** (Giulio Zausa, GPL-3.0), commit `9f32e02` (2026-10-06),
ZIP snapshotu v `archive\src\rdpiano\` (hlavní složka, mimo git).
Převzato: `librdpiano/` (bez JUCE, bez závislostí) a ze `rdpiano_juce/Source`
jen chorus `spaced.*`. Vynecháno: JUCE GUI, libresample (vlastní Hermite),
phaser. Postup úprav je v `ACRSynth_internals.md` (MKS-20).

Srovnání s **PicoVintageSynthCollection** (Michi71, GPL-3.0+, RP2350):
- PicoVintage je přepis pro mikrokontrolér, který přehrává „deskriptory“
  předzpracované Pythonovými skripty z ROM do vlastních balíčků. Uživatel by
  musel ROM nejdřív převést, a výsledek je aproximace chování firmwaru.
- rdpiano emuluje **přímo** CPU s originálním firmwarem a čip SA podle
  analýzy křemíku – ROM se jen zkopírují na SD kartu, chování (obálky, výběr
  vzorků, polyfonie, sustain) dělá firmware. Kód jsou 3 soubory C++ bez
  závislostí. Nevýhoda: emulace CPU + čipu je náročnější než přehrávač
  PicoVintage (viz Zátěž).
- Volba: **rdpiano** (věrnost, jednodušší pro uživatele, menší a přímočařejší
  kód). PicoVintage zůstává záložní možnost, kdyby zátěž na Pi 3 nešla zkrotit.

## Jak to funguje

- `Mcu` (HD63701) dostane ROM programu `RD200_B.bin`, parametry IC18 a vlny
  IC5–7; `generate_next_sample()` = jeden vzorek čipu SA + 100 instrukcí CPU
  (62 pro tóny 32 kHz).
- MIDI jde do fronty `commands_queue`, firmware ji čte na portu 1 – rdpiano
  to dělá „hackem“ podle adres PC, které platí **jen pro `RD200_B.bin`**.
- Start: `reset()`, handshake `0x30 0xE0 tuneMsb tuneLsb`, 1024 vzorků, pak
  `loadSounds(vlny, IC18, offset tónu)` a `0x31 0x30`. Změna zvuku = nový
  offset v IC18 (a jiná sada vln, mění-li se), `0x31 0x30`.
- Tabulky tónů (offset v IC18, sada vln A/B, 20/32 kHz) jsou z
  `PluginProcessor.cpp` rdpiana.
- Za čipem (mono): chorus SpaceD (úrovně jako rdpiano: vstup `<< 5`, výstup
  `>> 6`, `/ 65536`, `× 0,5`) na zdrojovém kmitočtu → Hermite 4 body na
  výstupní kmitočet → Butterworth dolní propust 0,45 × zdrojový kmitočet →
  středový EQ rdpiana (350 Hz, Q 0,2, +8 dB) → jas (CC 74) → hlasitost →
  tremolo (L/P v protifázi, kmitočet = rychlost / 2 Hz, hloubka / 14).

## Rozhodnutí

- **Varianta = model** podle toho, které ROM jsou na SD kartě (MKS-20 první,
  pak MK-80). ROM všech nalezených modelů se načtou při startu (~0,9 MB na
  model), emulace běží jen jedna; přepnutí modelu = nový `Start()`.
- **Preset = zvuk** (8 na model), také program change 0–7 nebo CC 102.
- Noty na **všech kanálech** (MKS-20 má jeden přijímací kanál, pro klaviaturu
  je omni praktičtější).
- Efekty jako na panelu rdpiana (rychlost a hloubka 0–14): chorus zapnutý
  (5 / 14), tremolo vypnuté (6 / 6); hloubka přes CC 0 efekt vypne.
- Číslo enginu 54: čísla 47–53 mají enginy z jiných větví. V této větvi jsou
  v `TSynth`, `ENUM_SYSTEMDEFAULTSYNTH`, `controllermap.cpp` a v testu
  `controllermap_test.cpp` rezervace `Reserved47`–`Reserved53` (prázdné
  profily, v menu nejsou, SysEx 47–53 vybere „Synth unavailable!“). Při
  sloučení se nahradí skutečnými enginy.

## Zátěž

Měřeno host testem na PC (Docker), viz `TESTS_MKS20.md`: čip SA s 160
aktivními částmi 0,28–0,39 s CPU na 1 s zvuku (20 kHz), 0,40–0,69 s (32 kHz);
chorus 2 ms. **Odhad Pi 3 v nejhorším případě 1,7–4 s na 1 s = víc než jedno
jádro.** Skutečné hraní s ROM zatím změřit nešlo (nečinné části čipu se
přeskakují). Návrhy (dvě jádra, sloučené tabulky vzorků) jsou v
`TODO_MKS20.md`, sekce optimalization.
