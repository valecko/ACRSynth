# GZ-70SP – GM modul Casio (engine 34)

Uživatelský popis (ROM, knoby, nastavení) je v `README_ACRSynth.md`, kapitola
„34 · GZ-70SP“. Tady je stavba enginu a zdroje.

## Zdroje a licence
- **MAME** commit `148ff819` (**BSD-3-Clause**), originály v `archive/src/mame/`:
  - `src/devices/cpu/h8/h8.cpp/.h/.lst`, `h8make.py` (Olivier Galibert): jádro
    H8/300, generátor dekodéru instrukcí;
  - `src/devices/cpu/h8/gt913.cpp/.h/.lst`, `gt913_timer.cpp/.h`, `h8_intc`, `h8_sci`
    (Devin Acker, Olivier Galibert): CPU Casio GT913 a periferie;
  - `src/devices/sound/gt913.cpp/.h` (Devin Acker): 24 hlasů DPCM;
  - `src/mame/casio/ctk551.cpp` (Devin Acker): stroj `gz70sp` (zapojení, ROM,
    porty) – jen reference.
- **ROM** `romsxgm.bin` (2 MB, CRC32 `c392cf89`) ze softsyntu Casio SW-10 (LANA Lite,
  Faith Inc. / Casio 1997). Licence jen pro vlastní použití – nepřibaluje se,
  uživatel ji kopíruje do `SD:gz70sp/`. Původ a rozbalení: `archive/roms/gz70sp/`.

## Soubory
| Soubor | Obsah |
|---|---|
| `include/synth/gz70spsynth.h`, `src/synth/gz70spsynth.cpp` | `CGZ70SPSynth` (CSynthBase): ROM ze SD, kontrola velikosti a CRC, preset = program kanálu 1, LCD, zátěž, soft limiter |
| `include/synth/gz70sp/gz70spcore.h`, `src/synth/gz70sp/gz70spcore.cpp` | `CGZ70SPCore`: start stroje (prohození bajtů vzorků, náběh firmwaru), MIDI do SCI1, převzorkování windowed-sinc, názvy GM |
| `include/synth/gz70sp/gt913emu.h` | port MAME: typy, `h8_device`, `gt913_device`, intc, časovače, SCI, zvuk (`namespace GT913Emu`) |
| `src/synth/gz70sp/h8.cpp` | jádro H8/300 (ALU z MAME beze změny, čtení/zápis, přerušení, smyčka) |
| `src/synth/gz70sp/h8.hxx`, `gt913.hxx` | dekodéry instrukcí generované `h8make.py` (`tests/gz70sp/gen_hxx.sh`) |
| `src/synth/gz70sp/gt913.cpp` | GT913: mapa paměti a I/O, intc, časovače, SCI (bajtový model), běh po vzorcích |
| `src/synth/gz70sp/gt913_sound.cpp` | zvuk GT913 (tabulky a výpočet hlasu z MAME) |
| `tests/gz70sp/` | host test, kontrola aarch64, generátor `.hxx`, rozbalovač InstallShield 3 |
| `sdcard/gz70sp/README.txt` | složka ROM na SD kartě |

## Jak to funguje
- **Stroj gz70sp:** krystal 30 MHz, CPU takt 15 MHz, zvuk 30 MHz / 208 =
  144 230,77 Hz stereo (104 cyklů CPU na vzorek). Datový prostor: ROM 0–0x1fffff,
  RAM 8 KB od 0x300000. Programový prostor: ROM 0–0x7fff a 0xc000–0xf7ff, okno
  0x8000–0xbfff do datového prostoru podle `banknum`, IRAM 0xfac0–0xffbf, I/O
  0xffc0+. Port 1 čte zpět výstup (bit 1), port 2 = 0xff, port 3 = 0, klávesnice
  žádná (0xff00).
- **ROM:** jeden soubor pro firmware i vzorky. Vzorky (0x2f000–0x1fe8c2) jsou
  little-endian, MAME je při startu prohodí na big-endian – stejně `Start()`.
- **MIDI:** bajty jdou do fronty (8 KB) a do RDR SCI1 se doručí přerušením RXI po
  ≥ 4 800 cyklech (320 µs), jen když firmware zapnul příjem. Firmware si GM zprávy
  zpracuje sám (žádná vlastní MIDI vrstva). `AllNotesOff` vyprázdní frontu a pošle
  CC 64 = 0, CC 120 a CC 123 na všech 16 kanálech.
- **Start:** emulace běží, dokud firmware nezapne příjem SCI1 (~0,5 s emulovaného
  času; limit 10 s, neplatná instrukce = chyba).
- **Render:** CPU běží po 64 nativních vzorcích, zvuk se generuje při zápisu do
  registrů zvuku a na konci dávky; stereo windowed-sinc 64 odboček / 128 fází
  (Kaiser β 8, mez 0,45 × výstupní kmitočet), DC filtr, pak zisk, hlasitost a soft
  limiter v obalu.
- **Rychlá cesta fetch:** instrukce z vnitřní ROM se čtou přímo (`m_fetch_rom`),
  bez virtuálního přístupu přes mapu (zátěž −30 %).

## Zátěž
Na PC (Docker, 1 s výstupu 48 kHz): ~115–125 ms bez not, ~110–155 ms se 16 notami
(emulace CPU běží pořád, i v tichu). Pro srovnání SC-55 mk2 ~550 ms, SC-55 ~330 ms.
Pi 3 neověřen (`TODO_GZ70SP.md`).

## Testy
Viz `TESTS_GZ70SP.md`. Host test (ROM se připojí jen pro čtení):
`MSYS_NO_PATHCONV=1 docker run --rm -v "<kořen>:/src:ro" -v "<složka s ROMSXGM.BIN>:/rom:ro" -v "<kořen>\out\gz70sp:/out" mt32pi-build sh /src/tests/gz70sp/build_gz70sp_test.sh /rom/ROMSXGM.BIN`
