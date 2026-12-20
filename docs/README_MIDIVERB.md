# MIDIverb – efekt Alesis MIDIverb z MAME s vestavěným zdrojem (engine 55)

Engine `midiverb` (`TSynth::MIDIverb`, SysEx `F0 7D 03 37 F7`) emuluje
digitální dozvuk / zpoždění **Alesis MIDIverb** (1986) a **MIDIFEX** (stejný
hardware, jiná ROM s echy). Uživatelský popis je v `docs/README_ACRSynth.md`,
kapitola 55; tady je návrh, zapojení a stav.

## Návrh: efekt jako engine

MIDIverb je efekt, ne syntezátor. Enginy v ACRSynth neběží souběžně
(`CMT32Pi::AudioTask` volá jen `m_pCurrentSynth->Render`), a tak:

- **Engine = vestavěný suchý zdroj + MIDIverb.** Zdroj je malý polyfonní
  syntezátor (8 hlasů) hraný z MIDI not: `Pluck` (Karplus-Strong), `Pad` (dvě
  rozladěné pily, pomalý náběh), `Bell` (dvouoperátorové FM), `Perc` (šum přes
  pásmovou propust na výšce noty – nejlépe ukáže odrazy). Volba CC 102.
- **Preset = program MIDIverbu 1–63** (tlačítka, MIDI program change 0–62 na
  kterémkoli kanálu jako originál, knob CC 106). Program 64 („defeat“, ticho)
  běží jen 50 ms při přepnutí, jako to dělá firmware.
- **Varianta = sada ROM:** MIDIverb (`mvobj_2-6-86.u51`), MIDIFEX
  (`midifex_7-17-86.u51`), jen nalezené.
- **Knoby:** K1 mix dry/wet (CC 91, potenciometr MIX), K2 program (CC 106),
  K3 zdroj, K4 délka tónu, K5 barva, K6 vstupní úroveň (CC 105 – jak moc se
  budí 12bitový ADC; přebuzení ukáže „CLIP“). Táhla F1 hlasitost (za efektem),
  F2 expression (před efektem).
- **Vstup z jiného enginu** zatím **ne**: viz „Řetězení efektu“ níže a
  `TODO_MIDIVERB.md`.

## Řetězení efektu za jiný engine (zjištění)

`CSynthBase` nemá vstup zvuku a v `AudioTask` (Pi) i `CHat::Render` (Windows)
renderuje jen aktuální engine do float bufferu, který jde rovnou na výstup.
Technicky by stačilo za `m_pCurrentSynth->Render(FloatBuffer, nFrames)` zavolat
`CMidiverbFx::Process(FloatBuffer, nFrames)` (třída zpracuje stereo buffer na
místě, RAM ~35 kB, zátěž Pi 3 odhadem 15–30 % jádra). Není to ale engine:
potřebuje globální volbu (cfg / SysEx / menu), vlastní MIDI ovládání, které se
nesmí pobít s CC aktivního enginu, a ROM i DSP by musely žít mimo přepínání
enginů. Proto v tomto kroku **není** zapojeno; návrh je v
`TODO_MIDIVERB.md` (new features).

## Zdroj a licence

- MAME `src/mame/alesis/midiverb.cpp`, commit
  `148ff819fe7d13dde7a208f65566f4e747b5f3c5`, autor **m1macrophage**,
  **BSD-3-Clause** (hlavička souboru). Ovladač má jen `MACHINE_SUPPORTS_SAVE`
  (žádné `IMPERFECT_SOUND` / `NOT_WORKING`) – zvuk je v MAME bez výhrad.
- Archiv: `archive/src/mame/mame-148ff819…/src/mame/alesis/midiverb.cpp`
  (nezměněný, stažen 2026-12-20). Layouty `alesis_midiverb.lay` /
  `alesis_midifex.lay` se nestahovaly (jen grafika panelu).
- `docs/THIRD_PARTY.md`: řádek MAME `alesis/midiverb.cpp`.

## Soubory

| Soubor | Obsah |
|---|---|
| `include/synth/midiverb/midiverbdsp.h`, `src/synth/midiverb/midiverbdsp.cpp` | port z MAME: `CMidiverbDSP` (`midiverb_dsp_device`), `CMidiverbBiquad` (Sallen-Key z `filter_biquad_device`), `CMidiverbFx` (`configure_audio()`); BSD-3, anglické komentáře |
| `include/synth/midiverb/midiverbcore.h`, `src/synth/midiverb/midiverbcore.cpp` | vlastní: zdroj (4 typy, 8 hlasů), MIDI, přepínání programů |
| `include/synth/midiverbsynth.h`, `src/synth/midiverbsynth.cpp` | obal `CSynthBase`: ROM ze SD, varianty, presety, OLED, zátěž do logu |
| `tests/midiverb/` | host test (WAV), kontrola překladu aarch64 |
| `sdcard/midiverb/README.txt` | co a kam nahrát (ROM nejsou v gitu) |

## DSP (z MAME)

- 6 MHz / 2 takty na instrukci / 128 instrukcí = **23 437,5 Hz**.
- Instrukce = 2 bajty: 2bitová operace (`ADDHF`, `LDHF`, `STPOS`, `STNEG`) a
  14bitový posun adresy. Pipeline: operace kroku *p* je z instrukce *p − 2*,
  posun po kroku *p* z instrukce *p − 1*; adresa se nikdy nenuluje (kruhový
  buffer, součet posunů za vzorek = posun ukazatele).
- Krok 0 = zápis ADC do RAM, kroky 0x60 / 0x70 = pravý / levý DAC, ostatní
  kroky přičítají polovinu sběrnice do akumulátoru (zaokrouhlení podle
  znaménka) a ukládají ho do registru.
- ADC 12 bitů (±4,8 V) rozšířený na 13 bitů s nejnižším bitem 1, DAC 13 bitů
  se saturací ±4095.
- ACRSynth dekóduje program jednou při změně a krok rozdělí podle řídicích
  signálů (4× rychlejší); host test porovnává s doslovnou smyčkou MAME.

## Analogová cesta (z MAME, na kmitočtu hosta)

Vstup: RC horní propust 31 Hz, zesílení 5,17×, součet L+R/2, Sallen-Key
6,5 kHz (Q 0,87) → 8,8 kHz (Q 2,75) → 10,5 kHz (Q 7,3; převýšení „preemfáze“,
soft-clipping originálu se neemuluje ani v MAME) → DSP (lineární interpolace na
23,4 kHz) → DAC (drží hodnotu) → Sallen-Key 10,5 kHz (Q 0,74) → mix
dry (1 − wet) / wet → dělič 0,172. RC 106 kHz za DAC je vynechaná.

## Konfigurace

`[midiverb]`: `gain` (1,0), `path` (`midiverb`), `variant` (`midiverb` /
`midifex`), `program` (1–63), `source` (0–3), `mix` (0–100, výchozí 50).

## Stav (2026-12-20)

- Host test `tests/midiverb` se syntetickým mikrokódem OK (viz
  `TESTS_MIDIVERB.md`), kontrola překladu aarch64 (engine + `mt32pi.cpp`,
  `panel.cpp`, `controllermap.cpp`) OK, Windows build viz TESTS.
- **Neověřeno:** skutečné ROM (63 programů MIDIverbu i MIDIFEXu), poslech,
  Raspberry Pi 3 (zátěž, OLED). Názvy programů z manuálu chybí.
