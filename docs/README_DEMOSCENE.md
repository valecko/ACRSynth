# Demoscene – syntezátory z demoscény (engine 59)

Engine hraje **syntezátory, kterými demoscéna skládá hudbu do 64k inter**:
zvuk se počítá až při běhu ze stovek bajtů parametrů. Číslo enginu **59**
(`TSynth::Demoscene`, SysEx `F0 7D 03 3B F7`).

| Varianta | Původ | Licence | Syntéza | Presety |
|---|---|---|---|---|
| **Falcon** | WaveSabre (logicoma), commit `9245fb8` | MIT | 2 operátory FM (modulátor → nosná), zpětné vazby, obálky, unisono, vibrato | 72 stop testovacích projektů WaveSabre |
| **Slaughter** | WaveSabre | MIT | 3 oscilátory (saw / pulse, PWM) + šum, stavový filtr (LP / HP / BP / notch) s obálkou, unisono | 123 stop |
| **Tunefish 4** | Tunefish (Brain Control), commit `7e48ce8` | GPL-3.0-or-later | aditivní spektrum → IFFT → vlna, filtry LP / HP / BP / notch, 2 obálky, 2 LFO, mod matrix, efekty | 91 továrních patchů |

## Co je převzato a co vynecháno

- **WaveSabre** (`src/synth/demoscene/wavesabre/`): `Device`, `SynthDevice`,
  `Helpers`, `Envelope`, `StateVariableFilter`, `Falcon`, `Slaughter` a efekty
  `Scissor` (zkreslení), `Leveller` (EQ), `Crusher` (bit crush), `Echo`
  (delay podle tempa písně), `Smasher` (kompresor), `Chamber` (reverb),
  `Twister` (chorus / flanger / phaser), `Cathedral` (reverb) s pomocnými
  třídami. Efekty jsou levné, proto hraje celý řetězec patche.
- **Vynecháno z WaveSabre:** **Specimen** (vzorky GSM 6.10 dekóduje přes
  Windows ACM), **Adultery** (vzorky z Windows `gm.dls` přes GmDls) a
  **Thunder** (také ACM) – bez Windows nefungují. Dále VST, GUI, přehrávač,
  konvertor projektů.
- **Tunefish 4** (`src/synth/demoscene/tunefish/`): `runtime` (typy, SIMD,
  pomocné funkce, náhoda) a `synth` (`tf4`, `tf4fx`). Vynecháno: plugin JUCE,
  GUI, přehrávač, `array.cpp` (zkopírováno, nepřekládá se).
- Převzatý kód se nepřekládá do češtiny; úpravy mají anglické komentáře
  `ACRSynth:` (seznam v `ACRSynth_internals.md`).

## Presety

`tools/demoscene_presets.py` (NÁSTROJ, viz `TESTS_DEMOSCENE.md`) čte
testovací projekty WaveSabre (`*.als`, gzip XML Ableton Live) a
`factorypatches.hpp` Tunefishe a zapisuje
`src/synth/demoscene/demoscenepresets.inc`:
- **WaveSabre:** stopa, kde je první zapnutý plugin Falcon nebo Slaughter;
  parametry = blok `Buffer` (float32 0..1 v pořadí `ParamIndices`), za ním až
  4 zapnuté podporované efekty na téže stopě a tempo projektu (Echo).
  Duplicity se slučují (stejné parametry, stejná píseň + název). Obecné
  názvy („3-Falcon“) dostanou název písně + číslo („Arps9 3“). Projekty
  `cputest`, `blanktest`, `compoedit`, `looppoints`, `GroupTest`, `SideChain`
  se přeskakují.
- **Tunefish:** 91 pojmenovaných patchů (bez „INIT …“).
- Názvy zůstávají původní (i hrubé, např. „Fuck“, „Sex Arp“).
- **Vyrovnání hlasitosti:** `src/synth/demoscene/demoscenegain.inc` vyrábí
  host test (`--calibrate`): zisk = min(0,1 / RMS, 0,5 / špička) v mezích
  1/64–16 pro C4 0,8 s + dozvuk.

## Ovládání

| Ovladač | Falcon | Slaughter | Tunefish 4 |
|---|---|---|---|
| K1 (CC 102) | míra FM | cutoff | LP cutoff |
| K2 (CC 103) | poměr modulátoru (hrubě) | rezonance | LP rezonance |
| K3 (CC 104) | zpětná vazba modulátoru | obálka filtru | šířka pásma |
| K4 (CC 105) | zpětná vazba nosné | pokles obálky filtru | počet harmonických |
| K5 (CC 106) | pokles modulátoru | vlna osc. 1 | tlumení |
| K6 (CC 107) | náběh | úroveň osc. 2 | drive |
| K7 (CC 108) | uvolnění | náběh | náběh obálky 1 |
| K8 (CC 109) | rozladění unisona | uvolnění | uvolnění obálky 1 |
| F1 / F2 | hlasitost (CC 7) / expression (CC 11) | | |
| F3 (CC 1) | vibrato (až půl tónu navíc k patchi) | totéž | zdroj mod matrix |
| F4 (CC 76) | rychlost vibrata | rychlost vibrata | rychlost LFO 1 |
| F5 (CC 5) | glide (jen mono patche) | glide (jen mono) | glide |

Knoby nastavují parametr přímo (0–127 → 0..1), pohnutí přepíše hodnotu
patche; nový patch vrací hodnoty patche. U Tunefishe se LP cutoff projeví,
jen když má patch zapnutý LP filtr.

**MIDI:** note on/off (velocity: WaveSabre ji ignoruje jako originál,
Tunefish podle patche), program change = patch, **CC 0** (bank select 0–2)
= syntezátor pro další program change, pitch bend ±2 půltóny, CC 64
sustain, CC 120 / 121 / 123; GM a GS reset. Kanál `channel` (0 = všechny).

**Tlačítka a OLED:** tlačítko 1 vybírá syntezátor (varianta) a patch
(preset). OLED: název patche, pod ním syntezátor, číslo patche a hrající
hlasy / strop (`Slaughter   12  6/8`).

## Hlasy a zátěž

- Strop hlasů `[demoscene] voices` (0 = výchozí **8** pro každý syntezátor,
  1–64). Hlasy unisona se počítají (Falcon patch s unisonem 4 = 2 noty při
  stropu 8). Při přetečení se krade **nejstarší** hlas (úprava `SynthDevice`;
  originál při 256 hlasech nekrade).
- Tunefish má pevnou polyfonii patche (až 16); strop ji zkrátí.
- Zátěž na PC (1 jádro i5-3570, host test, 1 s akordu na plný strop):

  | Varianta | Strop | Průměr | Nejhorší patch |
  |---|---|---|---|
  | Falcon | 8 | 11,3 % | 27,9 % (Trill 1) |
  | Slaughter | 8 | 7,1 % | 25,5 % (Bass BIT) |
  | Tunefish 4 | 8 | 4,9 % | 24,5 % (Sharp organ) |

  Měření je hlučné (souběžné procesy). Odhad Pi 3 (×10): **průměr 50–110 %,
  těžké patche přetíží** – na desce změřit z logu („Render load … with voices
  active“) a případně snížit `voices`. Profil gprof: Falcon `FastSin` 29 %,
  `FalconVoice::Run` 20 %, `Square35` 18 %; Slaughter `Oscillator::Next` 49 %.
- Denormály: `Render` zapíná flush-to-zero (aarch64 FPCR.FZ, x86 MXCSR
  FTZ/DAZ) jako originály; bez toho dozvuky efektů Tunefishe stály na PC až 88 %.

## Paměť

Tunefish: tabulky `eTfSynth` (~0,5 MB, jednou) a efekty patche se alokují při
výběru patche mimo audio vlákno (chorus ~4,6 MB). WaveSabre: zpožďovací
buffery efektů podle patche. Při nedostatku paměti zůstane engine v menu s
„Out of memory“.

## Nastavení (`[demoscene]`)

| Klíč | Hodnoty | Význam |
|---|---|---|
| `gain` | 0,0–4,0 (1,0) | zesílení před soft limiterem |
| `synth` | 1–3 (1) | syntezátor po startu: 1 Falcon, 2 Slaughter, 3 Tunefish 4 |
| `preset` | 1–123 (1) | patch po startu |
| `voices` | 0, 1–64 (0) | strop hlasů, 0 = výchozí 8 |
| `channel` | 0–16 (0) | MIDI kanál, 0 = všechny |

## Soubory

- `include/synth/demoscenesynth.h`, `src/synth/demoscenesynth.cpp` – obal
  `CDemosceneSynth` (Circle, zámek, zátěž, OLED, varianty / presety).
- `include/synth/demoscene/demoscenecore.h`, `src/synth/demoscene/demoscenecore.cpp`
  – jádro bez Circle (MIDI, stroje WaveSabre a Tunefish, efekty, zisk).
- `src/synth/demoscene/demoscenepresets.inc`, `demoscenegain.inc` – generované.
- `src/synth/demoscene/wavesabre/`, `src/synth/demoscene/tunefish/` – převzatý kód.
- Testy: `tests/demoscene/` (viz `TESTS_DEMOSCENE.md`), úkoly `TODO_DEMOSCENE.md`.
