# TESTS – JX10 (virtuální analog podle mda JX10)

<!-- INDEX:START -->
<!-- INDEX:END -->

## 2026-12-08 10-40-00 gen_programs – tabulka programů z mdaJX10.cpp
- Stav: **NÁSTROJ** · Opakovat: ano · Prostředí: Win · Klíče: JX10, MDA, PROGRAMY, GENERÁTOR

`tests/jx10/gen_programs.py` vytáhne volání `fillpatch(...)` z originálu (bez
zakomentovaných řádků) a vypíše 52 řádků tabulky `Programs[]` pro
`src/synth/jx10/jx10core.cpp`. Použito pro vložení tabulky (čísla se nepřepisovala
ručně).

```powershell
C:\ProgramData\anaconda3\python.exe tests\jx10\gen_programs.py archive\src\mdaepiano\mda-lv2\src\mdaJX10.cpp
```

## 2026-12-08 10-45-00 jx10_wav_test – 52 programů na PC
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: JX10, MDA, LADĚNÍ, VELOCITY, SUSTAIN, PITCHBEND, WAV

Spouští `src/synth/jx10/jx10core.cpp` nativním g++ v kontejneru `mt32pi-build`
(`-Wall -Wextra`, bez varování), polyfonie 8. Zapisuje `out/jx10_test.wav`
(257 s; doznívání dlouhých padů se do WAV nezapisuje).

```powershell
docker run --rm -v mt32pi-work:/work -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\out:/out" mt32pi-build sh /src/tests/jx10/build_jx10_test.sh
```

| Část | Výsledek |
|---|---|
| 52 programů: A4 + akord 6 not (vel. 100) | špičky 0,033–0,588 (výstup ×0,3), 0 hlasů po uvolnění (pady 4–6 s, Helicopter / Arctic Wind 21–25 s) |
| ladění A4 (Goertzel kolem A v oktávě programu) | −6 až +2 centy; 6 efektů (Car Horn, Helicopter, Arctic Wind, Thip, Synth Tom, Squelchy Frog) se nekontroluje |
| CPU akord 6 not | 0,9–11 ms / 1 s zvuku (mono programy ~1 ms) |
| velocity 30 / 64 / 120 (Solid Backing, C4) | 0,029 / 0,063 / 0,116 |
| sustain pedál | nota pod pedálem 0,084, po uvolnění pedálu 0,0000 |
| pitch bend max. | rozsah 2: 0 centů od B4; rozsah 12: 0 centů od A5 |
| 20 držených not, polyfonie 8 | max. 8 znějících hlasů (kradení nejtiššího mimo náběh) |
| 8 hlasů Synth Strings | 4,6 ms / 1 s, špička 0,41 |

Oprava podle běhů: výstup nejdřív ×0,37 (akord 0,04–0,74), Windows selftest
ale u Bubble (rezonance, špička podle fáze LFO) ukázal po limiteru 0,903 →
výstup ×0,3. Test čeká na doznění až 30 s (dlouhé release padů).

## 2026-12-08 11-05-00 build kernelu a Windows selftest s JX10
- Stav: **OK** · Opakovat: ano · Prostředí: Docker, Win · Klíče: JX10, BUILD, KERNEL, WINDOWS, SELFTEST

`docker/build_hammond.sh` (pi3-64, JV880=1), 0 varování: `kernel8.img`
2 599 724 B gzip (4 360 304 B nekomprimovaně, limit 8 MB; proti Aeolus
+7,6 KB gzip). Zkopírován do `out\sdcard\kernel8.img`.

Windows (`win/build_win.sh`, pak selftest; GUI proces – čekat na konec):

```powershell
$p = Start-Process D:\Sources\CPP\ACRSynth\out\win\ACRSynth.exe -ArgumentList "--selftest" -PassThru; $p.WaitForExit()
```

`out\win\selftest\report.txt`: `11 JX10 peak 0.332 OK, render 4.5 ms per 1 s`;
tlačítkem 2 všech 52 programů, akord 4 not 0,072–0,752 (po limiteru), žádný tichý.
Displej: `1 5th Sweep Pad` / `JX10  4 voices` + úroveň; zpráva `JX10 10 Hard Lead`
(značka autora ` [SA]` se nezobrazuje).

## Neověřeno
- Běh na Pi 3 (zvuk, LCD, tlačítko 2, zátěž) – na desku jen po dotazu.
- Poslech programů (porovnání s originálním pluginem).
