# TESTS – AMY (engine AMY: Juno-6, DX7, bicí)

<!-- INDEX:START -->
<!-- INDEX:END -->

## 2026-12-06 18-20-00 amy_wav_test – Juno-6, DX7 a bicí na PC
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: AMY, JUNO, DX7, LADĚNÍ, PŘEVZORKOVÁNÍ

Spouští jádro `src/synth/amy/amycore.cpp` + `amyglue.c` s nezměněným AMY nativním
gcc/g++ v kontejneru `mt32pi-build`, se stejnými přepínači jako kernel
(`-DAMY_NO_MINIAUDIO -DAMY_HOST_MIDI -DAMY_WAVETABLE`). Zapisuje
`out/amy_test.wav` (29,9 s, 48 kHz – převzorkováno z 44,1 kHz).

Spuštění (předtím `docker/build_hammond.sh`, který naklonuje AMY do svazku):

```powershell
docker run --rm -v mt32pi-work:/work -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\out:/out" mt32pi-build sh /src/tests/amy/build_amy_test.sh
```

| Část | Výsledek |
|---|---|
| 1./2. akord 4 not, pak release | Juno 0: 0,237 · Juno 10: 0,510 · Juno 50: 0,454 · DX7 0: 0,494 · DX7 10: 0,535; po release ticho |
| 3. bicí (kanál 10, kick/snare/hi-hat) | špička 0,509 |
| 4. ladění A4 (Juno 0, Goertzel 300–600 Hz) | 440,0 Hz – převzorkování 44,1 → 48 kHz sedí |
| 5. zátěž 6 hlasů Juno (x86) | 0,008–0,028 s CPU na 1 s zvuku |

Poznatky z ladění testu: nota hned po program change se ztratí, dokud AMY
načítá patch (v testu pauza 0,1 s – na desce stejné chování, viz TODO);
autokorelace na Juno (sub-oscilátor, chorus) selhávala → měření přes Goertzel.

## 2026-12-06 18-33-00 build kernelu s AMY (Docker) a limit velikosti kernelu
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: AMY, BUILD, KERNEL, KERNEL_MAX_SIZE, CIRCLE

`docker/build_hammond.sh` (pi3-64): 0 varování, `kernel8.img` 1 172 607 B gzip,
v paměti text 2 198 789 + data 9 176 + bss 457 488 B, `_end` = 0x30B2B0.
Výchozí `KERNEL_MAX_SIZE` Circle (2 MB, konec 0x280000) by to přesáhlo (už build
s Plaits byl ~2,05 MB) → `-DKERNEL_MAX_SIZE=0x800000` v `Makefile`, knihovny
Circle ve svazku přeloženy `docker/rebuild_circle.sh` (libcircle, fatfs, wlan,
wpa_supplicant 18:30–18:32, kernel 18:33).

Ověření velikosti:

```powershell
docker run --rm -v mt32pi-work:/work mt32pi-build sh -c "cd /work/hammond && aarch64-none-elf-size kernel8.elf && aarch64-none-elf-nm kernel8.elf | grep -w _end"
```

## Neověřeno
- Běh na Pi 3: zvuk, zátěž CPU, LCD, **start kernelu s větším KERNEL_MAX_SIZE**
  (týká se všech enginů). Na desku jen po dotazu.
