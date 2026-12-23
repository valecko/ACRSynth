# TESTS – Geonkick (perkusní syntéza, engine 57)

Engine nepotřebuje ROM ani soubory; všechny testy běží bez souborů z SD.

<!-- INDEX:START -->
<!-- INDEX:END -->

## 2026-12-23 12-00-00 geonkick_wav_test – render perkusí, kity, přehrávání, knoby, zátěž
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: GEONKICK, PERKUSE, KITY, ZÁTĚŽ, WAV

Překládá převzaté DSP (`-w`), `gkick_acrsynth.c` a `geonkickcore.cpp`
(`-Wall -Wextra -Werror`) a `tests/geonkick/geonkick_wav_test.cpp` nativním
gcc v kontejneru `mt32pi-build` (`build_geonkick_test.sh`). Výstup do
`out/geonkick/` (WAV). Návratový kód 0 = OK.

```powershell
powershell -ExecutionPolicy Bypass -File tests\geonkick\run_geonkick_test.ps1
```

Části testu:
1. **Render všech 102 perkusí:** délka podle presetu, ne-ticho, špička ≤ 1,
   bez NaN, dva rendery shodné (determinismus šumu); čas renderu.
2. **Kity (9):** render, velikost tabulek, špička; WAV `kit<N>_<název>.wav`
   (všechny zvuky kitu za sebou).
3. **Přehrávání (GM Kit):** kopák na kanálu 10, velocity lineárně, jiný kanál
   se ignoruje, kanál 0 = všechny, nota bez zvuku, dusení hi-hatu, groove do
   `groove_gm.wav`.
4. **Knoby a táhla:** CC 109 výběr, ladění, délka, tón, úroveň (v/100)²,
   panorama, drive, táhlo skupiny a master, návrat knobů = stejný zvuk.
5. **Zátěž přehrávání** plného kitu (30 hlasů) na jednom jádru PC.

Výsledek 2026-12-23: **OK: 0 chyb**. Render 14,8 ms na 1 s zvuku (nejhorší
HHopen 54 ms/s); kity 9–423 ms (Bells), tabulky 0,2–8,5 MB, celkem ~18 MB.
Přehrávání 30 hlasů 0,9 % jádra PC. Podrobnosti v `README_GEONKICK.md`.
První verze testu čekala 32 hlasů, ale kit krade po 4 hlasech na zvuk → 30;
podmínka je ≥ 24.

## 2026-12-23 12-30-00 check_aarch64 – překlad pro Pi (bez Pi buildu)
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: GEONKICK, AARCH64, BUILD

`tests/geonkick/check_aarch64.sh` přeloží v `mt32pi-build` s flagy kernelu
(Circle include ze svazku `mt32pi-work`, `-Werror -Wextra`) DSP, jádro, obal
`geonkicksynth.cpp` a sdílené soubory s řádky Geonkicku (`mt32pi.cpp`,
`panel.cpp`, `controllermap.cpp`, `config.cpp` se static_assert pořadí ENUM),
vypíše velikost a nedefinované symboly.

```powershell
docker run --rm -v mt32pi-work:/work:ro -v "${PWD}:/src:ro" mt32pi-build sh /src/tests/geonkick/check_aarch64.sh
```

Výsledek 2026-12-23: **aarch64 OK**, text 373 KB (jádro + data kitů),
nedefinované jen libc / libm / libstdc++ (malloc, free, exp, pow, sin, tanh,
nothrow new/delete…). Žádný pthread.

## 2026-12-23 12-40-00 controllermap_test – profil knobů Geonkick
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: GEONKICK, CONTROLLERMAP, CC

`tests/infoscreen` (host test infoscreenu a `CControllerMap`): přidán název
enginu 57 a 4 kontroly (K1 → CC 102, K8 → CC 109 na kanálu 10, F1 → CC 110,
F9 → CC 118). Static_assert počtu profilů podle `TSynth` prošel.
Výsledek 2026-12-23: **OK**. První běh spadl (segfault), protože pole názvů
enginů v testu nemělo položku 57.

## 2026-12-23 11-00-00 geonkick_kits.py – převod presetů na tabulky kitů
- Stav: **NÁSTROJ** · Opakovat: ano · Prostředí: Win · Klíče: GEONKICK, PRESETY, KITY, PYTHON

`tools/geonkick_kits.py` čte archivy presetů z `archive/banks/geonkick/`
a píše `src/synth/geonkick/geonkickkits.inc` (kity, mapy not, skupiny,
obálky, vzorky int16). Sémantika načítání podle GUI Geonkicku, viz
`ACRSynth_internals.md`. Po každé změně kitů spustit a znovu host test.

```powershell
C:\ProgramData\anaconda3\python.exe -I tools\geonkick_kits.py D:\Sources\CPP\ACRSynth\archive\banks\geonkick src\synth\geonkick\geonkickkits.inc
```

Výstup 2026-12-23: kits 9, percussions 102, envelope points 2375, sample
frames 55644.

## 2026-12-23 12-15-00 profile_geonkick.sh – profil renderu (gprof)
- Stav: **NÁSTROJ** · Opakovat: ne · Prostředí: Docker · Klíče: GEONKICK, PROFIL, ZÁTĚŽ

`tests/geonkick/profile_geonkick.sh` přeloží DSP, jádro a host test s `-pg`
a vypíše plochý profil gprof. Použito k rozhodnutí o líném renderu kitů:
render je drahý v celém DSP (`envelope_get_value`, posun fáze, filtr), ne
v jedné funkci, a úprava Bézieru bez `pow()` nic nezrychlila → render na Pi
bude trvat sekundy a musí běžet mimo audio zámek a jen pro použitý kit.

```powershell
docker run --rm -v "${PWD}:/src:ro" mt32pi-build sh /src/tests/geonkick/profile_geonkick.sh
```
