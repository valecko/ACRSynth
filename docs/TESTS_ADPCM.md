# TESTS – ADPCM (arkádový lo-fi sampler, engine 58)

ROM her nejsou v repozitáři; host test si vyrábí syntetické ROM vlastními
enkodéry.

<!-- INDEX:START -->
<!-- INDEX:END -->

## 2026-12-23 12-00-00 adpcm_wav_test – dekodéry, autodetekce, presety, banky, zátěž
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: ADPCM, OKIM6295, UPD7759, MSM5205, ZÁTĚŽ, WAV

Překládá `adpcmchips.cpp` a `adpcmcore.cpp` (`-Wall -Wextra -Werror`) a
`tests/adpcm/adpcm_wav_test.cpp` nativním g++ v kontejneru `mt32pi-build`
(`build_adpcm_test.sh`). Výstup do `out/adpcm/` (`oki_c1_sine440.wav`,
`adpcm_all.wav`). Návratový kód 0 = OK.

```powershell
powershell -ExecutionPolicy Bypass -File tests\adpcm\run_adpcm_test.ps1
```

Enkodéry v testu (hladový výběr půlbajtu podle dekodéru): OKI ADPCM (vysoký
i nízký půlbajt první), uPD7759 (ROM s hlavičkou, tabulkou a bloky 0x40 / 0x80,
dělič 20 = 8 kHz), YMZ280B, K053260 KADPCM; PCM přímo.

Části:
1. **MSM6295:** tabulka 3 frází (sinus 440 Hz 0,5 s, šum 0,2 s, 1 kHz 2 s);
   přímé dekódování čipem (délka v půlbajtech, SNR, status, útlum −6 dB),
   autodetekce, C1 → fráze 1 (výška, délka), C#1 → šum, D#1 bez fráze ticho,
   velocity 64 = −12 dB, preset Pitched (C5 = 880 Hz, Note Off), Phrase =
   note, CC 76 (+1 oktáva), filtr CC 74 = 20, bit crush CC 77 = 127.
2. **uPD7759:** hlavička, délka vzorku, SNR prvního bloku, autodetekce,
   C1 / C#1, Pitched C3 = 220 Hz.
3. **Čipy bez tabulky** (MSM5205, MSM6258, YMZ280B, K053260, K053260 PCM,
   SegaPCM): SNR přímého dekódování, dělení podle výplně (2 vzorky),
   `samples.txt` s notami a kmitočtem, preset Sample map (440 / 220 Hz).
4. **Chyby sad:** neznámý čip, MSM6295 bez frází, 2 banky MSM6295 a CC 103.
5. **Zátěž:** 32 hlasů, 1 s, filtr zapnutý, držení i lineárně.

Výsledek 2026-12-23: **OK: 0 chyb**. SNR: MSM6295 29,4 dB, uPD7759 27,8 dB
(první blok), MSM5205 30,6, MSM6258 36,1, YMZ280B 36,8, K053260 29,4, PCM
35,8 dB. Výška ±0,5 Hz, délky ±1 ms. Zátěž PC 32 hlasů: MSM6295 1,7–3,0 %,
uPD7759 1,0–2,6 %, YMZ280B 2,1–3,1 % jádra (rozptyl měření).

Zjištění při ladění testu (ne chyby enginu):
- MSM6295 hraje `2 * (stop - start + 1)` půlbajtů (stop včetně) – lichá
  délka zdroje dá jeden půlbajt navíc.
- uPD7759: hlavička bloku trvá 36 taktů navíc (MAME „just a guess“), vzorek
  0,5 s je o 12 vzorků delší a fáze ujíždí → SNR jen přes první blok.
- Velocity mapuje 40 log10 (64 → −11,9 dB → útlum 4 = −12 dB).

## 2026-12-23 12-30-00 check_aarch64 – překlad pro Pi (bez Pi buildu)
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: ADPCM, AARCH64, BUILD

`tests/adpcm/check_aarch64.sh` přeloží `adpcmchips.cpp`, `adpcmcore.cpp`,
`adpcmsynth.cpp` a společné `mt32pi.cpp`, `panel.cpp`, `controllermap.cpp`,
`config.cpp` přepínači kernelu (aarch64-none-elf, `-std=c++14`, newlib,
`-Werror`). Pi build se v podsession nespouští.

```powershell
docker run --rm -v mt32pi-work:/work:ro -v "<repozitář>:/src:ro" mt32pi-build sh /src/tests/adpcm/check_aarch64.sh
```

Výsledek 2026-12-23: **aarch64 OK** (první pokus: newlib nemá `std::exp2` /
`std::log2`, nahrazeno `std::pow`).

## 2026-12-23 12-40-00 infoscreen / controllermap – profil knobů ADPCM
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: ADPCM, CC, CONTROLLERMAP, INFOSCREEN

`tests/infoscreen/build_infoscreen_test.sh` (příkaz v `TESTS_ACRSynth.md`;
ve worktree s `B=/tmp/infoscreen` místo svazku `mt32pi-work`). Kontroluje
počet profilů podle `TSynth` (static_assert), K2 → CC 76, K8 → CC 104,
F2 → CC 11, F3 nic. Výsledek 2026-12-23: **OK**.
