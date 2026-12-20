# RZ1 – Casio RZ-1 (1986) v ACRSynth

Engine 53 (`rz1`, SysEx `F0 7D 03 35 F7`; ve větvi `engine-tr707-rz1` před
sloučením s enginy 47–51 má číslo 48). Uživatelský popis je
v `README_ACRSynth.md`, kapitola 53; tady je vnitřní popis pro další vývoj.

## Soubory

| Soubor | Co dělá |
|---|---|
| `src/synth/rz1/rz1audio.cpp`, `include/synth/rz1/rz1audio.h` | `CRZ1Audio`: dva uPD934G (port `upd934g_device`) se zapojením z `rz1.cpp`, tabulka zvuků (čip, kanál, adresy), vzorková RAM 16 KB |
| `src/synth/rz1/rz1core.cpp`, `include/synth/rz1/rz1core.h` | `CRZ1Core`: MIDI vrstva (noty → příkaz „hraj“, kity, CC), tabulka ROM s CRC, dekodér WAV pro vzorky 1–4 |
| `src/synth/rz1synth.cpp`, `include/synth/rz1synth.h` | `CRZ1Synth : CSynthBase`: načtení ROM a WAV ze SD, preset = kit, LCD, zátěž, limiter |
| `tests/rz1/` | host test (`run_rz1_test.ps1`), kontrola překladu pro Pi (`check_aarch64.sh`), deník `TESTS_RZ1.md` |
| `sdcard/rz1/README.txt` | seznam ROM (názvy a CRC z MAME `ROM_START`) a popis vzorků WAV |
| `archive/src/mame/mame-148ff819…/` | originály z MAME (`rz1.cpp`, `upd934g.cpp/.h`) |

## Původ kódu

MAME `src/mame/casio/rz1.cpp` a `src/devices/sound/upd934g.cpp` (BSD-3-Clause,
copyright-holders Dirk Best), commit `148ff819fe7d13dde7a208f65566f4e747b5f3c5`.
Převzatý je jen zvukový čip a jeho zapojení; CPU uPD7811, firmware, panel,
sekvencer a kazeta se neemulují.

## Zvuková část (CRZ1Audio)

- **uPD934G:** 16 začátečních adres, 4 kanály. Příkaz `write(0)`: bity 7–6
  efekt, 5–2 číslo vzorku, 1–0 kanál. Kanál hraje od `addr[n]` do
  `addr[n+1] − 1` (tu už ne), vzorek = int8, výstup `int8 × 4 × adjust[efekt]
  / 512` = `int8 / 128 × adjust`, `adjust = {0,4; 0,7; 0,4; 1,0}` (efekt 2 =
  normál, 3 = akcent). Nový příkaz na kanálu přeruší předchozí vzorek.
- **Zapojení RZ-1 (MAME):** čip „pg1“ čte ROM A (`sound_a.cm5`), „pg0“ ROM B
  (`sound_b.cm6`) a od adresy 0x8000 vzorkovou RAM (4 × 4 KB). Kanály:
  pg1 0 = tom 1/2, 1 = tom 3 / basový buben, 2 = rimshot / virbl, 3 = hi-hat;
  pg0 0 = tleskání / ride, 1 = zvon / crash, 2 = vzorky 1/2, 3 = vzorky 3/4.
  Oba čipy hrají 20 kHz (v MAME stream 20 kHz; takty 1,333 a 1,28 MHz).
- **Začáteční adresy** nastavuje firmware (`write(1..3)`), v MAME nejsou.
  Tabulka `Samples` v `rz1audio.cpp` je podle zveřejněného rozložení ROM
  (R-Massive, „Casio RZ-1 PCM Sound ROM Hacking“,
  https://zine.r-massive.com/casio-rz-1-pcm-sound-rom-hacking/ a navazující
  články o firmwaru): ROM A tom 1 0, tom 2 3791, tom 3 7635, basový buben
  11722, virbl 13349, rimshot 16573, zavřený hi-hat 17876, otevřený hi-hat
  19099, klik metronomu 31108–31615, zbytek prázdný; ROM B tleskání 0, ride
  2511, zvon 16446, crash 18397 do konce ROM. Konec zvuku = začátek dalšího
  − 1 (jako čip). **Ověřit s originálními ROM** (část 3 testu vypíše první
  vzorek každého zvuku, má být blízko nuly).
- **Vzorky 1–4:** RAM 4 × 4096 bajtů od 0x8000; délka = délka nahraného WAV
  (firmware by konec nastavil podle délky samplu; prázdný vzorek se nespustí).
- **Navíc proti originálu:** ladění každého zvuku (takt ±24 půltónů),
  hlasitost a panorama každého zvuku, master. Převzorkování 20 kHz → výstup
  lineární interpolací (MAME stream převzorkovává sám).

## MIDI vrstva (CRZ1Core)

- **Nota → zvuk:** kit 0/1 = GM mapa (`GMMap`), vzorky 1–4 na notách 60–63;
  kit 2 = 16 tlačítek od noty 36 v pořadí `TSound`.
- **Velocity:** ≥ 100 → efekt 3 (akcent), jinak efekt 2 (normál). Spojité
  škálování velocity originál nemá.
- **CC (všechny kanály):** 102–109 ladění skupin (bas, virbl, rimshot, tomy,
  hi-hat, tleskání, zvon, činely), 110–117 hlasitost skupin (bas, virbl,
  rimshot, tomy, hi-hat, tleskání + zvon, činely, vzorky), 118 master.
- **Kit 1** = panorama `StereoPan` (z pohledu hráče), kity 0 a 2 mono.
- **WAV:** `CRZ1Core::DecodeWav` – RIFF/WAVE, chunk `fmt ` PCM (formát 1),
  8 bitů bez znaménka / 16 bitů se znaménkem, mono nebo stereo (průměr),
  převzorkování na 20 kHz lineární interpolací, oříznutí na 4096 vzorků.

## Načtení (CRZ1Synth)

Blok 64 KB (ROM A + ROM B). Chybí-li ROM → `Missing RZ-1 ROMs`; jiné CRC32 =
varování. Potom `LoadSamples`: `sample1.wav` … `sample4.wav` ze stejné složky
(nejvýš 64 KB souboru), chybějící = ticho, nečitelný = varování v logu.

## Úroveň a zátěž

Plný vzorek s akcentem a MASTER 80 % = špička 0,39 (`OutputScale` 0,625 dává
rezervu na 8 kanálů; součet 8 plných sinusů 2,4 zachytí soft limiter).
Hlasitost proti ostatním enginům srovnat v hlavní session.

Host test: 16 zvuků na 8 kanálech, 10 s výstupu = 0,4–0,6 % jádra PC →
**odhad Pi 3 3–9 % jádra**.

## Co by šlo sjednotit

Viz `README_TR707.md` – obal `CRZ1Synth` je kopie vzoru LinnDrum (limiter,
zátěž, načtení ROM, LCD, CRC32). Dekodér WAV by mohl sdílet kód s enginem
Granular (`granular/`, také čte WAV ze SD).
