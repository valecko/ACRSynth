# TESTS – TX81Z (Yamaha TX81Z / DX11, FB-01; ymfm OPZ / OPP)

Jádro `CTX81ZCore` (`src/synth/tx81z/tx81zcore.cpp`), čtení bank
`src/synth/tx81z/tx81zvoice.cpp`, OPZ přes `src/synth/tx81z/tx81zymfm.cpp` (ymfm s
opravou pevné frekvence), obal `CTX81ZSynth` (`src/synth/tx81zsynth.cpp`). Žádné
chráněné banky; testovací banky si test vyrábí sám.

<!-- INDEX:START -->
<!-- INDEX:END -->

## 2026-12-11 09-55-00 tx81z_test – banky, ladění A4, pevná frekvence, převzorkování, zátěž, WAV
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: TX81Z, BANKY, LADĚNÍ, ZÁTĚŽ, WAV

`tests/tx81z/build_tx81z_test.sh`: přeloží ymfm (`ymfm_opm.cpp`, OPZ přes
`tx81zymfm.cpp` s `-w`) a jádro (`-Wall -Wextra -Werror`) nativním g++ v kontejneru
`mt32pi-build` a spustí `tx81z_test /out`. Výstupy: `out/tx81z_opz.wav`,
`out/tx81z_opp.wav` (fráze a akord přes všechny vestavěné hlasy),
`out/tx81z_test_vmem.syx` (VMEM 32 hlasů) a `out/tx81z_test_fb01.syx` (FB-01 48
hlasů) – ke zkoušce načítání bank na SD kartě (`tx81z/`).

```powershell
docker run --rm -v mt32pi-work-tx81z:/work:ro -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\out:/out" mt32pi-build sh /src/tests/tx81z/build_tx81z_test.sh
```
(svazek `mt32pi-work` po sloučení stačí, potřebuje `hammond/external/ymfm`)

Kontroly a výsledky (PC, 48 kHz) – 60 × OK:
- banky: VMEM 32 hlasů (4104 B) = hlasy z `ParseVMEMVoice`, název, algoritmus,
  vlna, pevná frekvence; špatný součet odmítnut; VCED (101 B) + ACED (41 B) = týž
  hlas jako z VMEM (hlas s pevnou frekvencí i s vlnami); FB-01 banka 6363 B (s `75`)
  i 6360 B, 48 hlasů, TL / algoritmus / feedback / pitch bend; FB-01 jeden hlas 139 B
- OPZ (55 930 Hz) / OPP (62 500 Hz): ticho bez not; sinus A4 439,94 / 439,41 Hz
  (±0,3 %); zbytek po odečtení sinu −51 / −53 dB, C8 4185 / 4181 Hz −52 / −54 dB
  (převzorkování + kvantování čipu); pitch bend +2 = 493,1 / 493,3 Hz
- OPZ pevná frekvence (CRS 12, FINE 7 = 55 Hz) na C4 i C6 = 55,0 Hz (s opravou ymfm;
  bez ní 0 Hz)
- 10 / 9 vestavěných hlasů: akord zní (RMS 0,02–0,2), 3 s po uvolnění < −60 dB;
  velocity 40 tišší než 120; CC 74 = 127 jasnější (průchody nulou ~10×); akord
  6 not E.Piano velocity 100 bez přebuzení (< 0,95); 8 not = 8 kanálů, 9. krade;
  8 not Organ velocity 127 špička 0,53 / 0,43; mono hlas = 1 kanál, legato zpět;
  AllSoundOff = ticho (vynuluje i historii převzorkovače)
- FB-01 sinusový hlas z banky na OPP: A4 439,4 Hz (korekce taktu 4 MHz)
- zátěž (nejlepší ze 3, Docker kolísá až 2×): bez not 8,3 / 8,8 ms, 8 not 24,3 /
  25,2 ms CPU na 1 s výstupu (OPZ / OPP); odhad Pi 3 (~10× PC) ~25–30 % jádra

## 2026-12-11 09-50-00 check_aarch64 – překlad pro Pi (bez kernelu)
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: TX81Z, AARCH64, KERNEL, PŘEKLAD

`tests/tx81z/check_aarch64.sh`: přepínače kernelu (aarch64-none-elf, newlib,
`-Wall -Wextra -Werror`, ymfm `-w`), objekty do `/tmp`; navíc společné soubory
`src/mt32pi.cpp`, `controllermap.cpp`, `config.cpp`, `panel.cpp`. Engine ~68 KB
kódu a dat. Potřebuje ve svazku i `hammond/build-fluidsynth` (`fluidsynth.h`).

```powershell
docker run --rm -v mt32pi-work-tx81z:/work:ro -v "D:\Sources\CPP\ACRSynth:/src:ro" mt32pi-build sh /src/tests/tx81z/check_aarch64.sh
```

## 2026-12-11 09-53-00 Windows build a host test infoscreen
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: TX81Z, WIN, INFOSCREEN, CONTROLLERMAP

`win/build_win.sh` v `mt32pi-win` (svazek `mt32pi-work-tx81z`) – `ACRSynth.exe`
přeložen, složka `tx81z` (README) u EXE. `tests/infoscreen/build_infoscreen_test.sh`:
profil TX81Z (knoby Algorithm … LFO depth, táhla Volume, Expression, Mod wheel),
`controllermap_test` OK (K1 → CC 70, K3 → CC 74, K8 → CC 77, F3 → CC 1, F4 nic).
Selftest (`ACRSynth.exe --selftest`) se nespouštěl (spouští jen uživatel).

## 2026-12-11 09-40-00 dbg_alloff – zbytek zvuku po AllSoundOff
- Stav: **DIAGNOSTIKA** · Opakovat: ne · Prostředí: Docker · Klíče: TX81Z, ALLSOUNDOFF, PŘEVZORKOVÁNÍ

Jednorázový program ve scratchpadu (RMS po 0,1 s po AllSoundOff): zbytek byl jen
v prvních 0,1 s = ~16 vstupních vzorků historie převzorkovače, čip je po TL 127
tichý. Zdánlivý „návrat zvuku“ byl artefakt pořadí vyhodnocení argumentů `printf`.
Oprava: `AllSoundOff` nuluje historii převzorkovače; kontrolu teď dělá
`tx81z_test` („AllSoundOff = ticho“).
