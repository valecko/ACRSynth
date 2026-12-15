# Engine 40 · Ensoniq (VFX / VFX-SD / SD-1 / SD-1 32)

Engine emuluje syntezátory Ensoniq řady VFX z let 1989–1991 **i s jejich původním
firmwarem**. Model se volí jako varianta. Preset je jeden z 60 interních programů
INT0–INT9 a jeho název se čte z emulovaného displeje VFD.

| Model | Rok | Hlasy | Kmitočet OTIS | Firmware (MAME) | Vzorky |
|---|---|---|---|---|---|
| VFX | 1989 | 21 | 10 MHz → 29 762 Hz | 2.30 (`vfx230-*`), záloha 2.10b | 3 × 512 kB (`u14`–`u16`) |
| VFX-SD | 1990 | 21 | 10 MHz → 29 762 Hz | 2.00 (`vfxsd_200_*`), záloha 1.33 | 3 × 512 kB (`u57`, `u58`, `u60`) |
| SD-1 | 1990 | 21 | 10 MHz → 29 762 Hz | 3.00b (`sd1_21_300b_*`) | 3 × 512 kB + 2 × 1 MB |
| SD-1 32 | 1991 | 32 | 15,238 MHz → 29 762 Hz | 4.10 (`sd1_410_*`), záloha 4.02 | jako SD-1 |

## Jak engine funguje

Emuluje se celý stroj podle MAME, ovladač `src/mame/ensoniq/esq5505.cpp` (commit
`148ff819`):
- **CPU 68000** – Musashi z 86Box (MIT, stejný zdroj jako engine SoundScape). Druhá
  kopie má symboly přejmenované na `ens_*` (`src/synth/ensoniq/ensm68k_config.h`),
  takže se SoundScape nekoliduje.
- **ES5505 OTIS** – vzorkovací čip (Aaron Giles, BSD-3), port z `es5506.cpp`
  bez frameworku MAME (`esq_es5505.cpp`).
- **ES5510 ESP** – efektový DSP s dozvukem, chorusem a delayem (Christian
  Brunschen, BSD-3), soubor `esq_es5510.cpp`.
- **MC68681 DUART** – MIDI, časovač a panel (R. Belmont, BSD-3, `esq_duart.cpp`):
  - MIDI jde do kanálu A jako u originálu, firmware ho zpracuje sám;
  - kanál B je panel: tlačítka a VFD 2 × 40 znaků s atributy;
  - časovač DUARTu dává tik firmwaru.
- **Stroj** `CEnsoniqCore` (`ensoniqcore.cpp`) obsahuje:
  - paměťovou mapu a přerušení (IRQ1 OTIS, IRQ3 DUART s vektorem z IVR);
  - pumpu OTIS → ESP → výstup;
  - převzorkování 29 762 Hz → výstupní kmitočet polyfázovým windowed-sinc filtrem (Kaiser).

Disketa (WD1772) a sekvencer modelů SD se neemulují: řadič vrací „bez diskety“
a paměť sekvenceru je jen RAM.

### Náběh

1. Firmware nabíhá ~9 s emulovaného času. Na PC to trvá 0,22–0,33 s, na Pi 3
   odhadem 2–3 s.
2. Při prázdné NVRAM (vždy po zapnutí, NVRAM se neukládá) firmware ukáže
   `SYSTEM ERROR … REINITIALIZE / PRESS ANY KEY`. Jádro samo stiskne tlačítko
   (Increment), firmware obnoví tovární programy a počká se 3 s.
3. Pak jádro projde banky INT0–INT9: pošle program change 0, 6, … 54 a z VFD
   přečte 6 názvů na banku. Čeká, až VFD ukáže `INTn` a je 300 ms stabilní.
4. Nakonec vrátí program 0.

Náběh běží **bez ESP** (rychlejší). Přepnutí modelu tlačítkem 1 znamená nový
náběh, během něj engine hraje ticho.

## MIDI

- Firmware poslouchá na svém základním kanálu 1. Obal přemapuje všechny kanály na
  kanál 1. S `[ensoniq] channel = N` (1–16) bere jen kanál N.
- Program change vybere program INT0–INT9. Čísla nad 59 se berou dokola (modulo 60).
- Note on/off, pitch bend, aftertouch a CC zpracuje firmware: mod wheel (1),
  volume (7), sustain (64) a další podle nastavení programu.
- SysEx jde do firmwaru beze změny (SysEx Ensoniq: programy, parametry).
- Multitimbrální režim (MULTI) a sekvencer se dají ovládat jen SysExem. Panel
  stroje není přístupný.

## Ovládání

- **Varianta** (tlačítko 1) = model, jehož ROM jsou na SD (pořadí VFX, VFX-SD,
  SD-1, SD-1 32).
- **Preset** = program `INTn-m NÁZEV` (např. `INT0-6 DRAWBARS-1`).
- **Knoby:** K1 mod wheel (CC 1), K2 breath (CC 2), K3 foot (CC 4), K4 sustain
  (CC 64). F9 = hlasitost (CC 7). Zbytek nic.
- **OLED:**
  - řádek 1: banka, číslo a název programu;
  - řádek 2: model a počet znějících hlasů OTIS;
  - vpravo: úroveň výstupu.

## Nastavení `[ensoniq]`

| Klíč | Výchozí | Význam |
|---|---|---|
| `gain` | 2,0 | zesílení před soft limiterem |
| `channel` | 0 | 0 = všechny kanály, 1–16 = jen tento |
| `model` | `auto` | `vfx`, `vfxsd`, `sd1`, `sd132` nebo první dostupný |
| `effects` | `off` | ESP efekty (dozvuk, chorus, delay programu) |
| `rom_path` | `ensoniq` | složka s podsložkami modelů |

## ROM

ROM se nepřibalují (autorská práva Ensoniq / E-mu / Creative). Uživatel je
kopíruje do `ensoniq/<model>/` na SD kartě s názvy jako v sadách MAME `vfx`,
`vfxsd`, `sd1` a `sd132`; seznam souborů je v `sdcard/ensoniq/README.txt`.
- Engine kontroluje jen velikost souborů: firmware 64 nebo 128 kB, vzorky 512 kB
  nebo 1 MB. CRC zapíše do logu jen při ladění.
- Chybí-li ROM všech modelů, engine zůstane v menu jako `Missing Ensoniq ROMs`
  (`ROMs -> ensoniq/<mod>/`).
- Archiv a CRC: `archive/roms/ensoniq/README.md`.

`u15.bin` (a stejné `u35`, `u58`) má ve všech sadách MAME CRC `c0055975`, ovladač
MAME čeká `a7deec02`. Zvuk je přesto v pořádku: test ladění a programů prošel.

## Co je nedokonalé

- MAME vede všechny čtyři modely jako `MACHINE_IMPERFECT_SOUND`: ES5510 a filtry OTIS
  nejsou ověřené proti hardwaru.
- **ESP je drahý.** Interpretuje se po instrukcích (90 instrukcí na vzorek).
  - Na PC stojí ~10 % reálného času navíc a celou zátěž zhruba ztrojnásobí.
  - Proto je výchozí `effects = off`: programy hrají „suché“, bez dozvuku a chorusu.
  - Optimalizace je v TODO.
- Disketa a sekvencer (modely SD) chybí. Programy z disket se dají nahrát jen
  SysExem.
- NVRAM se neukládá: po každém startu jsou v paměti tovární programy.
- Nejsou analogové výstupní filtry ani DAC původního stroje.
- KT-76 (stejná architektura, ESP2) je odložen.

## Zátěž

Měřeno host testem `tests/ensoniq` v Dockeru na PC (x86, jedno vlákno, % reálného
času). Hodnoty kolísají, protože hostitele sdílejí další sessions.

| Model | ESP vyp., 1 nota / akord 8 not | ESP zap., 1 nota / akord 8 not |
|---|---|---|
| VFX | 4,8 % / 4,9 % | 14,6 % / 16,3 % |
| VFX-SD | 4,7 % / 4,9 % | 12,6 % / 14,9 % |
| SD-1 | 5,3 % / 5,5 % | 16,5 % / 22,9 % |
| SD-1 32 | 6–15 % / 8–20 % | 22,7 % / 29,3 % |

**Odhad pro Pi 3** (poměr PC : Pi ≈ 1 : 7–8 jako u enginu SID):
- bez ESP 35–65 % jednoho jádra, to je proveditelné;
- s ESP 100–230 %, to je nereálné bez optimalizace ESP.

**Na desce neověřeno.**

## Soubory

| Soubor | Obsah |
|---|---|
| `include/synth/ensoniqsynth.h`, `src/synth/ensoniqsynth.cpp` | obal `CEnsoniqSynth`: ROM, modely, MIDI, limiter, zátěž, OLED |
| `include/synth/ensoniq/ensoniqcore.h`, `src/synth/ensoniq/ensoniqcore.cpp` | stroj, náběh, VFD, presety, převzorkování |
| `include/synth/ensoniq/esqemu.h`, `src/synth/ensoniq/esq_*.cpp` | porty ES5505, ES5510, MC68681 z MAME |
| `src/synth/ensoniq/ensemu_m68k*.c`, `ensm68k_config.h` | Musashi z 86Box s přejmenovanými symboly |
| `sdcard/ensoniq/README.txt` | co nakopírovat na SD |
| `tests/ensoniq/` | host test, kontrola aarch64, disassembler firmwaru |

## Licence

- **Porty z MAME:** BSD-3-Clause. Autoři: Aaron Giles (ES5505), Christian Brunschen
  (ES5510), R. Belmont, Joseph Zbiciak (MC68681), R. Belmont, Parduz (esq5505,
  esqpanel, esqvfd).
- **Musashi:** MIT (Karl Stenerud, přes 86Box). Softfloat sdílený se SoundScape.
- **Vlastní kód:** GPLv3+ (jako ACRSynth).
- **ROM:** nejsou volně šiřitelné.
