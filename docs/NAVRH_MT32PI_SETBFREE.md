# Návrh: setBfree jako třetí engine v mt32-pi (Raspberry Pi 3)

Zdroje (staženo 2026-12-05):
- mt32-pi `075b528` (2025-02-04), `archive/src/mt32-pi/mt32-pi/`, GPLv3+
- setBfree `39a2106` (2026-11-19), `archive/src/setbfree/setBfree/`, GPLv2+

Srovnání Beatrix a setBfree je v `SROVNANI_BEATRIX_SETBFREE.md`.

## Jak je mt32-pi postavené (co se nás týká)

- **Jádra CPU** (`CMT32Pi::Run`): core 0 = MainTask (MIDI, události, tlačítka),
  core 1 = UI (LCD), core 2 = AudioTask, core 3 je volné.
- **AudioTask** volá `m_pCurrentSynth->Render(float* stereo interleaved, nFrames)`
  a převádí výsledek na 24 bit pro I2S/PWM/HDMI. Výchozí nastavení je 48 kHz
  a chunk 256 vzorků.
- **Rozhraní syntezátoru** `CSynthBase` (`include/synth/synthbase.h`):
  `Initialize`, `HandleMIDIShortMessage(u32)`, `HandleMIDISysExMessage`, `IsActive`,
  `AllSoundOff`, `SetMasterVolume(u8)`, `Render(s16*)`, `Render(float*)`,
  `ReportStatus`, `UpdateLCD`. Souběh MIDI (core 0) a renderu (core 2) se
  hlídá spinlockem `m_Lock`.
- **Výběr enginu**: `enum class TSynth { MT32, SoundFont }` v `synth/synth.h`.
  Používají ho `SwitchSynth()`, tlačítko 1 (přepínání mezi dvěma enginy),
  tlačítko 2 (další ROM / SoundFont), custom SysEx `SwitchSynth`, MiSTer
  (`control/mister.cpp`) a `default_synth` v `config.def` (`ENUM_SYSTEMDEFAULTSYNTH`
  v `config.h`).
- **Konfigurace**: makra `CFG(...)` v `include/config.def` → `mt32-pi.cfg` na SD
  (parser inih).
- **Build**: `Makefile` sestaví circle-stdlib (Circle + newlib), Munt a FluidSynth
  jako statické knihovny (CMake + toolchain). `Kernel.mk` pak přeloží `src/*.cpp`
  s **`-Werror -Wextra`** a slinkuje to. Výchozí `BOARD=pi3-64`.
- Soubory: newlib v circle-stdlib mapuje `fopen` na FatFs, takže `fopen("SD:/...")`
  funguje (FluidSynth to tak používá).

## Napojení setBfree

### 1. Knihovna `libsetbfree.a` (jako Munt/FluidSynth)

Kvůli `-Werror` v `Kernel.mk` setBfree **nepřekládat jako součást kernelu**, ale
jako samostatnou statickou knihovnu s vlastními příznaky (`-Ofast`, CPU flags
z `Config.mk`). V `Makefile` přibude cíl `setbfree` (malý `Makefile` nebo
`CMakeLists.txt` v `external/setbfree-build/`).

Soubory z setBfree:

| Přeložit | Vynechat |
|---|---|
| `src/tonegen.c`, `src/vibrato.c`, `src/midi.c`, `src/program.c`, `src/pgmParser.c`, `src/cfgParser.c`, `src/state.c` | `src/main.c` (JACK), `src/midi_aseq.c` (ALSA), `src/midnam.c`, `src/memstream.c` (newlib má `open_memstream`) |
| `b_overdrive/overdrive.c`, `b_reverb/reverb.c`, `b_whirl/whirl.c`, `b_whirl/eqcomp.c` | `b_conv` (C++ konvoluce), všechny `lv2.c`, `ui/`, `robtk/`, `pugl/`, `b_synth/textures/` |

Nutné úpravy setBfree (držet jako patch `patches/setbfree-circle.patch`, stejně
jako mt32-pi patchuje FluidSynth):
- `LOCALEGUARD_START/END` (`setlocale`) → prázdná makra.
- Ladicí `fopen` v `tonegen.c` a `vibrato.c` jsou jen pod debug podmínkami. Ověřit,
  případně vyřadit.
- Globální `double SampleRateD` (definuje ho `main.c` a `lv2.c`) definovat
  v našem obalu.
- `#define _XOPEN_SOURCE 700` a podobné hlavičky ověřit vůči newlib.
- `pthread.h` v `midi.c` a `program.c` je jen include. Circle-stdlib ho nemá,
  takže include odstranit nebo dodat prázdnou hlavičku.

### 2. Třída `CHammondSynth : public CSynthBase`

`include/synth/hammondsynth.h`, `src/synth/hammondsynth.cpp`. Vzor je
`b_synth/lv2.c` (`instantiate` → `allocSynth` → `initSynth`, `synthSound`).

- **Initialize()**: `calloc b_instance` → `allocSynth` (alokace tonegen, whirl,
  reverb, preamp, midicfg, progs, state). Pak volitelně
  `parseConfigurationFile(inst, "SD:/hammond/default.cfg")`
  a `loadProgrammeFile(progs, "SD:/hammond/default.pgm")`, chybějící soubory
  nevadí. Nakonec `initSynth(inst, m_nSampleRate)`.
- **HandleMIDIShortMessage(u32)**: rozložit na 1–3 bajty → `parse_raw_midi_data()`
  pod `m_Lock` + `CSynthBase::HandleMIDIShortMessage` (MIDI monitor pro LCD).
- **HandleMIDISysExMessage**: setBfree SysEx nepoužívá, ignorovat.
- **Render(float*, n)**: pod `m_Lock` dělit `n` po blocích `BUFFER_SIZE_SAMPLES` (128)
  jako `synthSound()`: `oscGenerateFragment` → `preamp` → `reverb` →
  `whirlProc3` (nebo `whirlProc2` pro přímý L/R mix). Výstup prokládat do L/R
  a vynásobit master volume. `Render(s16*)` = float render + převod.
- **IsActive()**: tonegen má počet aktivních oscilátorů a kláves. Je ale potřeba
  počítat s doznívajícím reverbem a Leslie, jinak power-save utne dozvuk. Zvážit
  i krátké „hold“ okno po poslední klávese.
- **AllSoundOff()**: `oscKeyOff` pro všechny klávesy všech manuálů (nebo MIDI
  panic přes `parse_raw_midi_data` s CC 123).
- **SetMasterVolume(u8)**: výstupní gain 0–100.
- **UpdateLCD()**: 9 sloupců = táhla horního manuálu (0–8), pod tím Leslie
  slow/fast/stop a perkuse/vibrato. Na grafickém SSD1306 to bude vypadat
  přirozeně.
- **ReportStatus()**: název aktuálního programu (`pgm`).

### 3. Změny v mt32-pi

| Soubor | Změna |
|---|---|
| `include/synth/synth.h` | `TSynth::Hammond` |
| `include/config.h` | `ENUM(Hammond, hammond)` v `ENUM_SYSTEMDEFAULTSYNTH` |
| `include/config.def` | nová sekce `[hammond]`: `gain`, `upper_channel`, `lower_channel`, `pedal_channel`, `config_file`, `program_file`, `overdrive`, `reverb_mix`, `leslie` (on/off) |
| `include/mt32pi.h`, `src/mt32pi.cpp` | `m_pHammondSynth`, `InitHammondSynth()`, `SwitchSynth` se třemi enginy, tlačítko 1 cyklicky MT-32 → SoundFont → Hammond, tlačítko 2 v režimu Hammond = další program (preset) nebo Leslie slow/fast, výchozí synth, AllSoundOff při výpadku |
| `src/control/mister.cpp` | MiSTer zná jen MT-32/SoundFont, Hammond tam zatím nemapovat |
| `include/zoneallocator.h` | volitelně `TZoneTag::SetBfree` pro alokace |
| `Kernel.mk`, `Makefile` | objekt `src/synth/hammondsynth.o`, `INCLUDE` na setBfree, `EXTRALIBS += libsetbfree.a`, cíl `setbfree` |
| `sdcard/mt32-pi.cfg` | dokumentovaná sekce `[hammond]`, `default_synth = hammond` |
| `sdcard/hammond/` | `default.cfg`, `default.pgm`, `popular.pgm` ze setBfree (+ vzory pro klávesnice) |
| `.gitmodules` | `external/setBfree` jako submodul (místo kopie zdrojů) |

### 4. Výkon na Pi 3

- Render běží na core 2 stejně jako u ostatních enginů. Core 3 zůstává volné
  pro případné rozdělení (např. whirl + reverb na core 3 s jednoblokovým
  zpožděním), ale nejdřív měřit.
- Měření: čas `Render()` vůči rozpočtu chunku (`chunk_size` 256 vzorků = 128
  stereo rámců při 48 kHz = 2,67 ms),
  logovat maximum a průměr. Scénáře: 10 kláves s plnými táhly, perkuse, vibrato C3,
  Leslie fast, overdrive zapnutý.
- Když výkon nestačí:
  1. vypnout overdrive (výchozí stav),
  2. snížit přeslechy (`osc.*` jako `osc-noxtalk.cfg`),
  3. `audio.sample_rate = 44100` nebo 32000,
  4. přesunout whirl na core 3.
- Build `pi3-64` (AArch64) je výchozí a pro float DSP výhodnější než 32bit.

### 5. Postup a ověření

1. **Ve Windows bez desky**: přeložit jádro setBfree s vynechanými soubory a malým
   testovacím `main` (MSVC nebo MinGW). Zahrát akord přes `parse_raw_midi_data`
   a uložit WAV. Tím se ověří, že knihovna je nezávislá na OS.
2. Přidat `CHammondSynth` a úpravy mt32-pi, přeložit toolchainem
   `aarch64-none-elf` (Arm GNU Toolchain; ve Windows nejlépe přes WSL nebo
   MSYS2, kvůli `configure` v circle-stdlib).
3. Na desce: MIDI přes GPIO/USB, výstup přes hat (I2S), měření zátěže, LCD.
4. Přepínání enginů tlačítkem, SysEx a `default_synth`.

## Hardware a ovládání (podle uživatele, `mt32-pi.cfg`)

- **Výstup**: `output_device = i2s`, DAC Burr-Brown (PCM510x) na hatu, 48 kHz,
  `chunk_size = 256` (128 rámců = 2,67 ms → rozpočet renderu je 2,67 ms,
  což přesně odpovídá jednomu bloku setBfree 128 vzorků).
- **MIDI**: DIN MIDI IN na hatu (GPIO UART 31250 Bd).
- **Displej**: `ssd1306_i2c` 128×32, `rotation = inverted`.
- **Tlačítka**: `simple_buttons` (4 tlačítka). Hammond je ale ovládán z MIDI.
- **MIDI kanál**: jeden kanál se **splitem** (pedál / dolní / horní).
- **Ovládání**: vše z MIDI kontroleru (táhla, tlačítka). Na hatu nic.

### Důsledky pro implementaci

- **Split**: setBfree ho má (`setKeyboardSplitMulti`, v programu `keysplitlower`
  a `keysplitpedals`, transpozice `trssplit*`). Výchozí body splitu dát do
  `[hammond]` v `mt32-pi.cfg` (`split_pedals`, `split_lower`) a nastavit je při
  startu. Programy `.pgm` je mohou přepsat.
- **CC na jednom kanálu**: setBfree mapuje CC podle kanálu (tabulka A = horní,
  B = dolní, C = pedál). Při jednom kanálu chodí všechno do tabulky A. Táhla
  dolního manuálu a pedálu je proto potřeba namapovat na **jiná čísla CC
  v tabulce horního manuálu**:
  `midi.controller.upper.<cc>=lower.drawbar16` atd. Funkce jsou v `ccFuncNames[]`
  v `src/midi.c`. Výchozí mapování (`midiPrimeControllerMapping`): táhla
  CC 70–78, Leslie CC 1 (preset) a CC 64 (sustain = přepnout), perkuse CC 80–83
  a 66, vibrato CC 95, reverb CC 91, hlasitost CC 7 a 11.
- **Mapa pro vaši klávesnici**: soubor `SD:/hammond/default.cfg` s řádky
  `midi.controller.upper.<cc>=<funkce>`. Potřebuji vědět, jaká CC posílají
  táhla a tlačítka (typ klávesnice nebo výpis z MIDI monitoru).
- **Přepnutí na Hammond z MIDI**: mt32-pi má custom SysEx `SwitchSynth`
  (`F0 7D 03 <synth> F7`). Hammond dostane hodnotu 2. Tlačítko na klávesnici
  pak může poslat tento SysEx, pokud to klávesnice umí. Jinak `default_synth = hammond`.
- **Program change** vybírá preset setBfree (`.pgm`, 128 presetů). mt32-pi
  ho v režimu Hammond nesmí zachytit pro sebe.
- **LCD 128×32**: 9 sloupců táhel horního manuálu přes celou výšku, vpravo
  písmena stavu (Leslie S/F/0, perkuse, vibrato V1–C3).

## Ověření ve Windows (2026-12-05)

`wintest/` přeloží jádro setBfree (11 souborů C beze změny z `archive/`)
pomocí MSVC 2017 x64. Chybějící POSIX hlavičky dodává `wintest/compat/`.
Test `hammond_wav_test.exe` posílá MIDI přes `parse_raw_midi_data()` a ukládá
`hammond_test.wav` (18 s).

- Jádro funguje bez JACK, LV2 a vláken. Vstup je jen MIDI bajty, výstup je float.
- Render na desktopu: průměr ~65 µs na blok 128 vzorků (~2,5 % reálného času).
  Jednotlivé špičky 1,2–3,3 ms se mezi běhy liší, jde o plánovač Windows.
  Na Pi 3 (A53 1,2 GHz) odhaduji 10–15× pomalejší běh, tedy ~25–40 % rozpočtu.
  Změřit na desce.
- **Výstupní úroveň**: 10 kláves s táhly 888888888 přebudí výstup (peak > 0 dBFS).
  Akord 4 kláves s 886000000 má −17 dB RMS a peak 0,55. V `CHammondSynth` proto
  potřebujeme výchozí `gain` kolem 0,5 a měkký limiter před převodem na 24 bit.
- CC táhel jsou obrácené (0 = táhlo naplno, 127 = zasunuté), stejně jako u
  skutečných táhel. Na klávesnici s fadery jde směr otočit pro každé CC zvlášť
  znakem `-` na konci názvu funkce, např.
  `midi.controller.upper.70=upper.drawbar16-` (`parseCCFlags` v `src/midi.c`).

## Stav implementace (2026-12-05)

- Kód: kořen repozitáře ACRSynth je fork mt32-pi (do 2026-12-06 to byla pracovní
  kopie `mt32-pi-hammond/`, větev `hammond`), `core.autocrlf=false`.
  setBfree je submodul `external/setBfree` (`39a2106`).
- Překlad: Docker Desktop (disk na `D:\Docker`), obraz `mt32pi-build` z
  `docker/Dockerfile` (Ubuntu 22.04 + Arm GNU Toolchain 11.3.rel1 aarch64-none-elf,
  jako v CI mt32-pi). Prostředí pro build je ve svazku `mt32pi-work`.
  - `docker/build_baseline.sh` přeloží původní mt32-pi (`out/kernel8_baseline.img`)
  - `docker/build_hammond.sh` zkopíruje zdroje z kořene repozitáře do svazku a přeloží
    (`out/kernel8.img`, log `out/build_hammond.log`). Spuštění z kořene:
    `docker run --rm -v mt32pi-work:/work -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\out:/out" mt32pi-build sh /src/docker/build_hammond.sh`
    (ověřeno po přesunu do ACRSynth 2026-12-06: 0 varování, kernel 586 217 B gzip)
  - `docker/check_setbfree.sh` kontroluje implicitní deklarace v setBfree na aarch64
- Hotovo: `libsetbfree.a` (`setbfree.mk`), `CHammondSynth`, `TSynth::Hammond`,
  `default_synth = hammond`, sekce `[hammond]`, tlačítko 1 přepíná enginy
  MT-32 → SoundFont → Hammond, SysEx `F0 7D 03 02 F7`, hlasitost, LCD
  (9 táhel + Leslie/perkuse/vibrato), měkký limiter, `IsActive` s 1 s dozvukem.
- Balíček SD: `out/sdcard/` (kernel8.img, `config/mt32-pi.cfg` uživatele + `[hammond]`,
  `default_synth = hammond`, `split_lower = 60`, `hammond/default.cfg|pgm`).
- **Neověřeno na desce**: zvuk, zátěž CPU, LCD, split, načtení souborů z SD.

## Stav – engine DX7 (Synth_Dexed, 2026-12-06)

- Kandidát č. 1 zrealizován jako 4. engine: `CDexedSynth`
  (`src/synth/dexedsynth.cpp`), Synth_Dexed jako submodul `external/Synth_Dexed`
  (`e3f524c`), `default_synth = dexed`, sekce `[dexed]` (viz `ACRSynth_changes.md`).
- Jeden hlasový generátor (16 not, mono), banky `.syx` ze `SD:dexed`, program
  change / bank select, tlačítko 2 = další banka, SysEx DX7 (hlas, banka, parametry).
- Implementační podrobnosti v `ACRSynth_internals.md`, testy v `TESTS_DEXED.md`,
  úkoly v `TODO_DEXED.md`.
- Build v Dockeru: 0 varování, kernel 616 481 B gzip. Render na PC (Docker, g++) OK.
- **Neověřeno na desce.** Enginy se zatím pořád inicializují všechny při startu
  (výběr z menu s inicializací jen vybraného enginu je v `TODO_ACRSynth.md`).

## Stav – engine OPL3 (ymfm, 2026-12-06)

- Kandidát č. 2 zrealizován jako 5. engine: `COPL3Synth` + jádro `COPLMidi`
  (`src/synth/opl3/`), ymfm jako submodul `external/ymfm` (`81aec25`),
  `default_synth = opl3`, sekce `[opl3]`.
- General MIDI s bankou DMX GENMIDI (`.op2`); vestavěná DMXOPL3 (MIT), vlastní
  banka ze `SD:opl3/GENMIDI.op2`. 18 hlasů, bicí na kanálu 10.
- Build v Dockeru: 0 varování, kernel 633 263 B gzip. Test na PC OK
  (`TESTS_OPL3.md`), úkoly v `TODO_OPL3.md`. **Neověřeno na desce.**

## Stav – engine MiniSynth (MiniSynth Pi, 2026-12-06)

- Kandidát č. 3 (část) zrealizován jako 6. engine: `CMiniSynthSynth` + jádro
  `CMiniSynthCore` (`src/synth/minisynth/`), MiniSynth Pi jako submodul
  `external/minisynth` (`b8bfff3`), `default_synth = minisynth`, sekce `[minisynth]`.
- Moduly MiniSynth Pi beze změny, vlastní správce hlasů (jedno jádro, výchozí
  8 hlasů), 48 patchů ze `SD:minisynth`, 6 ukázkových přibaleno.
- Build v Dockeru: 0 varování, kernel 647 029 B gzip. Test na PC OK
  (`TESTS_MINISYNTH.md`), úkoly v `TODO_MINISYNTH.md`. **Neověřeno na desce.**

## Stav – engine Open303 (2026-12-06)

- Kandidát č. 3 (druhá část) zrealizován jako 7. engine: `COpen303Synth` + jádro
  `COpen303Core` (`src/synth/open303/`), Open303 (MIT) jako submodul
  `external/open303` (`313bf0d`), `default_synth = open303`, sekce `[open303]`.
- Jednohlasý TB-303: slide přes legato, accent přes velocity, 6 vestavěných
  presetů, CC pro cutoff, rezonanci, envelope mod, decay, accent a tvar vlny.
- Build v Dockeru: 0 varování, kernel 664 482 B gzip. Test na PC OK
  (`TESTS_OPEN303.md`), úkoly v `TODO_OPEN303.md`. **Neověřeno na desce.**

## Stav – engine Plaits (2026-12-06)

- Kandidát č. 4 zrealizován jako 8. engine: `CPlaitsSynth` + jádro `CPlaitsCore`
  (`src/synth/plaits/`), Plaits a stmlib (MIT) jako submoduly `external/eurorack`
  a `external/stmlib`, `default_synth = plaits`, sekce `[plaits]`.
- Polyfonní (výchozí 4 hlasy, drahé modely 2), všech 24 modelů Plaits 1.2,
  gate → TRIG, velocity → LEVEL, CC pro harmonics/timbre/morph/decay/LPG.
- Build v Dockeru: 0 varování, kernel 793 842 B gzip. Test na PC OK
  (`TESTS_PLAITS.md`), úkoly v `TODO_PLAITS.md`. **Neověřeno na desce.**

## Stav – engine AMY (2026-12-06)

- Kandidát č. 4 (druhá část) zrealizován jako 9. engine: `CAmySynth` + jádro
  `CAmyCore` + C vrstva `amyglue.c` (`src/synth/amy/`), AMY (MIT) jako submodul
  `external/amy`, `default_synth = amy`, sekce `[amy]`.
- Multitimbrální: Juno-6 na kanálu 1, DX7 na 2, bicí na 10 (výchozí syntezátory
  AMY), převzorkování 44,1 → 48 kHz.
- Build v Dockeru: 0 varování, kernel 1 172 607 B gzip (2,66 MB v paměti) –
  kvůli tomu zvýšen `KERNEL_MAX_SIZE` Circle na 8 MB (už Plaits byl nad 2 MB).
  Test na PC OK (`TESTS_AMY.md`), úkoly v `TODO_AMY.md`. **Neověřeno na desce.**
- Tím jsou všichni kandidáti z průzkumu kromě Mini-JV880 (vyžaduje ROM) hotoví.

## Stav – engine JV-880 (Mini-JV880, 2026-12-07)

- Zrealizován jako volitelný 10. engine: `CJV880Synth` + jádro `CJV880Core`,
  Mini-JV880 jako submodul `external/mini-jv880`, jen při buildu `JV880=1`
  (licence Nuked-SC55 není slučitelná s GPLv3 – kernel s JV-880 nešířit).
- ROM uživatele (`archive\roms\jv880\`, na SD `jv880/`), ROM2 v1.0.0, tovární
  inicializace NVRAM emulovanými tlačítky.
- Test na PC OK (`TESTS_JV880.md`). **Hlavní riziko: výkon na Pi 3** – emulace
  stojí na PC 0,23 s CPU na 1 s zvuku; Mini-JV880 rozkládá MCU a PCM na dvě jádra.

## Stav – engine Pd (libpd, 2026-12-11)

- Engine 37 `pd`: Pure Data přes libpd 0.16.1 (pure-data 0.56-5, BSD-3), hraje
  patche `.pd` ze SD (`pd/<banka>/`). Jádro Pd beze změny, chybějící POSIX
  funkce newlib doplňují `include/pdcompat` a `src/synth/pd/pdcompat.c`.
- Ověřeno: host test `tests/pd`, kontrola překladu aarch64, Windows build.
  **Pi 3 neověřen**, viz `TODO_PD.md`.

## Kandidáti na další enginy (průzkum 2026-12-06)

Enginy **neběží souběžně**. Engine se vybírá tlačítkem z menu a teprve pak se
celý inicializuje. Přepnutí není časově kritické a aktivní engine má pro sebe
celý výkon i celou RAM Pi 3 (1 GB).
Podmínky: přenositelné C/C++ bez OS (Circle), licence slučitelná s GPLv3.

| Pořadí | Engine | Co to je | Licence | Poznámky |
|---|---|---|---|---|
| 1 ✓ | **MiniDexed / Synth_Dexed** | FM à la Yamaha DX7, až 8 hlasových generátorů (TG) | GPLv3 | **Hotovo 2026-12-06** (1 TG), viz Stav výše. https://github.com/probonopd/MiniDexed |
| 2 ✓ | **OPL2/OPL3** (ymfm nebo Nuked-OPL3) | Yamaha OPL, zvuk AdLib/SoundBlaster | ymfm BSD-3, Nuked-OPL3 LGPL-2.1 | Pro DOSové uživatele mt32-pi přirozený doplněk (dnes jen SoundFont imitace). ymfm už je v ACRComp. Nutná vrstva MIDI→OPL + banka nástrojů (GENMIDI/OP2, WOPL). |
| 3 ✓ | **MiniSynth Pi** (rsta2) | polyfonní virtuálně analogový syntezátor | GPLv3 | Psaný přímo pro Circle, malý. https://github.com/rsta2/minisynth |
| 3 ✓ | **Open303** | emulace basového syntezátoru TB-303 | MIT (ověřeno) | Jádro v C++ nezávislé na platformě, existuje port pro ESP32. Jen jednohlasý. https://sourceforge.net/projects/open303 |
| ✓* | **Mini-JV880** (giulioz) | emulace ROMpleru Roland JV-880 | ověřit | Pod Circle na Pi 3B běží, ale na hraně výkonu (32 kHz, hlášené výpadky zvuku). Vyžaduje originální ROM Roland – nelze distribuovat, uživatel si ji nahraje sám. |
| 4 ✓ | **Plaits** (Mutable Instruments, 2018; předchůdce **Braids** 2013) | „makrooscilátor“ pro Eurorack: jeden modul, desítky syntézních modelů | MIT | Viz níže. Jednohlasý, polyfonii (N instancí) a mapování MIDI je nutné dopsat. https://github.com/pichenettes/eurorack |
| 4 ✓ | **AMY** (shorepine) | syntezátorová knihovna v C | MIT | Viz níže. Více syntéz v jedné knihovně, MIDI už umí. https://github.com/shorepine/amy |
| ✗ | Nuked-SC55 | emulace Roland SC-55 | – | Port pro Pi neexistuje, na Pi 3 výkonově nereálné. |

### Plaits / Braids

- Digitální oscilátor do modulárního syntezátoru (Eurorack). Původně běží na
  mikrokontroléru STM32 (Cortex-M4), takže na Pi 3 je výkonově nenáročný.
- Plaits má zhruba 16–24 modelů podle verze firmwaru: virtuálně analogový,
  waveshaping, dvouoperátorové FM, formanty, aditivní, wavetable, akordy, syntéza
  řeči, granulární, šum, struna (Karplus-Strong), modální rezonátor a bicí
  (kopák, virbl, hi-hat). Má vlastní obálku a low-pass gate.
- Ovládání: 4 parametry (frequency, harmonics, timbre, morph) + výběr modelu.
  Přirozeně se mapuje na MIDI: nota → výška, 3 CC → parametry, Program Change →
  model.
- Kód se použil v Korg prologue/minilogue xd, Arturia MicroFreak a VCV Rack.
- Braids je starší verze (přes 40 modelů, celočíselné DSP); zvukově je
  zajímavější Plaits.
- Práce: obal s N hlasy (např. 8–16), přidělování hlasů, mapování CC.

### AMY

- „A Music sYnthesizer“ od shorepine (projekty Tulip a Alles), píšou ji
  Brian Whitman a Dan Ellis. Je v C, bez závislostí a běží i na ESP32 nebo RP2040.
- Má sinus, pilu, pulz, trojúhelník a šum, PCM vzorky (včetně bicích),
  aditivní syntézu (partials), FM algoritmy à la DX7 (umí načíst patche DX7)
  a emulaci patchů Roland Juno-6/106. K tomu filtry, obálky, chorus, reverb a
  echo.
- Ovládá se textovými zprávami nebo přes MIDI, polyfonie jde přes „syntezátory“
  s přidělováním hlasů.
- Výhoda: několik zvukových světů (Juno, DX7, PCM bicí) v jedné malé knihovně.
  Nevýhoda: zvuk je zjednodušený oproti specializovaným enginům (Dexed pro DX7).
- Pozor: v průzkumu se objevil fork `ovelhaaa/amy`, originál je `shorepine/amy`.

Postup pro každý engine stejný jako u setBfree: knihovna `.a` → třída
`C<Engine>Synth : public CSynthBase` → `TSynth::<Engine>` → sekce v
`mt32-pi.cfg` → zařazení do cyklu přepínání a SysEx.

### Další zvukové karty z 86Box (průzkum 2026-12-18)
Zdroj: archivní ZIP 86Box `397e850f` (`archive\src\86box\`), adresář `src/sound/`. Kandidáti,
které ACRSynth ještě nemá, seřazení podle poměru přínosu a práce:

| Pořadí | Engine / změna | Co to je | Soubor v 86Box | Licence | Data | Práce |
|---|---|---|---|---|---|---|
| 1 | **Creative CQM** (varianta OPL3) | klon OPL3 v pozdních Sound Blasterech (ViBRA 16XV, AWE64), jiný zvuk než OPL3 | `snd_cqm_nuked.c` (Nuked CQM) | LGPL-2.1+ | nic | malá: jiný čip pod GM přehrávačem OPL3 |
| 2 | **ESS ESFM** (varianta OPL3) | rozšířený klon OPL3 (ES1868, ES1869 a další ESS) | `esfmu/` (ESFMu) | LGPL-2.1+ | nic | malá v režimu OPL3; vlastní režim ESFM (4op) potřebuje banky z ovladačů ESS |
| 3 | **Sound Blaster AWE32 / AWE64** (EMU8000) | 32 hlasů, GM z ROM, SoundFonty v RAM | `snd_emu8k.c` (z PCem) | GPL-2.0+ | ROM `AWE32.RAW` (1 MB) | střední: čip hotový, chybí GM přehrávač (jako `midi_opl4.c` u OPL4) |
| 4 | **Gravis UltraSound / InterWave** | GF1 (GUS, MAX, ACE, Extreme), InterWave (GUS PnP) | `snd_gus.c` | GPL-2.0+ | patche `.pat` (GF1) nebo ROM `IWROM.BIN` (InterWave) | **hotovo:** engine 45 GUS (GF1, 2026-12-18), InterWave jako varianta `IW` s patchi `.pat` (2026-12-21); sady `.FFF`/`.DAT` a `IWROM.BIN` zbývají (`TODO_GUS.md`) |
| 5 | **Bicí YM2608 ve FM Chips** | rytmus čipu (ADPCM-A) z vnitřní ROM | `snd_pc98_86.c` (`ym2608_adpcm_rom.bin`) | – | ROM uživatele | malá: dnes bicí jen FM + šum SSG |

Okrajově: řečový čip TMS5220 (`snd_tms5220.c`, BSD-3, port MAME; bez ROM řeči jen data LPC),
prostorový efekt YM7128 z AdLib Gold (`snd_ym7128.c`) jako efekt pro OPL3.

Nemá smysl: čipy, které už jsou v enginech (CMS / Game Blaster = SAA1099, Tandy PSSJ, IBM PS/1
a Tandy LPT = SN76489 → Chips; SSI-2001 → SID; desky PC-98 = YM2203 / YM2608 → FM Chips;
Mindscape Music Board, TexElec SAAYM = AY + SAA1099), a karty bez vlastního syntezátoru
(Vortex2, AWE64D / EMU8008, AC'97, CMI8x38, Solo-1, OPTi, YMF7xx, AD18xx, CS423x, Covox,
Disney Sound Source, MSound, IBM ACPA). ROM pro AWE32, GUS ani YM2608 v `archive\roms\` nejsou.

## Otevřené otázky

- Typ MIDI klávesnice nebo seznam CC, která posílají táhla a tlačítka.
- Toolchain: máte už prostředí pro build mt32-pi (WSL / Linux / MSYS2)?
