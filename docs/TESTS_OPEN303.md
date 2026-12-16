# TESTS – OPEN303 (engine TB-303 / Open303)

<!-- INDEX:START -->
<!-- INDEX:END -->

## 2026-12-06 17-35-00 open303_wav_test – basová linka na PC
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: OPEN303, TB303, PRESET, SLIDE, WAV

Spouští jádro `src/synth/open303/open303core.cpp` s nezměněným Open303
(`external/open303/Source/DSPCode`) nativním g++ v kontejneru `mt32pi-build`, se
stejnými přepínači jako kernel (`-include open303_prefix.h`, `-fno-strict-aliasing`).
Zapisuje `out/open303_test.wav` (24,7 s, 48 kHz).

Spuštění (předtím `docker/build_hammond.sh`, který naklonuje Open303 do svazku):

```powershell
docker run --rm -v mt32pi-work:/work -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\out:/out" mt32pi-build sh /src/tests/open303/build_open303_test.sh
```

| Část | Výsledek |
|---|---|
| 1. 6 presetů, basová linka 16tin s accenty | špičky 0,712–0,774, po uvolnění ticho |
| 2. accent (velocity 127 × 80) | RMS 0,209 × 0,103 |
| 3. slide o oktávu (legato) | poměr průchodů nulou 2,000 |
| 4. pitch bend +2 půltóny | poměr 1,159 (očekáváno ~1,122; hrubý odhad z nízké noty) |
| 5. CC 74 cutoff 0 → 127 | podíl vysokých frekvencí 0,00066 → 0,00495 |
| 6. zátěž (x86) | 0,021 s CPU na 1 s zvuku |

První běh: presety Acid Squelch, Soft Saw a Resonant Pluck měly špičku 1,4–1,9 →
presety dostaly vlastní úroveň (`Level` v dB), aby měly špičku kolem 0,75.

## 2026-12-06 17-48-00 build kernelu s Open303 (Docker)
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: OPEN303, BUILD, KERNEL, DOCKER

`docker/build_hammond.sh` (pi3-64): 0 varování, `kernel8.img` 664 482 B gzip
(s MiniSynth bez Open303 647 029 B). První pokus padl na `-Werror=strict-aliasing`
z makra `EXPOFDBL` v hlavičce Open303 → `-fno-strict-aliasing` pro kód Open303.

## Neověřeno
- Běh na Pi 3: zvuk, zátěž CPU (Open303 počítá 4× převzorkovaně), LCD, tlačítko 2.
  Na desku jen po dotazu.
