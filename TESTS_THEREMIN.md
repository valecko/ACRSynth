# TESTS – THEREMIN (monofonní theremin, vlastní DSP)

<!-- INDEX:START -->
<!-- INDEX:END -->

## 2026-12-09 16-30-00 theremin_wav_test – presety, glissando, antény, zátěž
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: THEREMIN, GLISSANDO, LEGATO, PITCHBEND, ZÁTĚŽ, WAV

Spouští `src/synth/theremin/theremincore.cpp` nativním g++ v kontejneru
`mt32pi-build` (`-Wall -Wextra`, 48 kHz), žádné externí zdroje. Zapisuje
`out/theremin_test.wav` (celý test, 42,8 s) a `out/theremin_glissando.wav`
(ukázka: melodie legato v presetu Clara Rockmore, bend o 2 půltóny dolů a zpět,
anténa hlasitosti dolů, 12,9 s). Návratový kód 1 při chybě.

```powershell
docker run --rm -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\out:/out" mt32pi-build sh /src/tests/theremin/build_theremin_test.sh
```

(ve worktree připojit složku worktree místo `D:\Sources\CPP\ACRSynth`)

| Část | Výsledek |
|---|---|
| 12 presetů: A4 1,5 s | špičky 0,20–0,40, ladění bez vibrata 0 až −2 centy (oktáva presetu −2 až +1), 2,2–3,2 ms CPU / 1 s |
| glissando C4 → C5 legato, glide 90 | monotónní, 95 % za 0,35 s, C5 +0 centů |
| uvolnění C5 při drženém C4 | zpět na C4 (+2 centy), hraje dál |
| pitch bend ±8192, rozsah 2 / RPN 0 = 12 | D4 +0 centů, C3 +0 centů |
| CC 16 (dříve anténa výšky) = 127 | výška beze změny (+0 centů) |
| anténa hlasitosti CC 2 = 0 / 64 / 127 (držená nota) | 0,0000 / 0,068 / 0,266 |
| sustain pedál | pod pedálem 0,266, po uvolnění 0,00001 |
| modely RCA / Etherwave / Sci-Fi (tvar vlny 64, A3) | harmonické 2–6 vůči základní −12,2 / −5,2 / −5,6 dB |
| all sound off při echu (Space Echo) | dozvuk echa 0,255 → 0,00000, `IsSounding()` = 0 |
| zátěž: ukázka glissanda / Martian 10 s | 2,45 / 2,60 ms CPU / 1 s |

Opravy podle prvních běhů: (1) glissando se zastavilo na 71,98 místo 72
(přírůstek pod rozlišením floatu) → odchylka od cíle klesající k nule;
(2) po CC 120 zbyl dozvuk 0,005 ze stavů filtrů a propusti echa → nulují se;
(3) výška jednou za 16 vzorků – zátěž z 4,6–10,8 na 2,2–3,2 ms / 1 s.

## 2026-12-09 16-40-00 host test infoscreen + controllermap s Thereminem
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: THEREMIN, CONTROLLERMAP, CC, INFOSCREEN

`tests/infoscreen/build_infoscreen_test.sh` (svazek `mt32pi-work-theremin`):
24 profilů (SID 21 a Chips 22 zatím prázdné), Theremin K1 → CC 5 (délka
klouzání, po změně zadání; dříve CC 16 anténa výšky), F1 → CC 2.
Výsledek `OK`.

## 2026-12-09 17-10-00 Windows build a ACRSynth.exe --selftest s Thereminem
- Stav: **OK** · Opakovat: ano · Prostředí: Docker, Win · Klíče: THEREMIN, BUILD, WINDOWS, SELFTEST

`win/build_win.sh` (obraz `mt32pi-win`, svazek `mt32pi-work-theremin`, výstup
`out\win` ve worktree) bez varování v souborech Thereminu. `ACRSynth.exe
--selftest` (trvá ~15 min, znovu po změně zadání se stejným výsledkem): Theremin špička 0,277 OK, render 5,6–6,0 ms / 1 s (MinGW
+ UI), varianty RCA / Etherwave / Sci-Fi 0,25 / 0,27 / 0,14, všech 12 presetů
0,13–0,31 OK. Ostatní enginy se stejnými špičkami jako v `D:\Sources\CPP\ACRSynth\out\win`
(DX7 se liší jinou bankou v hlavním `out\win`); bez ROM ve worktree N/A MT-32,
SC-55, SoundScape, OPL4, JV-880.

## Neověřeno
- Běh na Pi 3 (zvuk, OLED, zátěž, knoby / táhla) – kernel se v podsession nestavěl.
- Poslech presetů (jen měření).
