# TESTS – Pd (Pure Data, libpd)

Jádro `CPdCore` (`src/synth/pd/pdcore.cpp`) nad libpd 0.16.1 + pure-data 0.56-5,
obal `CPdSynth` (`src/synth/pdsynth.cpp`). Zdroje stahuje `docker/fetch_libpd.sh`
do svazku `mt32pi-work`.

<!-- INDEX:START -->
<!-- INDEX:END -->

## 2026-12-11 20-30-00 make_demo_patches.py – generátor demo patchů
- Stav: **NÁSTROJ** · Opakovat: ano · Prostředí: Win · Klíče: PD, PATCH, DEMO, SDCARD

`tests/pd/make_demo_patches.py` zapíše `sdcard/pd/` (synth: poly_saw, fm_bell,
pad_reverb a abstrakce `_subvoice`, `_fmvoice`; drums: drums; lib: `rev3~.pd` a
licence z `archive/src/libpd/extracted`). Úrovně výstupu dem (0,3 / 0,12 / 0,25,
hihat 1,0) jsou nastavené podle měření v `pd_test` (WAV špička 0,41–0,57).
Spuštění: `C:\ProgramData\anaconda3\python.exe tests\pd\make_demo_patches.py`.

## 2026-12-11 21-10-00 pd_test – otevření patchů, ladění A4, pitch bend, CC, přepnutí, bicí, chyby, zátěž, WAV
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: PD, LIBPD, LADĚNÍ, ZÁTĚŽ, WAV

Soubory `tests/pd/pd_test.cpp` + `build_pd_test.sh` (nativní gcc v
`mt32pi-build`, libpd s `-w`, `pdcore.cpp` a test s -Wall -Wextra -Werror). Patche
se berou ze `sdcard/pd` (kopie do `/tmp/pdsd`), WAV do `out/pd_*.wav`.
- **Chyby:** chybí složka / soubor → `Cannot read patch`; text bez `#N canvas`,
  prázdný soubor → není patch; BOM + `#N canvas` → patch; neznámý objekt → patch
  se otevře, 1 chyba objektu.
- **poly_saw:** A4 = **440,00 Hz** (Goertzel), pitch bend +2 = **493,90 Hz**,
  CC 20 jas 0,00342 → 0,05805, CC 123 uvolní držené noty a je ticho.
- **fm_bell:** A4 = 440,00 Hz, ticho po AllNotesOff.
- **pad_reverb:** zní, bez ořezu, dozvuk dozní (12. s ticho).
- **Přepnutí patche** (program change): uvolní držené noty, nový patch bez not mlčí.
- **drums:** kick 0,106, hihat 0,020, snare 0,046 rms, hihat jasnější než kick.
- **Zátěž (PC, ms CPU na 1 s zvuku, 48 kHz):** poly_saw 8 hlasů 7,8; fm_bell 5,1;
  pad_reverb + rev3~ 13,3; drums 1,8.

Spuštění:
`MSYS_NO_PATHCONV=1 docker run --rm -v mt32pi-work:/work -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\out:/out" mt32pi-build sh /src/tests/pd/build_pd_test.sh`

## 2026-12-11 21-15-00 check_aarch64 – překlad Pd s přepínači kernelu Pi
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: PD, LIBPD, AARCH64, CIRCLE

`tests/pd/check_aarch64.sh`: libpd (seznam z `libpd.mk`) s `include/pdcompat`
před newlib, `pdcompat.c`, `pdcore.cpp`, `pdsynth.cpp` a společné soubory
(mt32pi, controllermap, config, panel) s -Werror; nedefinované symboly proti
libc / libm / libcirclenewlib / libcircle. Výsledek: jádro Pd 764 KB kódu, z
Circle jen `calloc free malloc memcpy memmove memset realloc`, nic nechybí.
Oprava během testu: newlib nemá `GLOB_NOMATCH` (pdcompat vrací `GLOB_ABEND`).

Spuštění:
`MSYS_NO_PATHCONV=1 docker run --rm -v mt32pi-work:/work -v "D:\Sources\CPP\ACRSynth:/src:ro" mt32pi-build sh /src/tests/pd/check_aarch64.sh`

## 2026-12-11 21-21-00 Windows build s enginem Pd
- Stav: **ČÁSTEČNĚ** · Opakovat: ano · Prostředí: Docker · Klíče: PD, LIBPD, WINDOWS, BUILD

`win/build_win.sh` v `mt32pi-win` prošel bez varování v našem kódu, exe
archivován jako `out/builds/ACRSynth 2026-12-11 21-21.exe`, demo patche v
`out/win/pd/`. Oprava: `pdcore.cpp` s `-DPD_INTERNAL` (jinak `__imp_libpd_*`),
link s `-lws2_32`. Exe nespuštěn (GUI jen se svolením uživatele).

## 2026-12-11 21-25-00 infoscreen – profil knobů enginu Pd
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: PD, CONTROLLERMAP, INFOSCREEN, CC

`tests/infoscreen`: `static_assert` počtu profilů do `TSynth::Pd`, řádek Pd a 4
kontroly převodu (K1 → CC 20, K8 → CC 27, F8 → CC 77, F9 → CC 7).
