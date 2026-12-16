# TESTS – XG (Yamaha DB50XG / MU10 / MU50; H8/300H + SWP00 z MAME)

Jádro `CXGCore` (`src/synth/xg/xgcore.cpp`) nad portem z MAME (`src/synth/h8/h8*.cpp`,
`src/synth/xg/xgcpu.cpp`, `swp00.cpp`), obal `CXGSynth` (`src/synth/xgsynth.cpp`).
ROM jsou jen v `archive/roms/xg/*_extracted/`, do testu se připojí read-only.

<!-- INDEX:START -->
<!-- INDEX:END -->

## 2026-12-11 18-30-00 xg_test – náběh firmwaru, XG System On, ladění A4, program, bicí, pan, polyfonie, zátěž, WAV
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: XG, SWP00, H8, LADĚNÍ, ZÁTĚŽ, WAV

`tests/xg/xg_test.cpp` + `build_xg_test.sh` (g++ -std=c++14 -Wall -Wextra -Werror v
`mt32pi-build`, bez Circle; `swp00.cpp` navíc `-Wno-sign-compare
-Wno-unused-parameter`). Pro každý model (DB50XG, MU10, MU50) kontroluje:
- Bez ROM (`--norom`): chybějící / špatná velikost odmítnuta, render = ticho.
- CRC32 firmwaru a vlnové ROM, náběh do příjmu MIDI: **DB50XG 650 ms, MU10 696 ms,
  MU50 7383 ms** emulovaného času (68 / 81 / 760 ms na PC).
- Ticho bez not, XG System On (SysEx) bez pádu.
- **A4 Square Lead 438,50 Hz, Flute 439,75 Hz** (Goertzel, tolerance ±1,5 Hz).
- Program change, kanál 10 nota 38 = snare, CC 10 pan (CC 91 / 93 nejdřív 0 – jinak
  dozvuk zkresluje poměr kanálů).
- 16 not = 16 hlasů, po note off (CC 91 = 0, doznění 4 s) **ticho** – regrese
  zaseknutých hlasů MU50 (souběh obálky SWP00, opraveno v `port_swp00.py`).
- **Zátěž** (1 s výstupu 48 kHz, bez not / 16 not): DB50XG 88 / 135 ms, MU10
  94 / 160 ms, MU50 93 / 156 ms.
- 0 přetečení SCI, 0 zápisů DMA, nenamapované přístupy 4 (MU50 8, poslední
  0xffffac = RFSHCR, v MAME také nenamapovaný); LCD MU50 ukazuje `Strings 000 04`.

Výstup: `out/xg/xg_demo_<model>.wav` (stupnice, programy GM, bicí; špička 0,12–0,16
před ziskem → `[xg] gain` 4,0).

```powershell
docker run --rm -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\archive\roms\xg:/rom:ro" -v "D:\Sources\CPP\ACRSynth\out\xg:/out" mt32pi-build sh /src/tests/xg/build_xg_test.sh /rom
```

## 2026-12-11 18-35-00 check_aarch64 – překlad enginu XG s přepínači kernelu Pi
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: XG, AARCH64, BUILD, H8

`tests/xg/check_aarch64.sh`: `aarch64-none-elf-g++` s přepínači Circle (-std=c++14,
-Wall -Wextra -Werror) pro `h8/h8`, `h8/h8h`, `xg/xgcpu`, `xg/swp00`
(`-Wno-sign-compare`, stejně jako v `Kernel.mk`), `xg/xgcore`, `xgsynth` a společné
soubory (`mt32pi.cpp`, `controllermap.cpp`, `config.cpp`, `panel.cpp`). Kód XG
326 KB (text). Kernel se nestaví (zakázáno do odvolání).

```powershell
docker run --rm -v mt32pi-work:/work:ro -v "D:\Sources\CPP\ACRSynth:/src:ro" mt32pi-build sh /src/tests/xg/check_aarch64.sh
```

## 2026-12-11 18-40-00 infoscreen + controllermap s XG (36 profilů) a host test GZ-70SP po sdílení H8
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: XG, CC, CONTROLLERMAP, GZ70SP, H8

`tests/infoscreen/build_infoscreen_test.sh`: profil XG (K3 → CC 91, K8 → CC 72,
F1 → hlasitost kanálu 1) – OK. Po přesunu jádra H8 do `src/synth/h8/` a přidání
H8/300H prošel znovu i host test GZ-70SP (`TESTS_GZ70SP.md`, ALL OK, zátěž
120 ms). Windows build `out\builds\ACRSynth 2026-12-11 18-43.exe`: uživatel
ověřil, že engine XG ve Windows hraje (2026-12-11).

## 2026-12-11 15-00-00 port_swp00.py – strojový port SWP00 z MAME
- Stav: **NÁSTROJ** · Opakovat: ano · Prostředí: Docker · Klíče: XG, SWP00, PORT, MAME

`tests/xg/port_swp00.py` vyrobí `src/synth/xg/swp00.cpp` z
`archive/src/mame/…/src/devices/sound/swp00.cpp` (hlavička `include/synth/xg/swp00.h`
je ručně upravená): odstraní framework MAME (device_t, sound_stream, address_map),
`m_stream->update()` nahradí líným `sync()`, převede C++17 na C++14 a doplní opravu
souběhu obálky v `decay_level_w`. Použito pro kód enginu XG.

```powershell
docker run --rm -v "D:\Sources\CPP\ACRSynth:/src" mt32pi-build python3 /src/tests/xg/port_swp00.py /src/archive/src/mame/mame-148ff819fe7d13dde7a208f65566f4e747b5f3c5/src/devices/sound/swp00.cpp /src/src/synth/xg/swp00.cpp
```

## 2026-12-11 14-00-00 gen_hxx.sh – dekodér instrukcí H8/300H
- Stav: **NÁSTROJ** · Opakovat: ano · Prostředí: Docker · Klíče: XG, H8, PORT, MAME

`tests/xg/gen_hxx.sh` spustí `h8make.py` z MAME na `h8.lst` (typ `h`) a zapíše
`src/synth/h8/h8h.hxx`. Použito pro kód enginu XG.

```powershell
docker run --rm -v "D:\Sources\CPP\ACRSynth:/src" mt32pi-build sh /src/tests/xg/gen_hxx.sh
```
