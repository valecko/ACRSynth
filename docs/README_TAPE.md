# README – Tape (Mellotron / Chamberlin)

Engine 40 `Tape` (`default_synth = tape`, SysEx `F0 7D 03 28 F7`): klávesy s pásky ve
stylu **Mellotronu** a **Chamberlinu** nad sadami vzorků (jeden WAV na klávesu).
Vlastní kód (GPLv3+), bez knihoven. Přibaleno je 10 pásků Mellotronu M400S
(nahrávky Taijiguy, **CC BY 4.0**, přes PicoFaceMT), takže Tape hraje hned po
nahrání SD karty; vlastní sady se přidávají vedle. Ovládání, CC a nastavení jsou
v `README_ACRSynth.md`, kapitola 30; tady jsou sady vzorků a model pásku.

## Jak fungoval originál

Mellotron (M400: 35 kláves G2–F5) i starší Chamberlin mají pod každou klávesou
pásek s nahraným tónem nástroje. Stisk přitlačí pásek k hlavě, pásek běží
(capstan společný pro všechny klávesy) a po asi **8 s skončí** – nota utichne i
s drženou klávesou. Po puštění pružina pásek vrátí na začátek. Charakter zvuku
dávají kolísání rychlosti (wow a flutter capstanu a každého pásku), nestejné
napnutí pásků (každá klávesa trochu jinak naladěná), náběh hlavy, šum a saturace
pásku a stáří pásků (tupé výšky).

## Sady vzorků

- Složka `tape/` na SD kartě (Windows: `out\win\tape\` vedle `ACRSynth.exe`), jiná
  podle `[tape] path`. **Každá podsložka = jedna sada** (varianta, tlačítko 1),
  nejvýš 32 sad, v sadě nejvýš 128 souborů.
- **Jeden WAV na klávesu.** Nota z názvu souboru – poslední název noty v něm:
  `C3`, `F#4`, `Bb2`, `Fs3` (s = křížek), `Flute G2`, `fl_g2`, `Cello A#2 v1`,
  `Choir Ab3 (2)`; samotné číslo (`43`, `043`) = číslo MIDI noty. Bez noty v názvu
  rozhodne blok `smpl` (unity note), jinak C4 (60).
- **Oktávy:** výchozí `C4` = nota 60 (`[tape] middle_c_octave = 4`, většina sad);
  sady pojmenované ve stylu Yamaha (`C3` = 60) potřebují `middle_c_octave = 3`. Když sada
  hraje o oktávu vedle, je to tohle nastavení.
- Druhý soubor pro stejnou notu se přeskočí (v logu `Duplicate note`), vyhrává
  první podle abecedy – u sad s více vrstvami (`C3 v1`, `C3 v2`) tedy první vrstva.
- Klávesa bez vzorku hraje **nejbližší vzorek transponovaný** (při shodě nižší).
- Formáty: PCM 8 / 16 / 24 / 32 bitů nebo float 32, mono / stereo (stereo se smíchá
  do mono – Mellotron je mono), libovolný kmitočet (převzorkuje se na 48 kHz,
  Hermite). Načte se nejvýš 12 s z každého souboru.
- Úroveň: celá sada jedním měřítkem (nejhlasitější soubor na −1 dB); rozdíly
  hlasitosti mezi klávesami zůstanou.
- Paměť: ~96 KB na 1 s vzorku (35 kláves × 8 s ≈ 27 MB). V paměti je jen vybraná
  sada; přepnutí sady ji načte z karty (sekundy, zvuk mezitím stojí).

### Přibalená sada: pásky PicoFaceMT (CC BY 4.0)

Od 2026-12-23. **PicoFaceMT** (Michi71, PicoVintageSynthCollection, commit
`523cf0d3`) obsahuje 10 pásků z nahrávek **Taijiguy** (Mellotron M400S, výrobní
č. 500, 1973) pod **CC BY 4.0** – šiřitelné, smějí do `out\sdcard\` (ověřeno v
README a hlavičkách datových souborů repozitáře). Michi71 nahrávky upravil: každá
je zkrácená na náběh + smyčku ~1 s s prolínáním 250 ms a zůstala jedna nahrávka
na tři klávesy (12 na pásek, 22,05 kHz mono, C pole v `src/data/mello_*.cpp`).

| Sada (složka `tape/`) | Kořenové noty (12 nahrávek, klávesy G2–F5) |
|---|---|
| Gc3 Brass | G#2 B2 C#3 F3 G3 B3 D4 F4 G#4 B4 D5 E5 |
| M300A Violins | G#2 B2 D3 E3 G#3 B3 D4 F#4 G4 C5 D#5 E5 |
| M300B Violin | A2 A#2 D3 E3 G#3 B3 D4 F4 G#4 A#4 D5 F5 |
| M400 Cello | G#2 B2 D3 F3 G3 B3 D4 F4 G#4 B4 D#5 F5 |
| M400 Cmb Choir | G#2 B2 D3 F3 G#3 B3 D4 F4 G#4 B4 D5 E5 |
| M400 String Section | G#2 B2 D3 E3 G3 C4 D4 F4 G#4 B4 D5 E5 |
| M400 Woodwind2 | G#2 B2 D3 F3 G#3 B3 D4 F4 G#4 B4 D5 E5 |
| MKII 3 Violins | G#2 B2 D3 F3 G#3 B3 D4 F4 G#4 B4 D5 E5 |
| MKII Brass | G#2 B2 D3 F3 G#3 B3 D4 F4 G#4 B4 D5 E5 |
| **MKII Flute** (výchozí, `[tape] set`) | G#2 C3 D3 F3 G#3 B3 D4 E4 G#4 B4 D#5 E5 |

- Převod: `tests/tape/make_ccby_sets.py` čte přímo ZIP snapshotu
  (`archive\src\picovintage\`), smyčku **rozvine** do 12 s (engine smyčky nezná;
  nejdelší pásek presetu Long Tape) a zapíše `<nota>.wav` (16 bit mono 22,05 kHz,
  blok `smpl` s kořenovou notou a původní smyčkou) + `CREDITS.txt` (autor,
  licence, změny – CC BY vyžaduje uvedení autora). Bez převzorkování a normalizace.
- Do `out\sdcard\tape\` a `out\win\tape\` je dá `tools/install_banks.py`
  (spolu s bankami DX7 a OPL). Na SD 63,5 MB (120 souborů × 0,53 MB), v RAM
  13 499 KB na sadu.
- Klávesy mezi kořeny hraje engine nejbližší nahrávkou (při shodě nižší),
  PicoFaceMT má pevné zóny po třech klávesách – na několika klávesách tedy jiná
  nahrávka (např. A#2: G#2 + 2 půltóny místo C3 − 2), transpozice stejně nejvýš
  ±2 půltóny.
- Výška: f0 v rámci ±40 centů od noty (nahrávky pásků; M300B A#4 +38, sbor B4 +35).
  **M400 Cello zní o oktávu níž** než klávesa (u nízkých kláves je základní tón
  slabý) – stejně jako sada Sonic Bloom a originál.
- Jen 12 nahrávek na pásek a smyčka ~1 s: proti úplným sadám (35 × 8 s) méně
  „živé“ – kdo má Sonic Bloom nebo jinou úplnou sadu, dá ji vedle.

### Kde vzít další vzorky

Nahrávky pásků Mellotronu a Chamberlinu jsou chráněné autorským právem – kromě
přibalených pásků CC BY se do repozitáře, `sdcard\` ani `out\sdcard\` nedávají.
Volně stažitelné sady existují (např. sady „Taijiguy“ z M400S / M4000, Sonic Bloom,
Tronsonic Expressive Tron, DecenTron), ale bez volné licence k šíření (rešerše
2026-12-10) – uživatel si sadu stáhne a nakopíruje sám; podle podmínek dané sady
jen pro vlastní použití.

Zdroje (rešerše 2026-12-15). Skoro všechny volné sady jsou stejné nahrávky
„Taijiguy“ (B. Kornowicz, M400S #500 a M4000, každá nota zvlášť, WAV 16 bit / 44,1 kHz
mono, ~7–8 s bez smyčky – přesně formát pro Tape):

| Sada | Obsah | Stažení | Podmínky |
|---|---|---|---|
| Sonic Bloom #1 | 10 nástrojů (flétny, smyčce, žesťe, dřevo, sbory), ~350 WAV, ZIP ~215 MB | https://sonicbloom.net/free-sb-mellotron-samples/ → Gumroad `sonicbloom.gumroad.com/l/DJkQ` (cena 0, e-mail) | royalty free (komentář autora), s povolením Taijiguy |
| Sonic Bloom #2 | Bassoon, Church Organ, Trombone & Trumpet, 8 Choir, Tenor & Alto Sax, Orchestra, Mixed Brass B, Italian Accordion | https://sonicbloom.net/free-sb-mellotron-samples-2/ → Gumroad `/l/zawvn` | royalty free (komentář) |
| Sonic Bloom #3 | Tenor Sax, Trombone, Trumpet, Church Pipe Organ, Vibes | https://sonicbloom.net/free-sb-mellotron-samples-3/ → Gumroad `/l/oiieg` | v hudbě volně, soubory nesmí být přeprodávány |
| DecenTron (Pianobook) | 24 presetů (Cello, MkII Violins, MkII Flute, 8 Choir, …) | https://www.pianobook.co.uk/packs/decentron/ (účet zdarma) | zdarma, s povolením autora; formát Decent Sampler – WAV uvnitř balíku |
| Taijiguy originál | MkII Flute, M400 Cello, Woodwind 2, MkII Violins, … | `leisureland.us` už neexistuje (jen Wayback Machine) | „samples are free“, autorská práva autora |

**Ověřeno 2026-12-15 (Sonic Bloom #1–#3, staženo uživatelem, `archive\banks\tape\`):**
23 nástrojů × 35 kláves G2–F5, názvy `A#2.wav` / `A#2-1.wav` / `Bassoon A#2.wav`
engine čte beze změny s výchozím `middle_c_octave = 4`; nic se nepřeskočí, úrovně
sad vyrovnané. Stačí rozbalit složky nástrojů do `tape/` (bez `__MACOSX`). Soubor
patří ke klávese Mellotronu, ne ke znějící výšce: MK2 Flute, MK2 Violins, M300A,
Trumpet a Vibes znějí o oktávu výš, Cello a Church Pipe Organ o oktávu níž než
název klávesy – stejně jako na originálu. M300B a Woodwinds mají slyšitelný brum
50/60 Hz z nahrávek. Chamberlin samostatně volně nenalezen.

Pro testy jsou **syntetické sady** z `tests/tape/make_tape_samples.py` (aditivní
syntéza, volně použitelné): `Test Flute` (názvy `Flute G#2.wav`, 48 kHz 16 bit mono),
`Test Strings` (`STR_Ab2.wav`, 44,1 kHz 24 bit stereo, 6 s – kratší než pásek),
`Test Choir` (`043.wav`, jen každá 3. klávesa – ověří transpozici).

```powershell
C:\ProgramData\anaconda3\python.exe tests\tape\make_tape_samples.py out\win\tape
```

## Model pásku

| Část | Model | Parametr (CC) |
|---|---|---|
| délka pásku | po uplynutí (1–12 s, preset 8 s) nebo na konci vzorku rychlé stažení 20 ms, hlas volný | CC 18 |
| rychlost motoru | poměr ±1 půltón (zkracuje i čas pásku, jako skutečný motor) | CC 81 (64 = jmenovitá) |
| wow | společný capstan: sinus 0,6 Hz + náhodný drift; vlastní pásek: sinus s fází a rychlostí podle klávesy (35 %); hloubka 0–1 % | CC 16 |
| flutter | sinus 9,5 Hz + šum filtrovaný na 15 Hz; vlastní pásek 30 %; 0–0,3 % | CC 17 |
| náběh hlavy | lineární rampa 1–150 ms + podladění až −1,5 % doznívající s časem náběhu | CC 73 |
| uvolnění | exponenciálně, −80 dB za 10–600 ms | CC 72 |
| nestejné ladění | pevná odchylka každé klávesy (hash čísla klávesy), 0–±25 centů | CC 82 |
| šum | bílý šum přes horní propust 400 Hz, úroveň ∝ √(součet úrovní² hrajících pásků) | CC 80 |
| saturace | Padé-tanh na součtu hlasů, drive 1–5 | CC 19 |
| tón | 2pólová dolní propust (TPT SVF, Q 0,707) 1,2–20 kHz, 127 = bez filtru | CC 74 |

Presety (charakter pásku) jsou kombinace těchto parametrů: M400 Classic, MkII
Vintage, Clean Tape, Worn Tapes, Seasick, Short Tape, Chamberlin, Slow Motor, Fast
Motor, Long Tape, Lo-Fi, Soft Attack. Velocity mění hlasitost jen v rozsahu 75–100 %.

## Soubory

- `src/synth/tape/tapecore.cpp`, `include/synth/tape/tapecore.h` – `CTapeSet`
  (sada, názvy not, načtení WAV), `CTapeCore` (hlasy, simulace pásku, presety)
- `src/synth/tapesynth.cpp`, `include/synth/tapesynth.h` – `CTapeSynth` (CSynthBase,
  FatFs, varianty = sady, displej, zátěž)
- `src/synth/granular/granularwav.cpp` – společné čtení WAV (parametr `bNormalize`)
- `sdcard/tape/README.txt` – návod pro uživatele na SD kartě
- `tests/tape/make_ccby_sets.py` – přibalené pásky CC BY z PicoFaceMT (volá
  `tools/install_banks.py`), kontrola `tests/tape/check_ccby_sets.py`
- testy: `tests/tape/` (deník `TESTS_TAPE.md`), úkoly `TODO_TAPE.md`
