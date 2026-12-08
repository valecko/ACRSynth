# TESTS – PIANO (akustické piano podle mda Piano)

<!-- INDEX:START -->
<!-- INDEX:END -->

## 2026-12-08 16-40-00 piano_wav_test – 10 programů na PC
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: PIANO, MDA, LADĚNÍ, VELOCITY, SUSTAIN, SOSTENUTO, POLYFONIE, WAV

Spouští `src/synth/piano/pianocore.cpp` se vzorky z mda-lv2 nativním g++
v kontejneru `mt32pi-build` (`-Wall -Wextra`, 0 varování). Skript si mda-lv2
naklonuje, pokud chybí. Zapisuje `out/piano_test.wav` (76,5 s).

```powershell
docker run --rm -v mt32pi-work:/work -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\out:/out" mt32pi-build sh /src/tests/piano/build_piano_test.sh
```

| Část | Výsledek |
|---|---|
| 10 programů: A4 v100 + akord 8 not C2–E5 v120 | A4 0,09–0,15; akord 0,38–0,79 (Broken Piano 0,38); po uvolnění ticho za 0,9–2,8 s; 1,4–3,4 ms CPU / 1 s |
| ladění A4 podle programu | −3,8 až −0,1 centu (Broken Piano −20,7: Fine −5 ct + velké náhodné ladění, záměr programu) |
| ladění A0–C8 (Plain Piano, v80, Goertzel) | C2–C8 ±0,4 centu; A0–B1 −3,7 až 0 (nejhorší nota 25); max 3,7 |
| velocity 20 / 40 / 64 / 90 / 110 / 127 (C4) | 0,007 / 0,022 / 0,051 / 0,132 / 0,189 / 0,243 (rostoucí) |
| damper pedál | klávesa uvolněná pod pedálem po 1 s 0,011; 10 úhozů téže klávesy pod pedálem → 1 hlas; po uvolnění pedálu ticho, 0 hlasů |
| klávesa držená přes uvolnění pedálu | zní (0,011), po uvolnění klávesy 0 hlasů |
| sostenuto | C3 držené, C5 ne → po 1,5 s 1 hlas; po uvolnění 0 |
| pitch bend +2 / CC 77 = 127 | +0,0 centu od B4 / +49,2 centu (očekáváno +49,2) |
| kradení hlasů | 100 not pod pedálem při 32 hlasech → 32 hlasů, špička 0,65 |
| zátěž 64 hlasů | 21–29 ms CPU na 1 s (2 běhy), cluster 64 kláves špička 1,29 (limiter v obalu) |

Opravy podle prvního běhu:
- akord 8 not měl špičku až 2,0 už se ziskem 0,45 (originál ~4,4) → zisk 0,18 a
  úroveň po programech (`TProgram::Level` 0,95–2,0), akordy 0,38–0,79;
- vzorky hrály po skupinách kláves +2,6 až +8,7 centu (konstantní v rámci
  skupiny, A4 +2,6 potvrzené i pitch bendem a CC 77) → korekce
  `KeyGroupTuning` v půltónech, teď C2–C8 ±0,4 centu;
- Broken Piano (Release 0,957) doznívá po uvolnění až 2,8 s – test teď čeká až 8 s.

## 2026-12-08 16-55-00 build kernelu a Windows selftest s Piano
- Stav: **OK** · Opakovat: ano · Prostředí: Docker, Win · Klíče: PIANO, BUILD, KERNEL, WINDOWS, SELFTEST

`docker/build_hammond.sh` (pi3-64, JV880=1), 0 varování: `kernel8.img`
**3 781 338 B gzip** (5 637 920 B nekomprimovaně, limit 8 MB; proti OB-Xd
+1 127 406 B gzip / +1 182 496 B – vzorky 1,17 MB se skoro nekomprimují).
Zkopírován do `out\sdcard\kernel8.img` (`out\sdcard\mt32-pi.cfg` nepřepsán).
Build obsahoval i rozpracované změny jiné session v `src/lcd/drivers`.

Windows (`win/build_win.sh`, `ACRSynth.exe` 5 807 616 B), selftest (GUI proces –
čekat na konec):

```powershell
$p = Start-Process D:\Sources\CPP\ACRSynth\out\win\ACRSynth.exe -ArgumentList "--selftest" -PassThru; $p.WaitForExit()
```

`out\win\selftest\report.txt`: `13 Piano peak 0.275 OK, render 3.9 ms per 1 s`;
tlačítkem 2 všech 10 programů a návrat na 1, akord 4 not + snare 0,24–0,42,
žádný tichý. Displej `13_Piano_play.pbm`: `1 MDA Piano` / `Piano  4 voices` +
úroveň; po tlačítku 2 zpráva `Piano 4 Dance Piano`.

## Neověřeno
- Běh na Pi 3 (zvuk, LCD, tlačítko 2, zátěž) – na desku jen po dotazu.
- Poslech programů 9–10 (Bright Piano, Wide Grand) a vyrovnání úrovní poslechem.
