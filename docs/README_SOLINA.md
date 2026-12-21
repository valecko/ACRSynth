# Solina – ARP / Eminent Solina String Ensemble (engine 57)

Engine `solina` (TSynth 57, SysEx `F0 7D 03 39 F7`) hraje z MIDI smyčcový
„string machine“ **ARP Solina String Ensemble** (Eminent, 1974). Bez ROM a souborů.
Ovládání a nastavení pro uživatele: `README_ACRSynth.md`, kapitola 57.

## Zdroj a volba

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

## Struktura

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

## Varianty a presety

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

## Úpravy převzatého kódu (označené `ACRSynth:`)

- `solina_registers.h/.cpp`: přepínače registrů jsou **úrovně 0..1** (táhla
  klávesnice); 1 = původní sepnutý spínač, zvuk presetů beze změny.
- `solina.cpp`: předává úroveň registru místo `value != 0`;
  `SOLINA_OUTPUT_SCALE` 0,115 → 0,23 (+6 dB, úroveň jako ostatní enginy;
  husté clustery dál chytá soft limiter PicoFaceSM).
- `solina.h`, `solina_keyboard.h`: `getActiveKeys()` / `isSounding()` pro
  displej.
- Překlad s `-DSOLINA_HOST_BUILD -DSAMPLES_PER_BUFFER=64` (místo
  `audio_subsystem.h` z Pico SDK), include kořen `src/synth/solina/picofacesm`.

## Omezení

- Vzorkovací kmitočet nejvýš 48 kHz (buffer linek ensemble v PicoFaceSM je na
  48 kHz) – při vyšším engine hlásí „Sample rate > 48 kHz“.
- Pitch bend pevně ±2 půltóny (PicoFaceSM).
- Bez dynamiky (záměrně, jako originál).
- Emulace BBD (string-machine) není – digitální zpožďovací linky (viz výše).

## Testy

`docs/TESTS_SOLINA.md`; host test `tests/solina/build_solina_test.sh`,
kontrola překladu aarch64 `tests/solina/check_aarch64.sh`.
