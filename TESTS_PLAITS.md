# TESTS – PLAITS (engine Mutable Instruments Plaits)

<!-- INDEX:START -->
<!-- INDEX:END -->

## 2026-12-06 18-00-00 plaits_wav_test – 24 modelů na PC
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: PLAITS, STMLIB, MODEL, LADĚNÍ, WAV

Spouští jádro `src/synth/plaits/plaitscore.cpp` s nezměněným Plaits a stmlib
nativním g++ v kontejneru `mt32pi-build`, se stejnými přepínači jako kernel
(`-DTEST`, `-include plaits_prefix.h`). Zapisuje `out/plaits_test.wav` (25,3 s).

Spuštění (předtím `docker/build_hammond.sh`, který naklonuje eurorack a stmlib):

```powershell
docker run --rm -v mt32pi-work:/work -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\out:/out" mt32pi-build sh /src/tests/plaits/build_plaits_test.sh
```

| Část | Výsledek |
|---|---|
| 1. 24 modelů, akord 3 not | všechny slyšet, špičky 0,09 (String) až 0,67 (Wavetable), po uvolnění dozní (Six-op FM 1 má release > 6 s, po 6 s 0,5 % špičky) |
| 2. ladění A4 (aditivní model, jen základní tón) | 440,5 Hz |
| 3. velocity u kicku (40 / 127) | špička 0,018 → 0,025 |
| 4. 12 not při 4 hlasech | 4 obsazené hlasy |
| 5. zátěž 4 hlasů (x86) | většina modelů 0,006–0,06 s CPU / 1 s; Particle, String, Modal, kick, snare (už max. 2 hlasy) až 0,12–0,20 |

Opravy podle prvního běhu (stejný den):
- jeden hlas má plný rozsah Eurorack → akord 3 not až 3,0 → hlas ×0,3;
- Chiptune s TRIG = takt arpeggiátoru bez obálky, po uvolnění hrál dál → hraje
  se bez TRIG, jen přes LEVEL;
- ladění měřené na VA modelu (dva oscilátory) bylo nesmyslné → měří se na
  aditivním modelu; korekce −4,6 centu kvůli `kCorrectedSampleRate`;
- drahé modely omezeny na 2 hlasy.

## 2026-12-06 18-10-00 build kernelu s Plaits (Docker)
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: PLAITS, BUILD, KERNEL, DOCKER

`docker/build_hammond.sh` (pi3-64): 0 varování, `kernel8.img` 793 842 B gzip
(s Open303 bez Plaits 664 482 B). Postupně vyřešeno: `M_PI` v newlib (C++14),
`std::log2`/`std::fmax` v newlib, varování STATIC_ASSERT stmlib, chybějící
pravidlo Circle pro `.cc` (překládal hostitelský g++).

## Neověřeno
- Běh na Pi 3: zvuk, **zátěž CPU** (kolik hlasů zvládne jedno jádro u každého
  modelu), LCD, tlačítko 2. Na desku jen po dotazu.

## 2026-12-06 18-33-00 velikost kernelu s Plaits
- Stav: **ZASTARALÉ** · Opakovat: ne · Prostředí: Docker · Klíče: PLAITS, KERNEL, KERNEL_MAX_SIZE, CIRCLE

Build kernelu s Plaits (commit `b5d1172`, 1 589 880 B nekomprimovaně + BSS
~457 KB ≈ 2,05 MB) byl nad výchozím `KERNEL_MAX_SIZE` Circle (2 MB). Zjištěno až
při buildu s AMY; opraveno zvýšením limitu na 8 MB, viz `TESTS_AMY.md`. Kernel z
`b5d1172` na desku nedávat.
