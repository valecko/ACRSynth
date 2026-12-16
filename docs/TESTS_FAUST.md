# TESTS – Faust (fyzikální modely nástrojů)

Nástroje ve Faustu (`src/synth/faust/dsp/*.dsp`) předgenerované do C++
(`src/synth/faust/gen/`, `tests/faust/generate.sh`), jádro `CFaustCore`
(`src/synth/faust/faustcore.cpp`, presety `faustpresets.cpp`), obal `CFaustSynth`
(`src/synth/faustsynth.cpp`). Žádná chráněná data.

<!-- INDEX:START -->
<!-- INDEX:END -->

## 2026-12-10 19-40-00 build_faust_compiler – kompilátor Faust 2.95.5 v Dockeru
- Stav: **NÁSTROJ** · Opakovat: ano · Prostředí: Docker · Klíče: FAUST, KOMPILÁTOR, DOCKER, GENEROVÁNÍ

`tests/faust/build_faust_compiler.sh`: rozbalí `archive/src/faust/faust-2.95.5.tar.gz`
do svazku `mt32pi-work:/work/faust` a přeloží jen kompilátor (backendy C/C++,
`light.cmake` bez WASM, LLVM, OSC a HTTP; ~5 min). Při existujícím
`/work/faust/bin/faust` stejné verze nic nedělá. Použit pro veškeré generování.

```powershell
docker run --rm -v mt32pi-work:/work -v "D:\Sources\CPP\ACRSynth:/src:ro" mt32pi-build sh /src/tests/faust/build_faust_compiler.sh
```

## 2026-12-10 19-50-00 generate – C++ nástrojů z .dsp
- Stav: **NÁSTROJ** · Opakovat: ano · Prostředí: Docker · Klíče: FAUST, GENEROVÁNÍ, DSP, ARCHITEKTURA

`tests/faust/generate.sh`: `faust -lang cpp -single -cn Faust<Nástroj> -scn CFaustDsp
-a tests/faust/arch_acrsynth.cpp` pro `strings flute clarinet brass bells modal guitar
nylonguitar harp reverb`; výstup `src/synth/faust/gen/faust_*.cpp` (430–1500 řádků)
a `include/synth/faust/faustgen.h`. Svazek `/src` musí být zapisovatelný.

```powershell
docker run --rm -v mt32pi-work:/work -v "D:\Sources\CPP\ACRSynth:/src" mt32pi-build sh /src/tests/faust/generate.sh
```

## 2026-12-10 20-10-00 faust_test – ladění, presety, legato, MIDI, zátěž
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: FAUST, LADĚNÍ, PRESET, MIDI, ZÁTĚŽ

`tests/faust/build_faust_test.sh`: přeloží jádro (`-Wall -Wextra -Werror`) a generovaný
kód nativním g++ v kontejneru `mt32pi-build` a spustí `faust_test`. Demo
`out/faust_demo.wav` (~66 s: každý preset krátká fráze – mono legato C-E-G-C,
polyfonní arpeggio a akord). `--levels` vypíše RMS presetů (srovnání `nLevel`),
`--sweep` ladění flétny a trubky podle noty × tlaku. Návratový kód 0 = OK.

```powershell
docker run --rm -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\out:/out" mt32pi-build sh /src/tests/faust/build_faust_test.sh
```

Kontroly (výsledek 0 chyb):
- ladění A4 (s transpozicí presetu): smyčce −1,4 až −0,2 centu, flétny −1,8 až +7 centů,
  klarinety a žestě do ±7 centů kromě French horn −18,7 centu (vlastnost modelu, viz
  TODO), paličky −2,4 až −1,2 centu, kytary a harfa −1,6 až −0,9 centu; zvony,
  zvonkohra: spektrální vrchol na notě (×250–500 proti ±4 %), trubicové zvony
  alikvoty 880 / 1315 Hz (2f, 3f od A4)
- nejnižší noty: Violin G3, Viola C3, Cello C2 (−1,6 centu), Double bass E1 41,21 Hz
  (+0,4), flétny B3, Bass clarinet A♯1, Trombone E2, French horn A♯1, kytary E2
  (+0,1 / +0,3), harfa C1 (−0,1), marimba A2 (+4,5)
- 7 nástrojů × 37 presetů: tón / akord zní (RMS 0,12 mono, 0,15 akord), bez NaN,
  špička < 1,5, 9 s po puštění všechny hlasy volné
- legato (Violin solo): C5 přes drženou A4 → 522,8 Hz, 1 hlas; puštění → zpět 439,9 Hz;
  pitch bend +2 → 493,8 Hz
- velocity 40 tišší než 120 (Marimba), sustain drží kytaru a puštění pedálu ji ztlumí,
  CC 120 ticho ihned
- zátěž (PC, µs na 1 s zvuku, polyfonie presetu, s dozvukem): smyčce 1 hlas 10–14 ms,
  String ensemble 6 hlasů 41 ms, flétny 10–14 ms, klarinety 8–16 ms, žestě 15–23 ms,
  zvony 6 hlasů 60–64 ms, paličky 8 hlasů 20–22 ms, kytary 6 hlasů 33–35 ms,
  harfa / koto / banjo 8 hlasů 36–40 ms; odhad Pi 3 (5–10× PC) mono 5–20 % jádra,
  zvony 30–65 %

## 2026-12-10 19-55-00 faust_test – zátěž zvonů a denormály
- Stav: **DIAGNOSTIKA** · Opakovat: ne · Prostředí: Docker · Klíče: FAUST, ZÁTĚŽ, DENORMÁLY, ZVONY

První běh: zvony 6 hlasů 118 % jádra PC (8 hlasů až 180 %), paličky 8 hlasů 20–31 %.
Příčiny: (1) parametry vyhlazené `si.smoo` (místo, charakter, jas) nutily Faust počítat
koeficienty (`pow`, `tanh`, `tan`) v každém vzorku – bez vyhlazení po blocích: zvony
6 hlasů 25 %, paličky 3–8 %; (2) denormální mezivýsledky modálních filtrů – benchmark
jednoho hlasu zvonu: 41–53 ms / 1 s bez FTZ, 11–14 ms s FTZ|DAZ (s `-ftz 2`), 8–11 ms
s FTZ a bez `-ftz` (blok 256 / 64). Řešení: hardwarový flush-to-zero v
`CFaustCore::Render`, generování bez `-ftz`, blok 128 vzorků. Výsledek viz záznam výše.

## 2026-12-10 20-20-00 check_aarch64 – překlad pro Pi (bez stavby kernelu)
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: FAUST, AARCH64, NEWLIB, PŘEKLAD

`tests/faust/check_aarch64.sh`: přepínače kernelu (aarch64-none-elf, Circle, newlib,
`-Wall -Wextra -Werror`), objekty do `/tmp`: jádro, presety, wrapper a 10 generovaných
souborů (~118 KB textu) a společné `src/mt32pi.cpp`, `controllermap.cpp`, `config.cpp`.
Navíc ověřeno, že všechny nedefinované matematické symboly objektů (`tanhf`, `powf`,
`atan2f`, …) jsou v newlib `libm.a` / `libc.a` z circle-stdlib (zbytek: `new` /
`delete`, `memcpy` / `memset` – Circle).

```powershell
docker run --rm -v mt32pi-work:/work:ro -v "D:\Sources\CPP\ACRSynth:/src:ro" mt32pi-build sh /src/tests/faust/check_aarch64.sh
```

## 2026-12-10 21-25-00 selftest – Windows verze, Faust ve všech variantách a presetech
- Stav: **OK** · Opakovat: ano · Prostředí: Win · Klíče: FAUST, SELFTEST, PRESET, PANEL

Windows build v Dockeru `mt32pi-win` (`win/build_win.sh`) a `out\win\ACRSynth.exe --selftest`
(bez okna, zvuku a MIDI; WAV a snímky displeje v `out\win\selftest\`, report
`report.txt`). Faust je 28. položka menu (index enginu 29): akord C3-C4-E4-G4 peak 0,214,
**render 14,7 ms na 1 s zvuku**; 7 variant a všech 37 presetů (6 + 5 + 4 + 4 + 4 + 9 + 5)
hraje (peak 0,03–1,0, žádné „TICHO“; mono smyčce v 0,4 s kroku jen 0,03 – pomalý náběh
smyčce). Zvony, paličky a kytary s akordem 4 not + snare na 0,96–1,0 (soft limiter).
Ostatní enginy jako dřív (MT-32 ticho a SoundScape N/A – v `out\win` nejsou ROM;
SoundFont N/A ve Windows). Infoscreen / controllermap test (`tests/infoscreen`) OK
s profilem Faust (knoby Pressure … Vibrato rate, táhla Volume, Expression, Reverb, Vibrato).

```powershell
docker run --rm -v mt32pi-work:/work -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\out:/out" mt32pi-win sh /src/win/build_win.sh
```

```powershell
D:\Sources\CPP\ACRSynth\out\win\ACRSynth.exe --selftest
```
