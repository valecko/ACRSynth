# TESTS – CZ-101 (Casio CZ-101 / CZ-1000 / CZ-230S; port uPD933 z MAME)

Jádro `CCZ101Core` (`src/synth/cz101/cz101core.cpp`), čip
`src/synth/cz101/upd933.cpp` (port MAME), tóny SysEx `src/synth/cz101/cz101voice.cpp`,
obal `CCZ101Synth` (`src/synth/cz101synth.cpp`). Žádné chráněné tóny ani ROM;
testovací banku si test vyrábí sám z vestavěných tónů.

<!-- INDEX:START -->
<!-- INDEX:END -->

## 2026-12-11 15-00-00 cz101_test – SysEx, ladění A4, vestavěné tóny, polyfonie, velocity, zátěž, WAV
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: CZ101, SYSEX, LADĚNÍ, POLYFONIE, ZÁTĚŽ, WAV

`tests/cz101/cz101_test.cpp` + `build_cz101_test.sh` (g++ -std=c++14 -Wall -Wextra
-Werror v `mt32pi-build`, bez Circle). Kontroly:
- SysEx: 16 vestavěných tónů, round trip kódování → čtení 16/16, banka 16 zpráv
  (4224 B) → 16 tónů, odpověď CZ (263 B, příkaz 30), CZ-1 (296 B) s názvem,
  zkrácená zpráva odmítnuta.
- Ladění: ticho bez not, **A4 = 440,01 Hz** (průchody nulou) / **440,00 Hz**
  (Goertzel), úroveň sinu RMS 0,104, pitch bend +2 = 493,77 Hz, note off → ticho a
  0 hlasů.
- Vestavěné tóny: akord 48/55/60/64, každý zní (RMS > 0,01) a po uvolnění utichne
  (< 1e-4, 0 hlasů). Sweep Pad měl zpočátku pomalý náběh (RMS 0,007) – zrychlen
  náběh DCA (40 → 58), pak RMS 0,263.
- Polyfonie: linka 1 = 8 not / 8 hlasů, 9. nota krade, 1+2' = 4 noty / 8 hlasů,
  sustain pedál drží a uvolní, velocity knobem CC 70 (40: 0,015 × 120: 0,090),
  velocity z tónu CZ-1 (citlivost DCA 15, knob 0) stejně, AllSoundOff → ticho.
- Zátěž (1 s při 48 kHz): bez not 8,3 ms (0,8 %), 8 hlasů 13,0 ms (1,3 %) jádra PC.

Výstupy: `out/cz101/cz101_demo.wav` (vestavěné tóny), `out/cz101/cz101_test_bank.syx`
(16 vestavěných tónů ve formátu CZ-101, dá se nahrát do `SD:cz101/`).

```powershell
docker run --rm -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\out\cz101:/out" mt32pi-build sh /src/tests/cz101/build_cz101_test.sh
```

## 2026-12-11 15-05-00 check_aarch64 – překlad pro Pi (bez kernelu)
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: CZ101, AARCH64, KERNEL, PŘEKLAD

`tests/cz101/check_aarch64.sh`: přepínače kernelu (aarch64-none-elf, newlib,
-std=c++14, `-Wall -Wextra -Werror`), objekty do `/tmp`; navíc společné soubory
`src/mt32pi.cpp`, `controllermap.cpp`, `config.cpp`, `panel.cpp`. Engine ~28 KB
kódu a dat. Svazek `mt32pi-work` (`hammond/external`, `build-munt`, `build-fluidsynth`).

```powershell
docker run --rm -v mt32pi-work:/work:ro -v "D:\Sources\CPP\ACRSynth:/src:ro" mt32pi-build sh /src/tests/cz101/check_aarch64.sh
```

## 2026-12-11 15-09-00 Windows build a host test infoscreen
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: CZ101, WIN, INFOSCREEN, CONTROLLERMAP

`win/build_win.sh` v `mt32pi-win` (svazek `mt32pi-work`) – `ACRSynth.exe` přeložen
bez varování, složka `cz101` (README) u EXE, archiv
`out/builds/ACRSynth 2026-12-11 15-09.exe`. `tests/infoscreen/build_infoscreen_test.sh`:
profil CZ-101 (knoby DCW amount, DCW rate, Attack, Release, Detune, Vib rate,
Vib depth, Velocity; táhla Volume, Expression, Mod wheel), `controllermap_test` OK
(K1 → CC 74, K5 → CC 94, K8 → CC 70, F3 → CC 1, F4 nic; static_assert počtu profilů).
Selftest (`ACRSynth.exe --selftest`) se nespouštěl (spouští jen uživatel), aplikace
s oknem také ne.

## 2026-12-11 14-50-00 gen_tables.py – převodní tabulky z Edisyn
- Stav: **NÁSTROJ** · Opakovat: ano · Prostředí: Win · Klíče: CZ101, EDISYN, TABULKY, SYSEX

`tests/cz101/gen_tables.py` vypíše z `archive/src/edisyn/CasioCZ.java` tabulky
převodu hodnot panelu 0–99 na hodnoty čipu (rate / level DCA, DCW, DCO; vibrato
delay / rate / depth) jako pole C++. Výstup (81 řádků) je vložen do
`src/synth/cz101/cz101voice.cpp`.

```powershell
C:\ProgramData\anaconda3\python.exe -I tests\cz101\gen_tables.py archive\src\edisyn\CasioCZ.java
```
