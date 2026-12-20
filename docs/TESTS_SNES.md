# TESTS – SNES (Super Nintendo S-DSP, vzorky BRR v 64 KB)

SoundFonty pro test převodu se berou z `out\win\soundfonts\` hlavní složky
projektu (jen pro čtení, nic se nestahuje); do gitu ani do `out\sdcard\`
nepatří. Výstupy (WAV) jdou do `out\snes\` složky, ze které se test spouští.

<!-- INDEX:START -->
<!-- INDEX:END -->

## 2026-12-20 12-40-00 snes_wav_test – BRR, S-DSP, převod SoundFontů, zátěž
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: SNES, BRR, SF2, ECHO, ZÁTĚŽ

Překládá `brr.cpp`, `snesbank.cpp`, `snescore.cpp` (`-Wall -Wextra -Werror`),
převzatý `SPC_DSP` přes `snesdsp.cpp` (`-w`), sdílený `awe32/sf2bank.cpp` a
`tests/snes/snes_wav_test.cpp` nativním g++ v kontejneru `mt32pi-build`.
Návratový kód 0 = OK, 1 = chyba.

```powershell
powershell -ExecutionPolicy Bypass -File tests\snes\run_snes_test.ps1
powershell -ExecutionPolicy Bypass -File tests\snes\run_snes_test.ps1 -All
powershell -ExecutionPolicy Bypass -File tests\snes\run_snes_test.ps1 -Sf2Dir D:\cesta GM/TimGM6mb.sf2
```

Bez argumentů se převádí výběr: `GM/TimGM6mb.sf2`, `Cards/Creative_1mgm.sf2`,
`Retro/Super_Nintendo_Unofficial_update.sf2`, `GM/GeneralUser GS v1.471.sf2`,
`Roland/Roland_SC-55.sf2`.

Části testu:
1. **Kodér BRR:** sinus 440 Hz / 32 kHz (4096 vzorků) zakódovat a dekódovat
   (dekodér bit-exaktní jako čip), SNR > 40 dB; 9 B na 16 vzorků; první blok
   filtr 0; bez smyčky příznak konce, se smyčkou (od vzorku 1024) blok
   smyčky filtr 0 a konec + smyčka; bílý šum SNR > 15 dB.
2. **Vestavěná sada přes skutečný S-DSP:** banka se vejde, echo v ARAM; A4
   (flétna) 440 Hz ±5 centů z průchodů nulou; uvolnění uvolní hlas; pitch
   bend +2 = 493,88 Hz; 10 not → 8 hlasů (kradení), špička < 0,98, po note
   off všechny hlasy volné; echo (woodblock, note on + off ve stejném bloku,
   energie 0,3–0,6 s po úderu s CC 91 = 0 a 127); hi-hat zavřený umlčí
   otevřený; bicí dohrají po note off; ukázka `snes_builtin.wav`.
3. **Zátěž:** 8 hlasů smyčců, echo EDL 15, vibrato, 10 s – bez NaN, špička
   < 0,98, % reálného času na PC.
4. **SoundFonty:** převod s echem EDL 4 (vzorky 56 832 B) i EDL 15
   (34 304 B) – musí se vejít; názvy programů; ukázka 12 programů s akordem,
   basou a bicími s echem → `snes_<název>.wav`, bez NaN a přebuzení, zátěž.

| Část | Výsledek 2026-12-20 |
|---|---|
| 1 BRR | OK – sinus SNR 45,3 dB, šum 23,3 dB, příznaky smyčky a konce |
| 2 vestavěná sada | OK – 21 vzorků, 36 369 B z 56 832 B; A4 439,94 Hz; bend 493,90 Hz; 8 hlasů špička 0,685; echo ocas RMS 0 → 0,00051; ukázka špička 0,29 |
| 3 zátěž | OK – 8 hlasů špička 0,68; 2,6–4,3 % reálného času na PC (Docker souběžně vytížený jinými sessions) |
| 4 TimGM6mb (5,7 MB) | OK – 26 vzorků, 53 064 B, max 19 970 Hz, 0,4 s; EDL 15: 34 290 B, 17 640 Hz |
| 4 Creative 1 MB GM | OK – 25 vzorků, 54 063 B, max 33 600 Hz; EDL 15: 32 859 B, 21 382 Hz |
| 4 Super Nintendo Unofficial | OK – 27 vzorků, 53 118 B, max 8 767 Hz (vzorky už mají nízký kmitočet); EDL 15: 33 111 B |
| 4 GeneralUser GS 1.471 (31 MB) | OK – 27 vzorků, do 56 832 B; EDL 15: 33 786 B, 12 632 Hz |
| 4 Roland SC-55 (25 MB) | OK – 27 vzorků, 53 451 B, max 18 568 Hz, 0,5–0,8 s; EDL 15: 32 184 B, 13 397 Hz |

Zátěž na PC 2–4 % reálného času → odhad Pi 3 (10–15× pomalejší) asi
25–50 % jádra; ověřit na desce (log „Render load …“).

Chyby nalezené testem a opravené: note off ve stejném bloku jako note on
(KON a KOFF v jednom běhu čipu → nota nezazněla, echo test 0) – uvolnění se
odloží po běh čipu; 8 hlasů varhan mělo špičku 0,993 (ořez součtu hlasů
v čipu) → VOL hlasu max. 56 místo 80. Zápis WAV po vzorcích do sdílené
složky byl při vytíženém Dockeru velmi pomalý → zápis jedním `fwrite`.

## 2026-12-20 12-55-00 controllermap_test – profil SNES a zástupci 47–49
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: SNES, CONTROLLERMAP, CC, KNOBY

`tests/infoscreen/build_infoscreen_test.sh` (host test `CControllerMap`):
profil pro každý engine 0–50 (static_assert v `controllermap.cpp` i
kontrola v testu), zástupci `Reserved47`–`Reserved49` bez přiřazení, SNES
knob 1 → CC 91, knob 4 → CC 82, táhlo 9 → hlasitost bicích (kanál 10).
Výsledek: OK.

## 2026-12-20 13-10-00 check_aarch64 – překlad enginu SNES pro Pi (bez kernelu)
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: SNES, AARCH64, CIRCLE, BUILD

`tests/snes/check_aarch64.sh` přeloží `snesdsp.cpp` (`-w`), `brr`, `snesbank`,
`snescore`, `snessynth` s přepínači kernelu Pi (aarch64-none-elf, `-std=c++14`,
newlib, `-Wall -Wextra -Werror`) a společné soubory se zapojením
(`mt32pi.cpp`, `controllermap.cpp`, `config.cpp`, `panel.cpp`). Kernel se
nestaví (Pi build v podsession neběží – sdílený svazek `mt32pi-work`).

```powershell
docker run --rm -v mt32pi-work:/work:ro -v "<kořen repozitáře>:/src:ro" mt32pi-build sh /src/tests/snes/check_aarch64.sh
```

Výsledek: OK, objekty enginu 52 KB kódu (text).

## 2026-12-20 13-45-00 Windows build s enginem SNES
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: SNES, WIN, BUILD

Čistý překlad `win/build_win.sh` ve vlastní pracovní složce
(`WIN_WORK=/work/win-snes`, `WIN_OUT=/out/win-snes`): soubory SNES bez varování,
static_assert pořadí `TSynth` / `ENUM_SYSTEMDEFAULTSYNTH` prošel (zástupci
`Reserved47`–`Reserved49`). Výsledek `out\win-snes\ACRSynth.exe`, archiv
`out\builds\ACRSynth 2026-12-20 13-45.exe`. Aplikace se nespouštěla (GUI).
