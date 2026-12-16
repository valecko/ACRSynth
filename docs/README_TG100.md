# TG100 – modul Yamaha TG100 (engine 36)

Uživatelský popis (ROM, knoby, nastavení) je v `README_ACRSynth.md`, kapitola
„36 · TG100“. Tady je stavba enginu a zdroje.

Yamaha TG100 (1991) je GM modul s 28 hlasy AWM. Engine emuluje celý stroj podle
MAME s originálním firmwarem: CPU, zvukový čip, efektový DSP a EEPROM. MAME vede
ovladač `tg100` jako **IMPERFECT_SOUND**; uživatel s tím souhlasil (2026-12-11).

## Zdroje a licence
- **MAME** commit `148ff819` (**BSD-3-Clause**), originály v `archive/src/mame/`:
  - `src/devices/cpu/h8500/` (R. Belmont, AJR, Olivier Galibert): CPU H8/500.
    Patří sem `h8500.cpp/.h/.lst`, generátor `h8500make.py`, `h8520`
    (H8/520 = HD6435208), `h8500_intc` a `h8500_frt`. 8bitový časovač, SCI a ADC
    jsou přepsané podle jejich chování v `h8520.cpp`.
  - Zvuk (Miguel Angel Horna): `src/devices/sound/gew.cpp/.h` a
    `multipcm.cpp/.h`. Jde o GEW8 / YMW258-F, 28 hlasů s 12bitovými PCM vzorky,
    plus send do efektového DSP.
  - `src/devices/sound/ym3413.cpp/.h` (superctr): efektový DSP YM3413 (LDSP,
    dozvuk / zpoždění).
  - `src/devices/machine/eeprom.cpp`, `eepromser.cpp` (Aaron Giles): EEPROM 93C46.
  - `src/mame/yamaha/tg100.cpp` (R. Belmont, superctr): zapojení stroje.
- **ROM** Yamaha (firmware a vzorky) se nepřibalují. Uživatel je kopíruje do
  `SD:tg100/` (`sdcard/tg100/README.txt`). Původ a CRC jsou v
  `archive/roms/tg100/README.md`.

## Soubory
| Soubor | Obsah |
|---|---|
| `include/synth/tg100synth.h`, `src/synth/tg100synth.cpp` | `CTG100Synth` (CSynthBase): načtení a kontrola ROM, preset = program kanálu 1, LCD, zátěž, soft limiter |
| `include/synth/tg100/tg100core.h`, `src/synth/tg100/tg100core.cpp` | `CTG100Core`: start stroje a náběh, MIDI do SCI, převzorkování 41 964 Hz na výstup (polyfázový Kaiser, 64 odboček), názvy GM |
| `include/synth/tg100/tg100emu.h`, `src/synth/tg100/tg100cpu.cpp` | port MAME `tg100_device`: mapa paměti, zapojení periferií H8/520, EEPROM 93C46 na portu 5, LCD jako pahýl (2 × 8 znaků) |
| `include/synth/h8500/h8500core.h`, `h8500periph.h`, `src/synth/h8500/h8500.cpp`, `h8500.hxx`, `h8500periph.cpp` | jádro H8/500 bez frameworku MAME a periferie H8/520 (INTC, FRT, 8bit časovač, SCI, ADC), sdílené s SC-88; dekodér generuje `tests/tg100/gen_hxx.sh` (`h8500make.py`) |
| `include/synth/tg100/tg100sound.h`, `src/synth/tg100/tg100sound.cpp` | GEW8 + MultiPCM + YM3413; `.cpp` strojově generuje `tests/tg100/port_sound.py` |
| `tests/tg100/` | host test, kontrola aarch64, generátory, diagnostická sonda náběhu |
| `sdcard/tg100/README.txt` | složka ROM na SD kartě |

## Jak to funguje
- **Stroj:**
  - CPU H8/520 na 10 MHz (krystal 20 MHz), režim 4, 8bitová programová sběrnice.
  - Firmware 128 KB je na 0–0x7fff a 0x80000–0x9ffff, RAM 32 KB na 0xc0000.
  - GEW8 je na 0x9000, LCD na 0xe000 / 0xf000.
  - MIDI vstup jde přes SCI1.
- **Zvuk:**
  - GEW8 běží na 9,4 MHz / 224 = 41 964 Hz.
  - Výstup GEW8 a výstup YM3413 se sčítají. YM3413 má na vstupu L send z GEW8
    a na vstupu R nulu.
  - Zvuk se dopočítává líně podle času CPU (při přístupu na čip a na konci dávky).
- **MIDI:**
  - Bajty jdou do fronty (8 KB) a do SCI se doručují v rozestupu jednoho bajtu
    na 31 250 Bd (3 200 cyklů CPU).
  - GM zprávy a SysEx zpracuje firmware sám.
- **Start:** emulace běží, dokud firmware nezapne příjem MIDI SCI.
  - To trvá 1,95 s emulovaného času a asi 0,25 s na PC.
  - Limit je 10 s.
  - LCD potom ukazuje „  1   1 GrandPno“.
- **Odchylky od MAME:**
  - **Neexistující sloty GEW8.** Firmware vybírá i sloty 7, 15, 23 a 31.
    `VALUE_TO_CHANNEL` pro ně vrací -1 a MAME by zapisoval před pole `m_slots`.
    Port takový zápis zahodí.
  - **Registr WCR (0xfff8).** V MAME je nenamapovaný (`#if 0` v `h8520.cpp`) a
    port to zachovává: při startu na něj připadne jeden přístup.
- **Řízení (CC):** firmware podle host testu zpracuje CC 1, 7, 10, 11, 64 a 91.
  CC 71–74 a 93 ignoruje. TG100 je čistý GM modul bez filtru na CC a bez chorusu.

## Zátěž
Na PC (Docker, 1 s výstupu 48 kHz): **107–113 ms bez not, 117–124 ms při 16 notách**.
Pi 3 není ověřený (`TODO_TG100.md`).

## Testy
Viz `TESTS_TG100.md`. Host test (ROM se připojí jen pro čtení):
`MSYS_NO_PATHCONV=1 docker run --rm -v "<kořen>:/src:ro" -v "<kořen>\archive\roms\tg100\tg100_extracted:/rom:ro" -v "<kořen>\out\tg100:/out" mt32pi-build sh /src/tests/tg100/build_tg100_test.sh /rom`
