# archive/banks/tape – sady pásků Mellotronu pro engine Tape

Stáhl uživatel 2026-12-15 z Gumroad (Sonic Bloom, cena 0); archivováno nezměněné.
Soubory ZIP nejsou v gitu (jen tento README) a nikdy nepatří do `sdcard\` ani
`out\sdcard\`.

| Soubor | Velikost | SHA-256 | Zdroj |
|---|---|---|---|
| `Sonic Bloom Mellotron Samples.zip` | 226 025 454 B | `4cebfb6aa35996a495786b5b883a1fd26b217f6fe6d5be14f64d679acdaddc37` | https://sonicbloom.net/free-sb-mellotron-samples/ → https://sonicbloom.gumroad.com/l/DJkQ |
| `SB Mellotron Samples 2.zip` | 185 069 699 B | `2f2015058de052eabee443a5afcc657c61de791798f9f8d4cfa63a025eb5876f` | https://sonicbloom.net/free-sb-mellotron-samples-2/ → https://sonicbloom.gumroad.com/l/zawvn |
| `SB Mellotron Samples 3.zip` | 105 623 692 B | `34323141dc15496f32650c7855734e5edb4cc5c7587a6ccb561bf5c98712e387` | https://sonicbloom.net/free-sb-mellotron-samples-3/ → https://sonicbloom.gumroad.com/l/oiieg |

**Obsah:** 23 nástrojů × 35 kláves (G2–F5, jako Mellotron M400), WAV 16 bit
44,1 kHz mono, 6–8 s na klávesu (Vibes 2,9–7,9 s), bez smyček. Názvy souborů
`A#2.wav`, `A#2-1.wav` (přípona verze) nebo `Bassoon A#2.wav`; C4 = nota 60.
ZIPy obsahují i macOS soubory `__MACOSX/`, `._*`, `.DS_Store` (při rozbalení
vynechat).

- #1: Cello, Choir, M300 Brass, M300A, M300B, MK2 Brass, MK2 Flute, MK2 Violins,
  String Section, Woodwinds
- #2: 8 Choir, Bassoon, Church Organ, Italian Accordion, Mixed Brass B, Orchestra,
  Tenor & Alto Sax, Trombone & Trumpet
- #3: Tenor Sax, Trombone, Trumpet, Church Pipe Organ, Vibes

**Původ a licence:** nahrávky „Taijiguy“ (B. Kornowicz) z Mellotronů M400S a M4000,
zveřejněné Sonic Bloom s jeho svolením. Žádný formální licenční text: Sonic Bloom
uvádí, že vzorky lze používat v hudbě a živém hraní royalty free, ale soubory se
nesmějí přeprodávat (stránka #3; u #1 a #2 jen komentáře autora „royalty free“).
Šíření dál (repozitář, SD karta pro jiné) není povoleno → jen pro vlastní použití.

**Použití v ACRSynth:** rozbalit každou složku nástroje do `tape/<nástroj>/` na SD
kartě (Windows `out\win\tape\`); kontrola `tests/tape/build_tape_scan.sh`
(`TESTS_TAPE.md`).

## Pásky CC BY 4.0 z PicoFaceMT (přibalené, 2026-12-23)

Nic nového se nestahovalo: zdrojem je snapshot
`archive/src/picovintage/PicoVintageSynthCollection-523cf0d3807b00a039381f55cfd3e8a229b8ca28.zip`
(staženo 2026-12-20, commit `523cf0d3`, viz `archive/src/picovintage/README.md`),
složka `instruments/PicoFaceMT/src/data/mello_*.cpp` – 10 pásků jako C pole
(22 050 Hz mono, 12 nahrávek na pásek, náběh + smyčka ~1 s), 7,9 MB.

**Licence:** nahrávky **Taijiguy** (Mellotron M400S, výrobní č. 500, 1973) pod
**CC BY 4.0** (https://creativecommons.org/licenses/by/4.0/), upravené Michi71
(ověřeno: `instruments/PicoFaceMT/README.md`, SPDX `CC-BY-4.0` v hlavičkách
datových souborů, tabulka licencí v `README.md` repozitáře). Šiřitelné s uvedením
autora → smějí do `out\sdcard\tape\` (s `CREDITS.txt` v každé sadě); kód PicoFaceMT
je GPL-3.0-or-later.

WAV se neukládají zvlášť (vznikají ze ZIPu): `tests/tape/make_ccby_sets.py`, v buildu
přes `tools/install_banks.py`.
