# TESTS – OB-Xd (Oberheim OB-X / OB-Xa, OB-Xd 2.10)

<!-- INDEX:START -->
<!-- INDEX:END -->

## 2026-12-08 12-10-00 scan_patches – které patche OB-Xf jdou převést
- Stav: **NÁSTROJ** · Opakovat: ano · Prostředí: Win · Klíče: OBXD, OBXF, PROGRAMY, PATCHE

`tests/obxd/scan_patches.py` projde 621 továrních patchů OB-Xf (CC0) v
`archive/src/obxd/OB-Xf/assets/installer/Surge Synth Team/OB-Xf/Patches` stejnou
kontrolou jako generátor. Převoditelných **170 / 621**; důvody odmítnutí: ring
modulace 303, LFO2 203, filtr Xpander 102, LFO na hlasitost 71, synchronizace LFO
s tempem 66, invertovaná obálka PW 53 / výšky 29, transpozice 9. Podle výpisu se
vybralo 64 programů (`SELECTION` v `gen_programs.py`).

```powershell
C:\ProgramData\anaconda3\python.exe tests\obxd\scan_patches.py
```

## 2026-12-08 12-20-00 gen_programs – tabulka 64 programů z patchů OB-Xf
- Stav: **NÁSTROJ** · Opakovat: ano · Prostředí: Win · Klíče: OBXD, OBXF, PROGRAMY, GENERÁTOR

`tests/obxd/gen_programs.py` převede vybrané patche OB-Xf na 80 parametrů OB-Xd
2.10 (inverze OB-Xf `src/state/ObxdImporter.cpp`), počet hlasů patche a úroveň
programu z `tests/obxd/program_levels.txt` a zapíše `src/synth/obxd/obxdprograms.cpp`
(čísla se ručně nepřepisují). Úrovně zapisuje `obxd_wav_test` do
`out/obxd_program_levels.txt` (akord → špička 0,65); po změně programů nebo DSP
soubor zkopírovat do `tests/obxd/` a generátor pustit znovu (úrovně se ustálí po
dvou bězích).

```powershell
C:\ProgramData\anaconda3\python.exe tests\obxd\gen_programs.py > src\synth\obxd\obxdprograms.cpp
```

## 2026-12-08 12-50-00 bench_obxd – zátěž a profil instrukcí, rychlá matematika
- Stav: **MĚŘENÍ** · Opakovat: ano · Prostředí: Docker · Klíče: OBXD, ZÁTĚŽ, CPU, CALLGRIND, FASTMATH

`tests/obxd/bench_obxd.sh [profile]` (`obxd_bench.cpp`): 9 programů, akord 6 not,
polyfonie 6, minimum z 8 měření po 0,25 s; s `profile` navíc callgrind (instaluje
valgrind do dočasného kontejneru).

```powershell
docker run --rm -v mt32pi-work:/work -v "D:\Sources\CPP\ACRSynth:/src:ro" mt32pi-build sh /src/tests/obxd/bench_obxd.sh profile
```

| Varianta | čas (i5-3570, Docker) | instrukce 6 hlasů × 1 s |
|---|---|---|
| rychlá matematika (`obxd_fastmath.h`) | 50–56 ms / 1 s (mono 9 ms) | 255 M (~885 / hlas / vzorek) |
| libm (`-DOBXD_EXACT_MATH`) | 48–61 ms / 1 s | 296 M |

Čas se mezi variantami na PC neliší (glibc má rychlé `tanf`/`expf`, měření v
Dockeru kolísá až 2×, jednotlivé hodnoty např. Diver 48 vs 85 ms), instrukcí je
o 14 % méně. Nejvíc stojí oscilátory s BLEP (~27 %), hlas (portamento, obálky,
zpožďovací linky ~25 %), 24dB filtr (~13 %). Odhad Pi 3: 7–10× PC (newlib
`tanf`/`expf`/`atanf` jsou pomalejší než glibc, tam rychlá matematika pomůže víc),
tj. 6 hlasů ~30–50 % jednoho jádra → výchozí polyfonie 6, max 8. **Na desce
neměřeno** – engine loguje „Render load …“ každých 10 s hry.

## 2026-12-08 13-00-00 obxd_compare – rychlá matematika proti libm
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: OBXD, FASTMATH, PŘESNOST

`tests/obxd/obxd_compare.cpp` přeložený dvakrát (s a bez `-DOBXD_EXACT_MATH`):
každý 8. program, akord 6 not 1 s + doznění, surový výstup; engine je
deterministický (pevná semínka `Random`), porovnává se vzorek po vzorku. Spouští
ho `tests/obxd/build_obxd_test.sh` (krok 1).

Výsledek: rozdíl **−65,9 dB** vůči signálu, max. |rozdíl| 0,0034 (limit −40 dB).

## 2026-12-08 13-20-00 obxd_wav_test – 64 programů na PC
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: OBXD, LADĚNÍ, VELOCITY, SUSTAIN, PITCHBEND, WAV

`tests/obxd/build_obxd_test.sh` (g++ v `mt32pi-build`, `-Wall -Wextra`, bez
varování; engine OB-Xd přes `-isystem` z klonu v `mt32pi-work`). Zapisuje
`out/obxd_test.wav` (329 s) a `out/obxd_program_levels.txt`.

```powershell
docker run --rm -v mt32pi-work:/work -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\out:/out" mt32pi-build sh /src/tests/obxd/build_obxd_test.sh
```

| Část | Výsledek |
|---|---|
| 64 programů: A4 + akord 6 not (vel. 100), polyfonie 6 | špičky 0,525–0,820 (cíl 0,65, limit 0,4–0,9), doznění do ticha 1,5–10,5 s |
| ladění A4 (Goertzel kolem A v oktávě programu) | rozladěné pady a vibrato −11 až +17 centů (tolerance ±25); 8 programů se nekontroluje (efekty, xmod, kvinty, Diver +70 a Tubular Bells +43 centů = Tune patche) |
| referenční ladění (MelloWow: bez detune a modulace) | A4 → 440 Hz, −1,8 centu (tolerance ±5) – převod oktávy OB-Xf → OB-Xd sedí |
| velocity 30 / 64 / 120 (French Horn, C4) | 0,040 / 0,091 / 0,161 |
| sustain pedál (Obright Original) | nota pod pedálem 0,134, po uvolnění pedálu 0,0000 |
| pitch bend max. | rozsah 2: −4 centy od A+2; rozsah 12: 0 centů od A+12 |
| 7 kláves na 6 hlasů (Obright Original, „as played“) | nejstarší C3 59 → 35 dB, nová G#5 25 → 56 dB, 6 hlasů |
| CPU akord 6 not | 36–114 ms / 1 s (kolísá, viz bench), mono 11–17 ms |
| 6 / 8 hlasů Obright Original | 40 / 56 ms / 1 s, špička 0,65 / 0,81 |

Oprava podle běhů: bez úrovní programů měl akord 0,19–1,78 (E. Piano 2,
Sadness Radio, French Horn přes 1) → tabulka úrovní (2 iterace). Kradení hlasů
nejdřív hlásilo FAIL: měřilo C3 / A5 bez ohledu na oktávu programu a A5 = 3.
harmonická D4 → frekvence podle oktávy programu a nová nota G#5.

## 2026-12-08 13-35-00 selftest – tiché programy OB-Xd kvůli snare bez note-off
- Stav: **DIAGNOSTIKA** · Opakovat: ne · Prostředí: Win · Klíče: OBXD, SELFTEST, WINDOWS, SNARE

První Windows selftest: 3 programy OB-Xd „TICHO“ (44 OBX Bass 2, 46 Back To The
Future, 50 Slim Jim), přitom v host testu hrají. Příčina: selftest u každé
banky posílá snare `99 26 64` (kanál 10, nota 38) bez note-off; OB-Xd s
`channel = 0` ji drží, každou bankou přibude další držený hlas D2, až obsadí
všechny (mono Back To The Future hned) a programy s prioritou nejnižší noty
vyšší noty akordu jen řadí do fronty. Oprava v `win/main_win.cpp`: po akordu
i note-off snare `89 26 00`. Vedlejší efekt: zaseknutá snare dřív maskovala i
pomalé programy jiných enginů – teď DX7 bank 38 a JX10 bank 47 (Helicopter)
hlásí TICHO (pomalý náběh, akord jen 0,4 s), viz `TODO_OBXD.md`.

## 2026-12-08 13-40-00 build kernelu a Windows selftest s OB-Xd
- Stav: **OK** · Opakovat: ano · Prostředí: Docker, Win · Klíče: OBXD, BUILD, KERNEL, WINDOWS, SELFTEST

`docker/build_hammond.sh` (pi3-64, JV880=1), 0 varování: `kernel8.img`
**2 653 932 B gzip** (4 455 424 B nekomprimovaně, limit 8 MB; proti JX10 +54 KB
gzip / +95 KB). Zkopírován do `out\sdcard\kernel8.img` (`out\sdcard\mt32-pi.cfg`
nepřepsán). První build: `std::lround` v newlib `-std=c++14` chybí →
`roundToInt` jako JUCE.

Windows (`win/build_win.sh`, `ACRSynth.exe` 4 623 872 B), selftest (GUI proces –
čekat na konec):

```powershell
$p = Start-Process D:\Sources\CPP\ACRSynth\out\win\ACRSynth.exe -ArgumentList "--selftest" -PassThru; $p.WaitForExit()
```

`out\win\selftest\report.txt`: `12 OB-Xd peak 0.553 OK, render 45.5 ms per 1 s`;
tlačítkem 2 všech 64 programů a návrat na 1, akord 4 not + snare 0,29–0,95 (po
limiteru), žádný tichý. Displej `12_OB-Xd_*.pbm`: `1 Obright Original` /
`OB-Xd  4/6 voices` + úroveň.

## Neověřeno
- Běh na Pi 3 (zvuk, LCD, tlačítko 2, **zátěž** – log „Render load“) – na desku
  jen po dotazu.
- Poslech programů proti OB-Xf / OB-Xd pluginu (převod parametrů je ověřený jen
  laděním, úrovní a během bez chyb).
