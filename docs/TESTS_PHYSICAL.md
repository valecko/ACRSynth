# TESTS – PHYSICAL (engine Elements + Rings + Warps + Tides, Mutable Instruments)

<!-- INDEX:START -->
<!-- tools/tests_index.py v repozitáři chybí: index se zatím neudržuje (2026-12-23) -->
<!-- INDEX:END -->

## 2026-12-07 21-00-00 physical_wav_test – 12 modelů na PC
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: PHYSICAL, ELEMENTS, RINGS, LADĚNÍ, VÝKON, WAV

Spouští jádro `src/synth/physical/physicalcore.cpp` + `ringspart.cpp` s nezměněnými
Elements, Rings a stmlib nativním g++ v kontejneru `mt32pi-build`, se stejnými
přepínači jako kernel. Každý model: držené A3 (ladění Goertzelem ±100 centů),
uvolnění, akord C4 E4 G4 C5. Zapisuje `out/physical_test.wav` (49,3 s).
Argumenty: počet hlasů Elements a strun Rings (výchozí 4 4).

```powershell
docker run --rm -v mt32pi-work:/work -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\out:/out" mt32pi-build sh /src/tests/physical/build_physical_test.sh
```

Výsledek (4 hlasy / 4 struny, x86):

| Model | Špička | Ladění | ms CPU / 1 s |
|---|---|---|---|
| 1 Bowed Str | 0,525 | +2 c | 35 |
| 2 Flute | 0,527 | −2 c | 34 |
| 3 Reed Brass | 0,845 | −8 c | 47 |
| 4 Mallet | 0,589 | 0 c | 24 |
| 5 Plucked Str | 0,531 | +1 c | 10 |
| 6 Bell | 0,454 | −22 c (neharmonický) | 14 |
| 7 Modal Res | 0,689 | 0 c | 14 |
| 8 Sympath Str | 0,600 | 0 c | 16 |
| 9 Inharm Str | 0,870 | +28 c (neharmonická) | 16 |
| 10 FM Voice | 0,794 | 0 c | 10 |
| 11 Sympath Chrd | 0,558 | +1 c | 16 |
| 12 String Verb | 0,511 | +61 c (dozvuk / modulace) | 19 |

Opravy podle prvních běhů (stejný den):
- **denormální čísla:** Rings Modal s 1 strunou 387 ms/s (víc než se 4 strunami),
  Elements 113 ms/s → zapnutí flush-to-zero v `Render` → 13–47 ms/s;
- Reed Brass po dozvuku špička 1,83 → výstup Elements ×0,55; Bowed sám 0,1 →
  zesílení po presetech (Bowed ×3, Bell ×2,5, …).

## 2026-12-07 21-10-00 build kernelu a Windows verze s Physical
- Stav: **OK** · Opakovat: ano · Prostředí: Docker, Win · Klíče: PHYSICAL, BUILD, KERNEL, WINDOWS, SELFTEST

`docker/build_hammond.sh` (pi3-64, JV880=1): `kernel8.img` 1 546 566 B gzip
(2 689 752 B nekomprimovaně). Nejdřív selhal: makra `LUT_*` z `elements/resources.h`
a `rings/resources.h` v jedné překladové jednotce (`-Werror`) → Rings do
`ringspart.cpp`.

Windows (`win/build_win.sh`, `ACRSynth.exe --selftest`): Physical hraje, 12 modelů
tlačítkem 2 – všechny špičky 0,29–0,80. První selftest hlásil 8 hlasů a model 12:
Windows Makefile nesledoval hlavičky a `config.o` zůstal se starou strukturou
`CConfig` → `-MMD -MP` + `-include` souborů `.d`, čistý build.

## 2026-12-23 18-00-00 physical_wav_test – 36 modelů (Warps, Tides)
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: PHYSICAL, WARPS, TIDES, LADĚNÍ, VÝKON, WAV

Rozšířený `tests/physical/physical_wav_test.cpp` + `build_physical_test.sh`
(navíc `warps/dsp/*.cc`, `warps/resources.cc`, `tides2/*`, `warpsvoice.cpp`,
`tidesvoice.cpp`). Argumenty `[elements] [rings] [warps] [tides]` (výchozí 4 4 4 6).
Každý model jako dřív (A3 + akord), WAV `out/physical/physical_test_NN.wav`.
Navíc: ladění čisté nosné Warps (vnitřní sinus) a oscilátoru Tides na notách
33–81 (±5 c), 8 poloh algoritmu Warps (rms / špička), přepnutí nosné pila →
trojúhelník na znějících hlasech + trojúhelník s plnou FM do wavefolderu, zátěž
při plné polyfonii.

```powershell
docker run --rm -v mt32pi-work:/work:ro -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\out:/out" mt32pi-build sh /src/tests/physical/build_physical_test.sh
```

Výsledek (x86, -O2, 0 chyb): modely 1–12 beze změny proti 2026-12-07. Warps a
Tides po srovnání `Gain` presetů špička akordu 0,47–0,63 (Whisper 0,47). Ladění
nosné Warps i oscilátoru Tides +0 c v 5 oktávách; ±100 c u ring modulací
(Ring Bell, Digital Ring, Noise Ring, Whisper, Pan Sweep) = bez základní
frekvence, očekávané. Zátěž (ms CPU na 1 s zvuku): Warps 4 hlasy Xfade Pad 26,
Ring Bell 31, Vocoder Saw 49; Tides 6 hlasů Ramp Lead 13, Phase Chorus 27,
Ratio Chord 27. Jednotlivé modely Warps 5–33, Tides 2–22.

Chyby nalezené a opravené při ladění (ASan / UBSan s -O2 a diagnostická kopie
`modulator.cc` s výpisem vstupů wavefolderu ve scratchpadu):
- **Elements Tube:** `elements::Voice::Init()` nevolá `tube_.Init()` →
  neinicializovaný `delay_ptr_`, pád v `Tube::Process` (skrytá chyba i na Pi).
  Hlasy Elements se staví ve vynulované paměti.
- **Warps fold mimo tabulku:** přepnutí presetu na znějících hlasech (pila →
  trojúhelník) nechalo ve sdíleném `warps::Oscillator` stav pily; integrátor
  trojúhelníku ujel až na ±700 a `Xmod<FOLD>` četl daleko mimo `lut_bipolar_fold`
  (segfault). `CWarpsVoice` při změně tvaru nosné modulátor znovu inicializuje.
- **Ladění Warps:** posun noty pro 48 kHz měl opačné znaménko (nosná o 2 oktávy
  níž, akordy presetů to skryly harmonickými) → +12 půltónů.

## 2026-12-23 18-10-00 check_aarch64.sh – překlad Warps / Tides pro Pi
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: PHYSICAL, WARPS, TIDES, AARCH64, BUILD

`tests/physical/check_aarch64.sh` přeloží warps / tides2 (`-w`), `warpsvoice`,
`tidesvoice`, `physicalcore` (`-Wall -Wextra -Werror` jako kernel),
`physicalsynth.cpp` a `controllermap.cpp` toolchainem aarch64-none-elf, bez
buildu kernelu. Výsledek: OK, objekty celkem 204 643 B (text 202 391).

```powershell
docker run --rm -v mt32pi-work:/work:ro -v "D:\Sources\CPP\ACRSynth:/src:ro" mt32pi-build sh /src/tests/physical/check_aarch64.sh
```

## 2026-12-23 18-20-00 controllermap_test – profily Warps a Tides
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: PHYSICAL, CC, CONTROLLERMAP, INFOSCREEN

`tests/infoscreen/build_infoscreen_test.sh`: Physical varianty 0/1 = profil
enginu, Warps (varianta 2) knob 1 → CC 102, knob 8 → CC 72, táhlo 3 → CC 108,
Tides (varianta 3) knob 5 → CC 106, táhlo 4 → CC 111, táhlo 7 volné. Spouštět
s `--tmpfs /work/tests:exec` (test zapisuje do `/work/tests`). Výsledek: OK.

## Neověřeno
- Běh na Pi 3: zvuk, **zátěž CPU** (log „Render load …“ každých 10 s hry),
  LCD, tlačítko 2. Na desku jen po dotazu.
- Poslech presetů (nastavené podle parametrů, ne podle sluchu), i Warps a Tides.
- Zátěž Warps (vocoder) a Tides na Pi 3, výchozí `warps_polyphony` 4 a `tides_polyphony` 6.
