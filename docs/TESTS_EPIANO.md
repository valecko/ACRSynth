# TESTS – EPIANO (elektrické piano podle mda ePiano)

<!-- INDEX:START -->
<!-- INDEX:END -->

## 2026-12-08 07-40-00 epiano_wav_test – 8 programů na PC
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: EPIANO, MDA, RHODES, LADĚNÍ, VELOCITY, SUSTAIN, WAV

Spouští `src/synth/epiano/epianocore.cpp` se vzorky z mda-lv2 nativním g++
v kontejneru `mt32pi-build` (`-Wall -Wextra`). Skript si mda-lv2 naklonuje, pokud
chybí. Zapisuje `out/epiano_test.wav` (34,2 s).

```powershell
docker run --rm -v mt32pi-work:/work -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\out:/out" mt32pi-build sh /src/tests/epiano/build_epiano_test.sh
```

| Část | Výsledek |
|---|---|
| 8 programů: A4 + akord 6 not | špičky 0,46–0,77, A4 −2 až 0 centů, po uvolnění 0 hlasů, 1,3–4,7 ms CPU / 1 s |
| velocity 30 / 64 / 120 (C4) | 0,024 / 0,075 / 0,207 (3 vrstvy vzorků) |
| sustain pedál | nota pod pedálem 0,074, po uvolnění pedálu 0,0000 |
| pitch bend +2 | 0 centů od B4 |
| 40 rychlých not při 16 hlasech | 16 hlasů (kradení nejtiššího) |

Oprava podle prvního běhu: akord 6 not měl špičku 1,1–1,5 → výstup ×0,5.

## 2026-12-08 07-55-00 build kernelu a Windows verze s ePiano
- Stav: **OK** · Opakovat: ano · Prostředí: Docker, Win · Klíče: EPIANO, BUILD, KERNEL, WINDOWS, SELFTEST

`docker/build_hammond.sh` (pi3-64, JV880=1): `kernel8.img` 2 347 384 B gzip
(3 544 200 B nekomprimovaně, limit 8 MB). Windows `ACRSynth.exe --selftest`:
ePiano špička 0,421, 2,3 ms CPU / 1 s; tlačítkem 2 všech 8 programů 0,41–0,60.

## Neověřeno
- Běh na Pi 3 (zvuk, LCD, tlačítko 2) – na desku jen po dotazu.
- Poslech nových programů 6–8 (Overdrive, Suitcase, Dyno).
