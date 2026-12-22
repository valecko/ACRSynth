# TESTS – Prophet-5 / Six-Trak (hlasy Sequential Circuits z MAME, engine 56)

Engine nepotřebuje ROM ani firmware; všechny testy běží bez souborů z SD.

<!-- INDEX:START -->
<!-- INDEX:END -->

## 2026-12-22 14-00-00 prophet5_wav_test – ladění, filtr, obálky, polyfonie, presety, zátěž
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: PROPHET5, SIXTRAK, MAME, ZÁTĚŽ, WAV

Překládá `prophet5core.cpp` (`-Wall -Wextra -Werror`) a
`tests/prophet5/prophet5_wav_test.cpp` nativním g++ v kontejneru
`mt32pi-build` (`build_prophet5_test.sh`). Výstup do `out/prophet5/` (WAV).
Návratový kód 0 = OK.

```powershell
powershell -ExecutionPolicy Bypass -File tests\prophet5\run_prophet5_test.ps1
```

Části testu (oba modely, převzorkování 1× i 2×):
1. **Ladění** A1–A7 autokorelací (`PitchAC`) – odchylka < 4 centy.
2. **Filtr:** jas roste s cutoff, při max. rezonanci a nulovém mixu
   samooscilace.
3. **Obálky:** náběh a uvolnění VCA v očekávaných mezích.
4. **Polyfonie:** 7 not → 5 (P5) / 6 (Six-Trak) hlasů; unison s legatem
   zpět na předchozí notu (A3 220 Hz), po uvolnění 0 aktivních.
5. **Presety:** každý preset akord, bez NaN, špička < 2, RMS > 0,003;
   WAV `p5_presets.wav`, `st_presets.wav` (a `p5_/st_` osc, selfosc, envelope, unison).
6. **Zátěž** jednoho jádra PC, všechny hlasy, 48 kHz.

Výsledek 2026-12-22: **OK: 0 chyb**. Ladění ≤ 2,0 / 3,3 centu, P5 attack
0,040 s / release 0,175 s, Six-Trak 0,140 / 0,045 s. Zátěž: Prophet-5 1×
2,5–3,0 %, 2× 5,2–5,5 %; Six-Trak 1× 1,25 %, 2× 2,6–3,0 % → odhad Pi 3 viz
`README_PROPHET5.md`. První verze testu měřila výšku průchody nulou a
hlásila falešné odchylky (9,8 centu, unison 469 Hz) – nahrazeno
autokorelací, viz `ACRSynth_internals.md`.

## 2026-12-22 14-10-00 check_aarch64 – překlad pro Pi (bez Pi buildu)
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: PROPHET5, AARCH64, BUILD

`tests/prophet5/check_aarch64.sh`: přepínače kernelu Pi (aarch64-none-elf,
`-std=c++14`, newlib, `-Werror`) pro `prophet5core.cpp`, `prophet5synth.cpp`
a společné soubory `mt32pi.cpp`, `panel.cpp`, `controllermap.cpp`,
`config.cpp`. Celý Pi build se v podsession nespouští.

```powershell
docker run --rm -v mt32pi-work:/work:ro -v "D:\Sources\CPP\ACRSynth:/src:ro" mt32pi-build sh /src/tests/prophet5/check_aarch64.sh
```

Výsledek 2026-12-22: OK.

## 2026-12-22 14-15-00 infoscreen / controllermap – profil knobů
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: PROPHET5, CC, CONTROLLERMAP, INFOSCREEN

`tests/infoscreen/build_infoscreen_test.sh` s novým řádkem „Prophet-5“
v `controllermap_test.cpp`: K1 → CC 74, K7 → CC 77, F3 (CC 72) → CC 1,
F7 se zahodí; static_assert počtu profilů podle `TSynth`. Výsledek
2026-12-22: OK.

## 2026-12-22 14-20-00 build_prophet5_test.sh, run_prophet5_test.ps1 – skripty
- Stav: **NÁSTROJ** · Opakovat: ano · Prostředí: Docker · Klíče: PROPHET5, DOCKER, WAV

Překlad a spuštění host testu v kontejneru (použito pro všechna měření
zátěže a ladění v tomto deníku).
