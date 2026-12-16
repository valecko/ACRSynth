# TESTS – TG100 (Yamaha TG100; H8/520 + GEW8 + YM3413 z MAME)

Jádro `CTG100Core` (`src/synth/tg100/tg100core.cpp`) běží nad portem z MAME
(`src/synth/tg100/h8500.cpp`, `tg100cpu.cpp`, `tg100sound.cpp`). Obal je
`CTG100Synth` (`src/synth/tg100synth.cpp`). ROM jsou jen v
`archive/roms/tg100/tg100_extracted/` a do testu se připojí jen pro čtení.

<!-- INDEX:START -->
<!-- INDEX:END -->

## 2026-12-11 19-40-00 tg100_test – náběh firmwaru, ladění A4, program, bicí, pan, polyfonie, CC, zátěž, WAV
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: TG100, GEW8, H8500, LADĚNÍ, ZÁTĚŽ, WAV

Soubory `tests/tg100/tg100_test.cpp` + `build_tg100_test.sh`. Překlad: g++
-std=c++14 -Wall -Wextra -Werror v `mt32pi-build`, bez Circle; `h8500.cpp` navíc s
`-Wno-sign-compare`. Test kontroluje:
- **Bez ROM:** chybějící ROM a ROM se špatnou velikostí odmítne, render bez ROM
  je ticho.
- **ROM a náběh:**
  - velikost a CRC32 firmwaru (`8fb6139c`) a vzorků (`01dc6954`);
  - náběh do příjmu MIDI trvá **1952 ms** emulovaného času (190–240 ms na PC);
  - bez not je ticho, LCD ukazuje `  1   1 GrandPno`;
  - 1 nenamapovaný přístup (0xfff8 = WCR, nenamapovaný i v MAME).
- **Zvuk:**
  - **A4 Square Lead 440,65 Hz, Flute 439,90 Hz** (Goertzel, tolerance ±1,5 Hz).
  - Program change Grand Piano → Trumpet (rozdílná spektra).
  - Kanál 10, nota 38 = snare (jas 0,168 proti 0,009 na kanálu 1).
  - CC 10 pan s CC 91 / 93 = 0: L 131 / P 9 a obráceně.
  - 16 not = 16 hlasů; po note off 0 hlasů a ticho.
- **Zpracování CC** (měření, rozhoduje o profilu knobů). Porovnává se nota před
  CC a po něm podle fázově necitlivých příznaků po oknech 20 ms:
  - obálka RMS;
  - vyvážení L/(L+P);
  - kolísání kmitočtu z průchodů nulou, jen v ustálené části noty.

  Záznamy se zarovnají na nástup. Kontrolní kanál bez CC dává hladinu šumu.
  Firmware zpracuje **CC 1 (vibrato), 7, 10, 11, 64 a 91** a ignoruje
  **CC 71, 72, 73, 74 a 93**.
- **Zátěž** (1 s výstupu 48 kHz): **107–118 ms bez not, 117–124 ms se 16 notami**.
- Nenastal ilegální kód, ve frontě nezůstaly MIDI bajty, přetečení SCI 0.

Výstup: `out/tg100/tg100_demo.wav` (stupnice, programy GM, bicí; špička 0,75).

```powershell
docker run --rm -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\archive\roms\tg100\tg100_extracted:/rom:ro" -v "D:\Sources\CPP\ACRSynth\out\tg100:/out" mt32pi-build sh /src/tests/tg100/build_tg100_test.sh /rom
```

## 2026-12-11 19-30-00 oprava YM3413 – efektový DSP bez programu (vyřazený LOG v cd_w)
- Stav: **OK** · Opakovat: ne · Prostředí: Docker · Klíče: TG100, YM3413, DOZVUK, PORT

**Příznak:** test CC ukázal, že CC 91 (dozvuk) nic nedělá. `boot_probe`
naměřil špičku sendu z GEW8 do DSP 1810 a výstup YM3413 0.

**Příčina:** `port_sound.py` mazal řádky `LOGMASKED(...)`. V `ym3413::cd_w`
je `if (neznámá hlavička) LOGMASKED(...);` a hned za ním `command(...)`, takže
`command()` se dostal pod `if` a DSP nedostal program.

**Oprava:** generátor LOG nahrazuje prázdným blokem `{ }`.

**Výsledek po opravě:**
- 933 příkazů, 178 nenulových bajtů programu, úroveň 245;
- výstup DSP má špičku 642, CC 91 se projeví;
- ticho a doznění po note off v host testu dál OK.

## 2026-12-11 19-45-00 check_aarch64 – překlad enginu TG100 s přepínači kernelu Pi
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: TG100, AARCH64, BUILD, H8500

`tests/tg100/check_aarch64.sh` překládá `aarch64-none-elf-g++` s přepínači Circle
(-std=c++14, -Wall -Wextra -Werror). Přeloží:
- `tg100/h8500` (s `-Wno-sign-compare`, stejně jako v `Kernel.mk`);
- `tg100/tg100cpu`, `tg100/tg100sound`, `tg100/tg100core`, `tg100synth`;
- společné soubory `mt32pi.cpp`, `controllermap.cpp`, `config.cpp`, `panel.cpp`.

Kód TG100 má 193 KB (text). Kernel se nestaví (zakázáno do odvolání).

```powershell
docker run --rm -v mt32pi-work:/work:ro -v "D:\Sources\CPP\ACRSynth:/src:ro" mt32pi-build sh /src/tests/tg100/check_aarch64.sh
```

## 2026-12-11 19-50-00 infoscreen + controllermap s TG100 (37 profilů), regrese XG a GZ-70SP, Windows build
- Stav: **ČÁSTEČNĚ** · Opakovat: ano · Prostředí: Docker · Klíče: TG100, CC, CONTROLLERMAP, XG, GZ70SP

- **OK:** `tests/infoscreen/build_infoscreen_test.sh` (profil TG100: K4 → CC 64,
  K5 → CC 91, K6 se zahodí, F9 → hlasitost bicích).
- **OK:** po změnách společných souborů prošly znovu host testy XG
  (`TESTS_XG.md`) a GZ-70SP (`TESTS_GZ70SP.md`), oba ALL OK.
- **OK:** Windows build (`win/build_win.sh` v `mt32pi-win`) bez varování,
  archivovaný jako `out\builds\ACRSynth 2026-12-11 19-46.exe`, `out\win\tg100\`
  obsahuje `README.txt`.
- **Neověřeno:** aplikace ve Windows nespuštěna (GUI jen se svolením uživatele).

## 2026-12-11 18-50-00 boot_probe – diagnostika náběhu, LCD, vibrata a efektového DSP
- Stav: **NÁSTROJ** · Opakovat: ano · Prostředí: Docker · Klíče: TG100, H8500, YM3413, DIAGNOSTIKA

Soubory `tests/tg100/boot_probe.cpp` + `build_boot_probe.sh`. Po 0,25 s vypisuje
PC, ilegální kód, nenamapované přístupy, stav příjmu SCI, hlasy a LCD. Pak:
- zahraje A4 (Square Lead) a změří kmitočet po 50 ms; po 1 s pošle CC 1 = 127
  (vibrato ±6 Hz, platí i pro novou notu);
- vypíše špičku sendu do DSP a výstupu YM3413, úroveň, počet příkazů a bajtů
  programu DSP.

Použito k ověření náběhu (LCD „YAMAHA TG100“ → „  1   1 GrandPno“, RE po 2,0 s),
k ověření vibrata CC 1 a k nalezení chyby YM3413.

```powershell
docker run --rm -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\archive\roms\tg100\tg100_extracted:/rom:ro" mt32pi-build sh /src/tests/tg100/build_boot_probe.sh
```

## 2026-12-11 17-30-00 port_sound.py – strojový port GEW8 / MultiPCM / YM3413 z MAME
- Stav: **NÁSTROJ** · Opakovat: ano · Prostředí: Win · Klíče: TG100, GEW8, YM3413, PORT, MAME

`tests/tg100/port_sound.py` generuje `src/synth/tg100/tg100sound.cpp` z MAME
`gew.cpp`, `multipcm.cpp` a `ym3413.cpp` (commit 148ff819):
- mechanicky odstraní framework MAME;
- LOG nahradí prázdným blokem;
- doplní guard neexistujících slotů 7/15/23/31 a čítač příkazů DSP.

```powershell
C:\ProgramData\anaconda3\python.exe tests\tg100\port_sound.py
```

## 2026-12-11 17-00-00 gen_hxx.sh – dekodér instrukcí H8/500
- Stav: **NÁSTROJ** · Opakovat: ano · Prostředí: Docker · Klíče: TG100, H8500, PORT, MAME

`tests/tg100/gen_hxx.sh` vygeneruje `src/synth/tg100/h8500.hxx` skriptem MAME
`h8500make.py` (režim jádra, konce řádků LF).

```powershell
docker run --rm -v "D:\Sources\CPP\ACRSynth:/src" mt32pi-build sh /src/tests/tg100/gen_hxx.sh
```
