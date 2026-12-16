# XG – moduly Yamaha DB50XG / MU10 / MU50 (engine 35)

Uživatelský popis (ROM, knoby, nastavení) je v `README_ACRSynth.md`, kapitola
„35 · XG“. Tady je stavba enginu a zdroje.

## Zdroje a licence
- **MAME** commit `148ff819` (**BSD-3-Clause**), originály v `archive/src/mame/`:
  - `src/devices/cpu/h8/h8h.cpp/.h`, `h83002`, `h83003`, `h8_timer16`, `h8_timer8`,
    `h8_adc`, `h8_dma`, `h8_watchdog`, `h8_refresh`, `h8_intc`, `h8_sci`, `h8_port`
    (Olivier Galibert): CPU H8/300H a periferie;
  - `src/devices/sound/swp00.cpp/.h` (Olivier Galibert): zvukový čip SWP00 (AWM2 +
    efekty, 44,1 kHz);
  - `src/mame/yamaha/ymmu10.cpp`, `ymmu50.cpp`, `mulcd.cpp`,
    `src/devices/bus/waveblaster/db50xg.cpp`: zapojení strojů – jen reference.
- **ROM** (firmware a vlnová ROM, Yamaha) se nepřibalují, uživatel je kopíruje do
  `SD:xg/` (`sdcard/xg/README.txt`). Původ a CRC: `archive/roms/xg/README.md`.

## Soubory
| Soubor | Obsah |
|---|---|
| `include/synth/xgsynth.h`, `src/synth/xgsynth.cpp` | `CXGSynth` (CSynthBase): hledání ROM na SD, varianta = model, preset = program kanálu 1, LCD, zátěž, soft limiter |
| `include/synth/xg/xgcore.h`, `src/synth/xg/xgcore.cpp` | `CXGCore`: start stroje (prohození slov firmwaru, náběh), MIDI do SCI, převzorkování windowed-sinc 44,1 kHz → výstup, názvy GM |
| `include/synth/xg/xgemu.h`, `src/synth/xg/xgcpu.cpp` | port MAME: `xg_device` (H83002 / H83003) – mapa paměti a I/O, intc, 16bitové časovače, SCI (bajtový model), ADC, watchdog, refresh; porty a ADC tří strojů; LCD MU50 jako pahýl HD44780 |
| `include/synth/xg/swp00.h`, `src/synth/xg/swp00.cpp` | SWP00 – generuje `tests/xg/port_swp00.py` z MAME (bez frameworku, oprava obálky) |
| `include/synth/h8/h8h.h`, `src/synth/h8/h8h.cpp`, `h8h.hxx` | H8/300H nad **sdíleným** jádrem H8 (`src/synth/h8/h8.cpp`, používá i GZ-70SP); dekodér generuje `tests/xg/gen_hxx.sh` |
| `tests/xg/` | host test, kontrola aarch64, generátory `.hxx` a `swp00.cpp` |
| `sdcard/xg/README.txt` | složka ROM na SD kartě |

## Jak to funguje
- **Stroje:**

  | | DB50XG | MU10 | MU50 |
  |---|---|---|---|
  | CPU | H83002, 12 MHz | H83002, 12 MHz | H83003, 10 MHz |
  | RAM | 32 KB od 0x600000 | 32 KB od 0x600000 | 64 KB od 0x200000 |
  | MIDI | SCI0 | SCI1 | SCI1 |

  SWP00 je na 0x400000–0x4007ff, firmware 512 KB od 0 (`ROM_LOAD16_WORD_SWAP` –
  `Start()` prohodí bajty slov).
- **SWP00** běží líně podle času CPU: při zápisu / čtení čipu a na konci dávky se
  dopočítají vzorky (cykly × 44 100 / takt). `run_samples(n)` vede CPU přesně na
  n vzorků (64 na dávku), výstup 18 bitů (× 1/131072).
- **MIDI:** bajty jdou do fronty (8 KB) a do RDR SCI se doručí přerušením RXI v
  rozestupu jednoho bajtu na 31 250 Bd, jen když firmware zapnul příjem. XG / GM
  zprávy a SysEx zpracuje firmware sám. `AllNotesOff` vyprázdní frontu a pošle
  CC 64 = 0, CC 120 a CC 123 na všech 16 kanálech.
- **Start:** emulace běží, dokud firmware nezapne příjem MIDI SCI (limit 10 s
  emulovaného času). DB50XG 0,65 s, MU10 0,70 s, **MU50 7,4 s** (firmware MU50
  dlouho čeká – úvodní obrazovka / zpožďovací smyčky; na PC 0,76 s).
- **Neemulováno:** DMA (firmware ho nepoužívá – počítadlo zápisů v testu je 0),
  displej a tlačítka MU50 (LCD jen drží text, tlačítka nestisknutá), registr
  0xffffac (RFSHCR, v MAME také nenamapovaný – 4 / 8 přístupů při startu).
- **Oprava SWP00 (souběh obálky):** firmware při uvolnění zapíše rychlost poklesu
  a o ~16 cyklů později cíl poklesu 0xff. Když mezi nimi padne krok vzorku, MAME
  ukončí pokles jako `DECAY_DONE` na starém cíli 0 a hlas zní dál (zaseknuté noty
  MU50). `decay_level_w` proto pokles znovu spustí, když je hotový a nový cíl se
  liší (`tests/xg/port_swp00.py`). Kandidát na hlášení do MAME.

## Zátěž
Na PC (Docker, 1 s výstupu 48 kHz): DB50XG 88 / 135 ms (bez not / 16 not), MU10
94 / 160 ms, MU50 93 / 156 ms. Pi 3 neověřen (`TODO_XG.md`).

## Testy
Viz `TESTS_XG.md`. Host test (ROM se připojí jen pro čtení):
`MSYS_NO_PATHCONV=1 docker run --rm -v "<kořen>:/src:ro" -v "<kořen>\archive\roms\xg:/rom:ro" -v "<kořen>\out\xg:/out" mt32pi-build sh /src/tests/xg/build_xg_test.sh /rom`
