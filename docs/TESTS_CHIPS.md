# TESTS – Chips (8bitové zvukové čipy z ACRComp)

Čipy z `ACRComp\src\sound\` (commit `a4f7072`), MIDI vrstva `CChipsCore`
(`src/synth/chips/chipscore.cpp`), obal `CChipsSynth`. Žádné ROM ani soubory
na SD kartě.

<!-- INDEX:START -->
<!-- INDEX:END -->

## 2026-12-09 16-45-00 chips_wav_test – jádro a 9 čipů
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: CHIPS, ACRCOMP, MIDI, ZÁTĚŽ

`tests/chips/build_chips_test.sh`: překládá čipy a `chipscore.cpp` nativním g++
s `-Wall -Wextra -Werror` v kontejneru `mt32pi-build` (bez Circle) a spustí
`chips_wav_test`. Zapisuje demo `out/chips_<čip>.wav` (melodie přes všechny
presety + bicí). Návratový kód 0 = vše OK.

```powershell
docker run --rm -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\out:/out" mt32pi-build sh /src/tests/chips/build_chips_test.sh
```

Pro každý čip: ticho po startu, každý preset zní (A4 a akord), ladění A4 ±2 %
(autokorelace; ne u arpeggií, Laser Zap, Pluck a bicích), po uvolnění ticho,
bicí na kanálu 10 (36, 38, 42, 46, 49, 45), pitch bend +2 půltóny (±1 %),
akord 6 not velocity 127 + virbl: špička < 1 (před limiterem obalu),
AllSoundOff → ticho, RMS akordu C dur (srovnání hlasitosti) a zátěž.

| Čip | Presetů | RMS akordu | Špička (6 not + virbl) | CPU na 1 s (48 kHz) |
|---|---|---|---|---|
| AY-3-8910 | 12 | 0,079 | 0,32 | 1,9 ms |
| YM2149 | 12 | 0,081 | 0,35 | 2,0 ms |
| SN76489 | 10 | 0,080 | 0,35 | 3,9 ms |
| SAA1099 | 10 | 0,080 | 0,54 | 5,6 ms |
| POKEY | 12 | 0,079 | 0,29 | 2,7 ms |
| NES APU | 13 | 0,078 | 0,35 | 3,6 ms |
| Game Boy | 16 | 0,078 | 0,36 | 3,9 ms |
| Konami SCC | 16 | 0,077 | 0,33 | 2,0 ms |
| HuC6280 | 16 | 0,079 | 0,42 | 4,3 ms |

Výsledek 2026-12-09: **ALL OK (0 failures)**. Zisky čipů (`Chips[].nGain` v
`chipscore.cpp`) nastavené podle tohoto měření (cíl RMS ~0,08). První běh našel
skok stejnosměrné složky po startu u NES a Game Boye (klik) – opraveno nastavením
DC filtru na klidovou úroveň čipu v `SetChip`. Poslechem WAV neověřeno.

## 2026-12-09 17-00-00 controllermap_test – profily SID (prázdný) a Chips
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: CHIPS, CC, CONTROLLERMAP, INFOSCREEN

`tests/infoscreen/build_infoscreen_test.sh` (viz `TESTS_ACRSynth.md`): profil 22
Chips – knob 1 → CC 1, táhlo 9 → hlasitost kanálu 10, knob 6 se zahodí;
`static_assert` na počet profilů podle `TSynth::Chips` (s prázdným profilem 21
SID, nahradí ho větev SID); výpis tabulky obsahuje řádky SID a Chips. Výsledek OK.

## 2026-12-09 17-30-00 selftest ACRSynth.exe – Chips, 9 čipů a jejich presety
- Stav: **OK** · Opakovat: ano · Prostředí: Win · Klíče: CHIPS, SELFTEST, WIN, PRESET

`out\win\ACRSynth.exe --selftest` (build `win/build_win.sh` v `mt32pi-win`,
ve worktree se svazkem `mt32pi-work-chips`). Selftest nově u enginů s ≤ 16
presety na variantu projde presety v **každé** variantě (řádky `vN-p`), u Chips
tedy všech 9 čipů × jejich presety. Výsledek: Chips peak 0,254 OK, render
4,5 ms na 1 s; varianty 1–8 + 0 OK, všechny presety OK (nejnižší špička 0,051 =
Noise Drums, akord hraje bicí). Ostatní enginy jako v reportu hlavní složky
(MT-32 první řádek ticho a JX10 preset 47 „TICHO“ i tam, SoundScape a OPL4 bez
ROM `N/A`; SC-55 ~840 ms, JV-880 ~240 ms na 1 s).

## 2026-12-15 19-00-00 chips_wav_test – presety s hardwarovou obálkou
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: CHIPS, PRESET, OBÁLKA, AY, NES

`tests/chips/build_chips_test.sh` (worktree `chips-hwenv`): nová kontrola
`TestHwEnvelopes` – u presetů *HW* hlasitost v čase mění čip: *HW Pluck* RMS
10–50 ms vs. 170–210 ms klesne pod polovinu, *HW Stutter* okna 10 ms mezi 0,1 a
0,6 s kolísají (min < 0,35 × max), *HW Swell* (jen AY / YM) 520–580 ms nad
dvojnásobkem začátku. Výsledek ALL OK (0 chyb): AY / YM 15 presetů, SAA1099 12,
NES 15; Pluck AY 0,066 → 0,002, SAA 0,049 → 0,009, NES 0,130 → 0,044; Stutter
min/max AY 0,001/0,093, SAA 0,003/0,072, NES 0,012/0,152; Swell AY 0,001 → 0,086.
Ostatní kontroly beze změny (ladění, uvolnění akordu do ticha i u *HW*, špičky
< 1, RMS akordu ~0,08). Zátěž 1,6–15,8 ms na 1 s – vyšší než 2026-12-09, ale i u
čipů bez změny (souběžně běžel další build), nejde o regresi.
Windows build (`win/build_win.sh`, svazek `mt32pi-work-chips`) OK; selftest se
v podsession nespouštěl (CLAUDE.md).

## 2026-12-20 11-30-00 chips_wav_test – 7 nových čipů (VRC6, N163, FDS, MMC5, WonderSwan, Virtual Boy, Lynx)
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: CHIPS, NES, WONDERSWAN, VSU, LYNX, ZÁTĚŽ

`tests/chips/build_chips_test.sh` (worktree `chips-more-470279`, výstup
`out\chips-test` ve worktree). Nové kontroly pro všechny čipy: **unisono A4** na
všech tónových kanálech (nota 69 na MIDI kanálech 1, 2, … bez 10, tolik kanálů,
kolik má čip; ladění ±2 %) a `Peak()` hlásí NaN / nekonečno jako přebuzení.
Výsledek ALL OK (0 chyb), starých 9 čipů beze změny počtu presetů.

| Čip | Presetů | RMS akordu | Unisono | CPU na 1 s (48 kHz) |
|---|---|---|---|---|
| NES+VRC6 | 18 | 0,078 | 4 kanály OK | 4,7 ms |
| NES+N163 | 18 | 0,079 | 10 kanálů OK | 6,3 ms |
| NES+FDS | 19 | 0,079 | 3 kanály OK | 8,7 ms |
| NES+MMC5 | 15 | 0,078 | 4 kanály OK | 4,4 ms |
| WonderSwan | 16 | 0,078 | 4 kanály OK | 2,4 ms |
| Virtual Boy | 14 | 0,077 | 5 kanálů OK | 3,5 ms |
| Atari Lynx | 12 | 0,077 | 4 kanály OK | 2,7 ms |

*FM Bell* (FDS) A4 443 Hz (dřív 484 / 424 Hz – přetečení součinu counter × gain a
posun středu modulace; opraveno max. gain 30 a resetem čítače na začátku tabulky).
Lynx *Poly4* 438,7 Hz, *Poly5* 441,7 Hz. Špičky hlasitého akordu 0,24–0,69.
Zátěž kolísá (NES APU 13,7 ms, dřív 5–14 ms při souběžné zátěži PC); odhad Pi 3
do ~10 % jednoho jádra – **neověřeno**. Windows build (`WIN_WORK=/work/win-chips`,
`WIN_OUT=/out/win-chips`) OK, archiv `out\builds\ACRSynth 2026-12-20 12-05.exe`
(hlavní složka); selftest se v podsession nespouštěl.

## 2026-12-20 11-00-00 lynx_taps.py – odbočky LFSR Atari Lynx
- Stav: **NÁSTROJ** · Opakovat: ano · Prostředí: Win · Klíče: CHIPS, LYNX, LFSR

`tests/chips/lynx_taps.py` spočítá délku cyklu 12bitového posuvného registru
Mikey (nový bit = NOT parita odboček) pro všechny sady 1–3 odboček. Použito pro
volbu odboček v `ApplyLynx`: odbočka 0 → perioda 2 (obdélník), 0+3 → 15 (*Poly4*),
1+4 → 31 (*Poly5*), 0+2+11 → 4092 (šum bicích).

```powershell
C:\ProgramData\anaconda3\python.exe -I tests\chips\lynx_taps.py
```
