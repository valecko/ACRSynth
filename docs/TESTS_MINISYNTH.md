# TESTS – MINISYNTH (engine MiniSynth Pi, virtuální analog)

<!-- INDEX:START -->
<!-- INDEX:END -->

## 2026-12-06 16-50-00 minisynth_wav_test – render MiniSynth na PC
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: MINISYNTH, PATCH, WAV, VA, REVERB

Spouští jádro `src/synth/minisynth/minisynthcore.cpp` s nezměněnými moduly
MiniSynth Pi (`external/minisynth/src`) nativním g++ v kontejneru `mt32pi-build`.
Hlavičky Circle nahrazuje `tests/minisynth/compat/` (types, CString, Properties
čtené přes stdio, FatFs). Kolizi `rand_r()` s glibc obchází
`compat/minisynth_prefix.h` (v kernelu kolize není). Zapisuje
`out/minisynth_test.wav` (44,3 s, 48 kHz stereo).

Spuštění (předtím `docker/build_hammond.sh`, který naklonuje MiniSynth do svazku):

```powershell
docker run --rm -v mt32pi-work:/work -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\out:/out" mt32pi-build sh /src/tests/minisynth/build_minisynth_test.sh
```

| Část | Výsledek |
|---|---|
| 1. patche | 6 ukázkových (`config/patch0,2–6.txt`) načteno |
| 2./3. akord 4 not, pak release + dozvuk | DIGI-PIANO 0,937 · CHIPTUNE80 0,489 · POLY-BRASS 0,324 · PIPE-ORGAN 0,306 · STRNG-MACH 0,499 · SPACE-PAD 0,547; po doznění ticho, 0 hlasů |
| 4. CC 74 cutoff 20 → 120 | podíl vysokých frekvencí 0,00027 → 0,00815 |
| 5. sustain, 30 not | pedál drží notu; 16 hlasů, špička 3,18 (bez gainu a limiteru enginu) |
| 6. zátěž 16 hlasů (x86) | 0,134 s CPU na 1 s zvuku |

Z bodů 5 a 6: výchozí `[minisynth] gain = 0.5` s měkkým limiterem a
`polyphony = 8` (MiniSynth Pi sám dává 6 hlasů na jádro Pi 2/3).

## 2026-12-06 17-02-00 build kernelu s MiniSynth (Docker)
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: MINISYNTH, BUILD, KERNEL, DOCKER

`docker/build_hammond.sh` (pi3-64): 0 varování, `kernel8.img` 647 029 B gzip
(s OPL3 bez MiniSynth 633 263 B). První pokus padl na generování závislostí
(`.d` se tvoří zvláštním pravidlem bez `-iquote`) – opraveno v `Kernel.mk`.

## Neověřeno
- Běh na Pi 3: zvuk, **zátěž CPU** (kolik hlasů zvládne jedno jádro), LCD,
  tlačítko 2, načtení patchů ze SD. Na desku jen po dotazu.
