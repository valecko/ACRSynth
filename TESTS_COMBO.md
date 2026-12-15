# TESTS – Combo (tranzistorové combo varhany)

Jádro `Combo::CComboCore` (`src/synth/combo/combocore.cpp`, `combofilter.cpp`,
`combomodels.cpp`), obal `CComboSynth` (`src/synth/combosynth.cpp`). Bez ROM.

<!-- INDEX:START – generuje tools/tests_index.py, ručně neupravovat -->

## Přehled

Stav: **OK** prošel · **CHYBA** ukazuje otevřenou chybu · **ČÁSTEČNĚ** část neověřena · **MĚŘENÍ** výkon/paměť (srovnávací hodnoty) · **DIAGNOSTIKA** jednorázové hledání příčiny · **NÁSTROJ** pomocný skript · **ZASTARALÉ** už neplatí. Opakovat: **ano** = vhodný jako regresní test.

Celkem 5 záznamů: OK 3, ČÁSTEČNĚ 1, NÁSTROJ 1.

| Test | Stav | Opakovat | Prostředí | Klíče |
|---|---|---|---|---|
| 2026-12-14 20-30-00 check_aarch64 – překlad Combo s přepínači kernelu Pi | OK | ano | Docker | COMBO, AARCH64, CIRCLE, NEWLIB |
| 2026-12-14 20-35-00 spice.sh – frekvenční charakteristiky filtrů v ngspice | NÁSTROJ | ano | Docker | COMBO, FILTRY, NGSPICE, SPICE |
| 2026-12-14 20-40-00 infoscreen + controllermap s profilem Combo (39 profilů) | OK | ano | Docker | COMBO, CC, CONTROLLERMAP, INFOSCREEN |
| 2026-12-14 20-55-00 combo_test – ladění A4, oktávy, filtry vs. analog a ngspice, vibrato, 61 kláves, zátěž, WAV | OK | ano | Docker | COMBO, LADĚNÍ, FILTRY, ZÁTĚŽ, WAV |
| 2026-12-14 21-10-00 Windows build s enginem Combo | ČÁSTEČNĚ | ano | Docker | COMBO, WINDOWS, BUILD |

<!-- INDEX:END -->

## 2026-12-14 20-55-00 combo_test – ladění A4, oktávy, filtry vs. analog a ngspice, vibrato, 61 kláves, zátěž, WAV
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: COMBO, LADĚNÍ, FILTRY, ZÁTĚŽ, WAV

Soubory `tests/combo/combo_test.cpp` + `build_combo_test.sh` (nativní g++ v
`mt32pi-build`, -Wall -Wextra -Werror, C++14). WAV do `out/combo/`.
- **Ladění:** jen stopové rejstříky, saturace 0 (intermodulace kvinty se
  saturací u Yamahy dávala falešně 439,946 Hz). A4 = **440,000 Hz**, poměry
  oktáv **2,0000** u všech 4 modelů.
- **Filtry:** všech 48 sítí (27 sběrnicových + 21 na kartách generátoru Vox):
  číslicový návrh proti analogovému přenosu ≤ 1 dB v pásmu 30 Hz–5 kHz
  (nejhůř 0,8 dB). Když existuje `out/combo/spice/<síť>.txt` (výstup ngspice),
  porovná i s ním (≤ 0,1 dB) – zatím **0 ze 48** (ngspice neběželo).
- **Vibrato:** 5,80 / 6,50 / 7,00 / 6,00 Hz (Vox / Farfisa / Ace Tone / Yamaha).
- **Polyfonie:** 61 kláves najednou, výstup konečný, po uvolnění ticho.
- **Zátěž (PC, ms CPU na 1 s, 61 kláves, Leslie + dozvuk):** Vox 52,6–54,7,
  Farfisa 48,4–48,9, Ace Tone 48,0–51,6, Yamaha 34,6–40,1 (rozptyl běhů; před
  optimalizací maticí zesílení 80–99).
- Po přesunu tvarování karet a žebříků táhel do dat modelu (`TGenShaping`,
  `TLadder`) jsou demo WAVy beze změny (stejné špičky i RMS).
- **WAV** `combo_vox/farfisa/acetone/yamaha.wav`: po úpravě úrovní
  (`MixLevel` 0,06, `nOutGain` modelu) špička 0,51–0,74, RMS 0,13–0,23, bez
  ořezu (předtím všechny ořezané, RMS 0,46–0,58).
- `--netlists <složka>` zapíše netlisty `.cir` pro ngspice (kopie
  v `tests/combo/spice/`).

Spuštění:
`MSYS_NO_PATHCONV=1 docker run --rm -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\out:/out" mt32pi-build sh /src/tests/combo/build_combo_test.sh`

## 2026-12-14 20-30-00 check_aarch64 – překlad Combo s přepínači kernelu Pi
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: COMBO, AARCH64, CIRCLE, NEWLIB

`tests/combo/check_aarch64.sh`: `combofilter`, `combomodels`, `combocore`,
`combosynth` a společné soubory (mt32pi, controllermap, config, panel)
s -Wall -Wextra -Werror; nedefinované symboly proti libc / libm /
libcirclenewlib / libcircle / libstdc++ / libgcc / libgcc_eh. Výsledek
„aarch64 compile OK“, kód: combocore 10,9 KB, combofilter 10,1 KB,
combomodels 9,4 KB, combosynth 5,3 KB. Opravy během testu: newlib nemá
`std::fmax` / `std::fmin` (→ `std::max` / `std::min`); `_Unwind_Resume`,
`__gxx_personality_v0` jsou v libgcc_eh / libstdc++ (doplněny do kontroly).

Spuštění:
`MSYS_NO_PATHCONV=1 docker run --rm -v mt32pi-work:/work:ro -v "D:\Sources\CPP\ACRSynth:/src:ro" mt32pi-build sh /src/tests/combo/check_aarch64.sh`

## 2026-12-14 20-35-00 spice.sh – frekvenční charakteristiky filtrů v ngspice
- Stav: **NÁSTROJ** · Opakovat: ano · Prostředí: Docker · Klíče: COMBO, FILTRY, NGSPICE, SPICE

`tests/combo/spice.sh` doinstaluje ngspice (apt-get) jen do dočasného
kontejneru `mt32pi-build` (obraz se nemění) a nasimuluje AC analýzu všech
netlistů `tests/combo/spice/*.cir` do `out/combo/spice/<síť>.txt`. Výsledky pak
porovná `combo_test` s číslicovým návrhem. **Nespouštět**, dokud to uživatel
nepovolí (2026-12-14: ngspice zatím ne, filtry se ověřují analyticky v
`combo_test`).

Spuštění:
`MSYS_NO_PATHCONV=1 docker run --rm -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\out:/out" mt32pi-build sh /src/tests/combo/spice.sh`

## 2026-12-14 20-40-00 infoscreen + controllermap s profilem Combo (39 profilů)
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: COMBO, CC, CONTROLLERMAP, INFOSCREEN

`tests/infoscreen` (`controllermap_test.cpp`): profil Combo – K1 → CC 76,
K5 → CC 1, F1 → CC 102, F8 → CC 109, F9 → CC 11; static_assert počtu profilů
podle `TSynth::Combo`. EXIT=0.

Spuštění:
`MSYS_NO_PATHCONV=1 docker run --rm -v mt32pi-work:/work -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\out:/out" mt32pi-build sh /src/tests/infoscreen/build_infoscreen_test.sh`

## 2026-12-14 21-10-00 Windows build s enginem Combo
- Stav: **ČÁSTEČNĚ** · Opakovat: ano · Prostředí: Docker · Klíče: COMBO, WINDOWS, BUILD

`win/build_win.sh` v kontejneru `mt32pi-win`: překlad bez chyb, exe archivováno
jako `out/builds/ACRSynth 2026-12-14 22-02.exe` (9,25 MB). Exe **nespuštěno** (GUI jen se svolením uživatele).
