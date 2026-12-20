# GUS – Gravis UltraSound (GF1) v ACRSynth

Engine 45 (`gus`, SysEx `F0 7D 03 2D F7`). Uživatelský popis (soubory na SD,
tlačítka, MIDI, nastavení) je v `README_ACRSynth.md`, kapitola 45; tady je
vnitřní popis pro další vývoj.

## Soubory

| Soubor | Co dělá |
|---|---|
| `src/synth/gus/gf1/gf1.c/.h` | převzatý kód (86Box `397e850f`, GPL-2.0+): syntéza hlasů GF1 ze `snd_gus.c` |
| `src/synth/gus/guspatch.cpp`, `include/synth/gus/guspatch.h` | `CGusPatchSet`: parser patchů GF1PATCH110 a sad (`ultrasnd.ini`, TiMidity `.cfg`) |
| `src/synth/gus/guscore.cpp`, `include/synth/gus/guscore.h` | `CGusCore`: GM přehrávač nad čipem, správa 1 MB RAM, převzorkování |
| `src/synth/gussynth.cpp`, `include/synth/gussynth.h` | `CGusSynth : CSynthBase`: varianty (sady), presety, LCD, zátěž, limiter |
| `tests/gus/` | host test se syntetickými patchi (`run_gus_test.ps1`) |
| `sdcard/gus/README.txt` | co patří na SD kartu (patche se do gitu nedávají) |

## Čip GF1 (z 86Boxu)

Z `snd_gus.c` je jen syntéza hlasů: zápis a čtení registrů přes porty 0x302
(hlas), 0x303 (registr), 0x304/0x305 (data), `gus_poll_wave` jako
`gf1_poll_wave` (jeden vzorek čipu → `out_l/out_r`). Vypuštěno: ISA, DMA, IRQ
(včetně IRQ konce vlny), časovače AdLib, MIDI UART, kodek GUS MAX, InterWave.

Úpravy (komentáře `ACRSynth:`):
- 16bitové vzorky se čtou celé (86Box bere jen horní bajt), 8bitové se posunou
  `<< 8` – úroveň zůstává stejná, šum o 48 dB nižší.
- Hlasitost (`vol16bit`) a panorama v `double`, bez ořezu na hlas.
- Smyčka přes hlasy jen do aktivního počtu `voices` (registr 0x0E).

Registry, které přehrávač používá: 0x00 řízení hlasu (stop, 16 bitů, smyčka,
obousměrná), 0x01 FC (krok = FC/1024 vzorku na vzorek čipu, max. 32767), 0x02–
0x05 začátek / konec smyčky, 0x0A/0x0B aktuální adresa, 0x06–0x09 a 0x0D rampa
hlasitosti, 0x0C panorama (0–15), 0x0E počet hlasů, 0x4C reset. Kmitočet čipu je
`gusfreqs[voices-14]` (14 → 44 100 Hz, 24 → 25 725 Hz, 32 → 19 293 Hz).

## Patche a sady

- **GF1PATCH110:** hlavička 129 B, nástroj 63 B, vrstva 47 B, vzorek 96 B + data.
  Vzorek: délka a smyčka v bajtech (zlomky v bajtu 7), kmitočet vzorku, rozsah
  a kořen v mHz, balance, 6 rychlostí a 6 offsetů obálky, tremolo a vibrato
  (sweep / rate / depth), režimy (16 bitů, bez znaménka, smyčka, obousměrná,
  obrácená, sustain, obálka, clamped), scale freq / factor.
- **Pravidla TiMidity 0.2i:** smyčka → sustain; bicí bez smyčky a obálky
  (kromě `keep=`); bez smyčky → bez obálky; samé rychlosti 0x3F („??????“) nebo
  offset 5 ≥ 100 → bez obálky; obrácený vzorek se otočí; bez `amp=` se
  normalizuje na špičku (jen sady `.cfg`, `ultrasnd.ini` ne).
- **Sady:** `ultrasnd.ini` (`[Melodic Patches]` / `[Drum Patches]`, `N=jméno`,
  patche ve složce sady nebo v `midi/`) a TiMidity `.cfg` (`dir`, `source`,
  `bank 0`, `drumset 0`, volby `amp`, `pan`, `note`, `keep`, `strip`). Formát
  se pozná podle `[` na začátku řádku.

## GM přehrávač

- Obálka: body 0–2 náběh / pokles / sustain (bod 2 se drží, pokud má vzorek
  sustain), uvolnění = body 3–5; každý bod je rampa čipu (rychlost = bajt z
  patche do registru 0x06, cíl = offset × 16 + dB / 0,0235). Bez obálky
  note-off ukončí smyčku a vzorek dohraje.
- Úroveň: dB = gain sady − 6 dB rezerva + 40·log10 (velocity, CC 7, CC 11) +
  20·log10 master; výstup ×7/32768 (+17 dB, demo s freepats má RMS jako AWE32),
  pak `[gus] gain` a měkký limiter.
- Řízení každých 32 vzorků čipu (jako přerušení časovače ovladače): konec
  vzorku, další bod obálky, vibrato (patch + CC 1 do 50 centů, 5,5 Hz) a
  tremolo (při stojící rampě).
- Hlasy: volný hlas, jinak se krade uvolněný, pak nejtišší / nejstarší. Stejná
  nota na kanálu uvolní předchozí (TiMidity).
- **RAM 1 MB:** do RAM se nahrávají **jednotlivé vzorky** (zarovnané na 32 B),
  ne celé patche jako ovladač Gravis – patche freepats mají až 2,3 MB (9 z 72
  je větších než 1 MB), jedna nota ale potřebuje jen svůj vzorek. 16bitový
  vzorek nesmí přes hranici banky 256 kB (delší se při načtení převede na 8
  bitů). Vzorek se nahraje při note-on, při program change celý patch, pokud se
  vejde; když není místo, uvolní se nejdéle nepoužitý vzorek, který nehraje.

## Testy

`tests/gus/run_gus_test.ps1` (Docker `mt32pi-build`), deník `TESTS_GUS.md`.
