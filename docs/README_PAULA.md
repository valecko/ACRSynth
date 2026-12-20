# Paula – Amiga (8364 Paula) se vzorky z modulů MOD v ACRSynth

Engine 46 (`paula`, SysEx `F0 7D 03 2E F7`). Uživatelský popis (soubory na SD,
tlačítka, MIDI, nastavení) je v `README_ACRSynth.md`, kapitola 46; tady je
vnitřní popis pro další vývoj.

## Soubory

| Soubor | Co dělá |
|---|---|
| `src/synth/paula/paulachip.cpp`, `include/synth/paula/paulachip.h` | `CPaulaChip`: 4 kanály DMA čipu Paula (z ACRComp `ChipPaula`) |
| `src/synth/paula/modbank.cpp`, `include/synth/paula/modbank.h` | `CModBank`: parser hlaviček MOD, vzorky všech modulů složky v jedné „chip RAM“ |
| `src/synth/paula/paulacore.cpp`, `include/synth/paula/paulacore.h` | `CPaulaCore`: MIDI přehrávač (hlasy, ladění, bicí), 1–4 čipy, filtry A500 a LED |
| `src/synth/paulasynth.cpp`, `include/synth/paulasynth.h` | `CPaulaSynth : CSynthBase`: varianty (složky), presety (vzorky), LCD, zátěž, limiter |
| `tests/paula/` | host test (`run_paula_test.ps1`), deník `TESTS_PAULA.md` |
| `sdcard/paula/README.txt` | co patří na SD kartu (moduly se do gitu nedávají) |
| `archive/tunes/Paula/` | 4 testovací moduly z modarchive.org (převzaté z archivu ACRComp, jen lokálně) |

## Původ kódu

Čip i parser jsou **vlastní kód uživatele** z ACRComp (`src/sound/ChipPaula.h/.cpp`,
`ModPlayer.h/.cpp`, ACRComp `TESTS_SOUND.md`, oddíl Paula a MOD), podle Amiga
Hardware Reference Manual – nic převzatého od třetích stran, proto komentáře
česky a žádný záznam v `THIRD_PARTY.md`. Ze `SoundChip.h` / `ChipUtil.h` je
převzaté jen počítání taktů (`TickClock`, 16.16) přímo do `CPaulaChip`.

Změny proti ACRComp `ChipPaula`:
- chip RAM patří volajícímu (`SetRam`), víc čipů čte stejnou paměť;
- LCH má 8 bitů místo 5 → adresa 24 bitů, RAM až 16 MB (`CModBank::MaxRam`);
- `Render` přičítá surový průměr přes takty do float bufferu; dolní propust
  A500 a filtr LED počítá `CPaulaCore` jednou na součet čipů (lineární, stejný
  výsledek, méně práce);
- počítadlo načtení LC/LEN (`GetReloads`) – přehrávač pozná dohraný vzorek bez
  smyčky (kanál po prvním bloku hraje ticho na adrese 0);
- registry se zapisují po slovech (`WriteWord`), zápis po bajtech (latch
  horního bajtu) nebyl potřeba.

Z `ModPlayer` je jen čtení hlavičky a vzorků (délky, finetune, hlasitost,
smyčka, useknutý soubor); sekvencer skladeb se nepřebírá. Navíc proti
ModPlayeru: 15vzorkové moduly Soundtrackeru (heuristika hlavičky, začátek smyčky
v bajtech) a značky vícekanálových modulů (`xCHN`, `xxCH`, `OKTA`, `CD81`) –
vzorky mají stejný formát, liší se jen šířka vzorů. `FLT8` (vzory po dvojicích
4kanálových) se nepozná a modul se přeskočí jako „Not a MOD file“.

## Čip

Každý výstupní vzorek: takty čipu za vzorek (PAL 3 546 895 Hz / kmitočet
výstupu, zlomek 16.16 se přenáší), pro každý kanál součet bajtů vzorku vážený
dobou, po kterou zněly (obdélníkový filtr proti aliasingu), × VOL. Kanály 0+3
vlevo, 1+2 vpravo. Perioda < 124 se omezí na 124 (limit DMA). DMA: zapnutí
kanálu v DMACON zachytí LC/LEN, po dohrání LEN slov se LC/LEN znovu načtou
z registrů – smyčka.

## Přehrávač (CPaulaCore)

- **Nota:** DMA kanálu vypnout, LC/LEN = celý vzorek (u smyčky do konce
  smyčky), PER, VOL, DMA zapnout a hned LC/LEN = smyčka, nebo ticho (adresa 0,
  1 slovo) – přesně jako replayer ProTrackeru.
- **Perioda** = round(428 × 2^(−(nota − base_note + finetune/8 + ohyb)/12)),
  celé číslo jako v registru. Bicí (kanál 10) bez noty a ohybu (nativní výška).
- **VOL** = round(hlasitost vzorku × velocity × CC 7 × CC 11 / 127³).
- **Hlasy:** stejná nota na stejném kanálu → tentýž hlas; jinak volný hlas
  (na straně podle CC 10, pokud je pan < 43 nebo > 85), jinak nejstarší
  (uvolněné noty držené pedálem přednostně).
- **Konec vzorku bez smyčky:** v `Render` před výpočtem – kanál načetl LC/LEN
  aspoň jednou → hlas volný (s přesností na blok).
- **Výstup:** součet čipů / 16 384 (dva kanály jedné strany naplno = 1,0),
  RC dolní propust 4 420 Hz (1. řád, vždy), filtr LED (RBJ lowpass 3 275 Hz,
  Q 0,707) běží stále, CC 80 jen přepne, který výstup se bere (bez lupnutí).
  Limiter (měkké koleno 0,75) je v `CPaulaSynth`.

## Banka (CModBank)

- RAM: 4 nulové bajty (ticho) + vzorky za sebou; vektor `int8_t`, limit 16 MB.
- Vzorek ≤ 2 B (ProTracker „1 slovo“ = prázdný) a tichý (samé nuly) se vynechá.
- Sloučení: FNV-1a dat + porovnání bajtů; stejná data i parametry → vynechá se,
  stejná data s jinou smyčkou / finetune / hlasitostí → sdílí RAM, vlastní preset.
- Hlasitost 0 v modulu → 64 (skladby nastavují hlasitost efektem Cxx, jako
  nástroj by vzorek nezněl – např. akordy ve `space_debris.mod`).
- Název presetu „<modul>: <vzorek>“, modul = jméno souboru bez `.mod` /
  `mod.`, zkrácené na 8 znaků (`CPaulaSynth`, OLED má 21 znaků i s číslem).

## Rozhodnutí

- **Limit 16 MB** na variantu místo 2 MB chip RAM: složka může mít desítky
  modulů (typicky 100–400 kB), Pi 3 má 1 GB; 2 MB by stačily jen na ~5–10
  modulů. Jednotlivý vzorek je stejně omezený formátem MOD (128 kB).
- **base_note 60:** C-2 ProTrackeru (8 287 Hz) na střed klaviatury, jako
  FastTracker 2 / OpenMPT (C-5 = 8 363 Hz). Doslovné navázání na
  `channelFrequency` z ACRComp (C-1 = 32,7 Hz → C-2 = MIDI 36) by dalo
  nativní výšku na C2 a nad ~MIDI 57 by perioda narazila na limit 124 –
  hratelné by bylo jen spodních ~3 oktáv. Proto volba `base_note`
  (36 = názvy not trackeru).
- **Bank select × 128 + program** místo „jen prvních 128“: 4 testovací moduly
  dají 61 vzorků, větší složka snadno přes 128.
- **Bicí:** okno 92 kláves (36–127) od vzorku banky/programu kanálu 10 –
  program change na kanálu 10 posune okno po vzorcích varianty.
- **Note off vypíná hned** (Paula nemá obálku); bicí vzorky bez smyčky
  dohrají (v trackeru se one-shot také neutíná).

## Zátěž

Host test: 16 hlasů (4 čipy) 0,7 % reálného času na PC (48 kHz). Na hlas a
vzorek výstupu je jeden průchod smyčkou (perioda ≥ 124 taktů > 74 taktů na
vzorek při 48 kHz) → **odhad Pi 3 pod 5 % jádra** i pro 16 hlasů. Ověřit
z logu „Render load …“ (každých 10 s s aktivními hlasy).
