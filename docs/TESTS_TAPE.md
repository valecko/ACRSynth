# TESTS – Tape (Mellotron / Chamberlin)

Vlastní kód bez knihoven: jádro `CTapeSet` / `CTapeCore` (`src/synth/tape/tapecore.cpp`),
obal `CTapeSynth` (`src/synth/tapesynth.cpp`), čtení WAV `granularwav.cpp`. Testy
používají syntetické vzorky, nahrávky uživatele (Sonic Bloom, jen lokálně) a přibalené
pásky CC BY z PicoFaceMT.

<!-- INDEX:START -->
<!-- INDEX:END -->

## 2026-12-10 19-30-00 tape_test – názvy not, loader, ladění, pásek, wow / flutter, presety, zátěž
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: TAPE, MELLOTRON, WAV, MIDI, ZÁTĚŽ

`tests/tape/build_tape_test.sh`: přeloží `tapecore.cpp` a `granularwav.cpp` s
`-Wall -Wextra -Werror` nativním g++ v kontejneru `mt32pi-build` a spustí `tape_test`.
Demo `out/tape_demo.wav` (akord C3–C5 se sinusovými pásky, presety 1–4). Návratový
kód 0 = OK.

```powershell
docker run --rm -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\out:/out" mt32pi-build sh /src/tests/tape/build_tape_test.sh
```

Kontroly (výsledky 2026-12-10):
- názvy souborů → nota: 23 případů (`C4`, `C3` s oktávou 3 / 4, `F#4`, `Bb2`, `Fs3`,
  `Flute G2`, `fl_g2`, `Cello A#2 v1`, `STR_Ab2`, `043`, `C-1`, `G9`; bez noty
  `Cello`, `Strings 1`, `Bass`, `200`, `A9` → −1)
- loader z paměti: 16 bit stereo 44,1 kHz (převzorkováno na 95 999 vzorků / 2 s),
  24 bit mono s notou ze `smpl`, float 96 kHz; duplicitní nota a nesmysl odmítnuty;
  poměr úrovní kláves zachován (0,500), sada na −1 dB (0,890); nejbližší vzorek
  (57 → 48, 60 → 69, 0 → 48, 127 → 72)
- ladění: A4 440,00 Hz při 48 i 44,1 kHz, B4 z A4 493,88 Hz, rychlost 127 465,74 Hz,
  pitch bend +2 493,88 Hz; nestejné ladění 127: klávesa 70 −20,7 centu (stejně při
  opakování), max. odchylka v oktávě 20,7 centu
- délka pásku: 3 s → hraje v 2,85 s, od 3,05 s ticho s drženou klávesou, hlas volný;
  8 s (vzorek 9 s) → hraje do 7,9 s, od 8,1 s ticho; vzorek 1 s skončí před páskem
- wow / flutter (odchylka kmitočtu v oknech 20 ms): bez nich 0,01 centu, wow 127
  7,4 centu, flutter 127 2,4 centu
- náběh 150 ms (prvních 10 ms 0,007 proti 0,174), uvolnění 10 ms / 600 ms, sustain,
  znovu stisknutá klávesa = 1 pásek, 35 hlasů + 36. krade, CC 120, velocity 1 / 127
  = 0,142 / 0,189
- šum 127: 1 pásek RMS 0,022, 8 pásků 0,063, bez pásků ticho; saturace 127 crest
  1,414 → 1,283; tón 0: 5 kHz −25 dB, tón 110: −0,0 dB
- 12 presetů: akord 5 not RMS 0,23–0,40, špička 0,34–1,08 (Clean Tape bez saturace,
  limiter je ve wrapperu), bez NaN, po uvolnění ticho
- zátěž: 35 pásků ~19 ms CPU na 1 s zvuku (PC)
- sada ze souborů WAV (`/tmp/tapeset`, výběr `*.wav` a pořadí jako `CTapeSynth::LoadSet`):
  syntetická „Test Flute“ (13 not 48–72, 44,1 kHz, `readme.txt` přeskočen) – akord zní
  (RMS 0,30) a po uvolnění utichne → `out/tape_synthetic.wav`; prázdná sada = 0 not
  (podmínka `No tape samples`, engine N/A), bez sady žádný hlas a ticho → `out/tape_na.wav`
  (doplněno 2026-12-10 jako rychlá náhrada selftestu)

## 2026-12-10 19-40-00 make_tape_samples – syntetické sady pásků
- Stav: **NÁSTROJ** · Opakovat: ano · Prostředí: Win · Klíče: TAPE, WAV, GENERÁTOR, SELFTEST

`tests/tape/make_tape_samples.py` (numpy, Anaconda): sady `Test Flute` (35 kláves
G2–F5, `Flute G#2.wav`, 48 kHz 16 bit mono, 9 s), `Test Strings` (`STR_Ab2.wav`,
44,1 kHz 24 bit stereo, 6 s) a `Test Choir` (`043.wav`, každá 3. klávesa, 8,5 s).
Použito pro selftest Windows (~90 MB v `out\win\tape\`, ~20 s generování).

```powershell
C:\ProgramData\anaconda3\python.exe tests\tape\make_tape_samples.py out\win\tape
```

## 2026-12-10 19-50-00 check_aarch64 – překlad s přepínači kernelu Pi
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: TAPE, AARCH64, KERNEL, BUILD

`tests/tape/check_aarch64.sh`: `tape/tapecore`, `tapesynth`, `granular/granularwav`,
`granularsynth` a společné `mt32pi.cpp`, `controllermap.cpp`, `config.cpp`, `panel.cpp`
přeloží `aarch64-none-elf-g++` s přepínači Circle (`-std=c++14`, newlib,
`-Wall -Wextra -Werror`) do `/tmp`; kernel se nestaví. Výsledek: OK (objekty ~42 KB včetně souborů Granular).

```powershell
docker run --rm -v mt32pi-work-tape:/work:ro -v "D:\Sources\CPP\ACRSynth:/src:ro" mt32pi-build sh /src/tests/tape/check_aarch64.sh
```

## 2026-12-10 21-10-00 selftest – Tape se syntetickými sadami a bez sad (N/A)
- Stav: **OK** · Opakovat: ne · Prostředí: Win · Klíče: TAPE, SELFTEST, PANEL, NA

> Celý selftest se podle zadání spouští až po ukončení vývoje v hlavní session; pro
> Tape stačí rychlé testy (Windows build, `tests/infoscreen`, `tests/tape`). Tento běh
> proběhl ještě před změnou zadání.

`out\win\ACRSynth.exe --selftest` (build `win/build_win.sh` do `out\win\` worktree,
svazek `mt32pi-work-tape`), dvakrát:
- se sadami z `make_tape_samples.py` v `out\win\tape\`: `26 Tape peak 0.615 OK,
  render 6.3 ms per 1 s of audio`, variants 3, presets 12; každá sada (Test Choir,
  Test Flute, Test Strings) × každý preset zní (peak 0,29–0,98). Log: načtení sad
  170 / 554 / 373 ms (9,6 / 29,5 / 19,7 MB), 0 přeskočených souborů. OLED: `30 Tape`,
  preset, sada a délka pásku. Výstup `out\win\selftest\26_Tape*`.
- bez sad (`tape` přejmenována): `26 Tape N/A: No tape samples`, v seznamu
  „skipped (init failed)“, log `No tape samples: put WAV files … in SD:tape/<set name>/`.
  Výstup `out\win\selftest_no_tape\`.
- Jeden běh trvá ~18 min (všech 37 položek menu, varianty načítají WAV).

## 2026-12-15 12-30-00 tape_scan – skutečné sady Mellotronu (Sonic Bloom #1–#3)
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: TAPE, MELLOTRON, WAV, NÁSTROJ

`tests/tape/tape_scan.cpp` + `build_tape_scan.sh`: každou podsložku `out/win/tape`
načte stejně jako `CTapeSynth` (`*.wav` podle abecedy, bez jmen s tečkou na začátku,
`CTapeSet::LoadFile`, `Finalize`), vypíše noty, rozsah, přeskočené soubory, chybějící
klávesy, délku vzorků a měřítko sady; ukázky do `out/tape_scan/<sada>.wav`
(stupnice C4–C5, akord C3 E3 G3 C4, krajní klávesy; preset M400 Classic).

```powershell
docker run --rm -v "D:\Sources\CPP\ACRSynth\out:/out" -v "D:\Sources\CPP\ACRSynth:/src:ro" mt32pi-build sh /src/tests/tape/build_tape_scan.sh
```

Výsledek (sady z `archive\banks\tape\`, rozbalené bez `__MACOSX`):
- 23 sad × 35 not 43–77 (G2–F5), 0 přeskočených, 6,0–8,2 s (Vibes 2,9 s), měřítko
  0,89–1,66, ~23–26 MB RAM na sadu; syntetické sady jako dřív (Test Choir 12 not)
- ukázky: špička 0,39–0,55, RMS akordu 0,07–0,16, bez ořezu
- výška (Python, autokorelace + spektrum, jednorázově): třída tónu A3 / A4 sedí ve
  všech sadách; MK2 Flute, MK2 Violins, M300A, Trumpet, Vibes o oktávu výš, Cello
  a Church Pipe Organ o oktávu níž (soubor = klávesa Mellotronu, jako originál);
  M300B a Woodwinds brum ~60 Hz

## 2026-12-23 10-20-00 make_ccby_sets – přibalené pásky PicoFaceMT (CC BY 4.0)
- Stav: **NÁSTROJ** · Opakovat: ano · Prostředí: Win · Klíče: TAPE, MELLOTRON, WAV, CCBY, NÁSTROJ

`tests/tape/make_ccby_sets.py` převede 10 pásků PicoFaceMT (C pole `mello_*.cpp`, čte přímo
ZIP snapshotu `archive\src\picovintage\PicoVintageSynthCollection-523cf0d3….zip`) na
`<sada>/<nota>.wav` + `CREDITS.txt`; smyčku rozvine do 12 s. Použito pro přibalené sady
Tape; v buildu ho volá `tools/install_banks.py`.

```powershell
C:\ProgramData\anaconda3\python.exe -I tests\tape\make_ccby_sets.py "D:\Sources\CPP\ACRSynth\archive\src\picovintage\PicoVintageSynthCollection-523cf0d3807b00a039381f55cfd3e8a229b8ca28.zip" <scratch>\out\win\tape
```

Výsledek: 10 sad × 12 nahrávek (cents zón vždy 0), klávesy G2–F5 (M300B Violin do G5),
120 × 529 312 B = 63,5 MB.

## 2026-12-23 10-25-00 tape_scan – přibalené pásky CC BY (f0, úrovně)
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: TAPE, MELLOTRON, WAV, CCBY

`tape_scan` rozšířen o odhad f0 každého vzorku (rozdílová funkce, okno 0,1 s od 1,0 s,
hledání ±6 půltónů kolem noty z názvu) a RMS vůči nejhlasitějšímu vzorku sady.
Spuštěno na sadách z `make_ccby_sets.py` ve scratchpadu (`/out` = scratch):

```powershell
docker run --rm -v "<scratch>\out:/out" -v "<worktree>:/src:ro" mt32pi-build sh /src/tests/tape/build_tape_scan.sh
```

Výsledek: 10 sad, 12 not 44–76 (M300B 45–77), 0 přeskočených, 12,0 s, měřítko 0,89–1,08,
13 499 KB na sadu. f0 do ±40 centů (max M300B A#4 +38, Cmb Choir B4 +35, ostatní ≤ 24);
M400 Cello D3, D4, F4, G#4, D#5 −400 až −655 = hraniční hodnoty hledání → spektrum
(`check_ccby_sets.py`): nahrávky znějí o oktávu níž (jako Sonic Bloom Cello a originál).
Úrovně v sadě −3 až −8 dB, Cello −13 dB (B4). Ukázky `<scratch>\out\tape_scan\*.wav`
(neposlechnuto).

## 2026-12-23 10-35-00 check_ccby_sets – švy smyček a spektrum přibalených pásků
- Stav: **OK** · Opakovat: ano · Prostředí: Win · Klíče: TAPE, MELLOTRON, WAV, CCBY, NÁSTROJ

`tests/tape/check_ccby_sets.py <složka tape> [<sada> …]`: skok na prvních třech švech
rozvinuté smyčky (ze `smpl`) vůči 99,9% percentilu rozdílů uvnitř smyčky; u zadaných sad
vrcholy spektra (0,3 s od začátku).

```powershell
C:\ProgramData\anaconda3\python.exe -I tests\tape\check_ccby_sets.py <scratch>\out\win\tape "M400 Cello"
```

Výsledek: 120 souborů, nejhorší šev 0,77 (MKII Flute E5) – žádný skok nad běžný rozdíl
uvnitř smyčky, návratový kód 0. Cello: nejsilnější vrchol D4 145 Hz, F4 174 Hz,
G#4 206 Hz, B4 245 Hz, F5 347 Hz = o oktávu níž než klávesa.

## 2026-12-23 10-40-00 check_aarch64 a infoscreen – výchozí sada `MKII Flute`
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: TAPE, CONFIG, AARCH64, INFOSCREEN

Po změně výchozí hodnoty `[tape] set` v `include/config.def`: `tests/tape/check_aarch64.sh`
(svazek `mt32pi-work` jen ke čtení) – `aarch64 compile OK`; `tests/infoscreen` – `OK`.
