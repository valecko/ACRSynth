# TESTS – Aeolus (píšťalové varhany)

<!-- INDEX:START -->
<!-- INDEX:END -->

## 2026-12-08 10-10-00 aeolus_wav_test – registrace, ladění, píšťaly na PC
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: AEOLUS, LADĚNÍ, REGISTRACE, SUSTAIN, CC, WAV

Spouští `src/synth/aeolus/aeoluscore.cpp` (+ `aeolusrankwave.cpp`,
`aeolusstops.cpp`) se zdroji Aeolus nativním g++ v kontejneru `mt32pi-build`
(naše soubory `-Wall -Wextra`, Aeolus `-w`). Skript si Aeolus a stops stáhne,
pokud chybí. Zapisuje `out/aeolus_test.wav` (76 s). Argument: temperatura 0–10.

```powershell
docker run --rm -v mt32pi-work:/work -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\out:/out" mt32pi-build sh /src/tests/aeolus/build_aeolus_test.sh
```

Inicializace: 18 rejstříků za 0,58–0,80 s (kolísá mezi běhy), **17,9 MB**
alokováno (měřeno náhradou `operator new`). Na každou registraci akord C4 E4 G4 C5
na manuálu + C2 na pedálu 1,5 s, uvolnění; po 1 s nesmí znít žádná píšťala
(suchý signál) a `GetActivePipes() == 0`.

| Registrace | Rejstříky | Špička | ms CPU / 1 s (PC) |
|---|---|---|---|
| 1 Principal 8 | 2 | 0,448 | 13,0 |
| 2 Gemshorn 8 | 2 | 0,400 | 12,2 |
| 3 Flutes 8 4 | 3 | 0,402 | 12,6 |
| 4 Harmonic Flute | 2 | 0,421 | 12,7 |
| 5 Principals 8 4 2 | 5 | 0,480 | 13,1 |
| 6 Cornet | 6 | 0,480 | 13,6 |
| 7 Oboe | 3 | 0,419 | 14,3 |
| 8 Krumhorn | 3 | 0,401 | 15,4 |
| 9 Trumpet | 4 | 0,501 | 13,7 |
| 10 Plenum | 8 | 0,520 | 13,2 |
| 11 Full Organ | 12 | 0,549 | 16,6 |

Ladění A4 (Goertzel ±50 centů po 0,1 c, bez dozvuku): Principal 8' −0,4 / +0,4 c,
Rohrflöte −0,6, Gemshorn +0,3, Harmonic Flute +2,0, Trumpet +0,3, Oboe +2,3,
Krumhorn +1,0 c (Aeolus záměrně náhodně rozlaďuje píšťaly, `_n_ran`).

Plné varhany, 10 kláves + 2 pedálové + spojka: 104 píšťal, špička 0,96 (v enginu
dál soft limiter), **28 ms CPU / 1 s**. All notes off: 0 píšťal, ticho. Sustain:
píšťala zní pod pedálem, po uvolnění ne. CC 102–119 + spojka CC 90: pedálová
klávesa bez pedálových rejstříků mlčí, se spojkou zní. Žaluzie CC 11 = 0:
špička 0,144 → 0,025 (−15 dB). Tremulant (CC 1) bez NaN.

Úpravy podle prvních běhů (stejný den): špičky registrací 0,16–0,45 →
`TRegistration::nGain` (cíl 0,40–0,55, měkké registrace tišší).

## 2026-12-08 10-00-00 aeolus_wav_test levels – špičky registrací
- Stav: **NÁSTROJ** · Opakovat: ano · Prostředí: Docker · Klíče: AEOLUS, REGISTRACE, HLASITOST

Režim host testu bez kontrol: špička akordu C4 E4 G4 C5 + pedál C2 pro každou
registraci. Použit k nastavení `TRegistration::nGain` v `aeoluscore.cpp` (před
vyrovnáním 0,16–0,45).

```powershell
docker run --rm -v mt32pi-work:/work -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\out:/out" mt32pi-build sh /src/tests/aeolus/build_aeolus_test.sh levels
```

## 2026-12-08 09-55-00 aeolus_wav_test compare – rankwave.cc × aeolusrankwave.cpp
- Stav: **MĚŘENÍ** · Opakovat: ano · Prostředí: Docker · Klíče: AEOLUS, RANKWAVE, INIT, VÝKON

Přeloží test dvakrát (originální Aeolus `rankwave.cc` a kopie
`src/synth/aeolus/aeolusrankwave.cpp`), oba zapíší všech 11 registrací jako raw
float a porovnají je.

```powershell
docker run --rm -v mt32pi-work:/work -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\out:/out" mt32pi-build sh /src/tests/aeolus/build_aeolus_test.sh compare
```

| Varianta `genwave` | Init 18 rejstříků (PC) | Rozdíl výstupu |
|---|---|---|
| originál (`floorf` + `sinf`) | 1,97–3,36 s | – |
| tabulka sinu, `floorf` | 1,50 s | 1,8·10⁻⁷ (−127,5 dB) |
| **pevná řádová čárka + tabulka** (použito) | 0,61 s | 1,8·10⁻⁷ (−127,5 dB) |

Odhad pro Pi 3 (neměřeno): originál by trval desítky sekund při každém startu,
proto zrychlení. Čas na desce zapisuje engine do logu („pipe waves in … ms“).

## 2026-12-08 10-20-00 ACRSynth.exe --selftest – Aeolus ve Windows
- Stav: **OK** · Opakovat: ano · Prostředí: Win · Klíče: AEOLUS, WINDOWS, SELFTEST, TLAČÍTKO2, LCD

`win/build_win.sh` v obrazu `mt32pi-win`, pak `out\win\ACRSynth.exe --selftest`
(bez okna). Aeolus (engine 10 ve Windows pořadí): akord 48 60 64 67 – špička
0,381, render 34 ms / 1 s; tlačítko 2 projde všech 11 registrací (špičky
0,31–0,56) a vrátí se na první. Displej (`out\win\selftest\10_Aeolus_play.pbm`):
„1 Principal 8“ / „2 stops 4 pipes“ + úroveň; zpráva po tlačítku 2
„Organ 5 Principals 8“.

```powershell
docker run --rm -v mt32pi-work:/work -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\out:/out" mt32pi-win sh /src/win/build_win.sh
```

```powershell
out\win\ACRSynth.exe --selftest
```

## 2026-12-08 10-15-00 build_hammond.sh – kernel s Aeolus
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: AEOLUS, KERNEL, BUILD

Kernel pro Pi 3 bez varování (`-Werror`): `kernel8.img` nekomprimovaný
4 343 200 B (< 8 MB), gzip 2 592 145 B. Zkopírován do `out\sdcard\kernel8.img`.
Na desce zatím nespuštěno (TODO_AEOLUS.md).

```powershell
docker run --rm -v mt32pi-work:/work -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\out:/out" mt32pi-build sh /src/docker/build_hammond.sh
```
