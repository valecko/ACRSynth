# TESTS – Demoscene (WaveSabre, Tunefish 4; engine 59)

Engine nepotřebuje ROM; patche jsou vestavěné. Index níže je psaný ručně:
`tools/tests_index.py` v repozitáři chybí (po jeho doplnění přegenerovat).

<!-- INDEX:START -->
| Záznam | Stav | Opakovat | Prostředí | Klíče |
|---|---|---|---|---|
| 2026-12-23 18-00-00 demoscene_wav_test – všechny patche, ladění, zátěž, ovládání | OK | ano | Docker | DEMOSCENE, WAVESABRE, TUNEFISH, ZÁTĚŽ, WAV |
| 2026-12-23 18-10-00 check_aarch64 – překlad pro Pi (newlib, C++14) | OK | ano | Docker | DEMOSCENE, AARCH64, NEWLIB, PŘEKLAD |
| 2026-12-23 18-15-00 infoscreen + controllermap s Demoscene | OK | ano | Docker | DEMOSCENE, CC, KNOBY, TÁHLA, INFOSCREEN |
| 2026-12-23 16-00-00 profile_demoscene – profil gprof WaveSabre | MĚŘENÍ | ne | Docker | DEMOSCENE, WAVESABRE, ZÁTĚŽ, GPROF |
| 2026-12-23 14-00-00 demoscene_presets.py – převod patchů | NÁSTROJ | ano | Win | DEMOSCENE, WAVESABRE, TUNEFISH, PRESETY |
| 2026-12-23 17-30-00 demoscene_wav_test --calibrate – tabulka zisků | NÁSTROJ | ano | Docker | DEMOSCENE, HLASITOST, KALIBRACE |
<!-- INDEX:END -->

## 2026-12-23 18-00-00 demoscene_wav_test – všechny patche, ladění, zátěž, ovládání
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: DEMOSCENE, WAVESABRE, TUNEFISH, ZÁTĚŽ, WAV

Překládá převzatý kód WaveSabre a Tunefish (`-w`), jádro
`demoscenecore.cpp` (`-Wall -Wextra -Werror`, gnu++14), `src/controllermap.cpp`
(s `win/shim`) a `tests/demoscene/demoscene_wav_test.cpp` nativním g++
v kontejneru `mt32pi-build` (`build_demoscene_test.sh`). Výstup do
`out/demoscene/`: `demoscene_presets.csv` (špička, RMS, f0, zátěž, hlasy pro
každý patch), `demoscene_<varianta>.wav` (C4 všech patchů za sebou),
`demoscene_demo_<varianta>.wav`. Návratový kód 0 = OK.

```powershell
powershell -ExecutionPolicy Bypass -File tests\demoscene\run_demoscene_test.ps1
```

Části:
1. **Ladění f0** (autokorelace, oktáva složená) na notách 48 / 60 / 72:
   Falcon „SUB“, Slaughter „Sqr Flt Bass“ (tolerance 5 c), Tunefish „Saaaaw“
   (20 c – patch má náhodný „slop“ ±1 Hz).
2. **Profil knobů** v `controllermap.cpp` má stejné CC (102–109) a názvy jako
   jádro (`GetKnobName`); tabulka zisků má stejný počet jako patchů.
3. **Každý patch** (72 + 123 + 91): C4 0,8 s + dozvuk 0,6 s – ne-ticho
   (špička > 1e-4), bez NaN / Inf, špička ≤ 1,0; f0 C4 do CSV;
   **zátěž 1 s** akordu na plný strop hlasů (jedno jádro PC).
4. **Ovládání:** bank select + program change (Tunefish / Softstrings),
   pitch bend +2 půltóny (Slaughter, Tunefish), knob K1 cutoff (Slaughter
   „Sqr Flt Bass“, K3 = 64), sustain (držení a uvolnění).

Výsledek 2026-12-23 (strop 8 hlasů): **OK (0 chyb)**.
- Ladění: Falcon SUB 0,0 c; Slaughter Sqr Flt Bass ≤ 0,1 c; Saaaaw −13,6 /
  +3,5 / +1,1 c.
- Špičky max 0,51 (Falcon), 0,76 (Slaughter), 0,94 (Tunefish).
- Zátěž (průměr / max, i5-3570): Falcon 11,3 / 27,9 %, Slaughter 7,1 /
  25,5 %, Tunefish 4,9 / 24,5 %. Se stropem 12 / 10 / 8 to bylo 9,3 / 8,4 /
  3,4 % – měření je hlučné (souběžné procesy na PC).
- Laděné patche do 10 c: Falcon 37/59, Slaughter 27/64, Tunefish 46/68
  (zbytek = unisono, rozladění, neharmonické a bicí patche – očekávané).
- Pitch bend Slaughter +199 c, Tunefish +95 c (patch má rozsah 1 tón);
  knob K1: jas 0,165 → 0,026; sustain: drženo RMS 0,10, po uvolnění 0,00009.
- Dřívější běh se stropem 32 / 24 / 12 hlasů: průměr 21 / 17 / 5,5 % → strop
  snížen na 8 (odhad Pi).
- Bez flush-to-zero dělaly denormály v dozvucích Tunefishe až 88 % (opraveno
  `CFlushDenormals` v `Render`).

## 2026-12-23 18-10-00 check_aarch64 – překlad pro Pi (newlib, C++14)
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: DEMOSCENE, AARCH64, NEWLIB, PŘEKLAD

```powershell
docker run --rm -v mt32pi-work:/work:ro -v "D:\Sources\CPP\ACRSynth:/src:ro" mt32pi-build sh /src/tests/demoscene/check_aarch64.sh
```

Překládá `aarch64-none-elf-g++` s přepínači kernelu (`-std=c++14
-ffreestanding`, newlib z circle-stdlib) převzatý kód, jádro a obal
(`-Werror`) a společné soubory `mt32pi.cpp`, `panel.cpp`, `controllermap.cpp`,
`config.cpp`; vypíše velikosti a nedefinované symboly (`nm -u`). Pi build se
nespouští.

Výsledek 2026-12-23: **aarch64 OK**. Text: WaveSabre 36 KB, Tunefish 27 KB,
jádro + obal 133 KB (z toho většina tabulky patchů). Nedefinované jen libc /
libm / libstdc++ (`sin`, `powf`, `expf`, `fmod`, `ldexp`, `abs`, `new` …).
Opraveno cestou: chybějící `M_PI`, `M_LN2`, `M_LN10` (newlib v přísném
C++14) a `abs()` bez `stdlib.h` v Tunefishi; `-Wextra` výčet × size_t v obalu.

## 2026-12-23 18-15-00 infoscreen + controllermap s Demoscene
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: DEMOSCENE, CC, KNOBY, TÁHLA, INFOSCREEN

Stejný příkaz jako `TESTS_ACRSynth.md` (záznam 2026-12-08 17-20-00), se
složkou worktree jako `/src`. Nové kontroly v `controllermap_test.cpp`: profil
pro každý syntezátor (Falcon, Slaughter, Tunefish 4), knoby CC 102–109,
návrat na profil enginu pro neznámou variantu, Slaughter K1 → CC 102,
F4 → CC 76, Tunefish F5 → CC 5, Falcon F6 zahozeno. Výsledek: **OK**.

## 2026-12-23 16-00-00 profile_demoscene – profil gprof WaveSabre
- Stav: **MĚŘENÍ** · Opakovat: ne · Prostředí: Docker · Klíče: DEMOSCENE, WAVESABRE, ZÁTĚŽ, GPROF

```powershell
docker run --rm -v "D:\Sources\CPP\ACRSynth:/src:ro" mt32pi-build sh /src/tests/demoscene/profile_demoscene.sh 0 Garrix 16
```

`demoscene_bench.cpp` (strop 64 hlasů, 10 s, argumenty varianta, patch,
počet not) s `-pg`. Výsledek: Falcon „Garrix“ 16 not = 32 hlasů 70,8 %
jádra PC: `FastSin` 29 %, `FalconVoice::Run` 20 %, `Square35` 18 %,
`Envelope::Next` 8 %, `acrExp2` 5,6 %. Slaughter „Laser Riser 1“ 24 hlasů
53,9 %: `Oscillator::Next` 49 %, `Run` 11,6 %, `FastSin` 10,9 %. Podle toho
výstupně shodné úpravy (Square35 jen pro nenulovou vlnu, vibrato jednou za
vzorek, Exp2 bez `pow`, Oscillator bez `fmod`) a strop 8 hlasů.

## 2026-12-23 14-00-00 demoscene_presets.py – převod patchů
- Stav: **NÁSTROJ** · Opakovat: ano · Prostředí: Win · Klíče: DEMOSCENE, WAVESABRE, TUNEFISH, PRESETY

```powershell
C:\ProgramData\anaconda3\python.exe -I tools\demoscene_presets.py <WaveSabre> <tunefish> src\synth\demoscene\demoscenepresets.inc [--list]
```

Čte `*.als` (gzip XML Ableton) z `Tests/WaveSabreConvertTests/Tests` a
`factorypatches.hpp`; cesty viz `archive/banks/demoscene/README.md`.
Výsledek: Falcon 72, Slaughter 123, Tunefish 91 patchů. `--list` vypíše
patche s efekty a tempem.

## 2026-12-23 17-30-00 demoscene_wav_test --calibrate – tabulka zisků
- Stav: **NÁSTROJ** · Opakovat: ano · Prostředí: Docker · Klíče: DEMOSCENE, HLASITOST, KALIBRACE

```powershell
$env:DEMOSCENE_ARGS="--calibrate"; docker run --rm -e DEMOSCENE_ARGS -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\out:/out" mt32pi-build sh /src/tests/demoscene/build_demoscene_test.sh
```

Vykreslí každý patch bez zisku a zapíše `out/demoscene/demoscenegain.inc`
(zisk = min(0,1 / RMS, 0,5 / špička), 1/64–16); soubor se ručně zkopíruje do
`src/synth/demoscene/`. Spustit znovu po každé změně patchů.
