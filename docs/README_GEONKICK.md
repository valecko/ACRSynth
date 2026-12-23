# Geonkick – perkusní syntéza (engine 57)

Engine **Geonkick** syntetizuje bicí a perkuse DSP jádrem programu
[Geonkick](https://github.com/quamplex/geonkick) (Iurie Nistor, GPL-3.0-or-later).
Nepotřebuje ROM ani soubory na SD kartě: kity vznikly z presetů distribuce
Geonkicku a jsou přeložené přímo v kernelu.

Krátký přehled pro uživatele je v `README_ACRSynth.md`, kapitola 57. Tady je
popis implementace, zdrojů a měření.

## Jak Geonkick zní

Perkuse Geonkicku je **jednorázový zvuk dané délky** (typicky 0,1–1,5 s):

- **3 vrstvy po 3 oscilátorech** (sinus, obdélník, trojúhelník, pila, šum
  bílý / růžový / brownian, vzorek), každý s obálkami amplitudy, frekvence
  (lineárně nebo logaritmicky), výšky a hustoty šumu, vlastním filtrem
  (SVF LP / HP / BP s obálkou cutoff) a distorzí,
- **FM**: oscilátor 1 vrstvy moduluje oscilátor 2 (koeficient `fm_k`),
- na celé perkusi ještě **obálka amplitudy**, filtr a distorze (10 typů:
  hard / soft clip, arctan, exp, log, polynom, …) a limiter.

Původní Geonkick (LV2 / standalone) perkusi při každé změně parametru přepočítá
v pracovním vláknu do bufferu a pak ji jen přehrává. ACRSynth dělá totéž:
**render do tabulky jednou**, přehrávání z tabulky v audio vlákně.

## Co je převzato a co ne

Převzato beze změny logiky (`src/synth/geonkick/dsp/`, Geonkick 3.9.3,
commit `50a98b9`):

| Soubor | Obsah |
|---|---|
| `envelope.c/h` | obálky s body a Bézierovými křivkami (binární hledání) |
| `oscillator.c/h` | oscilátory, šum, vzorky, obálky oscilátoru, FM |
| `filter.c/h` | stavově proměnný filtr s obálkou cutoff |
| `distortion.c/h` | distorze (typy 0–9, drive, in / out limiter) |
| `gkick_buffer.c/h` | buffer vzorků oscilátoru |
| `geonkick.h`, `gkick_log.h`, `qx_math.h` | typy, konstanty, matematika |

Úpravy jsou označené komentářem `ACRSynth:` (anglicky, ve stylu upstreamu):

- `geonkick_internal.h` – bez `synthesizer.h`, `gkick_audio.h`, `worker.h`,
  `pthread.h` a `stdatomic.h` (vlákna, JACK, LV2); místo nich `gkick_pthread.h`
  (prázdné mutexy), přímé `#include "distortion.h"`, `GKICK_RAND_MAX`.
- `distortion.h` – `gkick_pthread.h` místo `pthread.h`.
- `oscillator.c` – šum dělí `GKICK_RAND_MAX` místo `RAND_MAX` (MinGW má 0x7FFF).
- `envelope.c` – Bézier bez `pow()` (součiny).

Nepřevzato: GUI (Qt / RedKite), LV2 / JACK, pracovní vlákno, `synthesizer.c`
(řízení renderu, přepsáno do `CGeonkickRenderer` v `geonkickcore.cpp`),
`gkick_audio`, `audio_output` (přehrávání, nahrazeno vlastním), kompresor
a humanizer výstupu, ukládání / načítání souborů (JSON se převádí předem
v Pythonu), ladění podle not (`tuned_output`).

## Stavba enginu

```
CGeonkickSynth  (src/synth/geonkicksynth.cpp, Circle: zámky, LCD, limiter, zátěž)
 └ CGeonkickCore (src/synth/geonkick/geonkickcore.cpp, bez Circle)
    ├ CGeonkickRenderer – port gkick_synth_process / get_value: 9 oscilátorů,
    │                     filtr, distorze a obálka vytvořené jednou
    ├ kity a perkuse    – geonkickkits.inc (tools/geonkick_kits.py)
    └ přehrávač         – 32 hlasů, max. 4 na zvuk, dusení hi-hatu, knoby
```

- **Render:** `RenderKit` syntetizuje všechny perkuse kitu do `float` tabulek
  (mono, 48 kHz). Malloc jen tady. Šum se před každou perkusí resetuje, takže
  render je deterministický.
- **Líný render:** kit se renderuje při první MIDI zprávě enginu, výběru
  varianty / presetu nebo program change, pod vlastním zámkem `m_RenderLock`
  (ne pod audio zámkem). Hotová banka se do jádra vymění pod `m_Lock`.
  Banky zůstávají v cache (16 míst), všechny kity dohromady ~18 MB.
- **Přehrávání:** lineární interpolace (ladění = rychlost čtení), hlas = slot
  + pozice; při 4 hlasech jednoho zvuku se krade nejstarší. Hi-hat
  (zavřený, pedál, otevřený) má skupinu dusení s 5ms útlumem.
- **Knoby** působí jen při přehrávání, perkuse se nepřepočítává:
  ladění (rychlost), délka (exponenciální obálka), tón (Chamberlin SVF
  LP / HP), drive (normalizovaný `tanh`), úroveň a panorama vybrané perkuse.

## Kity a mapování

| # | Kit | Zvuků | Zdroj (licence) |
|---|---|---|---|
| 1 | GM Kit | 26 | složený z TimeKit, UnfaTutorial, DigitalSamba; tomy = HiSurdo v 6 laděních (−9 … +5 půltónů), činely z Unfa Cymbal a DS Ride v laděních |
| 2 | Time Kit | 8 | TimeKit (Iurie Nistor, CC-BY 4.0) |
| 3 | Unfa Tutorial | 13 | UnfaTutorial (Unfa, CC-BY 4.0) |
| 4 | Digital Samba | 16 | DigitalSamba (Bart Brouns, CC-BY-SA 4.0) |
| 5 | DSoS | 5 | Dark Side of Synth (CC-BY 4.0) |
| 6 | Geonkick Bells | 16 | GeonkickBells (CC0 1.0), klávesy 36–51 |
| 7 | Harald Kicks | 7 | HaraldReveryKicks (Harald Revery, CC0 1.0), klávesy 36–42 |
| 8 | SP Kicks | 17 | SPKickPresetsVol1 (Oleh Bardiuk, CC0 1.0), klávesy 36–52 |
| 9 | Techno Kicks | 20 | ToniLinkTechnoKicks (Toni Link, CC-BY 4.0), klávesy 36–55 |

Celkem 102 různých perkusí (128 slotů). Kity 2–5 mají zvuky na GM klávesách
podle druhu (kopák 35/36, virbl 38/40, tleskání 39, hi-hat 42/44/46, …).
**AVL-Drumkit** (CC-BY-SA 3.0) je archivovaný, ale v enginu není: má 16 MB
vložených vzorků a je to přehrávání vzorků, ne syntéza.

Skupiny pro táhla: 0 kopák, 1 virbl, 2 tleskání / rim, 3 hi-hat, 4 tomy,
5 činely, 6 perkuse, 7 ostatní.

## Převod presetů

`tools/geonkick_kits.py` čte archivy presetů z `archive/banks/geonkick/`
(originály z repozitáře Geonkicku) a zapisuje `src/synth/geonkick/geonkickkits.inc`:

```powershell
C:\ProgramData\anaconda3\python.exe -I tools\geonkick_kits.py D:\Sources\CPP\ACRSynth\archive\banks\geonkick src\synth\geonkick\geonkickkits.inc
```

Převod napodobuje načítání v GUI (`InstrumentState.cpp`,
`DspProxy::setPercussionState`), viz `ACRSynth_internals.md`.
Výstup: 9 kitů, 102 perkusí, 2375 bodů obálek, 55 644 vzorků (int16 +
měřítko), ~690 KB zdrojového textu.

## MIDI

| Zpráva | Funkce |
|---|---|
| note on (kanál bicích) | perkuse podle mapy kitu, velocity lineárně = úroveň |
| note off | ignoruje se (zvuk dozní celý) |
| program change (kanál bicích) | kit (`program % 9`) |
| CC 7 / 11 (kanál bicích) | hlasitost (v/100)² / expression (v/127)² |
| CC 102 | ladění vybrané perkuse ±12 půltónů |
| CC 103 | délka (127 = celá) |
| CC 104 | tón: 64 = vypnuto, níž dolní propust, výš horní propust |
| CC 105 | drive |
| CC 106 | úroveň vybrané perkuse (v/100)² |
| CC 107 | panorama vybrané perkuse |
| CC 108 | ladění celého kitu |
| CC 109 | výběr perkuse (preset) |
| CC 110–117 | hlasitost skupin (v/127)² |
| CC 118 | master |
| CC 120 / 121 / 123 | ztlumit / reset ovladačů / ztlumit |
| GM / GS reset SysEx | reset ovladačů, ticho |

CC 102–118 platí na kterémkoli kanálu (knoby klávesnice posílají na kanálu
klávesnice), noty a CC 7 / 11 jen na kanálu bicích (`[geonkick] channel`,
výchozí 10, 0 = všechny).

## Měření (PC, 2026-12-23)

- Render: 1145 ms na 77,2 s zvuku = **14,8 ms na 1 s zvuku** (nejhorší
  HHopen 54 ms/s). Kity: GM 243 ms, Time 58, Unfa 180, Digital Samba 252,
  DSoS 9, Bells 423, Harald 36, SP 66, Techno 131 ms.
- Odhad Pi 3 (10–15× pomalejší): **1–5 s na kit** při prvním použití.
- Přehrávání 30 hlasů: 8,9 ms na 1 s = **0,9 % jádra PC** → odhad Pi 3
  10–15 %.
- Paměť: tabulky kitů 0,2–8,5 MB (Bells 8,5 MB), všechny ~18 MB; kód + data
  kitů ~370 KB (aarch64).
- Profil (gprof): nejvíc stojí `envelope_get_value`, posun fáze oscilátorů
  a filtr.

## Testy

Viz `TESTS_GEONKICK.md`: host test `tests/geonkick` (render, kity, WAV,
přehrávání, knoby, zátěž), `check_aarch64.sh` (překlad pro Pi) a test
profilu knobů `tests/infoscreen`.
