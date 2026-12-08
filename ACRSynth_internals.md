# ACRSynth – změny implementace vůči mt32-pi

## Enginy

- **Hammond** (2026-12-05): `CHammondSynth` (`src/synth/hammondsynth.cpp`),
  setBfree jako submodul `external/setBfree` (`39a2106`), knihovna přes
  `setbfree.mk` (bez `-Werror`).
- **DX7** (2026-12-06): `CDexedSynth` (`src/synth/dexedsynth.cpp`), Synth_Dexed
  jako submodul `external/Synth_Dexed` (`e3f524c`, codeberg). Zdroje se překládají
  přímo v `Kernel.mk` (objekty musí být v `OBJS` před `include Rules.mk`) s `-w`.
  - `include/dexedcompat/arm_math.h`: náhrada CMSIS-DSP (jen funkce, které
    Synth_Dexed volá), místo celé knihovny CMSIS.
  - `CDexedEngine` (podtřída `Dexed`): zpřístupní chráněné `getSamples()` a
    `LoadVoice()` obnoví hlas hned po načtení (jinak první render resetuje obálky
    nových not do fáze 3 – viz `TESTS_DEXED.md`).
  - Banky `.syx` (4104 B) ze `SD:dexed`, max. 128 + 1 banka přijatá SysExem,
    drží se v RAM (~520 KB).
- **OPL3** (2026-12-06): `COPL3Synth` (`src/synth/opl3synth.cpp`) obaluje
  přenositelné jádro `COPLMidi` (`src/synth/opl3/oplmidi.cpp`, bez závislostí na
  Circle – stejný kód běží v `tests/opl3`). ymfm jako submodul `external/ymfm`
  (`81aec25`), v `Kernel.mk` se překládá jen `ymfm_opl/adpcm/pcm.cpp` s `-w`.
  - Čip YMF262 v režimu OPL3, 18 dvouoperátorových hlasů, přidělování: volný →
    nejstarší uvolněný → krádež nejstaršího. Dvojhlasé nástroje DMX zaberou 2 hlasy.
  - Banka DMX GENMIDI (`.op2`); DMXOPL3 (MIT) vložená jako
    `include/synth/opl3/genmidi_dmxopl3.h`.
  - Hlasitost: GM křivka 40·log10(velocity·volume·expression) v krocích 0,75 dB
    přičtená k úrovni nosiče (u aditivního spojení i modulátoru).
  - ymfm běží na 49 716 Hz (14,318 MHz / 288), na výstup lineární interpolace.
- **MiniSynth** (2026-12-06): `CMiniSynthSynth` (`src/synth/minisynthsynth.cpp`)
  obaluje jádro `CMiniSynthCore` (`src/synth/minisynth/minisynthcore.cpp`).
  MiniSynth Pi jako submodul `external/minisynth` (`b8bfff3`); moduly `CVoice`,
  `CPatch`, `CReverbModule` a další se překládají beze změny (s `-w`), spolu s
  addonem Circle `Properties` (čtení patchů).
  - Vlastní správce hlasů na jednom jádře (MiniSynth rozkládá hlasy na 4 jádra
    přes `CMultiCoreSupport`, které v mt32-pi používá sám `CMT32Pi`). Přidělení:
    stejná klávesa → volný → nejstarší v release → nejstarší hrající.
  - Adresář MiniSynth se přidává jen přes `-iquote` a jen pro `minisynthcore.o/.d`:
    obsahuje vlastní `math.h` a `config.h`, které nesmí zastínit systémové.
  - Moduly mají pevně 48 kHz (`SAMPLE_RATE`); při jiné vzorkovací frekvenci se
    engine nespustí.
- **Open303** (2026-12-06): `COpen303Synth` (`src/synth/open303synth.cpp`) obaluje
  jádro `COpen303Core` (`src/synth/open303/open303core.cpp`, 6 vestavěných presetů
  s vyrovnanou hlasitostí). Open303 (MIT) jako submodul `external/open303`
  (`313bf0d`), zdroje z `Source/DSPCode` beze změny.
  - Kód je psaný pro MSVC: chybějící `<cstring>`/`<climits>` doplňuje vynucená
    hlavička `include/open303compat/open303_prefix.h` (`-include` jen pro C++
    zdroje Open303), `fft4g.c` se překládá jako C.
  - Makro `EXPOFDBL` obchází strict aliasing → `-fno-strict-aliasing` pro Open303
    i `open303core.o` (jinak hrozí chybný překlad při `-O2`).
  - Adresář Open303 jen přes `-iquote` pro `open303core.o/.d` (obecné názvy hlaviček).
  - Vestavěný sekvencer Open303 (`AcidSequencer`) se zatím nepoužívá.
- **Plaits** (2026-12-06): `CPlaitsSynth` (`src/synth/plaitssynth.cpp`) obaluje
  jádro `CPlaitsCore` (`src/synth/plaits/plaitscore.cpp`): N celých `plaits::Voice`
  (každý 16 KB RAM pro enginy), gate → TRIG, velocity → LEVEL. Submoduly
  `external/eurorack` (`f4cfa76`, Plaits) a `external/stmlib` (`e3bd7c9`), MIT.
  - Plaits/stmlib s `-DTEST`: přenositelné C místo asembleru Cortex-M (na AArch64
    nejde), tovární FM banky místo flash modulu, bez sekce `.ramtext`.
  - Vynucená hlavička `include/plaitscompat/plaits_prefix.h` (`<cstdio>`, `M_PI` –
    newlib ho v `-std=c++14` nedefinuje).
  - Circle nemá pravidlo pro `.cc` → `Kernel.mk` přidává `%.o/%.d: %.cc` (jinak by
    make použil vestavěné pravidlo s hostitelským g++).
  - Kořeny `plaits/...` a `stmlib/...` jen přes `-iquote` pro soubory, které je
    potřebují; pro `plaitscore.o` navíc `-Wno-unused-local-typedefs` (STATIC_ASSERT).
  - Hlas ×0,3 (jeden hlas má plný rozsah Eurorack), korekce ladění −4,6 centu
    (Plaits je laděný na 47 872 Hz), Chiptune se hraje bez TRIG (jinak je TRIG
    takt arpeggiátoru), drahé modely (Particle, String, Modal, kick, snare) max. 2 hlasy.
- **AMY** (2026-12-06): `CAmySynth` (`src/synth/amysynth.cpp`) obaluje jádro
  `CAmyCore` (`src/synth/amy/amycore.cpp`), které volá C vrstvu
  `src/synth/amy/amyglue.c` (C++ tak nemusí vkládat hlavičky AMY). AMY (MIT)
  jako submodul `external/amy` (`1f65265`), zdroje beze změny.
  - Bez audio a MIDI ovladačů: `-DAMY_NO_MINIAUDIO -DAMY_HOST_MIDI`, platformní
    funkce (`amy_platform_init`, `run_midi`, `midi_out`, …) jsou prázdné v `amyglue.c`.
  - Výchozí syntezátory AMY: Juno-6 (kanál 1), DX7 (2), bicí (10); MIDI bajty se
    předávají `amy_event_midi_message_received`.
  - AMY má pevně 44,1 kHz → lineární převzorkování na 48 kHz v `CAmyCore`.
- **Physical** (2026-12-07): `CPhysicalSynth` (`src/synth/physicalsynth.cpp`) obaluje
  jádro `CPhysicalCore` (`src/synth/physical/physicalcore.cpp`). Zdroje Elements a
  Rings z téhož `external/eurorack` (`f4cfa76`, MIT) beze změny, stejné přepínače
  jako Plaits (`-DTEST`, `plaits_prefix.h`, `-iquote`), sdílené objekty stmlib.
  - Elements (modely 1–6): místo `elements::Part` (jeden hlas) N × `elements::Voice`
    se sdíleným `elements::Reverb`; mix, stereo a dozvuk podle `Part::Process`.
    Elements běží na 32 kHz → kubická Hermitova interpolace na 48 kHz.
    Presety = nastavení budičů (smyčec, dech + trubice, úder) a rezonátoru.
  - Rings (modely 7–12): jeden `rings::Part` s vlastní polyfonií 1–4; note-on =
    „strum“ s notou (jeden za blok 24 vzorků, další noty akordu čekají ve frontě),
    interní budič, note-off se ignoruje. **Vlastní překladová jednotka**
    `ringspart.cpp` (`CRingsPart`): `elements/resources.h` a `rings/resources.h`
    definují stejná makra `LUT_*` s jinými hodnotami (s `-Werror` chyba).
  - **Flush-to-zero:** doznívající modální filtry vyrábějí denormální čísla (x86 až
    20× pomalejší; Circle nechává `FPCR.FZ` vypnuté) → `CPhysicalCore::Render`
    zapne FZ (AArch64 `FPCR` bit 24, x86 `MXCSR` FTZ|DAZ) na vlákně / jádru renderu.
  - Zátěž: `CPhysicalSynth::Render` měří čas `CTimer::GetClockTicks()` a každých
    10 s hry ji zapíše do logu (z `UpdateLCD`, ne z audio jádra).
- **ePiano** (2026-12-08): `CEPianoSynth` (`src/synth/epianosynth.cpp`) obaluje
  `CEPianoCore` (`src/synth/epiano/epianocore.cpp`) – port DSP z `mdaEPiano.cpp`
  (mda-lv2 `fb85abe`, GPLv3+) bez vrstvy LV2/VST: skupiny kláves, 3 vrstvy
  velocity, obálky, zesílení výšek, LFO tremolo/autopan, overdrive. Vzorky
  `mdaEPianoData.h` (`static short epianoData[]`, 32 kHz) beze změny z
  `external/mda-lv2` (klon v `docker/build_hammond.sh`, `MDALV2HOME` v `Config.mk`,
  `-iquote` jen pro `epianocore.o`); prolnutí smyček se do dat zapíše jednou.
  - Doplněno: pitch bend (inkrement hlasů násoben poměrem na začátku `Render`),
    CC 11 / 70–77, programy 6–8, polyfonie z `mt32-pi.cfg`, výstup ×0,5
    (akord 6 not měl špičku až 1,5). Hlasitost CC 7 působí i na znějící noty.
  - Nepoužitý kód originálu vynechán (filtr `muff` – v `processReplacing` se
    nepoužívá, `muffvel` byl neinicializovaný).
  - AMY má globální stav: smí existovat jen jedna instance.

- **STK** (2026-12-08): `CStkSynth` (`src/synth/stksynth.cpp`) obaluje `CStkCore`
  (`src/synth/stk/stkcore.cpp`): 20 nástrojů STK (thestk/stk `6aacd35`, licence
  MIT-like, klon `external/stk` v `docker/build_hammond.sh`, `STKHOME` v
  `Config.mk`). Ze STK se překládá jen 40 tříd, které nástroje potřebují
  (`STK_SRCS` v `Kernel.mk`), bez RtAudio/RtMidi, vláken, socketů, Skini, Messager,
  FileWvOut; hlavičky STK jen přes `-iquote`, zdroje STK s `-w`.
  - **Bez výjimek:** kernel má `-fno-exceptions`, `Stk::handleError` v STK hází
    `StkError`. `src/synth/stk/stkbase.cpp` je kopie STK `src/Stk.cpp`, jen
    `handleError` nehází ani nepíše na `std::cerr`, chyby počítá
    (`CStkCore::GetErrorCount`, test vyžaduje 0). Varování se zahazují.
  - **Rawwaves v kernelu:** `src/synth/stk/stkfileread.cpp` nahrazuje STK
    `FileRead.cpp` se stejným rozhraním (`FileRead.h` beze změny): místo `fopen`
    vrací data podle jména souboru (bez cesty) z tabulky `StkRawwaves`
    (`stkrawwaves.cpp`). Ta vkládá 17 použitých souborů (37 KB, 16 bit big-endian)
    direktivou assembleru `.incbin` přímo z klonu STK (`-DSTK_RAWWAVES_DIR=...`),
    bez generovaného zdrojáku. Ostatní formáty (WAV, AIFF, …) nepodporuje.
  - `include/stkcompat/stk_prefix.h` (`-include`): `M_PI`, `M_SQRT1_2` (newlib s
    `-std=c++14` je nedefinuje, STK `BiQuad.h` je potřebuje).
  - Polyfonie: `polyphony` instancí aktuálního nástroje, vlastní alokátor (stejná
    nota → stejný hlas, jinak volný, nejstarší uvolněný, nejstarší). Hlas je volný,
    když je po uvolnění 0,1 s pod −80 dB. Změna programu / all sound off vytvoří
    hlasy znovu (alokace pod zámkem syntezátoru).
  - Korekce ladění: nástroje se zpožďovací linkou ladí STK o 10–40 centů vedle;
    `CStkCore` předává periodu `(P − offset) / scale` podle měření
    (`tests/stk/fit_tuning.py`). PercFlut (nosná ×1,5) hraje o kvintu níž.
  - Doplněno: Mandolin po uvolnění tlumí struny (STK 11 → 0, při další notě zpět),
    Tibetan Bowl (BandedWG) po uvolnění zeslabí na −60 dB za 2 s, zisk každého
    nástroje (akord 8 not ≈ 0,6), CC 7/11 s rampou po blocích 64 vzorků,
    flush-to-zero v `Render`. STK Brass vynechán (při 48 kHz pod A4 nezní).
  - Vzorkovací kmitočet `Stk::setSampleRate(48000)` v konstruktoru `CStkCore`, před
    vytvořením prvního objektu STK. Statický `std::ostringstream` STK a `<iostream>`
    zvětšily kernel o ~540 KB.

- **Aeolus** (2026-12-08): `CAeolusSynth` (`src/synth/aeolussynth.cpp`) obaluje
  `CAeolusCore` (`src/synth/aeolus/aeoluscore.cpp`): píšťalové varhany podle Aeolus
  0.10.4 (Fons Adriaensen, GPLv3+) s daty rejstříků stops 0.4.0 (GPLv2+). Autor nemá
  git, `docker/build_hammond.sh` stáhne oba tarbally z kokkinizita.linuxaudio.org
  (kontrola SHA-256) do `external/aeolus` (`source/`, `stops/`), `AEOLUSHOME` v
  `Config.mk`.
  - **Beze změny** se překládá `addsynth`, `asection`, `division`, `exp2ap`,
    `reverb`, `rngen`, `scales` (`AEOLUS_SRCS`, `-w`). Model, audio, vlákna,
    JACK/ALSA, X11 a soubory nahrazuje `CAeolusCore` (tabulka 18 rejstříků, 11
    registrací, mapa kláves pro `Division::update`, CC, mix podle
    `Audio::proc_synth`: dvě divize (manuál, pedál), každá s vlastní `Asection`,
    společný `Reverb`, výstup `W + 0,5 X ± Y`). Hlavičky Aeolus (makra `PERIOD`,
    `NKEYBD`…) vidí jen `aeoluscore.cpp`.
  - **Rejstříky v kernelu:** `aeolusstops.cpp` vkládá 18 souborů `*.ae0`
    (12,8 KB/rejstřík) přes `.incbin` (`-DAEOLUS_STOPS_DIR=...`), `LoadStop()`
    čte formát jako `Addsynth::load()` z paměti (každá `N_func` přes `setv` všech
    11 bodů). Vlnové tabulky (`*.ae1`) se necachují, počítají se v `Initialize`.
  - **Rychlé generování:** `src/synth/aeolus/aeolusrankwave.cpp` je kopie
    `rankwave.cc`, jen v `Pipewave::genwave` je fáze vzorku 32bitové číslo s pevnou
    řádovou čárkou – fáze harmonické = celočíselný součin (přetečení = modulo
    perioda) a sinus z tabulky 4096 bodů s interpolací místo `floorf` + `sinf` na
    každý vzorek každé harmonické. Rozdíl výstupu −127 dB, na PC 5,5× rychlejší
    (18 rejstříků 3,4 s → 0,6 s; `tests/aeolus` `compare`), paměť tabulek 17,9 MB.
  - `include/aeoluscompat/endian.h` (glibc `<endian.h>` v `global.h`, newlib ani
    MinGW ho nemají) a `aeolus_prefix.h` (`-include`): `M_PI` a pevné semínko
    `time()` pro `Rngen` – statická instance `Pipewave::_rgen` volá `time(0)` při
    statické inicializaci, kdy v Circle ještě neběží časovač; navíc jsou tabulky
    reprodukovatelné.
  - Doplněno proti Aeolus: sustain (Aeolus 0.10 ho zrušil), spojka manuál → pedál
    přes `set_div_mask`, žaluzie na obě divize, tremulant jen manuál, vyrovnání
    hlasitosti registrací (`TRegistration::nGain`), CC 7 s rampou po periodě 64
    vzorků, flush-to-zero v `Render`. Zda píšťaly ještě zní (`IsSounding`), se
    měří na suchém signálu v bufferu `Asection` před dozvukem.
  - Poučení: dlouhé heredocy a řádky končící `\` se v nástroji Bash na Windows
    občas slijí do jednoho řádku (tak vznikl rozbitý řádek STK v `Kernel.mk` a
    `config.h`) – úpravy makefilů a maker dělat nástrojem Edit.

- **JX10** (2026-12-08): `CJX10Synth` (`src/synth/jx10synth.cpp`) obaluje
  `CJX10Core` (`src/synth/jx10/jx10core.cpp`) – port DSP z `mdaJX10.cpp` (mda-lv2
  `fb85abe`, GPLv3+) bez vrstvy LV2/VST: sinc-loop oscilátory, šum, SVF filtr,
  obálky, LFO, glide, mono / legato režimy, 52 programů originálu (sloty 0–45 a
  58–63, prázdné „Empty Patch“ vynechány). Z mda-lv2 se nic nepřekládá ani
  nevkládá, `-iquote` ani oddělené překladové jednotky nejsou potřeba (makra
  `mdaJX10.h` – `PI`, `NVOICES`, `SUSTAIN`… – nahrazují konstanty v anonymním
  jmenném prostoru). Tabulku programů generuje `tests/jx10/gen_programs.py`
  přímo z originálu (bez ručního přepisu čísel).
  - Doplněno: polyfonie z `mt32-pi.cfg` (pole 16 hlasů, smyčky přes `m_nVoices`;
    mono režimy používají hlasy 1…N−1 jako frontu not), nastavitelný rozsah pitch
    bendu (originál pevně 2 půltóny), CC 7 jako výstupní hlasitost (originál jen
    pro nové noty), CC 11, CC 5 / 72–77 / 79 na parametry programu, flush-to-zero
    v `Render`, výstup ×0,3 (akord Bubble měl špičku až 2,6).
  - Události MIDI se zpracují před blokem `Render` (originál uvnitř bloku po
    vzorcích); `sin`/`cos`/`exp` ve float (`sinf` …) místo double.
  - Displej: název programu bez značky autora (` [SA]`, ` [ZF]`).
  - Poučení: ani krátká náhrada `\` + nový řádek přes Python heredoc v nástroji
    Bash nepřežije (`"\\\n"` skončilo v `win/Makefile` jako doslovné `\n`) – víceřádkové
    úpravy makefilů jen nástrojem Edit, po skriptových úpravách
    `git diff | grep -F '\n'`.
  - Poučení: `ACRSynth.exe --selftest` je GUI aplikace – PowerShell na ni
    nečeká; spouštět `Start-Process -PassThru` + `WaitForExit()`, jinak se čte
    prázdný `report.txt`.

- **OB-Xd** (2026-12-08): `CObxdSynth` (`src/synth/obxdsynth.cpp`) obaluje
  `CObxdCore` (`src/synth/obxd/obxdcore.cpp`) nad DSP **OB-Xd 2.10** (discoDSP,
  GPLv3). `reales/OB-Xd` už je jen freeware README (historie smazaná), commit
  vydání 2.10 `f1fcdd5` se klonuje ze zrcadla `Wasted-Audio/OB-Xd`
  (`docker/build_hammond.sh`, `OBXDHOME` v `Config.mk`).
  - **Engine beze změny a bez kopie:** `Source/Engine` jsou jen hlavičky; vkládá je
    jen `obxdcore.cpp` přes `-isystem <OB-Xd>/Source/Engine` (jen pro tento objekt
    v `Kernel.mk`, `win/Makefile`, `tests/obxd`): obecná jména hlaviček (`Filter.h`,
    `Lfo.h`…), globální enum `ObxdParameters` (`VOLUME`, `PW`…) a makra
    (`ForEachVoice`) nevidí nic jiného, varování třetí strany potlačí `-isystem`.
  - **Náhrada JUCE** `include/obxdcompat/obxd_juce.h`: `float_Pi`, `jmin`, `jlimit`,
    `roundToInt` (jako JUCE: +1,5·2^52, zaokrouhlení na sudé – newlib v
    `-std=c++14` nemá `std::lround`), `zeromem`, `Random` (stejný 48bit LCG, systémový
    generátor s pevným semínkem → reprodukovatelný výstup), a `#define
    PLUGINPROCESSOR_H_INCLUDED` – `SynthEngine.h` vkládá `../PluginProcessor.h`
    (třída pluginu JUCE), jeho strážné makro ho vyprázdní. MTS-ESP (`Tuning.h`)
    jsou prázdné funkce v `obxdcore.cpp` (bez masteru, 12-TET).
  - `CObxdCore` nahrazuje `ObxdAudioProcessor`: dispatch parametrů (kopie
    `setEngineParameterValue`), MIDI, smyčka po vzorcích, polyfonie z cfg
    (`min(polyphony, hlasy programu)`; OB-Xd má pole 32 hlasů, počítá jen `totalvc`),
    pitch bend s libovolným rozsahem (OB-Xd zná jen 2/12 půltónů → hodnota kola se
    přeškáluje), CC 7/11 s vyhlazením, úroveň programu, flush-to-zero.
  - **Rychlá matematika** `include/obxdcompat/obxd_fastmath.h`: makra `tan`,
    `tanf`, `atan`, `expf` přesměrují volání v hlavičkách enginu (filtr, výška) na
    Padé / polynomy; `obxd_fastmath_end.h` je po vložení enginu zruší.
    `-DOBXD_EXACT_MATH` je vypne (`tests/obxd/obxd_compare.cpp`: rozdíl −66 dB).
    Na PC −14 % instrukcí; na A53 s newlib (pomalejší libm) čekám víc.
  - **Programy:** OB-Xd v repozitáři banku nemá → 64 továrních patchů OB-Xf (CC0)
    převedených inverzí OB-Xf `ObxdImporter.cpp` (`tests/obxd/gen_programs.py` →
    `obxdprograms.cpp`). OB-Xd hraje při stejném nastavení o oktávu výš: Transpose
    o krok níž (referenční A4 = 440 Hz ±2 centy). Patche s LFO2, ring modulací,
    filtrem Xpander, LFO na hlasitost, synchronizací s tempem a invertovanou
    obálkou výšky / PW generátor odmítne. Unison OB-Xf (N hlasů na klávesu) → v
    OB-Xd jen když stack zabere všechny hlasy (pak mono unison), jinak polyfonně.
    Úroveň programu (`nLevel`, akord ~0,65) měří host test a generátor ji vloží
    (`tests/obxd/program_levels.txt`).
  - Zátěž: na PC ~170 ns / hlas / vzorek (~880 instrukcí), 6 hlasů 40–55 ms CPU na
    1 s; engine loguje zátěž každých 10 s hry (jako Physical, z `UpdateLCD`).
  - Poučení: zdroj ze zadání se může změnit licenci i historii (discoDSP smazal GPL
    historii OB-Xd) – ověřit licenci v klonu, GPL commit hledat ve forcích (GitHub API
    `repos/<owner>/<repo>/forks`).
  - Poučení: hlavičky enginu s `#include "X.h"` hledají nejdřív ve své složce, takže
    jednotlivou hlavičku nejde podstrčit přes include cestu; drobné úpravy výpočtu
    jdou udělat makry kolem `#include` (jen v jedné překladové jednotce).
  - Poučení: měření času v Dockeru na Windows kolísá až 2× (jiné procesy); pro
    srovnání variant brát minimum z opakování, nebo počet instrukcí (callgrind:
    `apt-get install valgrind` v kontejneru `mt32pi-build`).
  - Poučení: selftest Windows posílá snare (kanál 10, nota 38) bez note-off; enginy
    s `channel = 0` ji držely – OB-Xd s prioritou nejnižší noty pak byl tichý.
    Selftest teď posílá i note-off.

- **Piano** (2026-12-08): `CPianoSynth` (`src/synth/pianosynth.cpp`) obaluje
  `CPianoCore` (`src/synth/piano/pianocore.cpp`) – port DSP z `mdaPiano.cpp`
  (mda-lv2 `fb85abe`, GPLv3+) bez vrstvy LV2/VST: 15 skupin kláves, velocity →
  tvrdost (posun skupiny) a filtr „muffle“, obálky doznívání / uvolnění, stretch a
  náhodné ladění, stereo simulátor (hřebenový filtr 128 vzorků), 8 programů
  originálu + 2 vlastní. Vzorky `mdaPianoData.h` (`static const short
  pianoData[]`, 586 348 × int16) beze změny přes `-iquote` jen pro `pianocore.o`
  (`Kernel.mk`, `win/Makefile`, `tests/piano`). Vzorky se v datech nemění (mda
  Piano na rozdíl od ePiana smyčky neprolíná).
  - **Převzorkování:** jako v originálu – inkrement hlasu
    `22050 / Fs · 2^(půltóny/12)` (16.16), lineární interpolace; vzorky jsou
    v kořenové klávese efektivně 22 050 Hz (ne 32 kHz jako ePiano). Součin
    interpolace `(Frac >> 1) · rozdíl >> 15` (originál `Frac · rozdíl >> 16` může
    přetéct int32).
  - **Korekce ladění:** vzorky hrají po skupinách kláves +2,6 až +8,7 centu
    (host test) → `KeyGroupTuning[15]` (půltóny) se přičte k výšce noty.
  - **Pedály a klávesy:** hlas má `bKeyDown`, `bSostenuto`, `bReleased` místo
    triku originálu (nota = 128 pod pedálem – uvolnění pedálu pak počítalo
    rychlost uvolnění pro notu 128 a klávesy ≥ 94 bez dusítek uvolňovalo).
    Opakovaný úhoz stejné klávesy (i pod pedálem) ztlumí předchozí hlas
    (τ = 12 ms), hlasy se nehromadí. Sostenuto drží jen klávesy stisknuté při
    sešlápnutí. CC 123 = uvolnění všech kláves (pedály dál drží), CC 120 = ticho.
  - Doplněno: polyfonie z cfg (32, max 64; parametr programu Polyphony se
    ignoruje), pitch bend a ladění CC 77 jako násobek inkrementu na začátku
    `Render` (i znějící noty), CC 7 / 11 jako výstupní hlasitost (originál CC 7
    jen pro nové noty), CC 67 soft pedál (CC 1 ne – v originálu také soft pedál),
    CC 71–74 / 76 / 78 / 94 na parametry programu, flush-to-zero v `Render`,
    výstup ×0,18 × úroveň programu (`TProgram::Level`, akord 8 not v120 ≤ 0,8;
    originál až 4,4). `printf` z audio smyčky originálu vynechán.
  - Velikost: kernel +1,13 MB gzip (vzorky se skoro nekomprimují).
  - Poučení: Python heredoc v nástroji Bash za `python - <<EOF || python.exe -
    <<EOF` se tiše nespustil (žádný výstup, žádná změna) – Python volat jen
    plnou cestou (`/c/ProgramData/anaconda3/python.exe -I - <<'PYEOF'`) a ověřit
    výsledek (`grep`, `git diff --stat`).
  - Poučení: ladění vzorků měřit Goertzelem s Hannovým oknem po skupinách kláves;
    odchylka je v rámci skupiny konstantní, takže korekce po skupinách stačí.
    Konzistenci měření potvrdí pitch bend / ladicí CC (stejný offset).

- **JV-880** (2026-12-07): `CJV880Synth` (`src/synth/jv880synth.cpp`) obaluje
  jádro `CJV880Core` (`src/synth/jv880/jv880core.cpp`) nad emulátorem Mini-JV880
  (submodul `external/mini-jv880`, `126bf6e`, zdroje `src/emulator` beze změny).
  - **Licence:** emulátor je pod licencí Nuked-SC55 (zákaz prodeje a komerčního
    použití) – s GPLv3 neslučitelná. Engine se proto překládá jen s `make JV880=1`
    (lokální Docker build ano, GitHub ne) a kernel s ním se nesmí šířit.
  - ROM uživatele ze `SD:jv880/`; ROM2 musí být verze 1.0.0 (emulátor při startu
    přepisuje bajt 0x318F7 – vypnutí intra; u 1.0.1 to rozbije kód).
  - Bez `jv880_nvram.bin` je paměť prázdná (firmware hlásí „Internal RAM read
    error“, patche prázdné, příjem MIDI vypnutý) → `FactoryPreset()` provede
    Utility → Factory preset emulovanými tlačítky podle textu na emulovaném LCD a
    výsledek se uloží na SD.
  - MCU a PCM běží v jednom vlákně; `CSpinLock` emulátoru nahrazuje prázdná třída
    (`include/jv880compat/jv880_prefix.h`, přes strážné makro hlavičky Circle).
  - Výstup 32 kHz → lineární převzorkování na 48 kHz.

## Informační displej a knoby / táhla (2026-12-08)

- `CInfoScreen` (`src/infoscreen.cpp`): renderer 320×240 RGB565 nezávislý na
  platformě (font `Font6x8`, vlastní `CMIDIMonitor` pro aktivitu kanálů, kruhový
  výpis 16 zpráv, špička výstupu a zátěž z audio vlákna přes `volatile`).
  Vstupy: `OnShortMessage` / `OnSysExMessage` (všechny příchozí zprávy před
  převodem), `OnAudio`, `SetRenderLoad`; `Render` v UI vlákně.
  - Pi: `CMT32Pi` při `[lcd] info_screen = on` vytvoří `CBcmFrameBuffer` 320×240×16
    (ne s `HDMI_CONSOLE`), kreslí na UI jádře (core 1) po 40 ms do vlastního bufferu
    a kopíruje po řádcích (pitch). Zátěž = doba `Render()` / doba bufferu v
    `AudioTask`. Teplota z `CCPUThrottle` jednou za 5 s.
  - Zrcadlo OLED: `CSSD1306::GetShownFrame()` – kopie posledního snímku odeslaného
    po I2C (`m_ShownFrame`, plní `WriteFrameBuffer` v SSD1306 i SH1106).
  - Windows: `Hat::UpdateInfoScreen` (pod MIDI mutexem), okno vpravo 2×
    (`StretchDIBits`, `BI_BITFIELDS` 565), selftest ukládá `<n>_<engine>_info.bmp`.
- `CControllerMap` (`src/controllermap.cpp`): tabulka profilů podle `TSynth`
  (knob K1–K8, táhlo F1–F9 → nativní CC enginu, volitelně pevný kanál a obrácená
  hodnota). Nepřiřazené se zahodí, ostatní CC projdou. Volá se v
  `CMT32Pi::OnShortMessage` a `CHat::OnShortMessage` před předáním enginu;
  `static_assert` hlídá, že má profil každý engine.
- Host test `tests/infoscreen` (snímek do `out/infoscreen_test.bmp`, kontrola
  zápisu mimo buffer, převody knobů a táhel).

## Verze pro Windows (2026-12-07)

- `win/`: stejné třídy enginů, `CConfig`, `CMIDIParser`, `CUserInterface` a driver
  `CSSD1306` jako kernel; Circle nahrazuje `win/shim` (typy, `CSpinLock` =
  rekurzivní mutex, `CTimer` v µs, log do `ACRSynth.log`, `CString` s textem na
  haldě, FatFs nad složkou s EXE, `CI2CMaster` posílá zápisy do emulace SSD1306).
- `win/hat.cpp`: logika hatu podle `src/mt32pi.cpp` (pořadí enginů, tlačítka,
  hlasitost, vlastní SysEx); `win/main_win.cpp`: okno (GDI), waveOut, MIDI vstupy
  (winmm), klávesnice PC, `--selftest`. Windows API a Circle shim jsou v oddělených
  překladových jednotkách (kolize typu `boolean`).
- Zvuk: waveOut, 6 bufferů × 512 vzorků (64 ms), plněné přísně v pořadí
  přehrávání (plnění podle indexu po přetečení kruhu přehazovalo bloky = trhání),
  vlákno `THREAD_PRIORITY_TIME_CRITICAL`. Selftest měří čas `Render()` enginů
  (všechny pod 5 % jednoho jádra).
- Překlad MinGW-w64 v Dockeru (`docker/win/Dockerfile`, `win/Makefile`,
  `win/build_win.sh`), Munt přes CMake; bez SoundFontu.

## Velikost kernelu

- 2026-12-06: kód + data + BSS s Plaits (~2,05 MB) a s AMY (2,66 MB) přesáhly
  výchozí `KERNEL_MAX_SIZE` Circle (2 MB), nad kterým začínají zásobníky. `Makefile`
  teď do konfigurace Circle přidává `-DKERNEL_MAX_SIZE=0x800000` (8 MB); existující
  Docker svazek se přeloží skriptem `docker/rebuild_circle.sh`.
- 2026-12-08: s Piano (vzorky 1,17 MB) `kernel8.img` 5,64 MB nekomprimovaně
  (3,78 MB gzip) – pod limitem 8 MB, rezerva ~2,3 MB.

## Úpravy upstream kódu

- `include/midiparser.h`: `SysExBufferSize` 1000 → 4104 (banka DX7).
- `Makefile`: `KERNEL_MAX_SIZE=0x800000` v konfiguraci Circle (viz výše).
- `Kernel.mk`: volitelný blok `JV880=1` (`-D ACRSYNTH_JV880`); `docker/build_hammond.sh`
  ho zapíná (`JV880=${JV880:-1}`).
- `.github/workflows/ci.yml`: automatické buildy vypnuté (jen ruční spuštění),
  2026-12-07 na přání uživatele.
- `src/mt32pi.cpp`: inicializace a přepínání nových enginů, tlačítka 1/2,
  hlasitost hlášená na LCD pro všechny enginy mimo MT-32.
- `include/config.def`, `include/config.h`, `include/synth/synth.h`: sekce
  `[hammond]`, `[dexed]`, `[opl3]`, `[minisynth]`, `[open303]`, `[plaits]`, `[amy]`, `[physical]`, `[epiano]`, `[stk]`, `[aeolus]`, `[jx10]`, `[obxd]`, `[piano]`, hodnoty `default_synth`, `TSynth`.
- `.github/workflows/ci.yml`: artefakty v4, CMake 4 (`CMAKE_POLICY_VERSION_MINIMUM`),
  glib, GeneralUser GS z autorova GitHubu.
