# Engine 37 · Pd (Pure Data, libpd)

Engine hraje **vlastní patche Pure Data** (`.pd`) ze SD karty. Pd běží přes
**libpd** 0.16.1 s jádrem **pure-data 0.56-5** (obojí BSD-3-Clause, Miller
Puckette a další, libpd Peter Brinkmann a další). Jádro Pd je přeložené beze
změny, bez GUI a bez externals: patch smí používat jen **vanilla objekty**.

- SysEx výběru enginu: `F0 7D 03 25 F7`, `default_synth = pd`.
- **Varianta** = banka = podsložka `pd/` (tlačítko 1, menu).
- **Preset** = patch = soubor `*.pd` v bance, název = jméno souboru bez `.pd`.
- **Program change** (libovolný kanál) přepne patch v bance, nad počtem patchů
  dokola (PC 0 = první patch). Do patche se nepošle, `[pgmin]` ho nedostane.
- Při přepnutí patche se předchozí patch zavře (držené noty se uvolní) a nový
  se otevře s `loadbang`.

## Složky na SD kartě

```
pd/
  synth/            banka "synth"
    poly_saw.pd     preset
    fm_bell.pd      preset
    pad_reverb.pd   preset
    _subvoice.pd    abstrakce (začíná "_": není preset)
    _fmvoice.pd
  drums/
    drums.pd
  lib/              sdílené abstrakce pro všechny patche (není banka)
    rev3~.pd        dozvuk z pure-data/extra (beze změny)
    LICENSE.txt     licence Pure Data
```

- Banky se řadí podle názvu, patche v bance také. Max. 32 bank, 128 patchů v bance.
- Soubory a složky začínající `_` nebo `.` se přeskakují (abstrakce, skryté).
- Složka `lib` je cesta k abstrakcím (Pd „search path“): objekt `[rev3~]` v patchi
  najde `pd/lib/rev3~.pd`. Abstrakce ve složce banky má přednost.
- Klíče `[pd]` v `mt32-pi.cfg`: `gain` (1,0), `path` (`pd`), `bank` a `patch`
  (výchozí banka a patch podle názvu; prázdné = první).
- Soubor, který nezačíná `#N canvas`, se nepovažuje za patch (`not a Pd patch`
  v logu) a přeskočí se.
- Bez banky s patchem je engine v menu nedostupný: `No Pd patches`
  (`.pd patches -> pd/<bank>/`). Když žádný patch nejde otevřít: `No valid Pd patch`.

## Jak psát patche

Patch se dá vytvořit a vyzkoušet v desktopovém Pure Data (vanilla 0.56) a pak
zkopírovat na SD kartu.

**Výstup:** `[dac~ 1 2]` (levý, pravý). Vstup zvuku (`adc~`) je ticho.
Vzorkovací kmitočet určuje engine (`[samplerate~]`), blok je 64 vzorků.

**MIDI vstup** (všechny kanály, kanál 1–16 jako v Pd):

| Objekt | Co dostane |
|---|---|
| `[notein]` | note on / off (note off = velocity 0) |
| `[ctlin]`, `[ctlin 20]` | control change (číslo, hodnota, kanál) |
| `[bendin]` | pitch bend **0–16383**, střed 8192 |
| `[touchin]`, `[polytouchin]` | aftertouch kanálu / noty |
| `[midiin]` | syrové bajty všech zpráv (kromě program change, který přepíná patch) |
| `[sysexin]` | SysEx (kromě SysExů ACRSynth `F0 7D …`) |

- **Knoby** MIDI klávesnice K1–K8 posílají **CC 20–27**, táhla F1–F8 **CC 70–77**
  (beze změny): význam si určí patch přes `[ctlin]`. **F9 = CC 7** = hlasitost
  enginu (engine ji uplatní sám, patch ji dostane také).
- Výchozí hodnoty parametrů nastav v patchi přes `[loadbang]`: knoby pošlou
  hodnotu až při pohybu.
- **CC 120 / 123** (all sound off / all notes off): engine pošle patchi note off
  pro všechny držené noty, takže polyfonie s `[poly]` se uvolní i bez ošetření v
  patchi. Při přepnutí patche a při „all sound off“ jde navíc CC 64 = 0.
- Polyfonie: `[notein]` → `[poly 8 1]` → `[pack 0 0 0]` → `[clone -s 1 _hlas 8]`
  (viz `synth/poly_saw.pd`). Hlas jako abstrakce se jménem začínajícím `_`.
- Hlasitost: výstup projde měkkým limiterem (koleno 0,75), špičky drž pod 1,0.
  Zesílení `[pd] gain`.
- Výpisy `[print]` a chyby Pd jdou do logu (sériová linka / log ve Windows). Na
  OLED se za názvem banky ukáže `E<n>`, když n objektů nešlo vytvořit.

**Co nefunguje** (Pi bez operačního systému):
- **externals** (`.pd_linux`, `.dll`), `[declare -lib]`;
- `[readsf~]`, `[writesf~]` (potřebují vlákna) – vzorky čti přes `[soundfiler]`
  do `[array]`, to funguje;
- síť: `[netsend]`, `[netreceive]`, `[oscformat]` přes síť, GUI;
- `[file glob]`, `[file delete]` rekurzivně, `[pd~]`;
- `[adc~]` (vstup zvuku), `[midiout]`/`[noteout]` (výstup MIDI se zahazuje).
GUI objekty (`[hsl]`, `[tgl]`, `[nbx]` …) se vytvoří a fungují jako ovladače bez
okna (hodnotu jim lze poslat zprávou).

## Demo patche

Vlastní dílo ACRSynth (`tests/pd/make_demo_patches.py` je generuje, licence jako
ACRSynth), `rev3~.pd` je z pure-data (BSD-3).

| Patch | Co to je | Knoby |
|---|---|---|
| `synth/poly_saw` | subtraktivní syntezátor, 8 hlasů, 2 rozladěné pily → `vcf~` | K1 cutoff, K2 rezonance, K3 náběh, K4 uvolnění, K5 rozladění |
| `synth/fm_bell` | 2-operátorová FM, index s vlastní doznívající obálkou | K1 poměr, K2 index, K3 doznění indexu, K4 uvolnění, K5 náběh |
| `synth/pad_reverb` | pomalý pad (hlas `_subvoice`) + dozvuk `rev3~` | K1–K5 jako poly_saw, K6 podíl dozvuku, K7 délka dozvuku |
| `drums/drums` | bicí: kick 35/36, snare 38/40, hihat zavřený 42/44 a otevřený 46 | K1 doznění kicku, K2 ladění kicku, K3 doznění snare, K4 doznění hihatu |

Všechny patche reagují na pitch bend ±2 půltóny (kromě bicích).

## Zátěž

PC (x86-64, Docker, host test `tests/pd`, minimum z 5 opakování), ms CPU na 1 s
zvuku při 48 kHz:

| Patch | ms / 1 s |
|---|---|
| poly_saw, 8 hlasů | 7,8 |
| fm_bell, 8 hlasů | 5,1 |
| pad_reverb, 8 hlasů + rev3~ | 13,3 |
| drums, šestnáctinové noty | 1,8 |

Pd počítá celý patch i bez not (každá instance hlasu v `[clone]` běží stále). Na
Pi 3 zatím neměřeno; engine každých 10 s zapíše zátěž do logu.

## Port na Circle

- Jádro Pd se překládá beze změny, seznam souborů je v `libpd.mk` (jako
  `PD_FILES` v Makefile libpd). Zdroje stahuje `docker/fetch_libpd.sh`
  (libpd `ba0dc63`, pure-data `f009fd8`).
- Newlib v Circle nemá sockety, vlákna, `glob`, `nftw` a další funkce POSIX:
  hlavičky doplňuje `include/pdcompat/`, funkce `src/synth/pd/pdcompat.c` (jen
  vracejí chybu nebo nic nedělají). Soubory čte Pd přes `open()`/`read()`, na
  Pi je převede newlib z circle-stdlib na FatFs (cesty `SD:pd/<banka>`).
- Pd je jedno globální jádro, MIDI i render běží pod zámkem enginu.
- Podrobnosti: `ACRSynth_internals.md`, testy `TESTS_PD.md`, úkoly `TODO_PD.md`.
