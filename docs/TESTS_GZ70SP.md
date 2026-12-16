# TESTS – GZ-70SP (GM modul Casio; GT913 z MAME)

Jádro `CGZ70SPCore` (`src/synth/gz70sp/gz70spcore.cpp`) nad portem GT913 z MAME
(`h8.cpp`, `gt913.cpp`, `gt913_sound.cpp`), obal `CGZ70SPSynth`
(`src/synth/gz70spsynth.cpp`). ROM `romsxgm.bin` (SW-10) je jen v
`archive/roms/gz70sp/LANA3_extracted/ROMSXGM.BIN`, do testu se připojí read-only.

<!-- INDEX:START -->
<!-- INDEX:END -->

## 2026-12-11 16-00-00 gz70sp_test – náběh firmwaru, ladění A4, GM program, bicí, pan, polyfonie, zátěž, WAV
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: GZ70SP, GT913, LADĚNÍ, BICÍ, ZÁTĚŽ, WAV

`tests/gz70sp/gz70sp_test.cpp` + `build_gz70sp_test.sh` (g++ -std=c++14 -Wall
-Wextra -Werror v `mt32pi-build`, bez Circle). Kontroly:
- Bez ROM: chybějící ROM i soubor 1 MB odmítnuty, render = ticho.
- ROM: 2 097 152 B, CRC32 `c392cf89`; firmware naběhne do příjmu MIDI za **511 ms**
  emulovaného času (30 ms na PC).
- Ticho bez not (špička 0), **A4 Square Lead 438,65 Hz, Flute 439,85 Hz** (Goertzel,
  tolerance ±1,5 Hz – vzorky GT913 nejsou laděné přesně).
- Program change Acoustic Grand → Trumpet: jiné spektrum harmonických (L1 0,56).
- Kanál 10 nota 38 = snare: šumová (podíl diference 0,109 proti 0,005 na kanálu 1).
- CC 10 = 0: levý kanál 83,3 × pravý 3,9 (pan funguje). CC 91 (reverb) měřitelně
  nic nedělá (GT913 nemá efekty) – v profilu knobů proto není.
- 16 not = 16 hlasů čipu, po note off 0 hlasů a ticho; žádná neplatná instrukce,
  fronta MIDI prázdná.
- **Zátěž** (1 s při 48 kHz, nejlepší ze 3): bez rychlé cesty fetch 177 / 156 ms,
  s ní **~117–122 ms bez not, 111–154 ms se 16 notami** jádra PC.

Výstup: `out/gz70sp/gz70sp_demo.wav` (stupnice piana, 12 programů GM, bicí).

```powershell
docker run --rm -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\archive\roms\gz70sp\LANA3_extracted:/rom:ro" -v "D:\Sources\CPP\ACRSynth\out\gz70sp:/out" mt32pi-build sh /src/tests/gz70sp/build_gz70sp_test.sh /rom/ROMSXGM.BIN
```

## 2026-12-11 16-05-00 gprof – profil emulace GT913
- Stav: **MĚŘENÍ** · Opakovat: ne · Prostředí: Docker · Klíče: GZ70SP, GT913, ZÁTĚŽ, PROFIL

Host test přeložený s `-O2 -pg` a vyhodnocený `gprof -b -p` (příkaz níže). Nejdražší: `program_read16`
14 % (fetch instrukcí přes virtuální mapu), `mix_sample` 11 %, `do_exec_full` 11 %,
`Render` (sinc) 8 %, `generate` 6 %. Podle toho přidána rychlá cesta fetch z ROM
v `h8_device::read16i` (zátěž −30 %).

```powershell
docker run --rm -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\archive\roms\gz70sp\LANA3_extracted:/rom:ro" mt32pi-build sh -c 'cd /tmp && for f in h8 gt913 gt913_sound gz70spcore; do g++ -O2 -pg -std=c++14 -I /src/include -c /src/src/synth/gz70sp/$f.cpp -o $f.o; done && g++ -O2 -pg -std=c++14 -I /src/include -c /src/tests/gz70sp/gz70sp_test.cpp -o t.o && g++ -pg *.o -o t && mkdir -p o && ./t /rom/ROMSXGM.BIN o >/dev/null; gprof -b -p t gmon.out | head -30'
```

## 2026-12-11 16-10-00 check_aarch64 – překlad pro Pi (bez kernelu)
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: GZ70SP, AARCH64, KERNEL, PŘEKLAD

`tests/gz70sp/check_aarch64.sh`: přepínače kernelu (aarch64-none-elf, newlib,
-std=c++14, -Werror) pro `h8`, `gt913`, `gt913_sound`, `gz70spcore`, `gz70spsynth`
(~183 KB) a společné soubory se zapojením (`mt32pi`, `controllermap`, `config`,
`panel`). Čisté.

```powershell
docker run --rm -v mt32pi-work:/work:ro -v "D:\Sources\CPP\ACRSynth:/src:ro" mt32pi-build sh /src/tests/gz70sp/check_aarch64.sh
```

## 2026-12-11 16-15-00 controllermap_test – profil knobů GZ-70SP
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: GZ70SP, CC, KNOBY, INFOSCREEN

`tests/infoscreen/build_infoscreen_test.sh`: počet profilů = TSynth (35), GZ-70SP
knob 2 → CC 10, knob 5 nepřiřazený, táhlo 9 → hlasitost bicích (kanál 10).

## 2026-12-11 16-26-00 Windows build
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: GZ70SP, WINDOWS, BUILD

`win/build_win.sh` v `mt32pi-win` bez varování, archiv
`out/builds/ACRSynth 2026-12-11 16-26.exe`. Aplikace se nespouštěla (GUI jen se
svolením uživatele), engine ve Windows tedy neověřen.

## 2026-12-11 15-50-00 extract_is3.py – rozbalení InstallShield 3 (ROM SW-10)
- Stav: **NÁSTROJ** · Opakovat: ano · Prostředí: Win · Klíče: GZ70SP, ROM, INSTALLSHIELD, ARCHIV

`tests/gz70sp/extract_is3.py <archiv.Z> [cíl]` – rozbalí archiv InstallShield 3
(PKWARE DCL „blast“), který 7-Zip neotevře. Použito na `LANA3.Z` z `LanaSw10.exe`
→ `ROMSXGM.BIN` (CRC sedí s MAME).

```powershell
C:\ProgramData\anaconda3\python.exe -I tests\gz70sp\extract_is3.py archive\roms\gz70sp\LanaSw10_extracted\LANAINST\LANA3.Z archive\roms\gz70sp\LANA3_extracted
```

## 2026-12-11 16-20-00 gen_hxx.sh – generování dekodérů H8 / GT913
- Stav: **NÁSTROJ** · Opakovat: ano · Prostředí: Docker · Klíče: GZ70SP, GT913, H8MAKE, GENERÁTOR

`tests/gz70sp/gen_hxx.sh`: `h8make.py` z archivu MAME → `src/synth/gz70sp/h8.hxx`,
`gt913.hxx` (LF). Výstup ověřen jako totožný s použitými soubory.

```powershell
docker run --rm -v "D:\Sources\CPP\ACRSynth:/src" mt32pi-build sh /src/tests/gz70sp/gen_hxx.sh
```
