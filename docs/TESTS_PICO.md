# TESTS – Pico (D-50, M1, Solina, Prophet VS, JV-880, Juno-60, reface DX, reface CP, OB-X, reface YC, Mellotron, RD, Minimoog – PicoVintageSynthCollection)

Engine Pico (51) od 2026-12-21. Testy enginu Pico jsou hned níž, testy jader
nástrojů (dřívější deníky `TESTS_D50.md`, `TESTS_M1.md`, `TESTS_SOLINA.md`,
`TESTS_PROPHETVS.md`) v oddílech D-50, M1, Solina a Prophet VS, testy JV-880 v oddílu
JV-880. Juno-60 nemá vlastní jádro: celý ho testuje `pico_juno_test` (níž). ROM D-50, M1 a JV-880 nejsou v gitu ani v `out\sdcard\`.

<!-- INDEX:START – generuje tools/tests_index.py, ručně neupravovat -->

## Přehled

Stav: **OK** prošel · **CHYBA** ukazuje otevřenou chybu · **ČÁSTEČNĚ** část neověřena · **MĚŘENÍ** výkon/paměť (srovnávací hodnoty) · **DIAGNOSTIKA** jednorázové hledání příčiny · **NÁSTROJ** pomocný skript · **ZASTARALÉ** už neplatí. Opakovat: **ano** = vhodný jako regresní test.

Celkem 49 záznamů: OK 36, ČÁSTEČNĚ 1, MĚŘENÍ 2, NÁSTROJ 7, ZASTARALÉ 3.

| Test | Stav | Opakovat | Prostředí | Klíče |
|---|---|---|---|---|
| 2026-12-20 13-05-00 m1_wav_test – načítání m1rom.bin, engine a jádro M1 | ČÁSTEČNĚ | ano | Docker | M1, KORG, ROM, ZÁTĚŽ |
| 2026-12-20 13-10-00 m1_make_sd.py – převod ROM M1 na m1rom.bin | NÁSTROJ | ano | Win | M1, KORG, ROM, KONVERTOR |
| 2026-12-20 13-15-00 check_aarch64.sh – překlad M1 pro kernel Pi | OK | ano | Docker | M1, AARCH64, KERNEL, NEWLIB |
| 2026-12-20 13-20-00 controllermap_test – profil M1 | ZASTARALÉ | ano | Docker | M1, CC, CONTROLLERMAP, INFOSCREEN |
| 2026-12-20 13-50-00 Windows build – engine M1 | OK | ano | Docker | M1, WINDOWS, BUILD, MINGW |
| 2026-12-20 15-00-00 solina_wav_test – ladění, polyfonie, obálka, ensemble, zátěž | OK | ano | Docker | SOLINA, ENSEMBLE, LADĚNÍ, ZÁTĚŽ |
| 2026-12-20 15-10-00 check_aarch64.sh – překlad pro Pi 3 | OK | ano | Docker | SOLINA, AARCH64, BUILD, NEWLIB |
| 2026-12-20 15-15-00 controllermap_test – profil knobů Soliny | ZASTARALÉ | ano | Docker | SOLINA, CC, CONTROLLERMAP, INFOSCREEN |
| 2026-12-20 16-30-00 d50_wav_test – jádro D-50, banky SysEx a dekodér ROM | OK | ano | Docker | D50, PICOFACED5, SYSEX, ROM, ZÁTĚŽ |
| 2026-12-20 16-35-00 make_pcm_table – tabulka vzorků PCM z JSON | NÁSTROJ | ano | Win | D50, PICOFACED5, PCM, ROM |
| 2026-12-20 16-40-00 d50_bench – zátěž jádra D-50 na PC | MĚŘENÍ | ano | Docker | D50, PICOFACED5, ZÁTĚŽ |
| 2026-12-20 16-45-00 check_aarch64 – překlad D-50 pro kernel Pi | OK | ano | Docker | D50, AARCH64, KERNEL, CONTROLLERMAP |
| 2026-12-20 16-50-00 controllermap_test – profil D-50 | ZASTARALÉ | ano | Docker | D50, CC, CONTROLLERMAP, INFOSCREEN |
| 2026-12-21 14-00-00 pico_test – přepínání nástrojů, paměť, chybějící ROM, presety | OK | ano | Docker | PICO, D50, M1, SOLINA, PANEL |
| 2026-12-21 14-10-00 check_aarch64.sh – překlad Pico a společných souborů pro Pi | OK | ano | Docker | PICO, AARCH64, KERNEL, CONFIG |
| 2026-12-21 14-15-00 controllermap_test – profily nástrojů Pico | OK | ano | Docker | PICO, CC, CONTROLLERMAP, INFOSCREEN |
| 2026-12-21 14-20-00 regrese jader D-50, M1 a Solina po sloučení | OK | ano | Docker | PICO, D50, M1, SOLINA |
| 2026-12-21 17-59-00 gen_data – generování dat PicoFaceVS bez ROM | NÁSTROJ | ano | Win | PROPHETVS, PICOFACEVS, VLNY, GENERÁTOR |
| 2026-12-21 18-00-00 vs_wave_survey – přehled vln VS z harmonické tabulky | NÁSTROJ | ne | Win | PROPHETVS, VLNY, PRESETY |
| 2026-12-21 18-40-00 prophetvs_wav_test – engine, jádro, presety, SysEx, zátěž | OK | ano | Docker | PROPHETVS, PICOFACEVS, SYSEX, ZÁTĚŽ, WAV |
| 2026-12-21 18-50-00 check_aarch64 – překlad pro Pi (newlib) | OK | ano | Docker | PROPHETVS, AARCH64, NEWLIB, PŘEKLAD |
| 2026-12-22 10-00-00 pico_vs_test – Prophet VS v enginu Pico, přepínání a paměť | OK | ano | Docker | PICO, PROPHETVS, PAMĚŤ, PRESETY |
| 2026-12-22 10-10-00 regrese Prophet VS, aarch64 a controllermap po přidání VS do Pico | OK | ano | Docker | PICO, PROPHETVS, AARCH64, CONTROLLERMAP |
| 2026-12-22 20-00-00 jvpico_wav_test – jádro JV-880, ROM, WAV, knoby, úrovně, zátěž | OK | ano | Docker | JV880, PICOFACEJV, ROM, ZÁTĚŽ, WAV |
| 2026-12-22 20-05-00 srovnání zátěže s enginem JV-880 (Mini-JV880) na stejném PC | MĚŘENÍ | ano | Docker | JV880, ZÁTĚŽ, MINI-JV880, SROVNÁNÍ |
| 2026-12-22 20-15-00 pico_jv_test – JV-880 v enginu Pico, chybějící ROM, přepínání a paměť | OK | ano | Docker | PICO, JV880, PAMĚŤ, PRESETY, ROM |
| 2026-12-22 20-20-00 regrese aarch64 a controllermap po přidání JV-880 do Pico | OK | ano | Docker | PICO, JV880, AARCH64, CONTROLLERMAP |
| 2026-12-23 11-00-00 pico_juno_test – Juno-60 v enginu Pico, presety, hlasy, úrovně, WAV, zátěž | OK | ano | Docker | PICO, JUNO60, PRESETY, PAMĚŤ, ZÁTĚŽ |
| 2026-12-23 11-10-00 regrese aarch64, newlib a controllermap po přidání Juno-60 do Pico | OK | ano | Docker | PICO, JUNO60, AARCH64, CONTROLLERMAP |
| 2026-12-23 12-15-00 refacedx_wav_test – reface DX: ladění, zpětná vazba, algoritmy, banky, zátěž | OK | ano | Docker | REFACEDX, PICOFACEDX, LADĚNÍ, ZÁTĚŽ, WAV |
| 2026-12-23 12-20-00 check_aarch64 – překlad reface DX pro Pi (newlib) | OK | ano | Docker | REFACEDX, AARCH64, NEWLIB, PŘEKLAD |
| 2026-12-23 12-25-00 pico_dx_test – reface DX v enginu Pico, přepínání a paměť | OK | ano | Docker | PICO, REFACEDX, PAMĚŤ, PRESETY |
| 2026-12-23 12-30-00 regrese aarch64 Pico, pico_test a controllermap po přidání reface DX | OK | ano | Docker | PICO, REFACEDX, AARCH64, CONTROLLERMAP |
| 2026-12-23 13-20-00 make_refacecp_sets.py – sady vzorků reface CP na SD kartu | NÁSTROJ | ano | Win | PICO, REFACECP, SD, VZORKY |
| 2026-12-23 13-25-00 check_refacecp_data.py – data Rd I a sad reface CP | NÁSTROJ | ano | Win | PICO, REFACECP, VZORKY, MDA |
| 2026-12-23 13-30-00 pico_refacecp_test – reface CP v enginu Pico, typy, efekty, úrovně, WAV, zátěž | OK | ano | Docker | PICO, REFACECP, PRESETY, EFEKTY, ZÁTĚŽ |
| 2026-12-23 13-35-00 regrese aarch64, newlib a controllermap po přidání reface CP do Pico | OK | ano | Docker | PICO, REFACECP, AARCH64, CONTROLLERMAP |
| 2026-12-23 16-00-00 pico_obx_test – OB-X v enginu Pico, kategorie, patche, hlasy, zátěž | OK | ano | Docker | PICO, OBX, PRESETY, ZÁTĚŽ, POLYFONIE |
| 2026-12-23 16-05-00 regrese aarch64, newlib a controllermap po přidání OB-X do Pico | OK | ano | Docker | PICO, OBX, AARCH64, CONTROLLERMAP |
| 2026-12-23 18-00-00 pico_refaceyc_test – reface YC v enginu Pico, stopy, CC, rotary, hlasy, zátěž | OK | ano | Docker | PICO, REFACEYC, VARHANY, ZÁTĚŽ, POLYFONIE |
| 2026-12-23 18-05-00 regrese aarch64, newlib a controllermap po přidání reface YC do Pico | OK | ano | Docker | PICO, REFACEYC, AARCH64, CONTROLLERMAP |
| 2026-12-23 18-30-00 regrese po sloučení reface DX do větve Pico (DX za Juno-60) | OK | ano | Docker | PICO, REFACEDX, AARCH64, CONTROLLERMAP |
| 2026-12-23 20-00-00 pico_mellotron_test – Mellotron v enginu Pico, pásky ze sad Tape, shoda s PicoFaceMT, zátěž | OK | ano | Docker | PICO, MELLOTRON, TAPE, VZORKY, ZÁTĚŽ |
| 2026-12-23 20-05-00 regrese aarch64, newlib a controllermap po přidání Mellotronu do Pico | OK | ano | Docker | PICO, MELLOTRON, AARCH64, CONTROLLERMAP |
| 2026-12-23 22-00-00 make_rd_fake_roms.py – syntetická sada ROM MKS-20 / MK-80 a reference skriptů tools/rd_extract | NÁSTROJ | ano | Win | PICO, RD, MKS20, ROM, KONVERTOR |
| 2026-12-23 22-05-00 pico_rd_test – RD v enginu Pico, převod ROM v C++ proti skriptům, MIDI, zátěž | OK | ano | Docker | PICO, RD, MKS20, ROM, ZÁTĚŽ |
| 2026-12-23 22-10-00 regrese aarch64, newlib a controllermap po přidání RD do Pico | OK | ano | Docker | PICO, RD, AARCH64, CONTROLLERMAP |
| 2026-12-23 23-00-00 pico_minimoog_test – Minimoog v enginu Pico, ladění, mono, CC, úrovně, zátěž | OK | ano | Docker | PICO, MINIMOOG, MONO, ZÁTĚŽ |
| 2026-12-23 23-05-00 regrese aarch64, newlib a controllermap po přidání Minimoogu do Pico | OK | ano | Docker | PICO, MINIMOOG, AARCH64, CONTROLLERMAP |

<!-- INDEX:END -->

## 2026-12-23 23-00-00 pico_minimoog_test – Minimoog v enginu Pico, ladění, mono, CC, úrovně, zátěž
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: PICO, MINIMOOG, MONO, ZÁTĚŽ

`tests/pico/pico_minimoog_test.cpp`, spouští ho `tests/pico/build_pico_test.sh` po
`pico_rd_test` (engine PicoFaceMD s `-DMOOG_HOST_BUILD -DSAMPLES_PER_BUFFER=64`);
WAV jen s `/out` (`out\pico_wav\minimoog\`). Příkaz jako u `pico_rd_test`.

Výsledek 2026-12-23: **ALL OK**, ostatní testy Pico ALL OK (12 binárek).
- Pico: start Fat Bass, 25 presetů, preset 24 Shine On, nota přes Pico, na haldě
  **259 kB**, po přepnutí zpět halda na výchozí hodnotě, preset obnoven.
- Tón A-440 (CC 112) přes převzorkování 44,1 → 48 kHz: **440,37 Hz** (korelace 1,000);
  Lead Solo A3 222,2 / A4 444,4 Hz, poměr **2,000** (rozlišení po celých vzorcích).
- Mono, priorita nejnižší noty: C3 131,5 Hz; C4 pak C3 i C3 pak C4 = 131,5 Hz. První běh
  selhal (145,9 Hz): Lead Solo má glide, měřilo se během klouzání → test vypne CC 65.
- Pitch bend +max: poměr **1,119** (+2 půltóny). První běh 0,995: `AllSoundOff` v testu
  (`Moog::resetVoices`) nuluje bend → test ho posílá až po notě.
- CC 74 = cutoff 0 / 1, CC 70 = drive, PC 26 mod 25 = preset 1; sustain: pod pedálem
  0,22, po uvolnění ticho.
- Nota C3 1 s všech 25 presetů: min 0,136 (Sixth Source), **medián 0,443**, max 0,597
  bez zeslabení → `OutputGain` 1,0.
- Zátěž (s CPU na 1 s zvuku, 48 kHz; dva běhy): Fat Bass klid 0,011–0,015, nota
  0,011–0,012; Shine On 0,015–0,016 → odhad Pi 3 (×10) ~10–15 % jádra.
- WAV: Fat Bass, Lead Solo, Taurus Bass, Brass, Reso Sweep (fráze 8 not).

## 2026-12-23 23-05-00 regrese aarch64, newlib a controllermap po přidání Minimoogu do Pico
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: PICO, MINIMOOG, AARCH64, CONTROLLERMAP

- `tests/pico/check_aarch64.sh` (nově PicoFaceMD s `-w`, `minimoogsynth.cpp` s `-Werror`):
  **aarch64 OK**.
- `tests/pico/check_newlib_syms.sh moog moog_fx moog_params moog_presets moog_voice
  minimoogsynth`: `cosf`, `exp2f`, `expf`, `fabsf`, `log2f`, `sinf`, `tanhf`, `snprintf`,
  `strncpy` v newlib; „MISSING“ jen vlastní tabulky `kMoogParams` / `moogPrograms`,
  `memset` a `_Unwind_Resume` – v pořádku.
- `controllermap_test`: **OK**, profil „Pico Minimoog“, K1 → CC 74, K8 → CC 70,
  F1 → CC 29, F9 → CC 7.

## 2026-12-23 22-00-00 make_rd_fake_roms.py – syntetická sada ROM MKS-20 / MK-80 a reference skriptů tools/rd_extract
- Stav: **NÁSTROJ** · Opakovat: ano · Prostředí: Win · Klíče: PICO, RD, MKS20, ROM, KONVERTOR

`tests/pico/make_rd_fake_roms.py <výstup>` (Python Anacondy, ~15 s). ROM MKS-20 / MK-80
uživatel nemá, proto: 12 souborů s názvy enginu MKS-20 do `<výstup>/roms` – náhodné vlny,
programová ROM s platnými ukazateli 128 křivek na `$ED9D`, IC18 obou modelů se strukturou
patchů (99 zón → 4 bloky po 10 částech, 1/4 částí nepoužitá, řetězce rohů 1–8 položek
s nulovým koncem, selektory křivek 0–31), zapsané rozházeně (inverzní permutace
`rd_descramble.py`). Pak **originální skripty beze změny**: `rd_make_packs.build` →
`<výstup>/ref/pack_p0..15.rdp` (88 not, 28–54 kB) a `rd_make_rom.py` → `rd_rom.blob`
(1 900 544 B). Pevné semínko, výstup deterministický. Použito pro `pico_rd_test` (níž).

```
C:\ProgramData\anaconda3\python.exe -I tests\pico\make_rd_fake_roms.py out\rd_fake
```

Pozor: řetězce rohů se zapisují před tabulkami patchu (náhodná pozice by jinak přepsala
zóny nebo záznamy částí).

## 2026-12-23 22-05-00 pico_rd_test – RD v enginu Pico, převod ROM v C++ proti skriptům, MIDI, zátěž
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: PICO, RD, MKS20, ROM, ZÁTĚŽ

`tests/pico/pico_rd_test.cpp`, spouští ho `tests/pico/build_pico_test.sh` po
`pico_mellotron_test` (s jádrem MKS-20 `src/synth/mks20/*.cpp`): vždy bez ROM, se složkou
`/rdfake` (výstup `make_rd_fake_roms.py`) znovu s ní; WAV jen s `/out`.

```
docker run --rm -v "<wt>:/src:ro" -v mt32pi-work:/work -v "<wt>\out\pico_wav:/out" -v "<wt>\out\rd_fake:/rdfake:ro" mt32pi-build sh /src/tests/pico/build_pico_test.sh
```

Výsledek 2026-12-23: **ALL OK** (bez ROM i se syntetickou sadou), ostatní testy Pico ALL OK
(11 binárek).
- Bez ROM: „RD N/A“, preset „MKS-20 ROMs -> mks20/“, halda zpět.
- **Převod v C++ (`CRDPicoData`) = skripty:** 16 z 16 balíčků `.rdp` bajt po bajtu
  (634 924 B), banky a / b / m shodné s `rd_make_rom.py`, tabulky phase_exp a samples_exp
  ze `SoundChip` enginu 54 shodné s `rd_chip_tables.bin.xz`.
- Data 2120 kB, nástroj v Pico **2,3 MB** na haldě, po přepnutí zpět halda na výchozí
  hodnotě, preset obnoven (MK-80 Contemporary); jen MK-80: 8 patchů, 968 kB, PC 14 =
  MK-80 Clavi, PC 3 (chybí MKS-20) se ignoruje.
- Piano 1 20 kHz / 16 hlasů, Harpsichord 32 kHz / 10 hlasů, PC 21 mod 16 = Vibraphone;
  20 kláves → 16 hlasů; noty 0–127 bez NaN, výstup ≤ 1.
- Sustain: první běh kontroloval počet hlasů a selhal (8 hlasů – náhodná data mají
  náhodně dlouhý release, i po all-notes-off) → kontroluje se odložené puštění: pod
  pedálem odloženo, nový úder odklad ruší, pedál nahoru uvolní.
- Chorus (CC 93) L–R rozdíl 0,86 (suchý 0), CC 7 = 32 ztiší (rms 0,0016 → 0,0005).
- Úrovně akordu s náhodnými daty (0,002–0,1) **bez vypovídací hodnoty** – kalibrace s ROM.
- Zátěž (s CPU na 1 s zvuku, 48 kHz): Piano 1 klid 0,0023, **16 hlasů 0,024**;
  Harpsichord 32 kHz klid 0,0049, **10 hlasů 0,023** → odhad Pi 3 (×10) ~25 % jádra
  (engine 54 s firmwarem: odhad přes jedno jádro).
- WAV `out\pico_wav\rd\rd_fake_piano1.wav` (jen kontrola převzorkování, náhodná data).

## 2026-12-23 22-10-00 regrese aarch64, newlib a controllermap po přidání RD do Pico
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: PICO, RD, AARCH64, CONTROLLERMAP

- `tests/pico/check_aarch64.sh` (nově PicoFaceRD s `-w`, `rdpicodata.cpp` a
  `rdpicosynth.cpp` s `-Werror`): první běh chyba `std::exp2` není
  v newlib (C++14) → `powf(2, x)`; pak **aarch64 OK**.
- `tests/pico/check_newlib_syms.sh rd_new_engine rd_effects rdpicodata rdpicosynth`:
  `expf`, `fabsf`, `floorf`, `fminf`, `powf`, `tanhf`, `snprintf`, `strchr`, `memcmp` v newlib;
  „MISSING“ jen vlastní tabulky `rd_*` (definuje obal), FatFs `f_*` (Circle), `memcpy` /
  `memmove` / `memset` (Circle) a `_Unwind_Resume` – v pořádku.
- `controllermap_test`: **OK**, profil „Pico RD“, K1 → CC 106, K3 → CC 93, F5 → CC 94,
  F9 → CC 7.

## 2026-12-23 20-00-00 pico_mellotron_test – Mellotron v enginu Pico, pásky ze sad Tape, shoda s PicoFaceMT, zátěž
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: PICO, MELLOTRON, TAPE, VZORKY, ZÁTĚŽ

`tests/pico/pico_mellotron_test.cpp`, spouští ho `tests/pico/build_pico_test.sh` po
`pico_refaceyc_test`: vždy bez pásek, se složkou `/tapes` znovu s páskami, s `/mtdata`
(= `instruments/PicoFaceMT/src/data` rozbaleného snapshotu) navíc přeloží původní
banku PicoFaceMT (`MELLO_REFERENCE`) a porovná ji s načtenými WAV; WAV jen s `/out`.
Pásky: `tests/tape/make_ccby_sets.py <ZIP snapshotu> out/mt_tapes` (63,5 MB, mimo git).

```
docker run --rm -v "<wt>:/src:ro" -v mt32pi-work:/work -v "<wt>\out\pico_wav:/out" -v "<wt>\out\mt_tapes:/tapes:ro" -v "<archive>\src\picovintage\extracted\PicoVintageSynthCollection-523cf0d…\instruments\PicoFaceMT\src\data:/mtdata:ro" mt32pi-build sh /src/tests/pico/build_pico_test.sh
```

Výsledek 2026-12-23: **ALL OK** (bez pásek i s nimi).
- Bez pásek: „Mellotron N/A“, init error „No tapes in tape/“, halda zpět.
- V Pico s páskami: 10 presetů (start MKII Flute), nota přes Pico, na haldě
  **7,8 MB** (pásky 723–781 kB), po přepnutí zpět halda na výchozí hodnotě, preset
  obnoven (M400 Cello).
- Shoda s PicoFaceMT: všech 10 pásek × 12 zón, **vzorky od začátku zóny do konce
  smyčky shodné**, kořeny a smyčky shodné; rozsah kláves se liší v 1 zóně
  (M300B Violin, PicoFaceMT horní mez G5, obal F5).
- MKII Flute A4: první běh přes nulové průchody 883,9 Hz (flétna má silnou
  2. harmonickou) → autokorelace v okolí ±půl oktávy: **444,4 Hz** (korelace 0,999;
  rozlišení po celých vzorcích 48000/108), bend +2 poměr 1,125.
- Klávesa 30 mimo pásky bez hlasu; volič A+B = 2 hlasy na klávesu; CC 14 = 127 →
  pásek 9 na A, CC 16 = 0 → pásek 0 na C; program 3 = M400 Cello, program 50 se
  ignoruje; 18 kláves → **16 hlasů**; sustain drží (0,166), po uvolnění ticho.
- Akord C-E-G-C 2 s všech 10 pásek: první běh s výstupem ×1 medián 0,65 → ×0,6:
  min 0,36, **medián 0,39**, max 0,43.
- WAV (`out\pico_wav\mellotron\`): MKII Flute, MKII 3 Violins, M400 Cello,
  M400 Cmb Choir, Gc3 Brass (fráze 6 not).
- Zátěž (s CPU na 1 s zvuku, 48 kHz, volič A+B): klid 0,0008, 1 klávesa (2 hlasy)
  0,0013, **8 kláves (16 hlasů) 0,0033** → odhad Pi 3 (×10) ~3–4 % jádra.
- Stejný běh: ostatní testy Pico ALL OK (10 binárek).

## 2026-12-23 20-05-00 regrese aarch64, newlib a controllermap po přidání Mellotronu do Pico
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: PICO, MELLOTRON, AARCH64, CONTROLLERMAP

- `tests/pico/check_aarch64.sh` (nově engine PicoFaceMT s `-w`, `mellotronsynth.cpp`
  s `-Werror`): **aarch64 OK**.
- `tests/pico/check_newlib_syms.sh engine mello_click mellotronsynth`: `cosf`, `expf`,
  `powf`, `sinf`, `tanhf`, `snprintf`, `memcmp`, `strchr` v newlib; „MISSING“ jen FatFs
  `f_open` / `f_read` / `f_lseek` / `f_close` (Circle), `memset` a `_Unwind_Resume` –
  v pořádku.
- `controllermap_test`: **OK**, profil „Pico Mellotron“, K1 → CC 3, K8 → CC 75,
  F1 → CC 14, F9 → CC 7.


## 2026-12-23 18-30-00 regrese po sloučení reface DX do větve Pico (DX za Juno-60)
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: PICO, REFACEDX, AARCH64, CONTROLLERMAP

Větev `claude/tx81z-refacedx-3846b4` (reface DX, commity a0068e3, a7bc206, 2761bab)
sloučená do větve Pico; reface DX v pořadí nástrojů za Juno-60 (enum, tabulka,
profil knobů, `controllermap_test`, dokumentace).
- `tests/pico/build_pico_test.sh`: všech 8 testů ALL OK (`pico_test`, `pico_vs_test`,
  `pico_jv_test`, `pico_juno_test`, `pico_dx_test`, `pico_refacecp_test`,
  `pico_obx_test`, `pico_refaceyc_test`) a zátěžové běhy OB-X / reface YC.
- `tests/pico/check_aarch64.sh`: **aarch64 OK** (s `refacedxsynth.cpp`).
- `controllermap_test`: **OK**, 9 profilů Pico v pořadí D-50, M1, Solina, VS, JV-880,
  Juno-60, reface DX, reface CP, OB-X, reface YC.
- `tests/refacedx/build_refacedx_test.sh`: ALL OK (8 hlasů 0,042 s CPU na 1 s zvuku).

## 2026-12-23 18-00-00 pico_refaceyc_test – reface YC v enginu Pico, stopy, CC, rotary, hlasy, zátěž
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: PICO, REFACEYC, VARHANY, ZÁTĚŽ, POLYFONIE

`tests/pico/pico_refaceyc_test.cpp`, spouští ho `tests/pico/build_pico_test.sh` po
`pico_obx_test`; WAV jen s připojenou složkou `/out` (do `/out/refaceyc`), potom
stejný test přeložený s `PICOFACEYC_MAX_VOICES` 32 / 64 jen se zátěží (`--cpu`).

Výsledek 2026-12-23: **ALL OK**.
- V Pico (falešný nástroj + skutečný `CRefaceYCSynth`): přepnutí, jediná varianta
  „reface YC“, 14 registrací s názvy (≤ 16 znaků), profil knobů = index, nota přes
  Pico, na haldě **27 kB**, po návratu i po zrušení enginu halda na výchozí
  hodnotě, preset obnoven.
- Nástroj přímo (engine 44,1 kHz → výstup 48 kHz, Hermite): A4 = **440,00 Hz**
  (jen 8'), pitch bend 493,88 Hz; kvantování CC jako reface YC (CC 102 = 18 → 0,
  19 → 1; CC 110 = 110 → 6; CC 80 = 103 → Y; CC 19 = 33 → stop; CC 1 = 100 / 0 →
  rychle / pomalu); všechny stopy proti 8': energie VF 0,0008 → 0,011, vlna F
  0,019; korelace L/R rotary vyp. 1,000, rychle 0,966; CC 11 = 32: 0,296 → 0,075,
  CC 121 vrátí; 18 not → **16 hlasů**; sustain drží (0,044), po uvolnění ticho;
  program 7 = V Combo, program 100 se ignoruje.
- Akord C-E-G-C 2 s 14 registrací: bez NaN; první běh s výstupem ×1 medián 0,89
  (plné registrace v limiteru) → ×0,5: min 0,15 (H Ballad), medián 0,46, max 0,55.
- WAV (`out\pico_wav\refaceyc\`): registrace 0, 1, 4, 7, 10, 13 (fráze 6 not).
- Zátěž (s CPU na 1 s zvuku, 48 kHz, H Full Organ: 9 stop, rotary, zkreslení,
  dozvuk, včetně převzorkování): 1 hlas 0,005, **16 hlasů 0,030**, 32 hlasů 0,058,
  64 hlasů 0,11 → výchozí 16 hlasů, odhad Pi 3 (×10) ~30 % jádra.
- Stejný běh: ostatní testy Pico ALL OK.

## 2026-12-23 18-05-00 regrese aarch64, newlib a controllermap po přidání reface YC do Pico
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: PICO, REFACEYC, AARCH64, CONTROLLERMAP

- `tests/pico/check_aarch64.sh` (nově `refaceycsynth.cpp` s `-Werror`, engine přes
  `-isystem`): **aarch64 OK**.
- `tests/pico/check_newlib_syms.sh refaceycsynth`: `exp2f`, `expf`, `fabsf`, `powf`,
  `snprintf`, `tanhf` v newlib; „MISSING“ jen `memcpy`, `memset` (Circle)
  a `_Unwind_Resume` – v pořádku.
- `controllermap_test`: **OK**, profil „Pico reface YC“, K1 → 80, K6 → 19, K8 → 91,
  F1–F9 → CC 102–110.

## 2026-12-23 16-00-00 pico_obx_test – OB-X v enginu Pico, kategorie, patche, hlasy, zátěž
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: PICO, OBX, PRESETY, ZÁTĚŽ, POLYFONIE

`tests/pico/pico_obx_test.cpp`, spouští ho `tests/pico/build_pico_test.sh` po
`pico_refacecp_test`; WAV jen s připojenou složkou `/out` (do `/out/obx`), potom
stejný test přeložený s `PICOFACEOB_MAX_VOICES` 6 / 12 / 16 jen se zátěží (`--cpu`):

```powershell
docker run --rm -v "<repozitář>:/src:ro" -v mt32pi-work:/work -v "<repozitář>\out\pico_wav:/out" mt32pi-build sh /src/tests/pico/build_pico_test.sh
```

Výsledek 2026-12-23: **ALL OK**.
- V Pico (falešný nástroj + skutečný `CObxPicoSynth`): přepnutí, varianty „OB-X
  Atmospheres“ … „OB-X Winds“ (18), 351 patchů s názvy, start „OB-X Brass“,
  profil knobů = index, nota přes Pico, na haldě **43 kB**, po návratu i po
  zrušení enginu halda přesně na výchozí hodnotě, preset obnoven.
- Nástroj přímo (48 kHz): A4 = **439,84 Hz** (jen pila osc 1, slop 0), pitch bend
  nahoru 493,89 Hz (2 půltóny); 10 not → **8 hlasů**; po note off ticho; sustain
  drží (0,034) a po uvolnění ticho; CC 74 30 → 110 energie VF 0,00014 → 0,00031;
  CC 11 = 32: 0,032 → 0,008, CC 121 vrátí; banka 1 + program 10 = patch 138
  („Keys“ / Accordion 2), program mimo tabulku se ignoruje.
- Akord C-E-G-C 2 s všech 351 patchů: bez NaN; před zeslabením medián špiček 0,85
  (řada v limiteru) → obal ×0,4: min 0,008 (JX E. Piano 1, pomalý náběh), medián
  0,357, max 0,999 (Expanded, v limiteru).
- WAV (`out\pico_wav\obx\`): `obx_Brass_Stabs`, `obx__32_Rez_Bass`,
  `obx_Bouncing_Phaser`, `obx_Tenor_Sax` (fráze 6 not, doznění).
- Zátěž (s CPU na 1 s zvuku, 48 kHz, Accented): ticho 0,001, 1 hlas 0,007–0,010,
  **6 hlasů 0,035, 8 hlasů 0,048**, 12 hlasů 0,079, 16 hlasů 0,138 → výchozí 8 hlasů
  (největší OB-X), odhad Pi 3 (×10) ~50 % jádra.
- První běh: sustain kontroloval úroveň 0,05 před zeslabením výstupu → práh 0,01.
- Stejný běh: `pico_test`, `pico_vs_test`, `pico_jv_test` (bez ROM), `pico_juno_test`,
  `pico_refacecp_test` (bez sad) ALL OK.

## 2026-12-23 16-05-00 regrese aarch64, newlib a controllermap po přidání OB-X do Pico
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: PICO, OBX, AARCH64, CONTROLLERMAP

- `tests/pico/check_aarch64.sh` (nově `OB_Engine.cpp` s `-std=gnu++17 -w`
  a `obxpicosynth.cpp` s `-Werror`): **aarch64 OK**.
- `tests/pico/check_newlib_syms.sh OB_Engine obxpicosynth`: `abs`, `fabsf`, `floorf`,
  `logf`, `rand`, `snprintf`, `sqrt`, `strcmp`, `tanhf` v newlib; „MISSING“ jen
  `memset` (Circle) a `_Unwind_Resume` – v pořádku.
- `tests/infoscreen/build_infoscreen_test.sh` (`controllermap_test`): **OK**, profil
  „Pico OB-X“ (Cutoff, Resonance, Filter env, Filter decay, Attack, Release, Detune,
  LFO rate), Translate K1 → 74, K3 → 115, K8 → 92, F1 → 102, F9 → 7.
- Kolize jmen: OB-Xd má `juce::Random` / `juce::jmax` (`include/obxdcompat/obxd_juce.h`)
  stejných jmen jako shim PicoFaceOB → celý PicoFaceOB v `namespace picofaceob`.

## 2026-12-23 13-30-00 pico_refacecp_test – reface CP v enginu Pico, typy, efekty, úrovně, WAV, zátěž
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: PICO, REFACECP, PRESETY, EFEKTY, ZÁTĚŽ

`tests/pico/pico_refacecp_test.cpp`, spouští ho `tests/pico/build_pico_test.sh` po
`pico_juno_test` dvakrát: bez sad (jen Rd I) a s připojenou složkou sad `/sets`
(výstup `make_refacecp_sets.py`); WAV jen s připojenou složkou `/out` (do `/out/refacecp`):

```powershell
docker run --rm -v "<repozitář>:/src:ro" -v mt32pi-work:/work -v "<repozitář>\out\refacecp_sd\refacecp:/sets:ro" -v "<repozitář>\out\pico_wav:/out" mt32pi-build sh /src/tests/pico/build_pico_test.sh
```

Výsledek 2026-12-23: **ALL OK** v obou bězích.
- V Pico (falešný nástroj + skutečný `CRefaceCPSynth`): přepnutí, varianta „reface CP“,
  16 presetů (0–5 = typy Rd I … CP), profil knobů = index, nota přes Pico, na haldě
  **352 kB** bez sad / **3,39 MB** se sadami, po návratu i po zrušení enginu halda
  přesně na výchozí hodnotě, preset obnoven.
- Bez sad: log „0 of 5 sample sets found“, presety a CC 80 typů 1–5 hrají Rd I.
  Se sadami: 5/5 sad, každý typ hraje svou sadu (CC 80 v 6 zónách).
- Ladění A4 (velocity 64, autokorelace): Rd I 439,14 Hz (−3,4 c, náhodné rozladění
  mda), Rd II −5,6 c, Wr −9,6 c, Piano −8,3 c, CP −10,1 c; **Clv** periodický až na
  219,19 Hz (−6,4 c) – vzorky mají složku o oktávu níž (data, viz `check_refacecp_data.py`).
- 70 not → **64 hlasů** (`refacecp_voices`), po note off žádný hlas a ticho; velocity
  30 / 120: RMS 0,012 / 0,082; sustain drží notu 1 s, po uvolnění pedálu dozní.
- Efekty (Rd I): rozdíl L−R suchý 0,000 / chorus 0,888 / tremolo pan 1,273; RMS po
  note off suchý 0,00001, dozvuk 0,098, digitální delay 0,033, analogový 0,031;
  drive 127: činitel výkyvu 2,36 → 1,60 (RMS 0,07 → 0,43); CC 74 treble 0 → 127
  energie VF 0,0029 → 0,0046; CC 11 = 32 sníží RMS 0,062 → 0,016, CC 121 vrátí.
- Akord C-E-G-C 2 s všech 16 presetů: bez NaN, se sadami špičky 0,165 (Clv Phaser)
  – medián 0,349 – 0,931 (Wr Drive), jen Rd I 0,216–0,925; bez clippingu, gain 1,0.
- WAV se sadami (`out\pico_wav\refacecp\cp_00_Rd_I.wav` … `cp_15_Clv_Phaser.wav`):
  fráze 7 not s pedálem, velocity 60–114, doznění 3 s.
- Zátěž (s CPU na 1 s zvuku, 48 kHz, Space Rd: chorus, delay, dozvuk): ticho 0,0045,
  1 hlas 0,005, **64 hlasů 0,033** (32 hlasů 0,015) → odhad Pi 3 (×10) **~35 % jádra**.
- První běhy: test drive měřil podíl VF (diference / RMS), který se saturací sinusu
  nemění → nahrazen činitelem výkyvu; detektor výšky 300–600 Hz našel u clavinetu
  316 Hz → rozsah ±1,5 půltónu, kontrola autokorelace a periodicita o oktávu níž.
- Stejný běh: `pico_test`, `pico_vs_test`, `pico_jv_test` (bez ROM), `pico_juno_test` ALL OK.

## 2026-12-23 13-35-00 regrese aarch64, newlib a controllermap po přidání reface CP do Pico
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: PICO, REFACECP, AARCH64, CONTROLLERMAP

- `tests/pico/check_aarch64.sh` (nově `mdaEPiano.cpp` s `-std=gnu++17 -w` a
  `-idirafter` mda-lv2, `refacecpsynth.cpp` s `-Werror`): **aarch64 OK**.
- `tests/pico/check_newlib_syms.sh mdaEPiano refacecpsynth`: `exp2f`, `expf`, `fabsf`,
  `lrintf`, `powf`, `sinf`, `sqrtf`, `tanhf`, `snprintf`, `sprintf`, `strcat`, `strcpy`,
  `strncpy` … v newlib; „MISSING“ jen `memcpy` / `memset` (Circle), `_Unwind_Resume`,
  `f_open` / `f_read` / `f_close` (FatFs) a `mdaInstruments` (obal) – v pořádku.
- `tests/infoscreen/build_infoscreen_test.sh` (`controllermap_test`): **OK**, profil
  „Pico reface CP“ (Type, Drive, Trem/wah depth, Trem/wah rate, Chorus depth, Chorus
  speed, Delay depth, Reverb), Translate K1 → 80, K8 → 91, F1 → 17, F5 → 74, F9 → 7.
- Kolize jmen: `grep` přes `src`, `include` a `external` ve svazku – globální
  `class Reverb` má Aeolus (`aeolus/source/reverb.h`, neinline `Reverb::init(float)`),
  proto jsou efekty PicoFaceCP v `namespace picofacecp`.

## 2026-12-23 13-20-00 make_refacecp_sets.py – sady vzorků reface CP na SD kartu
- Stav: **NÁSTROJ** · Opakovat: ano · Prostředí: Win · Klíče: PICO, REFACECP, SD, VZORKY

`tests/pico/make_refacecp_sets.py <ZIP snapshotu PicoVintageSynthCollection> <složka refacecp>`
čte `instruments/PicoFaceCP/include/{Rd_II,Wr,Clv,Pno,CP}{Data,Keygroups}.h` přímo ze
ZIPu a zapíše `Rd_II.bin` … `CP.bin` (hlavička `RCPS`, keygroupy 5 × i32, vzorky i16,
32 kHz, beze změny). Volá ho `tools/install_banks.py` pro `out\sdcard` a `out\win`.
Výsledek 2026-12-23: Rd II 57 keygroup / 442 405 vzorků, Wr 33 / 323 042, Clv 36 /
345 842, Pno 42 / 143 125, CP 42 / 261 433 (sedí s hlavičkami), celkem 3 035 994 B.

## 2026-12-23 13-25-00 check_refacecp_data.py – data Rd I a sad reface CP
- Stav: **NÁSTROJ** · Opakovat: ano · Prostředí: Win · Klíče: PICO, REFACECP, VZORKY, MDA

`tests/pico/check_refacecp_data.py <mda-lv2 src> <PicoFaceCP include> [<složka sad>]`.
Výsledek 2026-12-23: předpečená data Rd I PicoFaceCP = `mdaEPianoData.h` z mda-lv2
(731 rozdílů) + crossfade smyček mda → 2 vzorky ±1 LSB – proto engine bere data
z mda-lv2 a crossfade dělá konstruktor. Sady: kořeny keygroup a výška surových vzorků
(Rd II, Wr, Piano, CP do ±7 c); clavinet má u A3, A4, D5, G5 silnou složku na
1,5 × f0 (základ o oktávu níž) – zapsáno v TODO k poslechu.

## 2026-12-23 12-30-00 regrese aarch64 Pico, pico_test a controllermap po přidání reface DX
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: PICO, REFACEDX, AARCH64, CONTROLLERMAP

- `tests/pico/check_aarch64.sh` (nově i `refacedxsynth.cpp`): **aarch64 OK**.
- `tests/infoscreen/build_infoscreen_test.sh` (worktree jako `/src`): **OK**, profil
  „Pico DX“ – knoby OP1–4 level, OP1–4 feedback; táhla Volume, Expression, Mod wheel,
  Algorithm, Porta time, OP1–4 freq. Nové kontroly `controllermap_test`: K1 → CC 85,
  K4 → CC 114, K5 → CC 12, K8 → CC 15, F4 → CC 80, F6 → CC 16, F9 → CC 19.
- `build_pico_test.sh`: `pico_test`, `pico_vs_test`, `pico_jv_test` (bez ROM) beze
  změny ALL OK.

```powershell
docker run --rm -v mt32pi-work:/work:ro -v "<repozitář>:/src:ro" mt32pi-build sh /src/tests/pico/check_aarch64.sh
docker run --rm -v mt32pi-work:/work -v "<repozitář>:/src:ro" -v "<repozitář>\out:/out" mt32pi-build sh /src/tests/infoscreen/build_infoscreen_test.sh
```

## 2026-12-23 12-25-00 pico_dx_test – reface DX v enginu Pico, přepínání a paměť
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: PICO, REFACEDX, PAMĚŤ, PRESETY

`tests/pico/pico_dx_test.cpp` (podle `pico_vs_test.cpp`), spouští ho
`tests/pico/build_pico_test.sh` jako čtvrtý test (potřebuje `-v mt32pi-work:/work`):

```powershell
docker run --rm -v "<repozitář>:/src:ro" -v mt32pi-work:/work mt32pi-build sh /src/tests/pico/build_pico_test.sh
```

Falešný nástroj + skutečný `CRefaceDXSynth` (obal, `CRefaceDXCore`, PicoFaceDX), SD
karta chybí. Výsledek 2026-12-23: **ALL OK** – varianta „reface DX Factory“, 32
presetů „1-1 DigiChord“ … , ticho před notou, nota C4 na DigiChord špička 0,137
(po obalu, `OutputGain` 0,7), profil knobů = index reface DX, **DX na haldě
259 760 B**, po návratu na falešný nástroj i po zrušení enginu halda přesně na
výchozí hodnotě, po návratu obnoven preset 5.

## 2026-12-23 12-20-00 check_aarch64 – překlad reface DX pro Pi (newlib)
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: REFACEDX, AARCH64, NEWLIB, PŘEKLAD

`tests/refacedx/check_aarch64.sh`: `presets.cpp` a `refacedxcore.cpp` s `-std=gnu++17
-fbuiltin -isystem …/picofacedx` (jako `Kernel.mk`), obal `refacedxsynth.cpp` C++14,
`-Wall -Wextra -Werror`:

```powershell
docker run --rm -v mt32pi-work:/work:ro -v "<repozitář>:/src:ro" mt32pi-build sh /src/tests/refacedx/check_aarch64.sh
```

Výsledek: **aarch64 OK**; text 104 kB (jádro 81 kB, tabulka hlasů 8,6 kB + 5 kB
dat, obal 14 kB). Bez `-fbuiltin` překlad selže: `constexpr` tabulky
`RDX_Constants.h` volají `powf`, který s `-ffreestanding` není vestavěný.
Nedefinované symboly z newlib: `expf`, `powf`, `sin`, `sqrt`, `memmove`, `memset`,
`snprintf`, `__cxa_guard_*` (statická instance `RDX_State`).

## 2026-12-23 12-15-00 refacedx_wav_test – reface DX: ladění, zpětná vazba, algoritmy, banky, zátěž
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: REFACEDX, PICOFACEDX, LADĚNÍ, ZÁTĚŽ, WAV

`tests/refacedx/refacedx_wav_test.cpp` + `build_refacedx_test.sh` (nativní g++,
jádro `-Werror`):

```powershell
docker run --rm -v "<repozitář>:/src:ro" -v "<repozitář>\out:/out" mt32pi-build sh /src/tests/refacedx/build_refacedx_test.sh
```

Výsledek 2026-12-23: **ALL OK (0 failures)**.
- Tovární banka 32 hlasů („1-1 DigiChord“ … „4-8 Chopper“), program change 5,
  PC 40 ignorován.
- Ladění (vlastní hlas OP1 sinus přes `.syx`, 44,1 → 48 kHz): A4 440,00 Hz, C4
  261,62 Hz, H2/H1 0,006 (čistý sinus), CC 16 = 8 → poměr 2 = 880,00 Hz, pitch
  bend +2 půltóny 493,88 Hz.
- Zpětná vazba (CC 12): jas sinus 0,029 / pila 0,143 / obdélník 0,154; pila H2/H1
  0,48, H3/H1 0,31; obdélník H2/H1 0,000, H3/H1 0,28 (jen liché); CC 12 = 64 vrátí
  sinus; bez NaN.
- Algoritmy 1–12 (CC 80, všechny 4 operátory): všechny zní, bez NaN, špička
  0,46–0,70; jas 0,62 (sériový řetězec 1) → 0,05 (12, čtyři nosiče).
- 32 továrních hlasů (akord 4 not, 1,5 s + 2,5 s doznění): bez NaN, všechny zní,
  všechny doznějí (RMS konce < 0,01), špička 0,20–1,39 (4-1 SolPhase) → `OutputGain`
  obalu 0,7.
- Banky `.syx`: 3 hlasy v jednom souboru, název „1-3 Three“, neúplný hlas
  odmítnut, neplatný soubor nechá banku, chybný kontrolní součet vyřadí hlas.
- **Zátěž (PC, 1 s výstupu):** 8 hlasů × 4 operátory bez efektů 0,033–0,041 s,
  naprázdno bez efektů 0,003–0,004 s (převzorkování), jeden efekt +0,001 s
  (distortion … reverb 0,0039–0,0053 s celkem); tovární hlasy s 8 notami průměr
  0,027–0,031 s, max 0,034–0,057 s (měření v Dockeru kolísá). Mono hlasy (WobbleBass,
  DynaLead, BeginSweep, MoDemLead, BeepBass, UniLead) hrají 1 hlas. Flush-to-zero
  zátěž nezměnil. Odhad Pi 3 (×10): ~35–40 % jádra při 8 hlasech.
- WAV `out\refacedx\`: `refacedx_presets.wav` (32 hlasů), `refacedx_feedback.wav`
  (sinus, pila, obdélník), `refacedx_algorithms.wav` (algoritmy 1–12).

## 2026-12-23 11-00-00 pico_juno_test – Juno-60 v enginu Pico, presety, hlasy, úrovně, WAV, zátěž
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: PICO, JUNO60, PRESETY, PAMĚŤ, ZÁTĚŽ

`tests/pico/pico_juno_test.cpp`, spouští ho `tests/pico/build_pico_test.sh` po
`pico_jv_test` (engine PicoFaceJ6 a obal s `-std=gnu++17`); WAV jen s připojenou
složkou `/out`:

```powershell
docker run --rm -v "<repozitář>:/src:ro" -v mt32pi-work:/work -v "D:\Sources\CPP\ACRSynth\out\juno60:/out" mt32pi-build sh /src/tests/pico/build_pico_test.sh
```

Výsledek 2026-12-23: **ALL OK**.
- V Pico (tabulka falešný nástroj + skutečný `CJuno60Synth`): přepnutí na Juno-60,
  bez podvariant (varianta „Juno-60“), 56 presetů „11 Strings 1“ … „78 Synth Drum“,
  profil knobů = index v tabulce, nota přes Pico, Juno-60 na haldě **8 524 B**,
  po návratu na falešný nástroj i po zrušení enginu halda přesně na výchozí
  hodnotě, preset obnoven.
- Nástroj přímo (48 kHz): A4 = **440,00 Hz** (Organ 2, jen pila 8'), 8 držených
  not → **6 hlasů**, po note off žádný hlas a ticho, CC 74 10 → 110 energie VF
  0,00001 → 0,00146 (bez obálky VCF), CC 11 = 32 sníží špičku 0,083 → 0,025,
  CC 93 chorus: rozdíl L−R 0,000 (vypnuto) / 1,023 (II).
- Akord C-E-G-C 3,5 s všech 56 patchů: bez NaN, špičky min 0,044 (Space Sound 2,
  VCA 0,2 a attack 3 s), medián 0,251, max 0,701 – bez clippingu, gain 1,0 stačí.
- WAV (`out\juno60\`): `juno_11_strings1`, `juno_17_brass`, `juno_31_bass1`,
  `juno_58_pwm_chorus`, `juno_78_synth_drum` (arpeggio akordu C3–C5, doznění).
- Zátěž (s CPU na 1 s zvuku, 48 kHz, chorus I+II): ticho 0,003, 1 hlas 0,006,
  **6 hlasů 0,016–0,023** (dva běhy) → asi 0,003 na hlas; odhad Pi 3 (×10)
  **~20 % jádra** při 6 hlasech.
- První běh: chyby testu, ne enginu – „CC 74“ u Brass (filtr otevírá obálka, a poměr
  VF/úroveň u zavřeného filtru ovládne šum výstupu Juna) a „Space Sound 2 tichý“
  (akord jen 1 s, attack 3 s); opraveno (obálka VCF 0, absolutní energie VF, akord 3,5 s).
- Stejný běh: `pico_test`, `pico_vs_test`, `pico_jv_test` (bez ROM) ALL OK.

## 2026-12-23 11-10-00 regrese aarch64, newlib a controllermap po přidání Juno-60 do Pico
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: PICO, JUNO60, AARCH64, CONTROLLERMAP

- `tests/pico/check_aarch64.sh` (nově engine `juno*.cpp` s `-std=gnu++17 -w`
  a `juno60synth.cpp` s `-Werror`): **aarch64 OK**. PicoFaceJ6 potřebuje C++17
  (inline statické proměnné v `juno_filter.h`), proto gnu++17 v `Kernel.mk`
  i `win/Makefile` jako u Prophet VS.
- NÁSTROJ `tests/pico/check_newlib_syms.sh` (nedefinované symboly proti newlib):
  `cosf`, `exp2f`, `expf`, `fabsf`, `powf`, `sinf`, `tanf`, `tanhf`, `snprintf`,
  `strncpy` jsou v `libm.a` / `libc.a`; „MISSING“ jen tabulky enginu
  (`junoPrograms`, `kJunoParams`, ve vlastních objektech), `memset`
  a `_Unwind_Resume` – patch pro newlib není potřeba.
- `tests/infoscreen/build_infoscreen_test.sh` (`controllermap_test`): **OK**,
  profil „Pico Juno-60“ (Cutoff, Resonance, VCF env, Attack, Decay, Sustain,
  Release, Chorus), Translate K1 → 74, K3 → 31, K8 → 93, F1 → 3, F8 → 30, F9 → 7.

## 2026-12-22 20-15-00 pico_jv_test – JV-880 v enginu Pico, chybějící ROM, přepínání a paměť
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: PICO, JV880, PAMĚŤ, PRESETY, ROM

`tests/pico/pico_jv_test.cpp`, spouští ho `tests/pico/build_pico_test.sh` po
`pico_vs_test`; ROM uživatele jen ke čtení z archivu (bez `/roms` proběhne jen
část bez ROM):

```powershell
docker run --rm -v "<repozitář>:/src:ro" -v mt32pi-work:/work -v "D:\Sources\CPP\ACRSynth\archive\roms\jv880:/roms:ro" mt32pi-build sh /src/tests/pico/build_pico_test.sh
```

Tabulka: falešný nástroj + skutečný `CJVPicoSynth` (obal, `CJVPicoCore`,
PicoFaceJV); `f_open` mapuje `SD:jv880/` na složku z příkazové řádky,
počítadlo živých bajtů přes `operator new/delete`.
Výsledek 2026-12-22: **ALL OK** (s ROM i bez).
- Bez ROM: `[pico] instrument = jv880` spadne na falešný nástroj („JV-880 not
  available (Missing JV-880 ROMs)“), výběr JV-880 selže, varianta „JV-880 N/A“,
  po návratu halda přesně jako předtím.
- S ROM: varianty „JV-880 Preset A / Preset B / Internal“, 3 × 64 patchů
  („A11 A.Piano 1“ … „I88 REVERSE MAD“), ticho před notou, nota C4 na A11 špička
  0,069 (po −6 dB obalu), profil knobů = index JV-880 v tabulce, JV-880 na haldě
  4 631 968 B, po návratu na falešný nástroj i po zrušení enginu halda přesně na
  výchozí hodnotě, po návratu obnovena banka B a preset 10.
- Stejný běh: `pico_test` ALL OK, `pico_vs_test` ALL OK (beze změny).

## 2026-12-22 20-20-00 regrese aarch64 a controllermap po přidání JV-880 do Pico
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: PICO, JV880, AARCH64, CONTROLLERMAP

- `tests/pico/check_aarch64.sh` (nově i `jvpicosynth.cpp`, `jvpicocore.cpp`
  s `-Werror` a engine `jv_engine.cpp` s `-w`): **aarch64 OK**. Nedefinované
  matematické symboly enginu a jádra (`cosf`, `exp2f`, `powf`, `sinf`, `floorf`,
  `fmaxf`, `fminf`, `sqrt`, `sin`, `fabs`) jsou v newlib `libm.a` / `libc.a`
  z circle-stdlib (ověřeno `nm`); PicoFaceJV na rozdíl od PicoFaceVS žádný
  patch pro newlib nepotřebuje.
- `tests/infoscreen/build_infoscreen_test.sh` (`controllermap_test`): **OK**,
  profil „Pico JV-880“ (Cutoff, Resonance, Attack, Decay, Release, Reverb,
  Chorus, Porta time), Translate K1 → CC 74, K4 → 75, K6 → 91, K8 → 5,
  F2 → 11, F3 → 1, F4 volné.

## 2026-12-22 10-00-00 pico_vs_test – Prophet VS v enginu Pico, přepínání a paměť
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: PICO, PROPHETVS, PAMĚŤ, PRESETY

`tests/pico/pico_vs_test.cpp`, spouští ho `tests/pico/build_pico_test.sh` po
`pico_test` (potřebuje svazek `mt32pi-work` kvůli hlavičkám munt / inih z `config.h`):

```powershell
docker run --rm -v "<repozitář>:/src:ro" -v mt32pi-work:/work mt32pi-build sh /src/tests/pico/build_pico_test.sh
```

Tabulka: falešný nástroj + skutečný `CProphetVSSynth` (obal, `CProphetVSCore`,
PicoFaceVS); `CConfig` s výchozími hodnotami, FatFs bez SD karty (jen vlastní
banka), počítadlo živých bajtů přes vlastní `operator new/delete`.
Výsledek 2026-12-22: **ALL OK** – varianta „Prophet VS ACRSynth“, 16 presetů
(„00 VS BRASS“, „01 VECTPAD“…), ticho před notou, nota C4 špička 0,086, profil
knobů = 3, VS na haldě 32 560 B (+ statická data enginu), po návratu na falešný
nástroj i po zrušení enginu halda přesně na výchozí hodnotě, preset 5 obnoven
po návratu na VS. `pico_test` (falešné nástroje, nově jen první tři v tabulce)
dál ALL OK.

## 2026-12-22 10-10-00 regrese Prophet VS, aarch64 a controllermap po přidání VS do Pico
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: PICO, PROPHETVS, AARCH64, CONTROLLERMAP

- `tests/prophetvs/build_prophetvs_test.sh`: ALL OK (nejhorší program 3,17 % reálného času na PC).
- `tests/prophetvs/check_aarch64.sh`: OK (jádro a engine, C++17).
- `tests/pico/check_aarch64.sh`: OK, nově i `prophetvssynth.cpp` (C++14, `-Werror`).
- `tests/infoscreen/build_infoscreen_test.sh`: OK, profil „Pico VS“ (Vector X/Y,
  Cutoff…, F1 Volume, F2 Mod wheel, F5 Glide, F6 volné).

## 2026-12-21 14-00-00 pico_test – přepínání nástrojů, paměť, chybějící ROM, presety
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: PICO, D50, M1, SOLINA, PANEL
- Soubor: `tests/pico/pico_test.cpp`, `tests/pico/build_pico_test.sh`

`CPicoSynth` s tabulkou **falešných nástrojů** (1 MB RAM každý, počítadlo
živých instancí, ROM jako přepínač): start s `d50` bez ROM → Solina, nejvýš
jeden nástroj v paměti v celém testu, varianty 6 = D-50 + M1 + 4 režimy Soliny,
názvy („Solina String Machine“, „Solina Phaser“ bez zdvojení), výběr D-50 bez
ROM uvolní Solinu → „D-50 N/A“, preset „PCM ROMs -> d50/“, ticho, MIDI bez
pádu; M1 rozvinutá na 2 banky, návrat k Solině / M1 obnoví variantu a preset,
D-50 s ROM jako výchozí, neznámý klíč → Solina, M1 bez ROM → N/A a nový pokus
po doplnění dat, destruktor uvolní nástroj, profil knobů = nástroj.
Výsledek 2026-12-21: ALL OK (0 chyb).

```powershell
docker run --rm -v "<repozitář>:/src:ro" mt32pi-build sh /src/tests/pico/build_pico_test.sh
```

## 2026-12-21 14-10-00 check_aarch64.sh – překlad Pico a společných souborů pro Pi
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: PICO, AARCH64, KERNEL, CONFIG
- Soubor: `tests/pico/check_aarch64.sh`

`picosynth`, `picoinstruments`, `d50synth`, `m1synth`, `solinasynth`,
`controllermap`, `panel`, `config` (static_assert `ENUM_SYSTEMDEFAULTSYNTH`
= `TSynth`) s `-Werror` a `mt32pi.cpp` přepínači kernelu (aarch64-none-elf,
C++14, newlib), jen překlad do `/tmp`. Nedefinované symboly `picosynth.o` jen
knihovní (`snprintf`, `strcasecmp`, …) a z mt32-pi. Výsledek 2026-12-21: OK.
Pi build se v podsession nespouští.

```powershell
docker run --rm -v mt32pi-work:/work:ro -v "<repozitář>:/src:ro" mt32pi-build sh /src/tests/pico/check_aarch64.sh
```

## 2026-12-21 14-15-00 controllermap_test – profily nástrojů Pico
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: PICO, CC, CONTROLLERMAP, INFOSCREEN
- Soubor: `tests/infoscreen/controllermap_test.cpp`

Static_assert profilů podle `TSynth` (56 = `LastSynth` MIDIverb + 1) a podle
`PicoInstrumentCount` (3). Profily D-50 / M1 / Solina převedené beze změny
na `Translate(TSynth::Pico, zpráva, TPicoInstrument)`, profil enginu Pico pro
nástroj bez řádku (F2 → CC 11), neznámý profil → profil enginu; tabulka pro
README vypisuje řádky „Pico D-50 / M1 / Solina“. Spolu s `infoscreen_test`:
OK (2026-12-21).

```powershell
docker run --rm -v mt32pi-work:/work -v "<worktree>:/src:ro" -v "<worktree>\out:/out" mt32pi-build sh /src/tests/infoscreen/build_infoscreen_test.sh
```

## 2026-12-21 14-20-00 regrese jader D-50, M1 a Solina po sloučení
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: PICO, D50, M1, SOLINA
- Spuštění: `tests\d50\run_d50_test.ps1`, `tests\m1\run_m1_test.ps1`, `tests/solina/build_solina_test.sh`

Jádra nástrojů se sloučením nezměnila; host testy bez ROM po sloučení znovu:
D-50 PASSED, M1 ALL OK (syntetický obraz), Solina ALL OK (zátěž PC 3,1 %
10 kláves / 5,2 % 49 kláves). Výsledek 2026-12-21: OK.

## D-50 (dříve TESTS_D50.md)

PCM ROM D-50 a tovární patche nejsou v gitu ani v `out\sdcard\`. Skutečná ROM
zatím není ani v `archive\roms\d50\` – testy proto ověřují dekodér falešnou
ROM (kódovanou inverzně) a banky syntetickými bulk dumpy sestavenými v testu.
Složka ROM se mountuje **jen pro čtení**.

## 2026-12-20 16-30-00 d50_wav_test – jádro D-50, banky SysEx a dekodér ROM
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: D50, PICOFACED5, SYSEX, ROM, ZÁTĚŽ

Překládá `src/synth/d50/d50core.cpp` (`-Wall -Wextra -Werror -std=gnu++17`,
hlavičky PicoFaceD5 jako `-isystem`) a `tests/d50/d50_wav_test.cpp` nativním
g++ v kontejneru `mt32pi-build`. Výstup do `out/d50/` (`d50_norom.wav`, se
skutečnou ROM i `d50_demo.wav`). Návratový kód 0 = OK, 1 = chyba.

```powershell
powershell -ExecutionPolicy Bypass -File tests\d50\run_d50_test.ps1
powershell -ExecutionPolicy Bypass -File tests\d50\run_d50_test.ps1 D:\Sources\CPP\ACRSynth\archive\roms\d50
```

Části testu:
1. **Bez ROM (presety):** 8 presetů, Soft Pad A4 / A3, pitch bend o 2
   půltóny, 16 hlasů a krádež 17. noty, uvolnění hlasů po note off, zátěž
   16 hlasů, bez NaN, knob cutoff (CC 74) zavře TVF, špičky všech presetů,
   ukázka `d50_norom.wav`.
2. **Banka SysEx** (sestavená v testu, 64 patchů „TEST nn“, DT1 s kontrolním
   součtem): načtení, název patche, odmítnutí chybného součtu, cizího souboru
   a struktury mimo rozsah; 2 banky nahradí presety; bank select + program
   change; DT1 do dočasné oblasti přejmenuje hraný patch; DT1 do paměti
   patchů uloží patch do banky (RAM).
3. **Dekodér ROM** (falešná ROM kódovaná inverzní permutací bitů a log2):
   neplatná ROM se nepozná jako D-50, zdvojený výpis se složí na 256 kB,
   dekódování = původní vzorky (čip A pak B), Fantasia s PCM zní.
4. **Skutečná ROM** (jen když je složka `/roms`): poznání podle CRC32, banky
   `.syx` ze složky, ukázka `d50_demo.wav`.

| Část | Výsledek 2026-12-20 |
|---|---|
| 1 presety | OK – A4 440,17 Hz, A3 220,06 Hz, bend 246,97 Hz; 16/16 hlasů, špička 16 hlasů 0,957 / 0,961; cutoff 64 → 0: HF 0,0106 → 0,0000 |
| 1 špičky presetů | Fantasia 0,496, Glass Voices 0,714, Soft Pad 0,802, Bell Ring 0,577, **Steel Pluck 0 (P*S) a Breath Choir 0 (P+P) – bez ROM mlčí**, Digital Bass 0,632, Sweep Lead 0,497 |
| 1 zátěž | 16 hlasů 13,7–14,7 % reálného času na PC (Docker, souběžně jiné buildy) |
| 2 banky | OK – vše podle očekávání |
| 3 dekodér | OK – max. chyba 0,00011, Fantasia s falešnou PCM špička 0,142 |
| 4 skutečná ROM | **neověřeno** – ROM není k dispozici |

Poučení: presety PicoFaceD5 s parciály PCM bez ROM mlčí (struktury P*S, P+P),
proto engine bez ROM nestartuje (init error), i když by syntetické presety
hrály.

## 2026-12-20 16-35-00 make_pcm_table – tabulka vzorků PCM z JSON
- Stav: **NÁSTROJ** · Opakovat: ano · Prostředí: Win · Klíče: D50, PICOFACED5, PCM, ROM

`tests/d50/make_pcm_table.py` převede `src/synth/d50/picofaced5/d5_sample_table.json`
(začátky, délky, smyčky a ladění 100 vzorků, změřené autorem PicoFaceD5 ze
zvuku – bez dat ROM) na hlavičku `d5_pcm_table.h` (namespace `d5`,
`PcmSample`, `kPcmCount` 100, `kPcmWords` 262144). Použito pro vygenerování
hlavičky v gitu; spustit znovu jen při aktualizaci PicoFaceD5.

```powershell
C:\ProgramData\anaconda3\python.exe -I tests\d50\make_pcm_table.py
```

## 2026-12-20 16-40-00 d50_bench – zátěž jádra D-50 na PC
- Stav: **MĚŘENÍ** · Opakovat: ano · Prostředí: Docker · Klíče: D50, PICOFACED5, ZÁTĚŽ

`tests/d50/d50_bench.cpp` (`tests/d50/build_d50_bench.sh`): presety Soft Pad,
Fantasia, Bell Ring, Sweep Lead bez ROM, efekty vypnuté / zapnuté, 1 a 16
hlasů, 10 s výstupu 48 kHz; druhý běh s FTZ/DAZ.

```powershell
docker run --rm -v "D:\Sources\CPP\ACRSynth:/src:ro" mt32pi-build sh /src/tests/d50/build_d50_bench.sh
```

| Měření | Výsledek 2026-12-20 (PC, Docker) |
|---|---|
| 1 hlas | ~2,4 % reálného času (z velké části efekty: reverb a chorus) |
| 16 hlasů | 10–16 % podle presetu |
| FTZ/DAZ | rozdíl malý (denormály nejsou problém) |
| 2. běh (Docker vytížený ~10 souběžnými buildy jiných session) | 1 hlas 3,5–9 %, 16 hlasů 20–39 % – hodnoty rozházené (bez efektů občas víc než s nimi), jen orientačně; měřit na klidném PC |

Odhad Pi 3: poměr PC : Pi 3 z dřívějších měření (7–10×) dává pro 16 hlasů
100–140 % jádra, porovnání s RP2350 autora (12 hlasů na 150 MHz Cortex-M33)
naopak rezervu – **nejisté, rozhodne log „Render load“ na desce**. Proto
governor (ukončení doznívajících hlasů při zátěži nad 86 / 92 %) a
`[pico] d50_voices`.

## 2026-12-20 16-45-00 check_aarch64 – překlad D-50 pro kernel Pi
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: D50, AARCH64, KERNEL, CONTROLLERMAP

`tests/d50/check_aarch64.sh`: `aarch64-none-elf-g++` s přepínači kernelu
(newlib z circle-stdlib, `-Wall -Wextra -Werror`), `d50core.cpp` s
`-std=gnu++17 -isystem src/synth/d50/picofaced5` jako v `Kernel.mk`, dále
`d50synth.cpp`, `controllermap.cpp`, `config.cpp` (static_assert pořadí
`TSynth`) a `panel.cpp`. Objekty jen do `/tmp` kontejneru – nesahá na
sdílený build Pi.

```powershell
docker run --rm -v mt32pi-work:/work:ro -v "D:\Sources\CPP\ACRSynth:/src:ro" mt32pi-build sh /src/tests/d50/check_aarch64.sh
```

Výsledek 2026-12-20: OK – `d50core.o` 83,8 kB kódu + 1,4 kB bss, `d50synth.o`
13,5 kB.

## 2026-12-20 16-50-00 controllermap_test – profil D-50
- Stav: **ZASTARALÉ** · Opakovat: ano · Prostředí: Docker · Klíče: D50, CC, CONTROLLERMAP, INFOSCREEN
- Nahrazeno 2026-12-21 záznamem „controllermap_test – profily nástrojů Pico“ (profil přes `TSynth::Pico` a nástroj).

`tests/infoscreen/controllermap_test.cpp`: profil 51 D-50 – K1 → CC 74
(cutoff), K3 → CC 8 (balance), F3 → CC 1 (modulace); static_assert počtu
profilů podle `TSynth` (52, včetně zástupců 47–50) prošel. Příkaz v hlavičce
`tests/infoscreen/build_infoscreen_test.sh` (v podsession bez svazku
`mt32pi-work`, binárky jen v kontejneru).

## M1 (dříve TESTS_M1.md)

ROM M1 nejsou v gitu ani v `out\sdcard\`. Test bez ROM používá syntetický
obraz `m1rom.bin`, který zapíše `tools\m1_extract\m1_make_sd.py --synthetic`
(sinus 440 Hz, šumový bicí zvuk, tabulky ze vzorců, efektové tabulky =
značky). S ROM v `archive\roms\m1\` test navíc převede ROM do
`out\m1\rom\m1rom.bin` a projde všechny presety.

## 2026-12-20 13-05-00 m1_wav_test – načítání m1rom.bin, engine a jádro M1
- Stav: **ČÁSTEČNĚ** · Opakovat: ano · Prostředí: Docker · Klíče: M1, KORG, ROM, ZÁTĚŽ

Překládá engine PicoFaceM1 (`m1_engine.cpp`, `m1_fx.cpp`, C++14, `-w`),
`m1rom.cpp` a `m1core.cpp` (`-Wall -Wextra -Werror`) a
`tests/m1/m1_wav_test.cpp` nativním g++ v kontejneru `mt32pi-build`. Výstup do
`out/m1/` (`m1_sine_a4.wav`, `m1_slowfilter.wav`, s ROM `m1_demo.wav`).
Návratový kód 0 = OK, 1 = chyba. Stav ČÁSTEČNĚ: část 3 (ROM) zatím neběžela.

```powershell
powershell -ExecutionPolicy Bypass -File tests\m1\run_m1_test.ps1
powershell -ExecutionPolicy Bypass -File tests\m1\run_m1_test.ps1 D:\cesta\k\ROM\M1
```

Části testu:
1. **Načítání:** nesmysl, zkrácený soubor a soubor s bajtem navíc odmítnuty;
   syntetický obraz načten (100 multisamplů, 1 bicí zvuk); **rozložení
   efektových tabulek**: počet hodnot (zapsané = přečtené = součet z `m1_fx.h`
   = 7 832) a 27 polí na hranicích struktur (reverby, zpoždění, LFO, ER,
   rotary, symphonic, combo reverby, combo ER, EQ) má hodnotu svého pořadí.
2. **Zvuk (syntetický obraz, 48 kHz):** A4 = vzorek 440 Hz + 3/128 půltónu
   firmwaru (440,60 Hz) ±1 cent, A5 ±1 cent; program hraje na sběrnice A/B
   5:5 (L = P); pitch bend při JS bend 0 nemění výšku; uvolnění hlasů po
   release; 16 hlasů, 17. nota krade; zátěž 16 hlasů za 10 s; limit hlasů 8;
   Double = 2 hlasy na notu; Drums (kit 0: klávesa 36 hraje, 37 ne, one-shot
   uvolní hlas); CC 0 = 1 + program change = kombinace, dělení klaviatury
   (C3 1 hlas, C5 + 2 hlasy Double); SysEx dump programu 40h (7bitové balení,
   bajt s bitem 7) → „P** SysExProg“ hraje; banka ALL PROGRAM 4Ch (16 350 B,
   stejná velikost jako banky z presetpatch.com) přejmenuje program 5,
   kombinace zůstanou tovární, zkrácená banka odmítnuta a paměť beze změny,
   Factory obnoví paměť; pomalý náběh (attack 40) začíná potichu; knob CC 74
   (0 / 64 / 127) mění jas, program change knob vrátí.
3. **S ROM** (`m1rom.bin` z ROM uživatele): 100 programů (C4) a 100 kombinací
   (akord), každý 1,2 s + 0,6 s doznění: ticho, NaN, špička > 4; zátěž 16 not
   programu P00 s efekty za 10 s; `m1_demo.wav` (každý 10. preset).

| Část | Výsledek 2026-12-20 |
|---|---|
| 1 načítání | OK – 7 832 hodnot efektových tabulek, všechna pole na svých pozicích; RAM obrazu 4 224 kB |
| 2 zvuk | OK – A4 440,54 Hz (−0,23 centu), A5 881,20 Hz, 1 hlas špička 0,325; 16 hlasů špička ≤ 16 × 1 hlas; banka 16 350 B; knob CC 74: RMS 0,028 / 0,213 / 0,230 |
| 2 zátěž | 16 hlasů bez efektů (sinus, převzorkování 48 kHz) 4,4–5,1 % reálného času na PC (PC vytížený souběžnými buildy) |
| 3 ROM | neběželo – ROM nejsou k dispozici |

Poučení: první pokus se syntetickými tabulkami obálek měl dozvuk ~23 s
(rychlost pádu podle `i²`) – testy uvolnění hlasů pak selhávaly kvůli obrazu,
ne enginu. Po `AllSoundOff` zůstane v bufferech převzorkování ~3 ms starého
zvuku (≤ 64 + 48 vzorků 31,25 kHz) – měření začátku tónu až po krátkém renderu.

## 2026-12-20 13-10-00 m1_make_sd.py – převod ROM M1 na m1rom.bin
- Stav: **NÁSTROJ** · Opakovat: ano · Prostředí: Win · Klíče: M1, KORG, ROM, KONVERTOR

`tools/m1_extract/m1_make_sd.py <složka ROM> <výstup>` zapíše `m1rom.bin` pro
SD kartu (původní konvertor PicoFaceM1 `m1_rom.py` / `m1_fx_tables.py` /
`m1_make_blob.py` beze změn, jen binární zápis místo hlavičky C++).
`--synthetic <výstup>` zapíše testovací obraz bez ROM a `m1rom_markers.txt`
(počet hodnot efektových tabulek) pro `m1_wav_test`. Python 3 bez dalších
modulů: `C:\ProgramData\anaconda3\python.exe -I tools\m1_extract\m1_make_sd.py …`.
Použito k testu rozložení souboru a zvuku bez ROM (výše).

## 2026-12-20 13-15-00 check_aarch64.sh – překlad M1 pro kernel Pi
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: M1, AARCH64, KERNEL, NEWLIB

`tests/m1/check_aarch64.sh`: engine PicoFaceM1 (`-w`), `m1rom`, `m1core`,
`m1synth`, `controllermap`, `panel`, `config` (static_assert pořadí
`ENUM_SYSTEMDEFAULTSYNTH` = `TSynth`) přepínači kernelu (aarch64-none-elf,
C++14, newlib, `-Werror`), jen kontrola překladu do `/tmp`; vypíše
nedefinované symboly – `exp2f`, `lrintf`, `floorf`, `roundf` v `libm.a`
circle-stdlib jsou (ověřeno `nm`). Pi build se v podsession nespouští.

```powershell
docker run --rm -v mt32pi-work:/work:ro -v "<repozitář>:/src:ro" mt32pi-build sh /src/tests/m1/check_aarch64.sh
```

## 2026-12-20 13-20-00 controllermap_test – profil M1
- Stav: **ZASTARALÉ** · Opakovat: ano · Prostředí: Docker · Klíče: M1, CC, CONTROLLERMAP, INFOSCREEN
- Nahrazeno 2026-12-21 záznamem „controllermap_test – profily nástrojů Pico“ (profil přes `TSynth::Pico` a nástroj).

`tests/infoscreen/controllermap_test.cpp`: profil M1 – K1 → CC 74 (cutoff),
K7 → CC 65 (rotary), F1 → CC 7; static_assert počtu profilů podle `TSynth`
(ve větvi 48, po sloučení 57) prošel. Spuštěno jen překladem do `/tmp`
(`build_infoscreen_test.sh` píše do sdíleného `/work`).

## 2026-12-20 13-50-00 Windows build – engine M1
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: M1, WINDOWS, BUILD, MINGW

`win/build_win.sh` v kontejneru `mt32pi-win` s vlastními složkami worktree
(`WIN_WORK=/work/win-m1`, `WIN_OUT=/out/win-m1`, `/src` = worktree): soubory M1
bez chyb, `out\win-m1\ACRSynth.exe` (14,2 MB) + `m1\README.txt`, archiv
`out\builds\ACRSynth 2026-12-20 13-50.exe` (ve worktree). Exe nespuštěno (GUI
jen na pokyn uživatele; bez `m1rom.bin` ukáže „Missing m1rom.bin“).

## Solina (dříve TESTS_SOLINA.md)

Engine je bez ROM, všechny testy běží bez dalších souborů. Výstupy do
`out\solina\` (gitignorováno).

## 2026-12-20 15-00-00 solina_wav_test – ladění, polyfonie, obálka, ensemble, zátěž
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: SOLINA, ENSEMBLE, LADĚNÍ, ZÁTĚŽ

Překládá DSP PicoFaceSM (`src/synth/solina/picofacesm/solina/*.cpp`,
`-Wall -Wextra`) a `solinacore.cpp` (`-Werror`) s
`-DSOLINA_HOST_BUILD -DSAMPLES_PER_BUFFER=64` a `tests/solina/solina_wav_test.cpp`
nativním g++ v kontejneru `mt32pi-build`, 48 kHz. Návratový kód 0 = OK.

```powershell
docker run --rm -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\out:/out" mt32pi-build sh /src/tests/solina/build_solina_test.sh
```

Části testu:
1. **Ladění:** A4 na Viola 8′ (varianta Mono 1974, ensemble vypnutý CC 93 = 0)
   autokorelací přes 20 period ±0,05 Hz; pitch bend nahoru = B4; Violin 4′ zní
   o oktávu výš (880 Hz ±0,1).
2. **Polyfonie:** všech 49 kláves C2–C6 (Full Strings) v každé variantě: 49
   znějících kláves, žádný NaN, špička ≤ 1.
3. **Crescendo / sustain:** CC 73 = 0 / 127 → náběh na 90 % < 50 ms / > 0,5 s;
   CC 72 = 0 / 100 → doznění na −40 dB < 150 ms / > 0,8 s; klávesy se po
   doznění uvolní.
4. **Ensemble:** směrodatná odchylka energie pásma 1–4 kHz v rámcích 50 ms
   (pohyb spektra v čase) se zapnutým ensemble o > 1 dB vyšší než bez něj;
   korelace L/R: Mono 1974 > 0,999, ostatní varianty < 0,9.
5. **Presety:** akord C3–C5 (6 not) v každém z 10 presetů: slyšitelný
   (> −40 dBFS), konečný, bez clippingu; nejhorší případ (všechny knoby a táhla
   na 127, 49 kláves) ≤ 1; program change 5 = Brass; AllSoundOff ztiší.
6. **Ukázka** `solina_demo_strings.wav` (4 akordy Full Strings), dál
   `solina_49keys.wav`, `solina_ensemble_note.wav`, `solina_variant0–3.wav`.
7. **Zátěž:** 20 s renderu po 256 rámcích, varianta s phaserem, všech 6
   registrů, 10 a 49 kláves.

| Část | Výsledek 2026-12-20 |
|---|---|
| 1 ladění | OK – A4 439,997 Hz, bend 493,872 Hz, Violin 4′ 879,989 Hz |
| 2 polyfonie | OK – 49 kláves; RMS −8,0 / −6,5 / −10,7 / −10,0 dBFS (Solina, String Machine, Phaser, Mono), špička ≤ 1,000 (soft limiter) |
| 3 obálka | OK – náběh 0,00 / 0,84 s, doznění 0,05 / 2,99 s |
| 4 ensemble | OK – pohyb 0,17 dB (vypnuto) / 1,23 dB (zapnuto); korelace L/R 0,04 / −0,22 / −0,02 / 1,00 |
| 5 presety | OK – akord RMS −23,1 (Violin) až −16,3 dBFS (Strings+Brass), špička 0,16–0,59; vše na max 0,9998 |
| 7 zátěž | 10 kláves 47× reálný čas (2,1 % jádra PC), 49 kláves 21× (4,7 %) → odhad Pi 3 (Cortex-A53 1,2 GHz ~10× pomalejší) 20–50 % jádra |

Poučení: první odhad výšky (parabolická interpolace přes jednu periodu) dával
u 880 Hz chybu 0,2 Hz – měření, ne engine; zpřesnění přes 20 period dává
±0,01 Hz. Úroveň PicoFaceSM (`SOLINA_OUTPUT_SCALE` 0,115) byla o ~10 dB pod
ostatními enginy (akord špička 0,1–0,3) → +6 dB.

## 2026-12-20 15-10-00 check_aarch64.sh – překlad pro Pi 3
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: SOLINA, AARCH64, BUILD, NEWLIB

Překlad DSP PicoFaceSM (`-w`), `solinacore.cpp`, `solinasynth.cpp`,
`controllermap.cpp`, `panel.cpp` a `config.cpp` s přepínači kernelu
(aarch64-none-elf, C++14, newlib z circle-stdlib, `-Werror`) a výpis
nedefinovaných symbolů. Druhý skript `check_mt32pi_aarch64.sh` přeloží
`src/mt32pi.cpp` se všemi enginy.

```powershell
docker run --rm -v mt32pi-work:/work:ro -v "D:\Sources\CPP\ACRSynth:/src:ro" mt32pi-build sh /src/tests/solina/check_aarch64.sh
docker run --rm -v mt32pi-work:/work:ro -v "D:\Sources\CPP\ACRSynth:/src:ro" mt32pi-build sh /src/tests/solina/check_mt32pi_aarch64.sh
```

Výsledek 2026-12-20: OK, objekty 88 595 B (text 86 750 B); knihovní funkce
jen `expf`, `powf`, `sinf`, `cosf`, `tanf`, `tanhf`, `sqrtf`, `memset`,
`snprintf` (v newlib jsou). `mt32pi.cpp` přeložen bez chyb a varování.

## 2026-12-20 15-15-00 controllermap_test – profil knobů Soliny
- Stav: **ZASTARALÉ** · Opakovat: ano · Prostředí: Docker · Klíče: SOLINA, CC, CONTROLLERMAP, INFOSCREEN
- Nahrazeno 2026-12-21 záznamem „controllermap_test – profily nástrojů Pico“ (profil přes `TSynth::Pico` a nástroj).

`tests/infoscreen/controllermap_test.cpp` (static_assert počtu profilů podle
`TSynth`, název „Solina“ v poli enginů, K1 → CC 73, K3 → CC 93, F1 → CC 102,
F6 → CC 107, F9 → CC 7). Spuštěno jen překladem testu do `/tmp` (bez zápisu do
svazku `mt32pi-work`):

```powershell
docker run --rm -v "D:\Sources\CPP\ACRSynth:/src:ro" mt32pi-build sh -c "g++ -std=gnu++17 -O2 -Wall -Wextra -I /src/win/shim -I /src/include /src/tests/infoscreen/controllermap_test.cpp /src/src/controllermap.cpp -o /tmp/cm && /tmp/cm"
```

Výsledek 2026-12-20: OK.

## Prophet VS (dříve TESTS_PROPHETVS.md)

Nástroj nepotřebuje ROM; testy běží v Dockeru (obraz `mt32pi-build`), výstupy do `out\prophetvs\`.

## 2026-12-21 18-40-00 prophetvs_wav_test – engine, jádro, presety, SysEx, zátěž
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: PROPHETVS, PICOFACEVS, SYSEX, ZÁTĚŽ, WAV

Jádro se volá přes rozhraní nástroje (`Initialize(Rate)` s textem chyby,
`Render(L, R, n)` po 100 vzorcích – jiná délka než vnitřní blok 64,
`ProgramChange`, `ShortMessage`, `SysEx`, `LoadBank`). Překládá PicoFaceVS (`provs_engine.cpp`, C++17, `-w`), `prophetvscore.cpp`
(`-Wall -Wextra -Werror`, hlavičky enginu `-isystem`) a
`tests/prophetvs/prophetvs_wav_test.cpp` nativním g++ v kontejneru. Návratový
kód 0 = ALL OK. WAVy: `prophetvs_presets.wav` (všech 16 programů, akord
48/60/64/67 2 s + 1 s doznění), `prophetvs_joystick.wav` (GLASS s joystickem
vlevo a vpravo), `prophetvs_userwave.wav` (uživatelská vlna 0 z dumpu).

```powershell
$W = (Get-Location).Path; docker run --rm -v "${W}:/src:ro" -v "${W}\out:/out" mt32pi-build sh /src/tests/prophetvs/build_prophetvs_test.sh
```

Části testu a výsledky (2026-12-21, znovu po přestavbě na jádro nástroje Pico
se stejnými hodnotami):
1. **Presety:** 16 vlastních programů s názvy, program change 5 vybere 5,
   program change 99 (mimo banku) se ignoruje.
2. **Ladění** (program se čtyřmi sinusy SysExem do slotu 15): A4 440,00 Hz,
   C4 261,63 Hz, A5 880,00 Hz, A1 55,00 Hz (vše < 0,01 centu), A3 + coarse 12
   = 440,00 Hz.
3. **Úrovně** (akord, velocity 100, před obalem): špička 0,21–0,61
   (−13,5 až −4,4 dBFS), RMS −28 až −14 dBFS; po note off všechny hlasy
   uvolněné (0,1–8,2 s podle doznění programu) a ticho (< 1e-4).
4. **Knoby:** CC 74 na SYNBASS mění jas 0,054 < 0,062 < 0,087 (CC 10 / 64 /
   120), změna programu knob vrátí; CC 16 joystick na GLASS: jas vlevo 0,055 <
   vpravo 0,266; CC 121 vycentruje joystick.
5. **SysEx:** banka 100 programů (16 405 B) z `.syx` → 100 presetů, názvy a
   cutoff podle dat; soubor bez programů VS → chyba a vlastní banka; dump
   programu do slotu 3 přes MIDI; program s vlnou 0 bez dumpu vln = ticho, po
   dumpu vln `F0 01 0A 7F` (obdélník) hraje 261,6 Hz; vlastní banka smaže
   uživatelské vlny.
6. **Zátěž** (8 hlasů, 48 kHz, PC v Dockeru): 2,4–3,2 % reálného času, nejhorší
   VS BRASS / E PIANO; po přestavbě na jádro nástroje (Render L/R) 2,5–4,5 %
   (rozptyl měření na PC). Před flush-to-zero měl PLUCK 6,7 % (denormály
   v doznívajících filtrech) → FTZ v `CProphetVSCore::Render`.

## 2026-12-21 18-50-00 check_aarch64 – překlad pro Pi (newlib)
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: PROPHETVS, AARCH64, NEWLIB, PŘEKLAD

`tests/prophetvs/check_aarch64.sh`: `provs_engine.cpp` (C++17, `-w`) a
`prophetvscore.cpp` (C++17, `-Werror`) s přepínači kernelu Pi
(aarch64-none-elf, circle-stdlib). Obal (engine Pico) je v jiné větvi; samostatný
engine 58 (`backup/prophetvs-standalone`) prošel i s obalem, `controllermap.cpp`,
`panel.cpp`, `config.cpp` a `mt32pi.cpp`. Nedefinované symboly z libm: `cosf`,
`exp2f`, `expf`, `logf`, `lroundf`, `sinf`, `tanf` (newlib je má). Velikost:
engine 162 kB kódu a dat (vlny 130 kB) + 55 kB BSS (banka 100 programů,
uživatelské vlny), jádro 8 kB.

```powershell
$W = (Get-Location).Path; docker run --rm -v mt32pi-work:/work:ro -v "${W}:/src:ro" mt32pi-build sh /src/tests/prophetvs/check_aarch64.sh
```

## 2026-12-21 18-00-00 vs_wave_survey – přehled vln VS z harmonické tabulky
- Stav: **NÁSTROJ** · Opakovat: ne · Prostředí: Win · Klíče: PROPHETVS, VLNY, PRESETY

`tests/prophetvs/vs_wave_survey.py` vypíše pro vlny 32–125 těžiště spektra,
podíl lichých harmonických, podíl základní harmonické a nejvyšší harmonickou
nad −40 dB. Použito k výběru vln pro 16 vlastních programů v
`prophetvscore.cpp` (např. 32 sinus, 33 pila, 34 obdélník, 45/46/85/102 jasné
bez základní, 47/93 jen liché).

```powershell
C:\ProgramData\anaconda3\python.exe -I tests\prophetvs\vs_wave_survey.py
```

## 2026-12-21 17-59-00 gen_data – generování dat PicoFaceVS bez ROM
- Stav: **NÁSTROJ** · Opakovat: ano · Prostředí: Win · Klíče: PROPHETVS, PICOFACEVS, VLNY, GENERÁTOR

`tools/vs_data/gen_data.py --no-rom` (PicoFaceVS, Python 3 + numpy) zapsal
`src/synth/prophetvs/picofacevs/provs/gen/wavetables.h` a `rom_tables.h`
(„Without ROM. Waves: harmonic table“, špička vln 1,2651), `pvm_state.h`
zapsal `gen_pvm.py` z kolekce bez dat Behringer. Příkaz je v
`docs/README_PICO.md` (oddíl Prophet VS).

## JV-880 (PicoFaceJV)

Jádro `CJVPicoCore` + engine PicoFaceJV s ROM uživatele z `archive\roms\jv880\`
(jen lokálně, nikdy do gitu ani na SD v `out\`).

## 2026-12-22 20-00-00 jvpico_wav_test – jádro JV-880, ROM, WAV, knoby, úrovně, zátěž
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: JV880, PICOFACEJV, ROM, ZÁTĚŽ, WAV

`tests/jvpico/jvpico_wav_test.cpp` + `tests/jvpico/build_jvpico_test.sh`
(nativní g++ v `mt32pi-build`, engine `-w`, jádro `-Wall -Wextra -Werror`):

```powershell
docker run --rm -v "<repozitář>:/src:ro" -v "D:\Sources\CPP\ACRSynth\out:/out" -v "D:\Sources\CPP\ACRSynth\archive\roms\jv880:/roms:ro" mt32pi-build sh /src/tests/jvpico/build_jvpico_test.sh
```

Výsledek 2026-12-22: **ALL OK**.
- Nulová rom2 → „Unknown jv880_rom2“ (≤ 21 znaků). `jv880_rom2_1.0.1.bin` funguje
  stejně jako 1.0.0 (tabulky na stejném místě, A11 = „A11 A.Piano 1“).
- Init + rozšifrování 4 MB wave ROM: 10–11 ms. Paměť: engine 140 536 B
  (28 hlasů), rom2 262 144 B, wave 4 194 304 B, jádro 34 936 B.
- Názvy: A11 A.Piano 1 … A88 Stereoww Bs, B11 Pizzicato … B88 Analog Seq,
  I11 JV Strings … I88 REVERSE MAD.
- WAV (akord C dur 2 s + 2 s doznění, 48 kHz) `out\jvpico\jvpico_{a11,a22,b33,b61,i11,i44}.wav`:
  špičky 0,33 / 0,29 / 2,46 / 1,03 / 0,26 / 0,22 (před obalem; B33 Arasian Morn
  je pomalu nabíhající plocha s úrovní ~2,4), ticho před notou.
- Knob CC 74 (patch A12 A.Piano 2, všechny tóny LPF): jas 0,035 při 10 proti
  0,157 při 127.
- Úrovně akordu 4 not přes všech 192 patchů: min 0,036, medián 0,352, 90 %
  0,698, max 2,108 (I86 Arctic Winds) → `OutputGain` obalu 0,5 + limiter.
- Sustain (CC 64) drží 2 hlasy po note-off, po uvolnění pedálu ticho;
  program change 70 → Preset B #6; CC 0 = 80 + PC 5 → Internal #5.
- **Zátěž (PC, výstup 48 kHz):** ticho 0,0038 s CPU na 1 s zvuku, 1 nota
  (4 hlasy) 0,0089, **28 hlasů (B33) 0,0282**; ~0,00087 na hlas, pevná část
  (převzorkování, chorus, dozvuk) ~0,0038. Odhad Pi 3 (×10): ~30 % jádra při
  28 hlasech.

## 2026-12-22 20-05-00 srovnání zátěže s enginem JV-880 (Mini-JV880) na stejném PC
- Stav: **MĚŘENÍ** · Opakovat: ano · Prostředí: Docker · Klíče: JV880, ZÁTĚŽ, MINI-JV880, SROVNÁNÍ

Stávající host test enginu JV-880 (`tests/jv880/build_jv880_test.sh`, TESTS_JV880.md)
spuštěný ve stejné relaci a na stejném PC jako `jvpico_wav_test`:

```powershell
docker run --rm -v mt32pi-work:/work -v "<repozitář>:/src:ro" -v "<scratch>:/out" -v "D:\Sources\CPP\ACRSynth\archive\roms\jv880:/roms:ro" mt32pi-build sh /src/tests/jv880/build_jv880_test.sh
```

Výsledek: engine JV-880 **0,190 s CPU na 1 s zvuku** (emulace MCU + PCM běží
stále, nezávisle na počtu hlasů; dříve naměřeno 0,23). Pico JV-880: 0,004 naprázdno,
0,028 při 28 hlasech → **~7× méně při plné polyfonii, ~50× naprázdno**. RAM
obou ~4,3–4,6 MB (obě drží celou wave ROM). Souhrn v `README_PICO.md`, oddíl JV-880.
