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
  - **Klony OPL3 jako varianty** (2026-12-18): `COPLMidi::SetChip` přepíná mezi ymfm,
    Nuked CQM (`src/synth/opl3/cqm/`) a ESFMu (`src/synth/opl3/esfmu/`), obě C jádra
    LGPL-2.1+ zkopírovaná z 86Box `397e850f` skriptem `tests/opl3/extract_86box_fm.py`.
    ESFMu je samostatné (beze změny); `snd_cqm_nuked.c/.h` obsahují i ovladač 86Boxu
    (porty, časovače, `snd_worker`, `pc_timer_t`) – ten je odříznutý, úpravy mají
    komentář `ACRSynth:`. Přeložené s `-w` (`OPL3_CLONE_OBJS` v `Kernel.mk`,
    `OPL3CLONES` ve `win/Makefile`). Stav klonů se alokuje až při prvním výběru
    (CQM ~33 KB kvůli frontě zápisů, kterou nepoužíváme).
  - Poučení: registry se zapisují přímo (`CQM_WriteReg`, `ESFM_write_reg`), ne přes
    bufferované varianty 86Boxu (ty zpožďují zápis o vzorky kvůli časování CPU hosta).
    ESFM po resetu je v režimu emulace OPL3 (stejná mapa 0x000–0x1FF, bit NEW v 0x105);
    do nativního režimu by ho přepnul až zápis 0x105 s bitem 7. Obě jádra dávají při
    stejných registrech asi poloviční úroveň než ymfm → `COPLMidi::Render` je násobí 2.
    86Box navíc výstup CQM dělí 2 – to vynecháváme.
  - Varianta = čip × banka (index `čip·(banky+1) + banka`), takže dosavadní varianty
    (banky na ymfm) zůstaly na svých indexech. Zátěž: CQM ~3,5×, ESFM ~5–6× ymfm.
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
  - **Warps a Tides** (2026-12-23): moduly 3 a 4 = varianty (`TModule`), modely
    13–24 / 25–36. Vlastní překladové jednotky `warpsvoice.cpp` (`CWarpsVoice`) a
    `tidesvoice.cpp` (`CTidesVoice`) kvůli kolizi maker `LUT_*` v `resources.h`.
    Ze zdrojů navíc `warps/dsp/*.cc`, `warps/resources.cc`,
    `tides2/poly_slope_generator.cc`, `tides2/resources.cc` (beze změny).
  - Warps: jeden `warps::Modulator` na hlas, běží na 48 kHz (modul 96 kHz).
    Tabulky `lut_midi_to_f_*` jsou spočtené pro 96 kHz → nota vnitřního
    oscilátoru +12 půltónů (jinak hraje o oktávu níž); pásma vocoderu (filtry z tabulky) jsou o oktávu níž
    (přijato). Blok 48 vzorků (vocoder decimuje 3× a 4× → násobek 12).
    `Modulator::Init` nenuluje stav vstupních zesilovačů → objekt se staví v
    paměti vynulované `memset` (placement new). Vstupy jsou `ShortFrame` (int16),
    vlastní oscilátory (polyBLEP pila / obdélník, sinus z `lut_sin`, šum) na
    polovině plného rozsahu; obálka ADSR po blocích jako VCA.
    Warps má pro všechny tvary jeden `warps::Oscillator` (sdílený `lp_state_`,
    `next_sample_`, `high_`): přepnutí nosné pila → trojúhelník na znějícím hlase
    rozjede integrátor trojúhelníku až na ±700 a `Xmod<FOLD>` čte daleko mimo
    `lut_bipolar_fold` (segfault; na modulu by četl cizí flash). Proto
    `CWarpsVoice::ResetModulator()` při každé změně tvaru nosné (cvak přijat).
  - Tides: dva `tides::PolySlopeGenerator` na hlas – oscilátor (LOOPING,
    RANGE_AUDIO, frekvence f/48000, 4 výstupy ±5 V → ×0,2 a mix do sterea podle
    režimu výstupů) a obálka (AD / AR / LOOPING, RANGE_CONTROL, výstup 0 v režimu
    GATES ÷ 8) na 1/8 vzorkovací frekvence (4 vzorky na blok 32) s lineární
    interpolací a vyhlazením ~1,5 ms. V AR Tides při pádu gate během náběhu
    skočí fáze na 0,5 (vrchol) → note-off se odloží, dokud obálka nedosáhne
    0,98. Výstup gates a unipolární tvary → DC blokátor ~15 Hz na mixu.
  - **Oprava Elements (2026-12-23):** `elements::Voice::Init()` nevolá
    `tube_.Init()` → neinicializovaný `delay_ptr_` trubice, pád v `Tube::Process`
    (ASan v host testu; na Pi skrytý, paměť po startu bývá nulová). Hlasy
    Elements se staví ve vynulované paměti (`memset` + placement new).
  - `std::min(x, MaxWarpsVoices)` s `static constexpr` členem je při -O1 ODR-use
    (chybí definice při linkování) → `unsigned{MaxWarpsVoices}`; stejný problém
    mají starší `MaxElementsVoices` a `CRingsPart::MaxPolyphony` (projeví se jen
    bez optimalizace, při -O2 ne).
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

- **IMFC** (2026-12-08): `CImfcSynth` (`src/synth/imfcsynth.cpp`) obaluje
  `CImfcCore` (`src/synth/imfc/imfccore.cpp`): firmware IBM Music Feature Card
  (`CImfcFirmware`, `src/synth/imfc/imfcfirmware.cpp`) + čip YM2164 z ymfm
  (`ymfm::ym2164`, `ymfm_opm.cpp` přidán do `YMFM_SRCS`).
  - **Firmware:** port z DOSBox Staging `src/hardware/audio/imfc.cpp` (`ff10a11`,
    GPL-2.0-or-later; C++ přepis ROM Z80 od Lorise Chiocca). První řez udělal
    `tests/imfc/port_firmware.py` (typy + třída `MusicFeatureCard`), zbytek ručně
    s anglickými komentáři `ACRSynth`. Vynechána emulace hardwaru karty (hradla,
    PIU PD71055, časovač 8253, UART PD71051) a jádro YM2151 z MAME, vlákna a
    zámky SDL. `imfc_rom.c` (4 konfigurace, 5 bank po 48 hlasech) se vkládá
    beze změny z klonu (`external/dosbox-staging`, řídký mělký klon v
    `docker/build_hammond.sh`, `DOSBOXHOME` v `Config.mk`) přes `-iquote` jen
    pro `imfcfirmware.o`, který se překládá s `-w` (vlastní makra `u8`,
    `offs_t`, `YM_KEYCODE` zůstanou v jedné překladové jednotce).
  - **Jedno vlákno místo dvou:** DOSBox pouštěl hlavní smyčku a obsluhu
    přerušení firmwaru jako vlákna SDL se `sleep`. Teď `MidiIn()` vloží bajty
    do MIDI IN bufferu firmwaru (jako přerušení UART) a hned pustí smyčku
    hudebního režimu (`MUSIC_MODE_LOOP_read_MidiIn_And_Dispatch` – v DOSBoxu
    vypnutá, karta tam brala MIDI jen z PC). Čtení, které by čekalo na další
    bajt, vrátí „no data“, uvnitř datových paketů SysEx chybu (celá zpráva je
    v bufferu předem; buffer MIDI IN 0x2000 místo 2048 B). Zpětné odesílání
    (MIDI OUT, rozhraní PC) jsou prázdné funkce.
  - **Časovače YM:** `ymfm_set_timer` → odpočet ve vzorcích čipu v
    `CImfcCore::ClockTimers`, po vypršení `engine_timer_expired` a přerušení
    firmwaru (`process_ya2151_interrupts_callInInterruptHandler`) – časovač A
    (10 ms) posouvá portamento a obnovuje výšku (pitch bend). V DOSBoxu
    chybělo, portamento nešlo.
  - **Opravy firmwaru (ne v originálu):** pitch bend – převod v portu dával
    −8192 … −16384 a rozsah přičítal v jednotkách 1/256 půltónu (ohyb o pár
    centů); teď 14 bitů kolem 0x2000 × rozsah v půltónech, střed MSB 0x40
    (DOSBox měl LSB 0x40). Aktivní snímání se nesleduje (`FE` se zahodí;
    s běžícím časovačem by odpočet originálu po 32 ticích od posledního
    bajtu umlčel všechny noty). C++14 místo C++20 (`std::clamp`,
    strukturované vazby, `operator!=`, definice `constexpr` členů).
  - Logovací funkce firmwaru jsou prázdná makra (šablony vyhodnocovaly
    argumenty, `Note::toString()` alokoval `std::string` při každé notě).
  - **Výstup čipu bez ořezu:** `ym2151::generate()` ořezává součet 8 kanálů na
    16 bitů (a simuluje DAC YM3012) – akordy FB-01 v127 ho přesáhnou až 2,2×.
    `CImfcCore::CChip::GenerateUnclipped` sčítá kanály bez ořezu, měřítko
    0,37/32768 (nejhlasitější akord 8 not ze 240 hlasů ~0,8, průměr 0,37).
    `ymfm_opm.cpp` instancuje `fm_engine_base<opm_registers>` jen implicitně
    (inline), proto `imfccore.cpp` vkládá `ymfm_fm.ipp`.
  - Čip na 4 MHz (62 500 Hz) → lineární interpolace na 48 kHz; tabulka key
    code firmwaru s 4 MHz dává A4 = 440 Hz (−0,5 centu). Flush-to-zero v `Render`.
  - Varianta = banka (rom1–rom5, user 1–2), preset = hlas nástroje 1;
    konfigurace z `[imfc] configuration` (`SetConfiguration` = SysEx parametr
    uzlu 0x22 + přepočet tabulek kanálů).
  - Poučení: v nástroji Bash se v heredocu mění i `\\n` uvnitř Python řetězců
    (vznikl skutečný nový řádek v `printf`) – skripty s `\\` nebo `\\n` psát
    nástrojem Write do souboru a spouštět ze souboru.
  - Poučení: kontrolu `-Werror` kernelu jde udělat bez buildu kernelu – překlad
    jednotlivých souborů hostitelským g++ s `-I win/shim` (Circle stand-in)
    a `-Wall -Wextra -Werror`; našla `-Wformat-truncation` v `snprintf`.
  - Poučení: emulace s vlákny (DOSBox, 86Box) jde převést na jedno vlákno,
    když se vstup vkládá celými zprávami a čekací smyčky vrací „no data“;
    hledat `while (keepRunning)` a smyčky nad buffery bez časového limitu.

- **SC-55** (2026-12-08): `CSC55Synth` (`src/synth/sc55synth.cpp`) obaluje
  `CNukedSC55Core` (`src/synth/sc55/sc55core.cpp`) nad emulátorem **Nuked-SC55**
  (nukeykt, `0410d61`, **GPL-2.0-or-later** od `f6e5022` – ověřeno v `LICENSE` a
  hlavičkách; klon `external/Nuked-SC55` v `docker/build_hammond.sh`,
  `NUKEDSC55HOME` v `Config.mk`). Jedno jádro pro 9 sad ROM upstreamu (SC-55mk2,
  SC-55st, SC-55, CM-300/SCC-1, JV-880, SCB-55, RLP-3237, SC-155, SC-155mk2).
  - **Globální stav a kolize s mini-jv880:** upstream drží celý emulátor v
    globálních proměnných s obecnými jmény (`mcu`, `pcm`, `sm`, `timer`, `rom1`,
    `ram`, `unscramble`…), mini-jv880 (engine JV-880) má podobné soubory. Řešení:
    **obalové překladové jednotky** `src/synth/sc55/sc55emu_{interrupt,opcodes,timer,submcu,pcm}.cpp`
    vloží nezměněný upstream `.cpp` dovnitř `namespace NukedSC55 { #include "x.cpp" }`
    (systémové hlavičky jsou vložené předem v `sc55emu_prefix.h`, mimo jmenný
    prostor). Žádný symbol emulátoru není globální (`nm` – nic mimo
    `NukedSC55::`), oba enginy se slinkují do jednoho EXE / kernelu. Upstream
    `printf` (neznámé přístupy na sběrnici, i z audio smyčky) stíní prázdná
    `NukedSC55::printf` v prefixu. Hlavičky SDL nahrazuje `include/sc55compat`
    (`SDL_atomic.h` = obyčejný `int`, emulátor běží v jednom vlákně pod zámkem
    enginu; `SDL_audio.h` prázdná), jen přes `-iquote`, s `-w`.
  - `mcu.cpp` a `lcd.cpp` míchají emulaci se SDL (audio, vlákno, okno, `main()`):
    `sc55emu_mcu.cpp` je jejich emulační část beze změn (paměťová mapa, zařízení,
    UART, A/D, hradlové pole, `unscramble`, stav HD44780) + rozhraní hostitele
    (`synth/sc55/sc55emu.h`: `Host_Start/Stop/Render/PostMIDI/SetButtons/...`).
    Smyčka `work_thread` → `Host_Step` (bez synchronizace bufferu SDL),
    `MCU_PostSample` píše do bufferu `Host_Render` (přebytek ze 2× převzorkovaného
    kroku PCM do `host_carry`).
  - **Paměť:** upstream má v BSS 15 MB vlnových ROM (`pcm.cpp`), 8 MB `tempbuf` a
    512 KB `rom2` – přes limit kernelu. `rom2` a ROM jsou na haldě; `pcm.cpp` zůstal
    beze změny: obal přejmenuje deklarace z `pcm.h` (neznámá velikost) a pak makrem
    `#define waverom1 (*sc55_waverom1)` udělá z definice `uint8_t waverom1[0x200000]`
    ukazatel na pole stejné velikosti, `waverom1[i]` funguje beze změny. BSS
    emulátoru ~180 KB, halda 5 MB (SC-55) až 15 MB (JV-880 s rozšiřující deskou /
    kartou, prázdné = nuly jako upstream).
  - **Restart s jiným modelem:** upstream startuje jednou za běh procesu. `Host_Start`
    nastaví zpět veškerý stav všech jednotek: vlastní soubor přímo, nezměněné
    soubory přes reset funkce v jejich obalu (vidí i `static` proměnné souboru –
    např. `uart_rx_delay` sub-MCU, jinak by po restartu blokoval MIDI),
    `TIMER_Reset` (upstream ho nevolá). Host test ověřuje stejné ladění prvního
    modelu po ostatních modelech. Najednou smí běžet jen jedna instance
    `CNukedSC55Core` (druhý `Start` selže).
  - **Rychlejší časovač a přerušení** (výstup bitově shodný, `tests/sc55` s
    `SC55_REFERENCE=1` porovná WAV s buildem `-DNUKEDSC55_REFERENCE`): `TIMER_Clock`
    v obalu `sc55emu_timer.cpp` skočí na nejbližší cyklus, kdy některý časovač
    počítá, a pro něj zavolá nezměněnou upstream smyčku (`TIMER_Clock_Reference`);
    `Host_Step` volá `MCU_Interrupt_Handle` jen při čekající žádosti. Zisk jen
    10–20 % (mk2 má časovač na o/2 = tik každé 2 cykly).
  - **Jádro** `CNukedSC55Core`: ROM z paměti (soubory čte obal přes FatFs, jádro je
    přenositelné), boot podle **emulovaného času** (ne vzorků: před nastavením PCM
    čipu běží výstup mnohem rychleji), mk2 4 s (MIDI přijímá od ~3,5 s), SC-55 /
    CM-300 1,5 s, JV-880 čeká na zmizení úvodní obrazovky a „Internal RAM read
    error“ (jinak tlačítka nefungují) a bez NVRAM udělá Factory preset jako
    `jv880core.cpp`, pak režim Patch. Výstup 64 000 Hz (mk1, CM-300, JV-880) nebo
    66 207 Hz (mk2) → lineární interpolace na 48 kHz, **DC filtr** 5 Hz (mk1 /
    CM-300 mají offset 1/64 plného rozsahu, skutečné jednotky výstupní kondenzátor).
    LCD: SC-55 z paměti HD44780 (part 0–2, nástroj 3–18, level / pan / … 40–57),
    JV-880 2 × 24 znaků.
  - Obal: varianta = model s kompletní sadou ROM (`sc55/`, JV-880 i `jv880/`),
    přepnutí = načtení ROM mimo zámek + `Start` pod zámkem. Preset = program na
    kanálu 1 (název z LCD, jinak tabulka capital tones GS v jádře), JV-880 patch.
    Zátěž do logu každých 10 s (emulace běží i v tichu).
  - Zátěž na PC (Docker): mk2 ~550 ms CPU na 1 s, SC-55 / CM-300 ~330–360 ms,
    JV-880 ~370 ms (Mini-JV880 230 ms – zjednodušené časovače JV-880). Profil mk2:
    PCM 22 %, časovače 33 %, sub-MCU ~10 %.
  - Poučení: emulátor s globálním stavem jde izolovat bez úprav zdrojů – vložit
    `.cpp` do jmenného prostoru v obalovém souboru; tamtéž jde doplnit reset i
    `static` proměnných a nahradit funkci makrem kolem `#include`.
  - Poučení: heredoc v nástroji Bash zase rozbil `\` + nový řádek v `config.h` a
    `win/Makefile` (Python `replace` ve skriptu z heredocu) a `\n` v `printf` testu –
    kontrola `git diff | grep -F '\n'` to chytila. Řetězce s `\` jen nástrojem Edit.

- **SoundScape** (2026-12-09): `CSoundScapeSynth` (`src/synth/soundscapesynth.cpp`)
  obaluje `CSoundScapeCore` (`src/synth/soundscape/sscapecore.cpp`) – emulace karty
  Ensoniq SoundScape S-2000 z **86Box** (`397e850f`, GPL-2.0-or-later).
  - Zdroje 86Boxu stahuje `docker/fetch_86box.sh` (mělký sparse checkout:
    `src/sound/musashi/`, `snd_es5506.c/.h`, `snd_sscape.c`) do `external/86Box`
    (`B86HOME` v `Config.mk`); volá ho `build_hammond.sh`, `win/build_win.sh` i
    `tests/soundscape`. Musashi (68000, MIT, konfigurace 86Boxu s
    `sscape_m68k_int_ack`) a ES5506 (OTTO, port MAME BSD-3) se překládají **beze
    změny** přes obalové C soubory `sscapeemu_{m68kcpu,m68kops,softfloat,es5506}.c`.
  - `sscapecore.cpp` = deska podle `snd_sscape.c` bez ISA, PIC, AD1848, SoundBlaster
    / OPL emulace a gameportu (paměť, ODIE, porty, DMA, přerušení, časovače, sběrnice
    68000 a callbacky Musashi). Hostitelské DMA čte z bufferu nahrávaného souboru.
    68000 běží 8 MHz / frekvence OTTO cyklů na vzorek (dvě poloviny, mezi nimi
    bajt MIDI do portu MPU-401 → až 2 bajty za vzorek), OTTO 16 MHz → 31 250 Hz při
    32 hlasech, lineární převzorkování na výstup, 20 bit → float.
  - Hostitel jako ovladač ALSA `sound/isa/sscape.c` (archiv `archive/src/linux-sscape`):
    `sscape_configure_board` (bez startu procesoru), `upload_dma_data` (reset, DMA A
    8 bit, start, potvrzení 0xFE/0xFF a 0xFE), bootblock `scope.cod` → bajt verze
    (bit 4 → SMCFGA 0x2f), `sndscape.co<verze>`, hostitelské příkazy (hlasitost MIDI
    127, ext. MIDI vypnuto), režim MIDI, test MPU-401 (`& 0xc0 == 0x80`), příkazy
    MPU 0xFF a 0x3F. Časové limity v tikách OTTO (emulovaný čas).
  - `scope.cod` určuje verzi podle **bajtu 0x12 vzorkové ROM** (0xFD → 0, 0x0F → 1,
    0x19 → 2, 0x00 → 3, nebo 4 podle zpětného čtení registru ODIE 6), jinak 15 =
    neplatná. Soubory `.co?` jsou slova little-endian (DMA ukládá první bajt do
    dolní poloviny), reset vektor kódu je na začátku souboru.
  - Firmware nechává běžet všech 32 hlasů (ticho = nulová hlasitost);
    `GetPlayingVoices()` proto počítá hlasy bez STOP s nenulovou hlasitostí.
  - Musashi má globální stav: jen jedna instance (`Start` jinak vrátí `Busy`).
  - Zátěž na PC (Docker): ~45–55 ms CPU na 1 s s originálním firmwarem (bez ROM).
  - Poučení: protokol karty jde ověřit i bez ROM – ručně sestavený program 68000
    v testu (DMA, potvrzení, MPU-401) a originální firmware s prázdnou ROM, kde
    bajt 0x12 = 0x00 (`tests/soundscape`).

- **OPL4** (2026-12-09): `COPL4Synth` (`src/synth/opl4synth.cpp`) obaluje
  `COPL4Core` (`src/synth/opl4/opl4core.cpp`) – GM modul Yamaha YMF278B + ROM YRW801.
  - Přehrávač GM = **port** 86Box `src/sound/midi_opl4.c` (`397e850f`, GPL-2+, bez
    licenční hlavičky; „based off ROBOPLAY's OPL4 MID player“, RoboPlay = Simplified
    BSD podle README projektu, `opl4_defines.h` / `yrw801.h` jen „Copyright RoboSoft
    Inc.“). Logika a názvy polí beze změny, bez zařízení / časovače 86Boxu: MIDI
    přichází mezi bloky `Render()`, blok se dělí jen na hranicích odloženého key
    on/off (`KEY_OFF_FRAMES` = 3 výstupní vzorky). Počítadla vzorků běží na výstupní
    frekvenci (v 86Boxu pevně `FREQ_48000`). Tabulka `g_wave_pitch_map` je
    v `opl4pitchmap.inc` (nezměněná).
  - Tabulky nástrojů `midi_opl4_yrw801.c` (z ovladače Linux `opl4`) se překládají
    **beze změny** obalem `opl4emu_yrw801.c`; `yrw801.h` a `86box/opl4_defines.h`
    z `external/86Box` (`docker/fetch_86box.sh`, nově i soubory OPL4; skript
    stáhne klon znovu, když chybí `midi_opl4_yrw801.c`).
  - Čip = `ymfm::ymf278b` (ymfm se už překládá kvůli OPL3/IMFC, žádné nové
    soubory). Porty 86Boxu: 0x380/0x381 → offset 4/5 (PCM), 0x38A/0x389 → 2/1;
    init = registr 0x105 = 3 (NEW2). Výstup DO2 (`data[4]`, `data[5]` = FM + PCM
    kanály 0/1) jako 86Box `snd_opl_ymfm.cpp`, 44,1 kHz lineárně převzorkováno.
    ROM se čte přes `ymfm_external_read(ACCESS_PCM)`, adresy ≥ 2 MB vrací 0xFF.
  - `opl4synth.h` jádro jen dopředně deklaruje: hlavička jádra tahá `ymfm_opl.h`
    a `yrw801.h` a `win/hat.cpp` / `mt32pi.cpp` cesty k nim nemají (Windows build
    má ymfm jen u vybraných objektů). `TVoice` je definovaný až v `.cpp`, protože
    `YRW801_WAVE_DATA` je typedef anonymní struktury (nejde dopředně deklarovat).
  - Host test se syntetickou ROM (`tests/opl4`): 384 hlaviček tónů → jedna smyčka
    sinu; ověří zvuk, pitch bend, release, bicí, všech 128 programů, limit 24
    hlasů a SysEx bez autorsky chráněných dat. Zátěž na PC ~30–40 ms / 1 s.
  - Poučení: u GM přehrávačů „karta bez procesoru“ (ovladač v PC) stačí převést
    logiku ovladače do jádra a čip vzít z ymfm; syntetická ROM (hlavičky tónů dle
    `ymfm_pcm.cpp::load_wavetable`, konec smyčky záporně) otestuje celou cestu i bez
    ROM uživatele.
  - Poučení: heredoc v Bash znovu rozbil `\` + nový řádek (`config.h`, `Kernel.mk`);
    úpravy s `\` dělat Pythonem ze souboru (`Write`) nebo nástrojem Edit.

- **SID** (2026-12-09): `CSidSynth` (`src/synth/sidsynth.cpp`) obaluje přenositelné
  jádro `CSidCore` (`src/synth/sid/sidcore.cpp`, MIDI vrstva nad registry SIDu)
  a čip **reSIDfp** z libresidfp 1.3.0 (`5393471`, GPL-2.0-or-later).
  - Od libsidplayfp 3.0 je reSIDfp samostatná knihovna **libresidfp**. Zkopírován
    jen čip: `.cpp` do `src/synth/sid/residfp/`, hlavičky (se stejnou strukturou
    `resample/`, `residfp/`) do `include/synth/sid/residfp/`; bez `version.cc`
    a C API. Překlad s `-iquote include/synth/sid/residfp[/resample]`, `-w`.
  - `siddefs-fp.h` je vlastní (upstream ho generuje configure): větvení a inline
    zapnuté, navíc `RESIDFP_NO_THREADS`. Úpravy převzatého kódu (anglické komentáře
    „ACRSynth:“): `FilterModelConfig6581/8580.cpp` – tabulky filtru postupně místo
    `std::thread`, singleton bez `std::call_once`; `WaveformCalculator.cpp` – bez
    `std::mutex`. Circle (newlib bez gthreads) `<mutex>`/`<thread>` nemá.
  - `include/sidcompat/sid_prefix.h` (`-include` jen v `Kernel.mk`): Circle má
    vlastní `assert.h` → `circle/macros.h` s makrem **`WEAK`** (koliduje s enumem
    reSIDfp `CombinedWaveforms::WEAK`) a `likely/unlikely` (předefinováno shodně se
    `siddefs-fp.h`); Circle překládá s `-ffreestanding`, takže `std::log1p` chybí
    (doplněno `using ::log1p`). V `sidcore.cpp` proto `std::log` místo `std::log2`.
  - `SID()` počítá tabulky filtru **obou** modelů v konstruktoru (6581: op-amp
    model, ~0,5 s na PC; 8580 < 1 ms). `SetVariant` (model) pak trvá < 1 ms.
    Paměť: tabulky ~10 MB (volume / resonance 2× 2 MB na model + mixer, summer).
  - Čip taktuje 985 248 Hz (PAL) i v tichu; převzorkování `DECIMATE` (lineární).
    Zátěž na PC 6581 ~85 ms, 8580 ~65 ms CPU / 1 s, `RESAMPLE` +30 ms, směrování
    do filtru ani `-O3` nepomáhají → **jeden čip**, varianta 2× SID není.
  - MIDI vrstva: řídicí tik 200 Hz (vibrato, PWM, pitch bend, filtr), snímek
    50 Hz (kroky arpeggia a bicích, jako přehrávač C64). Registry se zapisují na
    hranicích bloků `Render()` (noty hned, ne až v tiku). Režimy programu: Poly
    (3 hlasy), Sync / Ring (mono: hlas 1 + modulátor hlas 3, 3OFF), Arp (mono,
    držené noty vzestupně), Drums (kroky vlna + nota po snímcích). Velocity →
    výdrž (S) a hloubka posunu cutoff (SID nemá hlasitost hlasu).
  - **ADSR delay bug** (reSIDfp ho emuluje věrně: 15bit LFSR obálky musí při
    přepnutí na rychlejší rychlost přetéct, až 33 ms): po doběhnutí release
    (odhad z tabulky časů) se hlasu zapíše ADSR 0000, po 40 ms je „připravený“ a
    nabíhá bez zpoždění. Přidělení hlasů: připravený → nejblíž připravenosti →
    krádež nejstaršího. Mono režimy hrají legato (bez nového gate).
  - Připravenému hlasu se nastaví vlna 0 a frekvence 0 (oscilátor jinak při nulové
    obálce prosakuje, −40 dBFS) a výstup má DC blocker 5 Hz (reSIDfp nechává
    stejnosměrnou složku po filtru, až 0,006). Šum nečinného čipu pak −64 dBFS.
  - 8580 je v reSIDfp asi o 4,5 dB tišší → zesílení 1,7 v jádře (stejná hlasitost
    variant).
  - Poučení: kernel se překládá s `STDLIB_SUPPORT=3` (Circle **s výjimkami a RTTI**,
    `-ffreestanding`, `-Werror -Wextra` pro náš kód). Převzatý kód s vlákny /
    `std::` matematikou C99 ověřit bez stavby kernelu jen překladem objektů se
    stejnými přepínači: `tests/sid/check_aarch64.sh` (vzor pro další enginy).
  - Poučení: v Git Bash potřebuje `docker run -v …:/src` proměnnou
    `MSYS_NO_PATHCONV=1`, jinak se `/src/...` přeloží na cestu Windows.
- **Chips** (2026-12-09): `CChipsSynth` (`src/synth/chipssynth.cpp`) obaluje
  `CChipsCore` (`src/synth/chips/chipscore.cpp`, nezávislé na Circle) – 8bitové
  zvukové čipy z ACRComp s MIDI vrstvou.
  - Čipy zkopírované z `D:\Sources\CPP\ACRComp\src\sound\` (commit `a4f7072`, vlastní
    kód uživatele, licenčně volný pro ACRSynth): `ChipAy8910`, `ChipSn76489`,
    `ChipSaa1099`, `ChipPokey`, `ChipNesApu`, `ChipGbDmg`, `ChipK051649`,
    `ChipHuC6280`, `SoundChip.h`, `ChipUtil.h` → `include/synth/chips/`,
    `src/synth/chips/`. **Jediná úprava:** `#include "ChipXxx.h"` v `.cpp` →
    `"synth/chips/ChipXxx.h"`. `SoundChip.h` deklaruje `createChip()` /
    `defaultClock()` (v ACRComp v `SoundMixer.cpp`) – nepoužívají se, nedefinují se.
    Tabulky hlasitosti AY/YM jsou podle emulátoru ayumi (MIT).
  - MIDI vrstva: zprávy mění jen stav hlasů; `Render()` 240× za sekundu spočítá
    pro každý kanál čipu `TOut` (výška, úroveň, barva, šum, spouštění) a ovladač
    čipu (`Apply*`) zapíše registry – jen změněné (stínové registry `m_Shadow`,
    u HuC6280 podle vybraného kanálu, u SN76489 podle latch). Kanál čipu = hlas;
    barva presetu (`TTimbre`) určuje, které kanály ji umí (`Supports`), z toho se
    skládá i seznam presetů čipu. Bicí mají pevný kanál (`nDrumChannel`): u SN /
    NES / Game Boy kanál šumu, jinde poslední tónový (krade notu).
  - Zvláštnosti ovladačů: NES `$4003` / `$400B` jen při úderu nebo změně horních
    bitů (restart fáze), trojúhelník zap/vyp lineárním čítačem, kopák = 1bitový
    delta vzorek DMC vygenerovaný při startu do `$C000`. Game Boy: hlasitost jen
    obálkou čipu při spuštění (uvolnění = nové spuštění s obálkou dolů), vlna se
    zapisuje s vypnutým DAC. SCC: vlny přes port 4 (SCC+, 5 vlastních vln), šum =
    náhodná vlna přepisovaná každý takt. HuC6280: vlna jen do vypnutého kanálu
    (DDA bit vynuluje index). POKEY: dvojice kanálů 16 bitů 1,79 MHz, dělič pro
    polynomy nesoudělný s 15 / 31.
  - Presety s hardwarovou obálkou (2026-12-15, barvy `THwDecay` / `THwRepeat` /
    `THwSwell`, doba v `TOut::nHwEnvMs`, po puštění `TOut::bReleased` → softwarová
    obálka): AY R11–R13 (tvar 0x09 / 0x08 / 0x0D, perioda E = doba × takt / 256),
    jen kanál A. NES `$4000` bez konstantní hlasitosti (V = doba × 240 / 16 − 1,
    bit 5 = opakování); bez opakování musí běžet délkový čítač, proto `$4003` s
    indexem 1 (254 půlsnímků). SAA1099: obálka kanálu 2 / 5 krokuje při překlopení
    kanálu 1 / 4 (emulace ChipSaa1099), ten mlčí a je taktem (f = 8 / doba, nejdéle
    ~0,26 s); `Supports` ho po dobu tónu nepřidělí a `NoteOn` na něm notu ukončí.
    Externí takt obálky SAA (zápis adresy) emulace neumí – zápis registru obálku
    vždy vynuluje.
  - Výstup čipu int32 (~±12 000 na čip) × `Chips[].nGain` / 16384, horní propust
    20 Hz (AY je unipolární); po `SetChip` se filtr nastaví na klidovou úroveň čipu
    (NES DMC / Game Boy DAC by jinak klikly). Zisky čipů srovnané host testem na
    RMS akordu ~0,08.
  - `TSynth`: `Chips` = 22 (SysEx `F0 7D 03 16 F7`), za `SID` (21);
    `CConfig::TSystemDefaultSynth` má `sid` a `chips` ve stejném pořadí (Windows
    `CHat` převádí enum přímo na `TSynth`).
  - Další čipy bez ROM (2026-12-20), **vlastní kód** psaný podle dokumentace
    (nesdev.org, ws.nesdev.org; VSU a Lynx podle chování Mednafen / Handy, bez
    převzatého kódu): `ChipFamicomExp` (`ChipVrc6`, `ChipN163`, `ChipFds`,
    `ChipMmc5` a složený `ChipFamicom` = `ChipNesApu` + rozšíření; registry < 0x100
    jdou do APU, ≥ 0x100 do rozšíření), `ChipHandheld` (`ChipWonderSwan`,
    `ChipVsu`, `ChipLynx`). Rozhraní `SoundChip` jako čipy z ACRComp. U NES variant
    jsou kanály 0–3 APU (bicí kanál 3 = šum + DMC), rozšíření od kanálu 4;
    `IsNes()` sdílí inicializaci a `Supports` APU. N163 sčítá kanály (bez
    multiplexu), FDS má jen přímý gain modulace (*FM Bell*: tabulka modulace
    začíná resetem čítače, |counter × gain| ≤ 1024, jinak se posune ladění).
    Nové barvy `TPulse6`, `TPulse37`, `TFmBell` přidány za `TDrums` (pořadí
    starých presetů beze změny), `MaxChannels` 12, `MaxPresets` 28.
  - Arkádové čipy (2026-12-23) z MAME commit 148ff819: `ChipMsm5232` (port
    `msm5232.cpp`, GPL-2.0+, vlastní soubor kvůli licenci; obálky a stopy na
    takt / 16, průměr na výstup, stopy obou skupin do mono), `ChipArcade`
    (přepsané podle BSD-3 zdrojů: `ChipX1010` jen vlnový režim, `ChipEs5503`
    zjednodušené kolo oscilátorů bez slotů a přerušení a s lineární hlasitostí,
    `ChipRf5c164` s vlastní plochou mapou registrů místo výběru kanálu / banky,
    `ChipK005289` s PROM v reg 0x1000). RAM vln (ES5503, RF5C164 64 KB) plní
    `ChipInit` pevnou sadou `ArcadeWaves` + šum; X1-010 hlasitost / panorama =
    první bajt obálky kanálu (krok obálky 0). MSM5232: registrace a obálka jsou
    společné skupině 4 hlasů (`MsmVoices`, `Supports` pustí jinou barvu jen do
    skupiny bez znějících hlasů), výška jen po půltónech, nejnižší zapnutá stopa
    = zahraná nota, `AllSoundOff` čip resetuje (obálka kondenzátoru doznívá).
    `MaxChannels` 16, `MaxPresets` 36.
  - Poučení: souběžné podsessiony – vlastní worktree a Docker svazek
    `mt32pi-work-chips` (kopie `hammond/external` a `win/build-munt` ze svazku
    `mt32pi-work` připojeného jen pro čtení), výstupy do `out\` worktree.

- **Theremin** (2026-12-09): `CThereminSynth` (`src/synth/thereminsynth.cpp`)
  obaluje `CThereminCore` (`src/synth/theremin/theremincore.cpp`) – vlastní DSP,
  bez převzatého kódu a bez ROM, přenositelné C++ bez Circle (`tests/theremin`).
  - TSynth 23 (`F0 7D 03 17 F7`), za SID (21) a Chips (22).
  - Glissando je uložené jako **odchylka od cílové noty** klesající k nule:
    s `float m_nNote += (cíl - nota) * k` se při malém `k` (dlouhé glissando)
    výška zastavila ~2 centy před cílem (přírůstek pod rozlišením floatu u 72,0).
  - Výška jen z MIDI not a pitch bendu (±2); anténu výšky na knobu (CC 16) uživatel
    nechtěl (2026-12-09), K1 = délka klouzání (CC 5).
  - Výška (glissando, vibrato, drift, `exp2`) se počítá jednou za 16
    vzorků, přírůstek fáze mezi tím lineárně; zátěž na PC klesla z ~5–10 na
    ~2–3 ms / 1 s.
  - Po tichu (obálka < 1e-4) nová nota začne přímo na své výšce, jinak glissando.
  - CC 120 nuluje i stavy filtrů a propust ve zpětné vazbě echa (jinak zbyl
    dozvuk ~0,005).
  - Echo: jedna linka 0,65 s (~125 KB při 48 kHz), odbočky L = čas, R = 0,71 × čas.
  - Varianta = model jádra (`SetModel`), preset = program napříč modely
    (`SetProgram` nastaví model i hodnoty knobů) – selftest tak projde všech 12
    presetů.
  - Docker ve worktree: vlastní svazek `mt32pi-work-theremin`, do něj zkopírováno
    `/work/hammond/external` a `/work/win/build-munt` ze `mt32pi-work` (připojen
    jen pro čtení).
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


- **Sampler** (2026-12-09): `CSamplerSynth` (`src/synth/samplersynth.cpp`) obaluje
  knihovnu obrazů `CSamplerLibrary` a přehrávač `CSamplerCore`
  (`src/synth/sampler/`, vlastní kód, GPLv3+, bez Circle – host test `tests/sampler`).
  - Model programu `TSamplerProgram` (`samplerprogram.h`): vzorky (mono int16,
    stereo = dva vzorky a dvě zóny), parametry hlasu (obálky amp / mod / aux,
    filtr, LFO 1/2 cíle, citlivosti), zóny (klávesy, rychlost, kořen, ladění,
    smyčka). Parsery převádějí parametry přístroje na s / Hz / dB / půltóny.
  - Formáty podle **ConvertWithMoss** (J. Moßgraber, LGPL-3.0, slučitelná s GPLv3;
    `archive/src/sampler/ConvertWithMoss`, `3a90d76`): Akai `format/akai/diskformat`
    + `s1000` (z libgig akai.cpp), E-mu `format/emu/emulator3`, `emulator4`,
    `Emu3DiskImage`. Kód se nepřebírá (Java), převzaté jsou struktury a tabulky
    (časy obálek Akai, mezní kmitočty filtru, stupnice hlasitosti 0,2372 dB,
    tabulky EIII, vzorce EOS). akaiutil a libgig (GPL-2-only) nepoužity.
  - Interpolace = tabulka 8bodové okénkové sinc **L7A1045** z MAME
    (`src/devices/sound/l7a1045_l6028_dsp_a.cpp`, BSD-3, R. Belmont, O. Galibert,
    `archive/src/sampler/mame`, `1e890da`) – stejný výpočet v Q30, převedený na
    float; historie po přeskoku smyčky = vzorky před koncem smyčky. Filtr S3000 =
    Chamberlin z téhož čipu (q = 1 - R/16), běží **2× převzorkovaný** (jinak je při
    q = 1 nad ~fs/5 nestabilní); S1000 = tři jednopólové stupně podle tabulky.
  - Akai: oddíly (u16 velikost v 8KB blocích), kořenový adresář 0xCA, svazky
    (typ 1 / 3 / 7), soubory souvisle od počátečního bloku (FAT jen pro položky
    adresáře nad 341). Délka hlavičky programu / vzorku (150 / 192 B) se určuje
    z velikosti souboru (S3000 typy mají bit 7). Obálka hlasitosti v logaritmické
    oblasti (stupnice 60,5 dB), smyčka se zlomkem délky (FINE) v 32.32.
  - E-mu: disk EMU3 (superblok, FAT u16, banky typ 0x81) → banka jako souvislý
    soubor přes úseky clusterů (`OpenBank/ReadBank`); E4B kusy E4P1 / E3S1, EIII
    tabulky presetů / vzorků, odkazy presetů (vrstvy). Obálky EOS 6 úseků
    nativně (`bDuration`: úsek trvá daný čas, stejná úroveň = výdrž).
  - Líné načítání: `Scan` při startu (jen svazky s programy / banky s presety),
    `SelectVariant` čte seznam presetů, `LoadPreset` vzorky (limit
    `[sampler] max_memory`, starý program se uvolní před načtením nového).
    Program change načítá přímo v MIDI vlákně (trvá podle velikosti programu).
  - Číslování: `TSynth::Sampler` = 24 (`F0 7D 03 18 F7`), za SID, Chips a Theremin.
  - Poučení: generátor syntetických obrazů (`tests/sampler/sampler_images.cpp`)
    zapisuje formát nezávisle na parseru; Chamberlinův filtr potřebuje omezení k
    nebo převzorkování (test s otevřeným filtrem dával NaN).

- **AudioPCI** (2026-12-09): `CAudioPCISynth` (`src/synth/audiopcisynth.cpp`) obaluje
  banku `CEcwBank` a přehrávač `CAudioPCICore` (`src/synth/audiopci/`, vlastní kód,
  GPLv3+, bez Circle – host test `tests/audiopci`).
  - Formát ECW podle „.ECW file specification 1.5“ (J. N. Engelmann) z projektu
    **ecw2sfz** (SourceForge, **public domain**, `archive/src/ecw2sfz/`, SVN r3);
    kód Perlu se nepřebírá (neúplný, jen vzorky). Banka se načte celá do RAM
    (buffer o 1 B delší: oblast vzorků na lichém offsetu se posune kvůli zarovnání
    int16). Řetězec: mapa bank / bicích sad → mapa programů / not → nástroj
    (typ 2: 1–2 vrstvy, režim 0/1/2/3; typ 255: rozdělení klaviatury) → patch
    (obálky, vibrato) → pole 1 → pole 3 → první hlavička vzorku → podle `nMaxNote`.
  - Odchylky od specifikace (zjištěno měřením, `tests/audiopci/ecw_*.py`): fine
    tune vzorku je **bez znaménka** (coarse·256 + fine = u16 v 1/256 půltónu);
    výška = nota + root/256 − 128 + coarse + fine/256 vrstvy − **134,81** půltónů
    vůči 1:1 při 44,1 kHz (rozptyl ±0,07 na ~240 programech); pozice v **1/16
    vzorku**; flag ≥ 129 = (flag − 128) dalších rámců smyčky za koncem (smyčka hraje
    poslední); v bicí sadě vzorek s flag 0 hraje bez ladění nástroje jako nota 60;
    pole 1 = 0xFFFF = patch bez vzorku (banky 2M, 4M). Scale 1 = pevná výška
    (nota 60), 2 = čtvrttóny.
  - Odhady (nepopsané jednotky): úroveň obálky 0,75 dB / krok, čas 12 ms·2^(t/8),
    citlivost na notu 32 = poloviční časy o oktávu, velocity jako GM
    (40·log10 při citlivosti 40), vibrato centy + mod wheel · citlivost · 5 centů,
    rychlost 0,1 Hz / krok, obálka výšky hloubka·úroveň/(127·4) půltónů.
  - Obálka: zpoždění → náběh → pokles → úsek k výdrži → výdrž → uvolnění (lineárně
    v dB), `bNoRelease` (bicí) ignoruje note off, dokud obálka nedojde na výdrž.
    Řízení po 16 vzorcích, hlasitost s rampou uvnitř bloku, pozice 32.32,
    lineární interpolace. Kradení hlasu: nejtišší uvolněný, jinak nejstarší.
  - Číslování: `TSynth::AudioPCI` = 25 (`F0 7D 03 19 F7`), za Samplerem.
  - Poučení: úpravy souborů pomocnými skripty v Pythonu – zpětná lomítka v běžných
    (ne raw) řetězcích Python přeloží jako escape sekvence (`\a` = znak BEL,
    lomítko na konci řádku v Makefile / `config.h`); text se zpětnými lomítky
    vkládat nástrojem Edit nebo přes `chr(92)` a po úpravě zkontrolovat `git diff`.

- **FM Chips** (2026-12-09): `CFMChipsSynth` (`src/synth/fmchipssynth.cpp`, kopie
  obalu Chips) obaluje `CFMChipsCore` (`src/synth/fmchips/fmchipscore.cpp`, bez
  Circle, host test `tests/fmchips`) – FM čipy Yamaha z ymfm s MIDI vrstvou.
  - Čip: šablona `TYmfmEmu<čip, mix>` podle `FmChip` z ACRComp
    (`src/sound/ChipFm.cpp`, vlastní kód uživatele): zápis `port << 1 | adresa/data`,
    převzorkování průměrem nativních vzorků za výstupní vzorek (16.16), mix výstupů
    ymfm na L/P (OPN2 / OPM stereo, OPN a OPLL součet, OPNA FM L/P + SSG do obou).
    ymfm je **stejná kopie** `external/ymfm` (`81aec25`, jako ACRComp); Kernel.mk a
    `win/Makefile` nově překládají i `ymfm_opn.cpp` a `ymfm_ssg.cpp`.
  - YM2203 / YM2608: `set_fidelity(OPN_FIDELITY_MIN)` – výchozí věrnost počítá SSG
    taktem/8 (YM2608 ~1 MHz volání `generate`), minimum takt/24 a takt/48 (~166 kHz).
    SSG ladí jako AY s taktem/2 (OPN) a taktem/4 (OPNA) – ověřeno testem.
  - MIDI vrstva: hlas = kanál čipu (OPN2 / OPNA / OPLL / OPL 6, OPM 8, OPN 3 FM;
    OPN / OPNA navíc 3 hlasy SSG). Nota zapíše patch (stínové registry, jen změny),
    úroveň nosičů (TL patche + útlum velocity, CC 7, CC 11 po 0,75 dB = 40·log10),
    frekvenci (OPN fnum/blok podle takt/144 resp. /72, OPM KC/KF, OPL / OPLL fnum
    10 / 9 bitů) a klíč. 240× za sekundu (`ControlTick`) se přepočítá výška
    (pitch bend, softwarové vibrato CC 1, pokles výšky bicích) a obálka SSG.
  - **Nový úhoz na znějícím kanálu:** ymfm zpracuje změnu klíče až v taktu čipu –
    vypnutí a zapnutí mezi dvěma takty by obálku nerestartovalo. Klíč se proto
    vypne hned a zapne až na začátku dalšího `Render()` po `Step()` (4 nativní
    vzorky bez výstupu); stejně rytmus YM2413 / Y8950 (`m_nRhythmPending`).
  - YM2413 a Y8950 běží v rytmickém režimu (6 melodických kanálů + 5 bicích);
    rytmické patche Y8950 a frekvence kanálů 6–8 nastaví `ChipInit` (hodnoty
    z datasheetu YM2413, fnum OPL ×2). Výška tomů = frekvence kanálu 8 (i činel).
  - YM2612: ymfm emuluje nespojitost DAC (ladder effect) → stejnosměrný posun
    ~0,02 i v tichu. Horní propust 10 Hz na výstupu, po `SetChip` nastavená na
    klidovou úroveň čipu. `AllSoundOff` = `reset()` čipu + `ChipInit` (ROM
    nástroje a rytmus YM2413 jinak nejde hned ztlumit).
  - YM2608: rytmus ADPCM-A potřebuje vnitřní ROM čipu – ymfm ji nemá (čte přes
    `ymfm_external_read`, vrací 0) → bicí jako YM2203 (FM + šum SSG).
    **Doplněno 2026-12-18:** `CFMChipsSynth::Initialize` načte volitelnou
    `SD:fmchips/ym2608_adpcm_rom.bin` (8192 B; CRC32 proti `23C9E0D8` z MAME jen
    do logu) do `CFMChipsCore::LoadRhythmRom` (kopie 8 KB v jádře).
    `TYmfmEmu::ymfm_external_read` vrací pro `ACCESS_ADPCM_A` bajt ROM (adresy
    0x0000–0x1FFF; oblasti nástrojů nastavuje sám `ym2608::reset`), ostatní čipy
    a typy dál 0. S ROM `ChipInit` zapíše 0x11 (celková hlasitost 0x38) a
    0x18–0x1D (L+P, 0x1F) a `DrumOn` místo FM/SSG hlasu zapíše 0x18+n (pan CC 10,
    hlasitost 31 − útlum v krocích 0,75 dB) a klíč 0x10 = `1 << n` (bit 7 = 0;
    ymfm vzorek při novém klíči spustí od začátku). GM nota → nástroj je nové pole
    `TFMDrum::nAdpcm` (`fmchipspatches.cpp`). Bez ROM se nic z toho nezapisuje
    (beze změny proti dřívějšku).
  - Poučení (ADPCM-A v ymfm): kanály 4 a 5 (TOM, RIM) taktuje ymfm každý druhý
    takt obálky – hrají poloviční vzorkovací frekvencí (jako čip). Syntetická ROM
    v `tests/fmchips` to musí zohlednit. Výstup ADPCM-A přičítá ymfm k FM L/P
    (`m_last_fm`), takže mix OPNA (`MixOPNA`) se nemění.
  - **YM2610 a YM3526 (2026-12-20):** varianty 8 a 9 na konci seznamu (pořadí
    dřívějších zachováno). YM3526 = `ymfm::ym3526` v rodině `FamOPL` (stejné
    patche, rytmus a registry jako Y8950; OPL nemá výběr vlny, patche ho
    nepoužívají). YM2610 = `ymfm::ym2610` v rodině `FamOPNA` (výstupy FM L/P + SSG
    jako YM2608, SSG taktem/4, FM takt/144, `OPN_FIDELITY_MIN` = /144 ≈ 55,5 kHz –
    levnější než YM2608): čip má jen FM kanály 1, 2, 4, 5 (maska 0x36), hlasy 0–3
    se mapují přes `ChipChannel()` (klíč 0x28, registry operátorů, 0xA0/0xA4,
    0xB0/0xB4). ADPCM-A YM2610 je na portu 1 (0x00 klíč, 0x01 TL, 0x08–0x0D pan +
    úroveň, 0x10–0x2D začátek/konec v blocích 256 B, `addrshift` 8; ymfm porovnává
    konec jen v 20 bitech → sada max. 1 MB). `AttachAdpcm()` volí paměť a registry
    (YM2608 port 0 základ 0x10, YM2610 port 1 základ 0x00), `m_bAdpcmDrums` řídí
    `DrumOn` / `ChipInit`. Paměť YM2610: vlastní sada `ym2610_adpcma.bin`
    (`LoadAdpcmASet`, hlavička „ACRADPA1“ + 6× začátek/konec v bloku 0), jinak
    `BuildAdpcmAFromRhythmRom()` z ROM YM2608: dekódování + znovu zakódování
    (`EncodeAdpcmA`, greedy obraz dekodéru ymfm; na dekódovaných datech vrátí
    původní nibbly), TOM a RIM lineárně převzorkované 2× (YM2608 je hraje
    poloviční rychlostí, YM2610 všechny kanály stejně), ~9,5 KB. ADPCM-B nepoužito.
  - **YMF271 (2026-12-23):** varianta 10, rodina `FamOPX`. ymfm YMF271 nemá →
    `src/synth/fmchips/ymf271.cpp` / `include/synth/fmchips/ymf271.h` (`CYmf271`) je
    port FM části MAME `ymf271.cpp` (superctr, BSD-3, commit 148ff819) bez frameworku
    MAME; úpravy anotované `ACRSynth:` (vyříznuta PCM část, banka 5, časovače, IRQ,
    status, externí paměť a save state; vlna 7 = ticho; tabulky algoritmů z C++17
    `static inline` do anonymního namespace; cache fázového inkrementu bez LFO PM).
    Obal `CYmf271Emu`: port 0–3 = banka S1–S4, port 6 = utility (sync); nativně
    takt/384 = 44,1 kHz, na 48 kHz stejný fázový akumulátor 16.16 jako `TYmfmEmu`,
    ale s lineární interpolací (nativní kmitočet je nižší než výstupní). Výstup DO1
    (CH0/CH1), CH2/3 a EXT se zahazují. MIDI vrstva: 12 hlasů = 12 skupin ve 4op
    (`MaxFMVoices` 8 → 12), skupina g = nibble adresy `g + g/3`; registry 0 (KON),
    9/A (F-number přes západku), C (algoritmus) a D (úrovně L/P) se zapisují jen do
    S1 – čip je ve 4op kopíruje do celé skupiny. `m_Shadow` má 8 portů (dříve 2).
    Ladění: f = fnum · 2^(blok − 21) · fs, fnum normalizovaný do 2048–4095, blok −8..7.
    Patche `TOPXPatch` / `TOPXOp` (vlna WS, hloubka modulace ML, AM, akumulátor ACC;
    `TFMChipsPreset::nInstrument` = index do `FMPatchesOPX`). Bicí: `FMDrumPatches4`
    (OPN) převedené – algoritmus OPN → OPX `{0, 2, 3, 4, 6, 12, 10, 15}` při
    prohození S2 ↔ S3 (OPX čísluje řetězec S1>S3>S2>S4), KS + 1 (OPX KS 0–7).
  - Poučení (YMF271): pole FB slotu má dva významy – u S1 zpětná vazba (zákon OPM),
    u modulovaných slotů hloubka modulace (0 = 16π = jako OPM); akumulátor (Acc On)
    saturuje nezávisle na TL, na nosiči proto nejde řídit hlasitost – v patchi jen na
    modulátoru s hloubkou π (Fuzz Bass). `tests/infoscreen` ve worktree jde spustit
    s `--tmpfs /work:exec` (skript zapisuje binárky do `/work`, sdílený svazek netřeba).
  - Číslování: `TSynth::FMChips` = 26 (`F0 7D 03 1A F7`), za AudioPCI (25).
  - Pi kernel nestavěn: překlad s přepínači kernelu ověřuje
    `tests/fmchips/check_aarch64.sh` (~93 KB kódu včetně ymfm OPN/SSG).
  - Poučení: v heredocu Git Bash (`<<'EOF'`) se `\` na konci řádku uvnitř
    Python skriptu spojí s dalším řádkem – úpravy Makefile s pokračováním řádku
    dělat nástrojem Edit, ne skriptem z heredocu.
- **Granular** (2026-12-10): `CGranularSynth` (`src/synth/granularsynth.cpp`) obaluje
  `CGranularCore` (`src/synth/granular/granularcore.cpp`, bez Circle, host test
  `tests/granular`) a loader `GranularLoadWav` (`granularwav.cpp`, čtení přes
  rozhraní `CGranularReader` – wrapper FatFs, test paměť).
  - **Clouds, nebo Beads – rozhodnutí: Beads** (oba MIT, `external/eurorack`
    `f4cfa76`, Beads je v submodulu, nic se nestahovalo):
    - Clouds `GranularProcessor` je jeden monolitický granulátor (jedna výška, jeden
      buffer 118 KB + 64 KB) s pevným kmitočtem **32 kHz** (bloky 32, SRC jen 2:1
      pro low-fi) – pro 48 kHz by byl potřeba převzorkovač 3:2 a polyfonie = N celých
      procesorů s vlastním bufferem.
    - Beads běží nativně na 48 kHz (režim Digital), jeho bloky jsou šablony
      oddělené od bufferu: `DelayGranularPlayer::Render(&linka, …)` bere linku
      ukazatelem → **jedna společná linka pro všechny hlasy**, každý hlas jen
      vlastní generátor spouštění a 32 zrn. Má i vestavěné vlny (hraní bez vstupu),
      plynulou hustotu (pravidelně / náhodně), reverb a limitery.
    - Měření (`tests/granular`, PC v Dockeru, 1 s zvuku): Clouds 1 granulátor
      32 kHz ~8 ms; Beads 4 granulátory 48 kHz ~40–65 ms (≈ 10–16 ms na hlas,
      přepočteno na 48 kHz srovnatelné s Clouds ~12 ms). Zátěž rozhodnutí nemění,
      rozhoduje 48 kHz a sdílený buffer. Režimy Clouds (stretch, looping delay,
      spektrální) jsou v `TODO_GRANULAR.md` jako možná další varianta.
  - Překládají se jen `beads/dsp/trigger_generator.cc`, `mu_law.cc` a
    `beads/resources.cc` (vlny 100 KB); zbytek Beads je v hlavičkách. Příznaky jako
    Plaits (`-DTEST`, `plaits_prefix.h`, `-iquote`); `granularcore.cpp` obaluje
    hlavičky Beads `#pragma GCC diagnostic` (šablony fx_engine.h a další mají nepoužité
    parametry, s `-Wextra -Werror` chyba). stmlib `units`/`random` sdílí s Plaits.
  - Zdroj (buffer): smyčka zdroje se po vzorcích zapisuje do `beads::DelayLine`
    (16 bitů stereo, 10 s = 480 000 vzorků, 2 banky po 1 MB); při načtení se linka
    vyplní přesně zdrojem (`Trim()` + zápis) → s freeze pozice 0..1 = celý zdroj.
    Zpětná vazba a vstupní limiter jako `GranularProcessor` Beads (16 bitů).
    **Zápis do linky a čtení zrn musí být prokládané po vzorcích** – zrno počítá
    zpoždění relativně k zapisovací hlavě; po blocích by pozice skákala o délku bloku.
  - Vlny Beads: vlastní `CGranularWavePlayer` = `WavetableGranularPlayer::Render`
    bez ladicího `printf` (s `-DTEST` ho Beads tiskne při každém kradení zrna),
    suchá cesta `WavetableVoice`, banka = knob feedback (`HysteresisQuantizer2` jako Beads).
  - Hlas: `TriggerGenerator` s polem gate (první vzorek LOW při nové notě na znějícím
    hlase → nové zrno hned), hustota Beads pod 0,48 pravidelně / nad 0,52 náhodně,
    obálka lineární náběh / exponenciální uvolnění; zrna vznikají i během uvolnění.
    Suchá cesta buffer = zdroj s výškou noty (lineární interpolace) × 0,5 jako Beads.
  - `beads::DelayLine::Init` má assert na velikost bank + konec pro freeze, i když
    konec ukládá do poslední banky → alokace o 2 KB větší.
  - Výstup: součet hlasů × 0,4, limiter před reverbem, reverb Beads, výstupní
    limiter (náběh → překmit do ~1,05 u sinu), v wrapperu soft limiter. FTZ na
    jádru renderu (zpětná vazba, reverb).
  - Číslování: `TSynth::Granular` = 27 (`F0 7D 03 1B F7`), za FM Chips (26).
  - Pi kernel nestavěn: `tests/granular/check_aarch64.sh` (~155 KB kódu a dat).
  - Poučení: newlib s `-std=c++14` nemá v `std::` C99 funkce (`std::lrint`,
    `std::round`, `std::isfinite`) – host g++ a MinGW je mají, chyba se ukáže až
    v kontrole aarch64; zaokrouhlovat `std::floor(x + 0.5f)`.
  - Poučení: Python `open(…, 'w')` na Windows píše `\r\n` – soubory s LF se celé
    změní; číst a zapisovat s `newline=''`.
- **Vector** (2026-12-10): `CVectorSynth` (`src/synth/vectorsynth.cpp`) obaluje
  `CVectorCore` (`src/synth/vector/vectorcore.cpp`, data `vectordata.cpp`; vlastní
  kód bez knihoven a bez Circle, host test `tests/vector`).
  - Otevřená emulace Prophet VS / Wavestation neexistuje (rešerše F2) – vlastní
    engine. Plaits / Braids nepoužity: vlastní spektra stačí a engine pak nemá
    závislosti ani příznaky `plaits_prefix.h`.
  - Vlny: 32 spekter (`VectorWaveSpectrum`: amplituda a fáze 512 harmonických),
    aditivně do tabulek 1024 vzorků × 10 mipmap (512, 256, … 1 harmonická), 1,3 MB
    float na haldě, ~30 ms při startu (sinus z celočíselné tabulky). Mipmapa se
    volí po blocích tak, aby nejvyšší harmonická < 0,45 fs; normalizace podle
    úrovně 0 (stejná hlasitost všech oktáv). Bez crossfade mezi mipmapami.
  - Hlas: 4 oscilátory s 32bit fází, lineární interpolace; váhy z X/Y otočením
    diamantu o 45° na čtverec a bilineárně (součet vah 1), mezi bloky (16 vzorků)
    lineárně. Řada vln = 2 fáze na oscilátor (aktuální a další krok, crossfade);
    krok končí na hranici bloku.
  - Obálka vektoru po blocích: úsek z aktuální polohy do cílového bodu; smyčka
    `nLoopStart..3` skokem (z bodu 3 do začátku smyčky za čas `Times[loopStart]`,
    u smyčky od 0 uzavře kruh) nebo tam a zpět; po puštění do bodu 4 za `Times[3]`.
    Max. 4 úseky za blok (ochrana proti smyčce z nulových časů).
  - Filtr: ZDF ladder (Zavalishin) 4 póly, koeficienty po blocích, saturace vstupu
    Padé-tanh se zesílením 0,3 (sinus 0 dB → H3 ≈ −44 dB), kompenzace zisku 1 + k/2.
  - Výstup: součet hlasů × 0,35 × velocity, chorus (2 odbočky 7 ± 2 ms, LFO 0,45 Hz
    posunuté o 90° → L/P), v wrapperu soft limiter.
  - Číslování: `TSynth::Vector` = 28 (`F0 7D 03 1C F7`), za Granular (27).
  - Pi kernel nestavěn: `tests/vector/check_aarch64.sh` (~28 KB) přeloží i
    `src/mt32pi.cpp`, `controllermap.cpp` a `config.cpp` (Windows build je nemá,
    chyba v zapojení enginu by se jinak ukázala až při stavbě kernelu).
  - Poučení: newlib nemá ani `std::exp2` / `std::lround` – použít `exp2f`,
    `lroundf` (globální C funkce).
- **Faust** (2026-12-10): `CFaustSynth` (`src/synth/faustsynth.cpp`) obaluje
  `CFaustCore` (`src/synth/faust/faustcore.cpp`, presety `faustpresets.cpp`; bez
  Circle, host test `tests/faust`). Nástroje jsou C++ vygenerované kompilátorem
  **Faust 2.95.5** z vlastních `.dsp` (`src/synth/faust/dsp/`) do
  `src/synth/faust/gen/faust_*.cpp` + `include/synth/faust/faustgen.h`
  (`tests/faust/generate.sh`, kompilátor ze zdrojového tarballu v archivu přeložený
  v Dockeru `tests/faust/build_faust_compiler.sh` do svazku `mt32pi-work:/work/faust`).
  Generovaný kód je v gitu; po změně `.dsp` spustit `generate.sh` a host test.
  - **Licence (ověřeno v hlavičkách tarballu):** `physmodels.lib` a ostatní knihovny
    GRAME (`basics`, `maths`, `signals`, `delays`, `envelopes`, `noises`,
    `oscillators`, `routes`, `platform`, `reverbs.lib` / `stereo_freeverb`) jsou
    LGPL-2.1+ s „EXCEPTION TO THE LGPL LICENSE“ (vygenerovaný kód smí mít libovolnou
    licenci); `filters.lib` (`lowpass`, `highpass`, `dcblocker`, `tf2`,
    `allpass_comb`) a `instruments.lib` STK-4.3 (MIT styl); příklady
    `examples/physicalModeling` MIT. Data módů `englishBell` (LGPL-2.1+ s výjimkou)
    zkopírována do `bells.dsp`. Kompilátor LGPL-2.1+, do ACRSynth se nešíří.
    GPL-3.0-only funkce `reverbs.lib` (`vital_rev`, `kb_rom_rev1`) nepoužity. Vše
    slučitelné s GPL-3; vlastní `.dsp`, architektura a generovaný C++ GPL-3.0-or-later.
    Podrobně `archive/src/faust/README.md`.
  - **Architektura:** vlastní `tests/faust/arch_acrsynth.cpp` (třída v namespace
    `FaustGen`, továrna `CreateFaust<Nástroj>()`), přepínač `-scn CFaustDsp` (základní
    třída v `include/synth/faust/faustdsp.h`) – žádná architektura Faustu (poly-dsp,
    MIDI, std::map). Pozor: `-scn` nahradí v architektuře **každé slovo `dsp`** (i
    v komentářích a cestách `.dsp`) – cesty doplňuje `generate.sh` až po kompilaci.
    `generate.sh` doplní `(void)inputs;` do `compute()` (nástroje bez vstupu by
    varovaly `-Wunused-parameter`).
  - **Parametry:** ploché názvy prvků UI (`freq`, `gate`, `gain`, `pressure`,
    `position`, `bright`, `character`, `attack`, `release`, `decay`, `vibdepth`,
    `vibrate`; modální model navíc `r2..r6`, `g2..g6`, `tube`), wrapper je najde přes
    `CFaustUI::AddZone` a píše před každým blokem (128 vzorků).
  - **Hlasy:** každý hlas má instanci všech 9 modelů (`Initialize()`, ~0,6 MB na hlas, s 8 hlasy a dozvukem ~6 MB,
    zpožďovací linky až 8192 floatů); přepnutí presetu = `instanceClear()` modelu.
    Mono presety: hlas 0 + zásobník držených not, legato jen mění `freq`
    (`si.polySmooth(gate, 0.999, 1)`: skok při náběhu brány, jinak klouzání).
    Nový náběh u znějícího hlasu: 1 vzorek s `gate = 0` (`bRetrigger`). Hlas se uvolní
    po 0,25 s ticha (< 1e-4) po puštění.
  - **Výkon – poučení:** (1) parametry, které mění koeficienty filtrů (jas,
    charakter, místo úderu u modálních modelů), **nevyhlazovat `si.smoo`** – Faust
    pak počítá `pow`/`tan`/`tanh` v každém vzorku (zvony 5× dražší); bez vyhlazení
    je spočítá jednou za blok. (2) **Denormály**: Faust `-ftz 2` maskuje jen stavy
    zpětných vazeb, mezivýsledky modálních filtrů zůstaly denormální (x86: zvony
    4× pomalejší podle délky doznění). `CFaustCore::Render` proto zapne hardwarový
    flush-to-zero (x86 MXCSR FTZ|DAZ, aarch64 FPCR.FZ bit 24) a po výpočtu vrátí
    původní stav; generuje se bez `-ftz`.
  - **Delší vlnovody:** `pm.maxLength` = 3 m nestačí pod ~110 Hz (kytara E2, cello,
    kontrabas). `common.lib`: `pmx = library("physmodels.lib")[maxLength = 9;];`
    (Faust „environment modification“) – modely z `pmx` mají linky do 38 Hz.
  - **Ladění modelů:** `physmodels.lib` 2.95.5 má fity ladění pro výchozí parametry:
    flétna jen s embouchure 0,5 a tlakem ≥ 0,8 (0,35 = −190 centů, nízký tlak −50 až
    −90 centů, pod B3 přeskakuje), žestě jen s napětím rtů 0,5 (±0,05 = desítky
    centů) – proto pevné hodnoty a omezené rozsahy tlaku (`tests/faust/faust_test
    --sweep`). Zvony: módy `englishBell` × freq / 493,331 (3. mód „prime“ = nota).
  - Číslování: `TSynth::Faust` = 29 (`F0 7D 03 1D F7`), za Vector (28).
  - Pi kernel nestavěn: `tests/faust/check_aarch64.sh` (~118 KB textu, vč.
    `src/mt32pi.cpp`, `controllermap.cpp`, `config.cpp`); nedefinované matematické
    symboly generovaného kódu (`tanhf`, `powf`, `atan2f`, …) ověřeny v newlib libm.
- **Tape** (2026-12-10): `CTapeSynth` (`src/synth/tapesynth.cpp`) obaluje `CTapeCore`
  a `CTapeSet` (`src/synth/tape/tapecore.cpp`; vlastní kód bez Circle, host test
  `tests/tape`). Otevřená emulace Mellotronu / Chamberlinu neexistuje (rešerše F4).
  - Vzorky: WAV čte `GranularLoadWav` (Granular) s novým parametrem `bNormalize`
    (výchozí `true`, Tape `false`) – převzorkuje na 48 kHz, Tape smíchá do mono
    int16. Sada se normalizuje jedním měřítkem (nejhlasitější klávesa −1 dB), aby
    zůstaly poměry hlasitostí kláves. Nota z názvu souboru (poslední `<A-G>[#|b|s][-]<oktáva>`
    bez písmene před a písmene / číslice za; samotné číslo = MIDI nota), jinak `smpl`;
    duplicitní nota se odmítne (první podle abecedy vyhrává, např. `C3 v1`).
  - Sady = podsložky `[tape] path`, načte se jen vybraná (při přepnutí varianty
    v UI vlákně, mimo zámek audia; výměna ukazatele pod zámkem, stará sada se smaže
    po uvolnění zámku). Bez načtené sady `Initialize()` selže (`No tape samples`),
    `CPanel::NeedFor` = `WAV -> tape/<set>/`.
  - Hlas: pozice 32.32 (48 kHz), Hermite, poměr = 48000/fs × rychlost × 2^(půltóny/12)
    × (1 + wow + flutter + podladění náběhu), počítaný po blocích 16 vzorků. Wow =
    společný capstan (sinus 0,6 Hz + náhodný drift) + 35 % vlastní sinus s fází a
    rychlostí podle klávesy; flutter = sinus 9,5 Hz + filtrovaný šum (15 Hz), 30 %
    vlastní šum pásku. Konec pásku: 30 ms před koncem (délka pásku nebo vzorku)
    rychlé stažení 20 ms → hlas volný.
  - Výstup: součet × 0,3, šum (bílý přes horní propust 400 Hz, úroveň ∝ √Σ úroveň²
    hlasů), saturace Padé-tanh (drive 1–5), TPT SVF dolní propust (tón), mono do
    obou kanálů; soft limiter ve wrapperu.
  - Číslování: `TSynth::Tape` = 30 (`F0 7D 03 1E F7`), za Faust (29).
  - Poučení: `newlib` printf bez jistoty `%f` – displej píše čas v desetinách přes
    celá čísla. Selftest Windows prochází varianty → s velkými sadami trvá déle
    (načítání WAV); syntetické sady jsou ~90 MB v `out\win\tape\`.
  - Přibalené pásky (2026-12-23): `tests/tape/make_ccby_sets.py` převádí C pole PicoFaceMT
    (`mello_*.cpp`, 22,05 kHz, zóny se smyčkou) přímo ze ZIPu snapshotu na `<nota>.wav`;
    engine smyčky nezná, proto se smyčka rozvine do 12 s (`CTapeSet::MaxSeconds`) –
    soubory 4× větší, kód beze změny. Volá ho `tools/install_banks.py`. Švy kontroluje
    `tests/tape/check_ccby_sets.py`, ladění `tape_scan` (odhad f0 ±6 půltónů – oktávu
    navíc neodhalí, na to spektrum v `check_ccby_sets.py`).
- **Bristol** (2026-12-10): `CBristolSynth` (`src/synth/bristolsynth.cpp`) obaluje
  `CBristolCore` (`src/synth/bristol/bristolcore.cpp`, bez Circle, host test
  `tests/bristol`) nad **Bristolem 0.60.11** (Nick Copeland, GPLv3+, tarball ze
  SourceForge, `archive/src/bristol/`). 6 emulací: Minimoog, Explorer (Voyager),
  Prophet-5, OB-X, Juno-60, Odyssey.
  - **Kopie zdrojů** `src/synth/bristol/upstream/` (není git, jako reSIDfp u SID):
    34 `.c` (operátory `dco`, `envelope`, `dca`, `filter`, `filter2`, `noise`, `lfo`,
    `prophetdco`, `hpf`, `junodco`, `dimensionD`, `expdco`, `arpdco`, `ringmod`, `blo`;
    algoritmy `bristolmm/explorer/prophet/obx/juno/odyssey.c`; `audioEngine.c`,
    `midinote.c`, `arpeggiator.c`, `activesense.c`, `soundManager.c`, `mixroutines.c`,
    `opmgt.c`; GUI `brighton<Mini|Explorer|Prophet|OBX|Juno|Odyssey>.c`) a jen
    použité hlavičky. Změněné (anglické komentáře `ACRSynth:`): `bristol.h` (bez
    `<config.h>`, `<pthread.h>`, `<strings.h>`, `<unistd.h>`, `sched_param`; BSD typy
    `u_char`/`u_int64_t` pro MinGW, `bzero`/`bcopy` jako `memset`/`memmove`,
    `printf`, `sleep`, `usleep` prázdná makra, `BRISTOL_RAMP_RATE` 10), `brighton.h`
    (totéž pro GUI), `bristolmidi.h` (prototyp s `pthread_t`), `bristolodyssey.c`
    (chyba PPC, viz níže), `midinote.c` (`RAND_MAX`, viz níže). Ostatní beze změny (ověřeno `cmp` s tarballem).
  - **Hostitel** `src/synth/bristol/bristolhost.c` nahrazuje démon Bristolu
    (`audiothread.c`, `midithread.c`, `midihandlers.c`, `bristolsystem.c`,
    `bristol.c`, `libbristol` malloc): paleta 14 operátorů, tabulky frekvencí (A3 =
    220 Hz), sekvence HELLO + `initBristolAudio` pro každou emulaci (všech 6 instancí
    `Baudio` při startu, aktivní je jen jedna v `audiolist`), MIDI noty přímo
    `rbMidiNote()` (jack ringbuffer = prázdné stuby), CC / pitch bend / aftertouch
    podle `midihandlers.c`, NRP/RP podle `bristolMidiController()`, systémové zprávy
    GUI (transpozice, hold, unison). Jedno vlákno pod zámkem enginu.
  - **Bezhlavé GUI** `src/synth/bristol/bristolgui.c`: originální `brighton<Synth>.c`
    se překládají beze změny proti náhradě libbrighton – `findSynth`,
    `bristolMidiSendMsg/NRP/RP` (přímo do hostitele), `loadMemory` (z
    `brightonRoutines.c`, paměti zkompilované), `brightonParamChange` (chování
    zařízení rotary / scale / button / lever z libbrighton: zaokrouhlení
    stupňovitých ovladačů, CHECKBUTTON bez callbacku), ostatní prázdné. Init
    rutina GUI postaví dispatch tabulku a pošle základní parametry, configure
    globály (gain, detune, glide, pitch bend; mono emulace `-hnp -retrig -lvel`
    jako `brighton.c`). Preset = MIDI program change vlastního `midiCallback` GUI
    (OB-X po načtení posílá šířky pulsů, které se během načítání neposílají);
    Explorer jen `loadMemory` (jeho callback paměť nenačte, jen `BRISTOL_STAT`).
    Knoby MIDI klávesnice = `BristolGuiSetControl` (jako pohyb ovladače panelu).
  - **Paměti:** `tests/bristol/gen_memories.py` → `bristolmemories.c` (165 pamětí,
    float hodnoty ovladačů; prázdné Mini 3 a 12 vynechány).
  - `-fcommon` pro kopii Bristolu: hlavičky obsahují předběžné definice (`blo`,
    `note_diff`, `pidsr`) sdílené mezi soubory; GCC ≥ 10 má `-fno-common` (chyba
    „multiple definition“).
  - **Chyba Bristolu – mono hlas po all notes off:** `allNotesOff()` označí hlasy
    KEYDONE, ale mono emulace s prioritou not (`-hnp`) hlas nechává v playlistu a
    `doAudioOps` KEYDONE zase maže; další nota vezme jiný hlas, starý se nikdy
    neuvolní a po několika all notes off emulace mlčí. `BristolHostAllNotesOff()`
    (i CC 120–127, hold off) proto po `allNotesOff()` vrátí všechny hlasy do
    freelistu (`hostResetVoices`, totéž při výběru emulace).
  - **Chyba Bristolu – Odyssey PPC:** pady Flat / Sharp počítaly ladění vzorcem
    knobu 0–1 se středem 0,5 (`ivalue * 2 - 1`) – puštěný pad = o půltón níž,
    Sharp z paměti o půltón výš. Opraveno na `ivalue` (−1 / 0 / +1) a pady se po
    načtení paměti pustí (paměti je obsahují, komentář GUI „should not save“).
  - **Chyba Bristolu – drift ladění ve Windows (pád):** `doMidiNoteOn` (`midinote.c`)
    bere náhodné číslo z vlastního 32bitového šumového generátoru (`nx1/nx2`), ale dělí
    ho `RAND_MAX`. glibc a newlib mají 2³¹−1, MinGW jen 32767 → `dTune` až ±detune·65536,
    obří / záporná frekvence a `junodco.c` četl vlnovou tabulku mimo rozsah (pád selftestu
    při zahřátí Juna, c0000005). Opraveno: dělí se 2³¹−1 (`BRISTOL_NOISE_MAX`).
    Pi (newlib) nebyl postižen. Host test v Linuxu to neodhalí – ve Windows spustit selftest.
  - **Žádná alokace za běhu:** `bristolmalloc` počítá bajty (2,4 MB při startu).
    Algoritmy Prophet / OB-X alokují buffery při prvním hlasu a `prophetdco.c`
    tabulky vln při prvním použití každého hlasu (`local->wave0`) → při startu
    „zahřátí“ každé emulace 16 notami (hlasy dočasně 16). Test hlídá, že se počet
    bajtů po `Initialize` nezmění.
  - Výstup Bristolu ±32767 → ×1/32768 × zisk varianty (medián noty A4 přes presety
    ≈ −24 dB), Bristol gain NRP 32 (0,125) jako v GUI. Bloky 64 vzorků, flush-to-zero.
    Drift ladění `-detune` (náhodně ± na notu, ne spojitě): Bristol 100 = ±10,5 centu,
    výchozí `[bristol] detune = 25`.
  - Displej: počet znějících hlasů počítá `Render()` (UI vlákno nesmí procházet
    seznamy hlasů enginu).
  - Číslování: `TSynth::Bristol` = 31 (`F0 7D 03 1F F7`), za Tape (30).
  - Pi kernel nestavěn: `tests/bristol/check_aarch64.sh` (~490 KB kódu a dat, jen
    libc/libm symboly; `printf` jen v `blo.c` při startu – nevkládá `bristol.h`).
  - Poučení: u převzaté aplikace s GUI v jiném procesu (Bristol: brighton ↔ engine
    přes socket) jde GUI vrstvu přeložit beze změny proti malé náhradě knihovny
    oken – mapování ovladačů a pamětí na parametry enginu se pak nemusí přepisovat.
  - Poučení: `printf`/`sleep` v převzatém C kódu potlačit makrem v jeho společné
    hlavičce až za `#include <stdio.h>` (deklarace se makrem nerozbije).

- **TX81Z** (2026-12-11): `CTX81ZSynth` (`src/synth/tx81zsynth.cpp`) obaluje
  `CTX81ZCore` (`src/synth/tx81z/tx81zcore.cpp`, bez Circle, host test `tests/tx81z`)
  nad ymfm YM2414 (OPZ, TX81Z / DX11) a YM2164 (OPP, FB-01); čtení bank SysEx
  `src/synth/tx81z/tx81zvoice.cpp` (VMEM, VCED + ACED, FB-01; offsety podle Edisyn).
  Podrobně `README_TX81Z.md`.
  - TSynth 32 (`F0 7D 03 20 F7`), za Bristol (31). Z `CPanel::AddPlannedEngines`
    odebrány FB-01 a TX81Z (tehdy zbývalo XG MU50, TG100, SC-88Pro, CZ-101, GZ-70SP).
  - **ymfm OPZ (81aec25) má chybu v pevné frekvenci** (`compute_phase_step`:
    krok `(75·f) >> 12` bez posunu o 10 desetinných bitů fáze → 1024× nižší tón).
    Oprava bez změny submodulu: `src/synth/tx81z/tx81zymfm.cpp` vloží
    `ymfm_opz.cpp` s makrem `#define op_fix_range(o) op_fix_range(o) + 10` (hlavička
    vložená předem, makro mění jen tělo .cpp). `ymfm_opz.cpp` proto **není** v
    `YMFM_SRCS` (Kernel.mk) ani `YM_SRCS` (win/Makefile) – jinak duplicitní symboly.
  - **OPZ v ymfm:** klíč 0x20+k jen pro kanál v registru 0x08; zápis 0x08 obnoví
    SL/RR (0xE0) a EG shift (0xC0 alt) z „presetové“ paměti čipu, která se plní
    jen po alternativním zápisu 0x40 (bit 7). SL/RR se proto vždy píše trojicí
    0x40 alt → 0xC0 alt → 0xE0, jinak by každý úhoz přepsal SL/RR nulou.
    Výstup L+P: 0x30 bit 0 a 0x20 bit 7 (0x30 nese i KF – psát s bitem 0).
  - OPP na 4 MHz (FB-01) hraje o 1,92 půltónu výš než tabulka kódů not OPM
    (3,579545 MHz) – korekce v ladění.
  - Převzorkování 55,9 / 62,5 kHz → výstup: vlastní polyfázový windowed-sinc
    (32 odboček, Kaiser β 7, 128 fází); FMChips průměruje bloky (horší alias).
  - `include/midiparser.h`: `SysExBufferSize` 4104 → 6400 (banka FB-01 6363 B).
  - Docker ve worktree: svazek `mt32pi-work-tx81z` (kopie `hammond/external`,
    `hammond/build-munt`, `hammond/build-fluidsynth` a `win/build-munt` ze
    `mt32pi-work`); `build-fluidsynth` je potřeba pro `check_aarch64.sh`
    (mt32pi.cpp vkládá `fluidsynth.h`).
  - Poučení: v testech nevolat funkci se stavem v argumentech `printf`/`Check`
    spolu s jinými voláními téhož objektu (pořadí vyhodnocení argumentů je
    nespecifikované – „nativní kmitočet 0 Hz“, zdánlivý návrat zvuku).

- **CZ-101** (2026-12-11): `CCZ101Synth` (`src/synth/cz101synth.cpp`) obaluje
  `CCZ101Core` (`src/synth/cz101/cz101core.cpp`, bez Circle, host test `tests/cz101`)
  nad portem čipu **uPD933 z MAME** (`src/synth/cz101/upd933.cpp`, BSD-3, bez
  `device_t`; úpravy s komentářem `ACRSynth:`). Čtení / zápis tónů SysEx
  `src/synth/cz101/cz101voice.cpp` (formát podle Edisyn `CasioCZ.java`).
  Podrobně `README_CZ101.md`.
  - TSynth 33 (`F0 7D 03 21 F7`), za TX81Z (32). Z `CPanel::AddPlannedEngines`
    odebrán CZ-101 (zbývá XG MU50, TG100, SC-88Pro, GZ-70SP).
  - **Bez firmwaru a ROM:** firmware CZ (uPD7810) řídí obálky přes IRQ čipu. Port
    místo IRQ nabízí `env_done()` (cíl dosažen, krok bez sustainu) a
    `env_current()` (aktuální hodnota pro bit směru dalšího kroku); osmikrokové
    obálky, sustain / end / uvolnění, vibrato a key follow dělá `CCZ101Core` v
    řídicím taktu po 32 vzorcích čipu. Vibrato, key follow a velocity jsou odhady
    (`TODO_CZ101.md`).
  - Čip ladí notu 62 na 442 Hz (takt CZ-101): korekce −40 v jednotkách 1/512
    půltónu, A4 v testu 440,00 Hz.
  - Párování hlasů 1+2' podle zapojení modulace v čipu: bity modulace v sudém
    registru 0x68+v platí pro hlas (v+6)&7, proto dvojice 5→0, 7→2, 1→4, 3→6.
  - MAME `upd933.cpp` používá C++20 (`std::numbers::pi`) a `machine().rand()`:
    náhrada konstantou a LCG, jinak výpočet beze změny (Pi: -std=c++14).
  - Převzorkování 40 kHz → výstup: stejný windowed-sinc jako TX81Z (mono).
  - Pi kernel nestavěn: `tests/cz101/check_aarch64.sh` (svazek `mt32pi-work`, ~28 KB
    kódu enginu, společné soubory se zapojením čisté s -Werror).
  - `docker/build_hammond.sh` beze změny: kopíruje celé `src/` a `include/`, engine
    nemá externí knihovnu.
  - Poučení: tóny s pomalým náběhem (Sweep Pad) neprojdou testem „tón zní“ v krátkém
    okně – vestavěné tóny ladit tak, aby zněly do ~1 s.
- **GZ-70SP** (2026-12-11): `CGZ70SPSynth` (`src/synth/gz70spsynth.cpp`) obaluje
  `CGZ70SPCore` (`src/synth/gz70sp/gz70spcore.cpp`, bez Circle, host test
  `tests/gz70sp`) nad portem **GT913 z MAME** (BSD-3): `h8.cpp` (jádro H8/300,
  ALU beze změny), `gt913.cpp` (intc, časovače, SCI, mapa paměti a I/O),
  `gt913_sound.cpp` (24 hlasů DPCM), vše v `namespace GT913Emu`
  (`include/synth/gz70sp/gt913emu.h`), bez `device_t`, plánovače a debuggeru;
  úpravy s komentářem `ACRSynth:`. Podrobně `README_GZ70SP.md`.
  - TSynth 34 (`F0 7D 03 22 F7`), za CZ-101 (33). Z `CPanel::AddPlannedEngines`
    odebrán GZ-70SP (zbývá XG MU50, TG100, SC-88Pro), `NeedFor` =
    `romsxgm.bin -> gz70sp/`.
  - Dekodéry instrukcí `h8.hxx` / `gt913.hxx` generuje MAME `h8make.py`
    (`tests/gz70sp/gen_hxx.sh`, typ `o` = H8/300, `g` = GT913). Python na Windows
    píše CRLF – skript je proto pouští v Dockeru a odstraní `\r`.
  - Jedno vlákno: `run_until()` pouští CPU po vzorcích zvuku (104 cyklů CPU =
    1 vzorek 144 230,77 Hz), události časovačů a SCI přes `internal_update` jako v
    MAME. **SCI zjednodušené na bajty:** MIDI bajty čekají ve frontě (8 KB) a do RDR
    se doručí po ≥ 4 800 cyklech (320 µs = rychlost MIDI), jen když firmware zapnul
    příjem (RE); bitové časování z BRR se neemuluje. Start čeká na RE (~0,5 s
    emulovaného času, ~30 ms na PC).
  - **Rychlá cesta fetch:** profil (gprof) ukázal `program_read16` (virtuální
    přístup přes mapu) jako nejdražší funkci; `read16i` čte instrukce z ROM přímo
    (`m_fetch_rom`), zátěž klesla ze ~177 na ~120 ms / 1 s.
  - ROM `romsxgm.bin` (SW-10): vzorky jsou little-endian, při načtení se prohodí
    bajty v rozsahu vzorků (jako `ctk551.cpp` u gz70sp).
  - ROM z instalátoru InstallShield 3 (`LANA3.Z`): 7-Zip ho neotevře, rozbalí ho
    `tests/gz70sp/extract_is3.py` (PKWARE DCL „blast“ podle zlib `contrib/blast`).
  - Pi kernel nestavěn: `tests/gz70sp/check_aarch64.sh` (~183 KB kódu enginu,
    společné soubory čisté s -Werror). `docker/build_hammond.sh` jen zapisuje
    `MAME_SHA` (port je v `src/`, nic se neklonuje).
  - Poučení: MAME generovaný kód s `[[fallthrough]]` jde přeložit s -std=c++14
    bez varování; emulace CPU s firmwarem se vyplatí profilovat hned po prvním
    zvuku (levné zrychlení fetch).
- **XG** (2026-12-11): `CXGSynth` (`src/synth/xgsynth.cpp`) obaluje `CXGCore`
  (`src/synth/xg/xgcore.cpp`, bez Circle, host test `tests/xg`) nad portem z MAME
  (BSD-3): **sdílené jádro H8** (`src/synth/h8/h8.cpp` + `include/synth/h8/h8core.h`,
  přesunuté z `gz70sp/`; GZ-70SP ho používá dál), `h8h.cpp` (H8/300H, dekodér
  `h8h.hxx`), `xgcpu.cpp` (periferie H83002 / H83003: intc, timer16, SCI, ADC,
  watchdog, refresh; porty a ADC strojů DB50XG / MU10 / MU50), `swp00.cpp`
  (zvukový čip, `namespace XGEmu`). Podrobně `README_XG.md`.
  - TSynth 35 (`F0 7D 03 23 F7`), za GZ-70SP (34). Z `CPanel::AddPlannedEngines`
    odebrán XG MU50 (zbývá TG100, SC-88Pro), `NeedFor` = `XG ROMs -> xg/`.
  - Varianta = model s firmwarem na SD (jako SC-55), vlnová ROM se hledá ve
    třech sadách názvů (obsah je stejný). `[xg] model` = model po startu.
  - `swp00.cpp` je strojový port (`tests/xg/port_swp00.py`): `m_stream->update()`
    → líný `sync()` podle cyklů CPU, `run_samples(n)` dojede CPU přesně na n
    vzorků 44,1 kHz. V `Kernel.mk` má `-Wno-sign-compare` (MAME kód).
  - `h8h.hxx` generuje `tests/xg/gen_hxx.sh` (typ `h`), stejně jako u GZ-70SP v
    Dockeru kvůli LF.
  - Watchdog firmwaru (reset) se provádí mezi dávkami (`request_reset`), DMA se
    neemuluje (jen počítadlo zápisů), LCD MU50 = pahýl HD44780.
  - Pi kernel nestavěn: `tests/xg/check_aarch64.sh` (~326 KB kódu, společné
    soubory čisté s -Werror).
  - **Oprava SWP00 (souběh obálky)**: firmware při uvolnění zapíše rychlost
    poklesu a ~16 cyklů po ní cíl 0xff; krok vzorku mezi zápisy ukončil pokles na
    starém cíli 0 (`DECAY_DONE`) a hlas zněl dál (MU50 na 10 MHz, slabě i
    DB50XG). `decay_level_w` pokles znovu spustí. Chyba je i v MAME.
  - Poučení: emulace s líně synchronizovaným zvukovým čipem je citlivá na pořadí
    zápisů registrů vůči krokům vzorku – „zaseknuté“ noty hledat výpisem stavu
    obálek (režim, úroveň, cíl) zaseknutých kanálů, ne v MIDI vrstvě; a pokaždé
    testovat i model s jiným taktem CPU.
  - Poučení: v testu panoramy a doznění vypnout dozvuk / chorus (CC 91 / 93 = 0),
    jinak efekt v pravém kanálu a v ocasu zkreslí výsledek.
- **TG100** (2026-12-11): `CTG100Synth` (`src/synth/tg100synth.cpp`) obaluje
  `CTG100Core` (`src/synth/tg100/tg100core.cpp`, bez Circle, host test
  `tests/tg100`) nad portem z MAME (BSD-3, ovladač `tg100` je IMPERFECT_SOUND).
  Podrobně `README_TG100.md`. Části portu:
  - `h8500.cpp`: jádro H8/500, **vlastní**, nesdílí `src/synth/h8/`. Jde o jinou
    rodinu CPU. Dekodér `h8500.hxx` generuje `h8500make.py` přes
    `tests/tg100/gen_hxx.sh`.
  - `tg100cpu.cpp`: periferie H8/520 (INTC, FRT, 8bit časovač, SCI, ADC), EEPROM
    93C46 na portu 5 a zapojení stroje.
  - `tg100sound.cpp`: GEW8 + MultiPCM + YM3413 v `namespace TG100Emu`.

  Zapojení do ACRSynth:
  - TSynth 36 (`F0 7D 03 24 F7`), za XG (35). Z `CPanel::AddPlannedEngines`
    odebrán TG100 (zbývá SC-88Pro). `NeedFor` = `TG100 ROMs -> tg100/`.
  - Varianty nejsou, preset = program kanálu 1. Knoby jsou jen CC, které
    firmware zpracuje (měřeno testem): 1, 10, 11, 64, 91.
  - `tg100sound.cpp` je strojový port (`tests/tg100/port_sound.py`).
    `m_stream->update()` nahradila líná synchronizace podle cyklů CPU.
  - V `Kernel.mk` má `-Wno-sign-compare` jen `h8500.o` (generovaný dekodér).
  - Pi kernel nestavěn: `tests/tg100/check_aarch64.sh` (~193 KB kódu, společné
    soubory čisté s -Werror).

  Opravy MAME kódu:
  - **Sloty GEW8 7/15/23/31.** Firmware je vybírá, `VALUE_TO_CHANNEL` pro ně
    vrací -1 a MAME zapisuje do `m_slots[-1]`. V portu to byl segfault. Zápis se
    proto zahodí (guard v `port_sound.py`).
  - **Registr WCR (0xfff8)** je v MAME nenamapovaný (`#if 0` v `h8520.cpp`).
    Port to zachovává: při startu na něj připadne jeden přístup.

  Poučení:
  - **Vyřazení LOG řádků z MAME nesmí měnit tok programu.** V `ym3413::cd_w` je
    `if (neznámá hlavička) LOGMASKED(...);` a hned za ním `command(...)`. Smazání
    LOG přesunulo `command()` pod `if`, takže efektový DSP nedostal program a
    dozvuk mlčel. Přitom žádný test zvuku nepadl. Generátor teď LOG nahrazuje
    prázdným blokem `{ }`. U strojových portů kontroluj `if` / `else` bez
    složených závorek kolem odstraněných řádků. Diagnostika, která chybu
    odhalila: špička sendu do DSP > 0, výstup DSP = 0, počet přijatých příkazů.
  - **Test CC nesmí porovnávat průběhy.** Dva záznamy téže noty se liší fází,
    LFO a zpožděním zpracování MIDI ve firmwaru. Kontrolní kanál pak vycházel
    „jiný“ víc než kterýkoli CC. Fungují fázově necitlivé příznaky po oknech
    20 ms:
    - obálka RMS, vyvážení L/(L+P), kolísání kmitočtu z průchodů nulou;
    - zarovnání na nástup noty;
    - první nota po program change se zahraje navíc (zahřátí);
    - vibrato se počítá jen z ustálené části (obálka nad 10 % maxima). Square
      Lead po náběhu klesne na čtvrtinu, práh 50 % vibrato vyřadil.
  - V kontejneru `mt32pi-build` není gdb. Pád v emulaci najde
    `-fsanitize=address,undefined` (zásobník i index mimo pole).
- **Pd** (2026-12-11): `CPdSynth` (`src/synth/pdsynth.cpp`) obaluje `CPdCore`
  (`src/synth/pd/pdcore.cpp`, bez Circle, host test `tests/pd`) nad libpd 0.16.1
  a pure-data 0.56-5 (BSD-3). Podrobně `README_PD.md`.
  - Zdroje: `docker/fetch_libpd.sh` stáhne libpd a pure-data podle commitu do
    `external/libpd` ve svazku (nejsou submodul repozitáře). Seznam souborů jádra
    je v `libpd.mk` (`LIBPD_SRCS`, `LIBPD_DEFS`), sdílí ho `Kernel.mk`,
    `win/Makefile` a skripty testů.
  - TSynth 37 (`F0 7D 03 25 F7`), za TG100. Varianta = podsložka `pd/`, preset =
    patch. Program change přepíná patch (do Pd nejde). Profil knobů CC 20–27 a
    táhel CC 70–77 beze změny, F9 = CC 7.
  - **Pd jádro se překládá beze změny.** Newlib z circle-stdlib nemá sockety,
    vlákna (`_POSIX_THREADS`), `glob`, `nftw`, `mman.h` aj.:
    - hlavičky `include/pdcompat/` (sys/socket.h, netinet/*, arpa/inet.h, netdb.h,
      sys/ioctl.h, sys/mman.h, ftw.h a `pthread.h` přes `#include_next`);
    - funkce `src/synth/pd/pdcompat.c` (jen Circle): sockety a `pthread_create`
      vrací chybu, mutexy nic nedělají, `glob` vrací `GLOB_ABEND` (newlib nemá
      `GLOB_NOMATCH`), `lstat` = `stat`.
  - **`-I include/pdcompat` musí být před cestami newlib.** Pravidlo C v Circle
    `Rules.mk` dává `CFLAGS` před vlastní přepínače a target-specific `+=` přidá
    na konec. Objekty libpd a `pdcompat.o` proto mají vlastní statické pravidlo v
    `Kernel.mk`. `pthread.h` se v Pd vkládá jako `<pthread.h>` i `"pthread.h"`.
  - `PDTHREADS=0` v upstreamu nejde přeložit (`m_sched.c`), zůstává výchozí
    hodnota a mutexy jsou prázdné. Engine volá Pd vždy pod svým zámkem.
  - **Soubory:** Pd čte patche přes `open()`. Na Pi ho newlib převede na FatFs
    `f_open` s cestou beze změny, proto cesty `SD:pd/<banka>` (FatFs svazek „SD:“,
    relativní cesty `FF_FS_RPATH`). Ve Windows převede `ACR_MapPath` a `\` → `/`.
  - `libpd_init` jen jednou za běh (statický příznak), při přepnutí enginu se
    patch zavře, ne jádro. Výstup Pd je prokládaný, render přes FIFO bloků 64
    vzorků. Pd počítá DSP stále (i bez not), zátěž se měří vždy.
  - Ve Windows je v hlavičkách Pd `EXTERN` = `__declspec(dllimport)` bez
    `PD_INTERNAL`: `pdcore.cpp` se proto překládá s `-DPD_INTERNAL`. Link
    potřebuje `-lws2_32`.
  - Pi kernel nestavěn: `tests/pd/check_aarch64.sh` (jádro Pd ~764 KB kódu, z
    Circle potřebuje jen malloc / mem*, vlastní a společné soubory čisté s
    -Werror).
- **Combo** (2026-12-14): `CComboSynth` (`src/synth/combosynth.cpp`, vzor
  Theremin) obaluje `Combo::CComboCore` (`src/synth/combo/`):
  - `combofilter` navrhuje filtry z hodnot součástek: příčkový článek → ABCD
    polynomy → kořeny → bikvady bilineární transformací; zesílení se srovná
    na analogovém vrcholu do 5 kHz. Umí zapsat netlist pro ngspice
    (`tests/combo/spice/`).
  - `combomodels` drží 4 modely jen jako data (`TModel`: sítě součástek, řady,
    žebříky táhel `TLadder`, tvarování karet generátoru `TGenShaping`,
    vibrato, klíčování, perkuse, saturace); nový model nemění kód jádra (postup
    v `README_COMBO.md`). `combocore` dělá syntézu: 12 akumulátorů fáze nejnižší oktávy, oktáva j = fáze << j (přesné
    dělení), PolyBLEP jen blízko hran, blok 32 vzorků.
  - **Optimalizace:** odbočky kláves se počítají jednou za blok. Ustálené klávesy
    (bez obálky) se sčítají do matice zesílení generátor × sběrnice, takže každý
    generátor se míchá jednou bez ohledu na počet kláves. 61 kláves s Leslie a
    dozvukem: 35–53 ms CPU na 1 s na PC (předtím 80–99).
  - Výstup: sběrnice dávají u akordu úroveň 0,6–14 (sčítají obdélníky 1),
    proto pevné `MixLevel` 0,06 před saturací a `nOutGain` modelu na vyrovnání.
  - Poučení: newlib (`-std=c++14`) nemá ani `std::fmax` / `std::fmin` – použít
    `std::max` / `std::min`. Kontrola symbolů v `tests/combo/check_aarch64.sh`
    musí brát i libstdc++ / libgcc / libgcc_eh (`_Unwind_Resume`,
    `__gxx_personality_v0`), jinak hlásí falešně chybějící symboly.
- **Home Keys** (2026-12-15): `CHomeKeysSynth` (`src/synth/homekeyssynth.cpp`,
  vzor XG) obaluje `CHomeKeysCore` (`src/synth/homekeys/`), klávesy Casio GT913
  z MAME `casio/ctk551.cpp`.
  - **Sdílené jádro GT913** (`include/synth/gz70sp/gt913emu.h`, `gt913.cpp`) je
    zobecněné, ne zkopírované: `gt913_config` (velikost ROM / RAM, SCI pro MIDI –
    klávesy SCI0, GZ-70SP SCI1 – a takt; rychlost bajtu SCI = takt × 32 / 100000),
    virtuální háčky `port_input` / `adc_input` / `ext_read8` / `ext_write8`
    (externí sběrnice ≥ 0x380000 = DSP port kláves), FIFO klávesnicového řadiče
    (16 položek, kód = řádek << 3 | sloupec, bit 7 = uvolnění, IRQ 5) a vstup NMI
    (hrana jako `h8_intc` v MAME, tlačítko napájení). Výchozí chování = GZ-70SP;
    regresní host test GZ-70SP po změně ALL OK.
  - **Dekódování ROM** dělá MAME na little-endian hostiteli: soubor je slovo LE
    W(i), CPU čte big-endian. Prosté `ROM_LOAD16_WORD_SWAP` → slovo CPU = W;
    `init_ap10` (AP-10, CTK-630) prohazuje bity datového slova; `init_ctk530`
    navíc adresy (bitswap 19 bitů). U oblastí `ROM_REGION16_BE` pozor na to, co je
    „nativní“ slovo: region CPU (big-endian H8) je po post-processu MAME uložený
    jako nativní slova = slova CPU, takže `init_ap10` / `init_ctk530` pracují
    přímo s W, **bez** prohazování bajtů (první verze bajty prohazovala a firmware
    spadl po ~20 ms). Ověřeno host testem.
  - Spínač režimu CTK-551 se čte přes klávesnicový řadič (KI1) → při zapnutí se do
    FIFO vloží stisk 0x65; CTK-601 čte spínač přes DSP port (PB). Vstupy MAME
    `IPT_CUSTOM` active-low se XORují s výchozí hodnotou – při převodu na konstanty
    to nezapomenout.
  - Náběh: emulace do povolení příjmu SCI **a** konce standby (max. 10 s). CTK-601
    a CTK-530 po studeném startu povolí SCI a pak se samy vypnou (auto power off,
    SLEEP); ve standby se proto stiskne tlačítko napájení (NMI) a drží se
    **150 ms** – firmware po probuzení přepne hranu NMI a čeká na uvolnění (MAME
    uvolňuje NMI nejdřív za 100 ms; krátký pulz 14 ms nestačil). Pak 100 ms
    ustálení.
  - Sady MAME 0.264 mají ROM pod staršími názvy (`ctk551.lsi2` …), engine hledá
    oba názvy (`pRomFileOld`). Počty hlasů přes MIDI se dají změřit host testem
    s `HOMEKEYS_PROBE=1`.
  - Poučení: při buildu pro Windows může být `out\win\ACRSynth.exe` zamčený
    spuštěnou aplikací (jiné session / uživatel) – nezabíjet cizí proces, slinkovat
    s `OUT=/out/win_<engine>` (objekty v `/work/win/obj` už jsou přeložené).
  - **Klávesy Yamaha bez MIDI** (2026-12-15): `CHomeKeysCore` drží jeden stroj
    `CHomeKeysMachine` (`include/synth/homekeys/homekeysmachine.h`: Boot,
    GetNativeRate, Run do int16 stereo, MIDI, hlasy, pád). Casio =
    `homekeysgt913.cpp` (dosavadní kód beze změny chování). Yamaha dědí z
    `CKeyMatrixMachine` (`homekeysmatrix.cpp`): fronta událostí v čase nativních
    vzorků, každý vstup (klávesa 0–127, tlačítko 128+) drží stav nejméně 12 ms
    (tlačítka 60 ms), program change = sekvence tlačítek z `VoiceButtons`.
    Odvozený stroj jen převede stav na řádky matice podle zapojení MAME.
  - **HD6301Y0** (`hd6301emu.cpp`, `6800ops.hxx` z MAME beze změny): třída
    `hd6301y_device` s háčky `ext_read` / `ext_write` / `port_input` /
    `port_output`; E = xtal / 4, takt CPU na vzorek ymfm (49 716 Hz) v pevné řádové
    čárce 32.32. FM z **ymfm projektu** (`external/ymfm`, YM3812 / YM2413), žádná
    druhá kopie; časovače OPL přes `ymfm_set_timer` (odpočet po 72 taktech čipu).
  - **GEW7** (`gew7emu.cpp`): W65C02 bez frameworku MAME – instrukce generuje
    `tests/homekeys/gen_w65c02.py` jen ve variantě „full“ (instrukce se dokončí
    vždy, `m_icount` může skončit záporný a dluh se odečte příště). Běh se dělí
    na úseky do další události časovače (`internal_update` zkracuje úsek místo
    `m_bcount`), aby IRQ přišlo na správné instrukci. PCM se generuje po 72
    taktech CPU (= 1 vzorek 111 111 Hz), proto netřeba `stream->update()`.
    Modely GEW7 mají horní propust 16 Hz (FILTER_RC set_ac v MAME).
  - **Rodina GEW7** (`homekeysgew7.cpp`, 9 modelů): jeden stroj řízený tabulkou
    `gew7models.hxx`, kterou generuje `tests/homekeys/gen_gew7_models.py`
    z `INPUT_PORTS` v `ympsr150.cpp`. Napodobuje ioport MAME: čtení = vlastní
    pole (`keys_r`, přepínač) nahradí své bity, výsledek XOR defvalue (pole
    aktivní v 0); nezapojený vstup čte 0xff (`m_in_cb(*this, 0xff)`); zápis
    projde `port_pullup_w` (pull-upy na bitech nastavených jako vstup) a
    výstupní pole dostanou (hodnota XOR defvalue). `gew7_device` má nově
    `port_force_bits` (PSR-75: PF 6–7 = model).
  - Poučení: `port_pullup_w` zapisuje do ioportu, takže port je výstupní, i když
    v konfiguraci není `set_ioport` pro zápis. Ioport dostává celý latch portu
    bez masky DDR – s maskou zůstával na PSR-180 vybraný sloupec displeje
    (`pwm_col_w`) a firmware viděl číslice jako bicí pady (empiricky,
    `tests/homekeys/gew7_button_diag.cpp`).
  - Poučení: Circle definuje makro `BIT(n)` (přes `<cassert>`), které se bije
    s MAME `BIT(x, n)` – v portech použít explicitní posuny nebo `#undef BIT` a
    lokální šablonu; v hlavičkách `BIT` nepoužívat. `std::clamp` je C++17, kernel
    i testy jsou C++14.
- **Ensoniq** (2026-12-15): `CEnsoniqSynth` (`src/synth/ensoniqsynth.cpp`, vzor
  TG100) obaluje `CEnsoniqCore` (`src/synth/ensoniq/`). Podrobnosti v `README_ENSONIQ.md`.
  - **Porty z MAME bez frameworku:** `esq_es5505.cpp` (OTIS z `es5506.cpp`),
    `esq_es5510.cpp` (ESP), `esq_duart.cpp` (MC68681 bez bitového sériového
    rozhraní, bajty do FIFO). Stroj podle `esq5505.cpp` / `esqpanel.cpp` /
    `esqvfd.cpp` je v `ensoniqcore.cpp`. Úpravy převzatého kódu mají komentář
    `ACRSynth:`.
  - **Druhá kopie Musashi:** 86Box `m68kcpu.c` / `m68kops.c` se přeloží
    podruhé přes `ensemu_m68k*.c`. `ensm68k_config.h` přejmenuje všechny
    vnější symboly na `ens_*`, takže se nebije se SoundScape. Softfloat je
    sdílený (`sscapeemu_softfloat.c`). Musashi je globální, proto jen jeden
    `CEnsoniqCore` najednou (`s_pMachine`). Kontrola `nm` je v
    `build_ensoniq_test.sh` i `check_aarch64.sh`.
  - **Poučení – úroveň IRQ musí platit hned:** firmware VFX v obsluze DUARTu
    čte ISR. Když nenajde obsloužený bit, skončí `SYSTEM ERROR 145`. Úroveň IRQ
    přepočítávaná jen mezi úseky CPU (po N cyklech) nechala CPU znovu vstoupit do
    ISR po vynulování příznaku. Řešení: `UpdateIRQ()` hned po každém přístupu k
    OTIS / DUARTu. `m68k_set_irq` v Musashi jen uloží úroveň, volat ho z
    paměťových callbacků je bezpečné. Platí pro každou emulaci 68000 s
    periferiemi.
  - **Prázdná NVRAM:** firmware chce „PRESS ANY KEY“ a pak obnoví tovární
    programy. Jádro stiskne tlačítko 62 přes emulovaný panel a počká 3 s.
  - **Názvy presetů z VFD:** jádro sleduje atributy VFD (podtržení = vybraný
    program). Při náběhu pošle program change 0, 6, … 54 a čeká, až VFD ukáže
    `INTn` a je 300 ms beze změny. Kratší čekání (150 ms) četlo napůl
    překreslený displej.
  - **Náběh bez ESP:** `Tick(false)` přeskočí ES5510 (náběh 1,1 s → 0,25 s na
    PC). `effects = off` je výchozí kvůli zátěži, viz `TESTS_ENSONIQ.md`.
  - **TSynth 40 bez enginu 39:** Home Keys (39) vzniká v jiné větvi. Tady je
    `TSynth::HomeKeys` a `ENUM(HomeKeys, homekeys)` jen jako zástupce:
    `win/hat.cpp` převádí `TSystemDefaultSynth` na `TSynth` přes číslo, takže
    obě řady musí mít stejné pořadí. `controllermap.cpp` má pro 39 prázdný profil
    (static_assert počítá do `TSynth::Ensoniq`), při sloučení ho nahradit.
- **Guitar** (2026-12-15): `CGuitarSynth` (`src/synth/guitarsynth.cpp`, vzor
  Combo) obaluje `Guitar::CGuitarCore` (`src/synth/guitar/`, vlastní kód bez
  Circle). Podrobnosti v `README_GUITAR.md`.
  - `guitarmodels.cpp` drží jen data (těla, modely a sady snímačů, sady strun,
    zesilovače, 20 kytar); nová kytara nemění kód. `guitarcore.cpp`: struny jako
    smyčky se zpožděním (buffer 2^n ≥ fs/18 na smyčku, 12 smyček), snímače =
    odbočky na lince, tělo = banka RBJ pásmových propustí, zesilovač, dozvuk.
  - **Ladění smyčky:** celé vzorky + allpass 1. řádu; fázové zpoždění allpassu
    i ztrátového filtru na f0 se dorovnává iteračně (3 kroky `nDesign += nWant −
    nSkutečné`). Bez toho vysoké tóny ujížděly o jednotky centů.
  - **Budič bez bufferu:** hřeben místa úderu `x[n] − x[n−M]` = dva stejné
    generátory (půlsinus + šum se stejným semínkem), druhý spuštěný o M vzorků
    později.
  - **Přidělení strun:** nejnižší volná struna do 12. pražce; když volná
    chybí, rozšiřující cesta párování přesune noty akordu zahrané před < 50 ms.
    Akord v náhodném pořadí MIDI pak sedí na správných strunách.
  - **Poučení – časování strumu:** ztlumení znějící struny (2 ms před novou
    notou) se musí odečíst od čekání strumu, jinak znějící struny udeří o 2 ms
    později než volné a rozteč úderu nahoru nesedí. Úroveň presetu a hlasitost
    patří **za** zesilovač (před ním mění zkreslení). Test dynamiky a ladění
    jde bez zesilovače: saturace stlačuje rozdíl síly úderu a intermodulace
    posouvá odhad výšky.
  - Host test `tests/guitar` a `analyze_response.py` (odezvy proti analytickému
    výpočtu); `tests/guitar/check_aarch64.sh` (kernel nestavěn).

- **Csound** (2026-12-15): `CCsoundSynth` (`src/synth/csoundsynth.cpp`, vzor Pd)
  obaluje `CCsoundCore` (`src/synth/csound/csoundcore.cpp`, API Csoundu bez
  Circle, host test `tests/csound`). Knihovna Csound 7.0.0 s jedním patchem
  (`midion`, viz níže). Podrobně
  `README_CSOUND.md`.
  - **Build knihovny:** `docker/fetch_csound.sh` jednou spustí CMake
    (`docker/csound/Custom.cmake`: BARE_METAL, float, bez pluginů) jen kvůli
    parseru (flex + bison, cíl `csound.dir/build.make`) a `float-version.h` /
    `version.h` do `external/csound-cfg`. Flex a bison jsou jen v `mt32pi-win`
    (přidané do `docker/win/Dockerfile`), v `mt32pi-build` ne. Pi build proto
    potřebuje `csound-cfg` vygenerovaný dřív ve svazku `mt32pi-work`. V
    `mt32pi-win` není `curl`, stahuje se `wget`. `sha256sum` má `--status`, ne `-s`.
  - Seznam zdrojů `csound.mk` generuje `tests/csound/gen_csound_mk.py` z
    `compile_commands.json` (277 souborů, 12 C++). Make pravidla jsou vlastní,
    CMake se na překlad nepoužívá.
  - **Kolize symbolů:** Csound má globální funkce s obecnými jmény (`reverb`
    koliduje se setBfree). Knihovna se proto slinkuje `ld -r` do jednoho objektu a
    `objcopy -w --keep-global-symbol='csound*'` zbytek zlokalizuje. Stejně ve
    `win/Makefile` (`csound.o`) i v `Kernel.mk` (`acrsynth-csound.o`).
  - **Windows / MinGW:** C zdroje Csoundu používají `DWORD`, `CP_UTF8`,
    `WAVEFORMATEX` bez `#include <windows.h>` (upstream ho dostává přes
    libsndfile). Řešení: `-include windows.h` pro všechny C zdroje.
    `WIN32_LEAN_AND_MEAN` nejde, chybí pak `WAVEFORMATEX` (mmreg).
  - **Pi / newlib:** libstdc++ toolchainu nemá `_GLIBCXX_USE_C99_MATH_TR1`, v `std::`
    chybí `round`, `trunc`, `fmin`, `fmax`, `hypot`, `cbrt`, `exp2`, `log2`.
    `include/csoundcompat/csound_prefix.h` je doplní (vynucený include jen pro
    C++ opcody Csoundu). Include Circle musí být před newlib (Circle má vlastní
    `assert.h`).
  - **Chybějící POSIX:** jen `Opcodes/control.c` (okna Tcl/Tk) volá `pipe`,
    `execvp`, `select` (Pi) / `pipe`, `fork`, `kill` (MinGW).
    `src/synth/csound/csoundcompat.c` je nahrazuje stuby, které vrací chybu.
  - **Rozhraní:** `.csd` se předá jako text (`csoundCompileCSD` s mode 1),
    volby `-n -d -m0 -M0 --sample-rate=<výstup>`. MIDI jde přes host MIDI
    callbacky z fronty, výstup se čte ze `spout` po `ksmps`. Přepnutí presetu
    kompiluje pod zámkem audia (PC ~7 ms), chybný `.csd` vrátí předchozí preset.
  - **Cizí `.csd` (2026-12-15):** `<CsOptions>` se před kompilací nahradí
    mezerami (`CCsoundCore::BlankOptions`, konce řádků zůstanou). Volby
    `-Q`, `-Ma` a `-+rtmidi=virtual/alsaseq` by jinak přebily host MIDI
    (`-+rtmidi='hostbased': unknown module` → Start failed). Engine nastaví
    `-Q0` a prázdné callbacky MIDI výstupu (`MIDIOutOpen` / `MIDIWrite`), MIDI
    výstup se zahazuje.
  - **Patch 1 Csoundu (`docker/fetch_csound.sh`):** ve struktuře `KOUT_ON`
    (`H/midiout.h`, opcode `midion`) je ukazatel nepovinného argumentu `port`
    až za poli `int32_t`. Csound plní ukazatele argumentů za `OPDS` popořadě,
    takže `port` zůstane NULL a `kvar_out_on` spadne (SIGSEGV, ASan). Patch
    přesune `*port` k ostatním ukazatelům. Knihovna nemá závislosti na
    hlavičkách, proto `touch OOps/midiout.c`. Značka `.acrsynth-patch1`
    zajistí jedno provedení i ve stávajícím stromu svazku. Kandidát na
    poslání upstreamu.
  - **Poučení (Csound 7):** výchozí hodnota v `chn_k` je jen hint a kanál
    nenastaví, proto má demo `chnset` v hlavičce. `active(1)` ve funkčním
    zápisu je jen i-rate, správně je `active:k(1)`. CSD tagy musí být na
    samostatných řádcích. `wgpluck2` ladí na celé vzorky (A3 −17 centů), lepší
    je `streson`. `notnum()` ve funkčním zápisu v k-výrazu neprojde (Unable
    to find opcode entry), správně je `iNote notnum`. `wgbow` potřebuje tlak
    1–5, FLOSS příklad s 0,03–0,1 dá jen slabý odraz. PhISEM opcody třesou po
    celé `p3`, z MIDI se volají přes `schedule` s pevnou délkou. `moogladder`
    stojí ~48 ms CPU na hlas a 1 s (PC), `moogladder2` ~7 ms.
  - **Poučení (test):** detektor kliků (poměr 2. diference) hlásí i hrany pily
    (~20), proto práh 25 a samokontrola detektoru (utnutý sinus musí být klik).
    U bicích se kliky jen vypisují.
  - Kontroly: `tests/csound/check_aarch64.sh` (celá knihovna + `ld -r` na
    nedefinované symboly, ~2,9 MB kódu), Windows build. `Kernel.mk` je zapojený,
    ale kernel se nestavěl.

- **SC-88** (2026-12-15): `CSC88Synth` (`src/synth/sc88synth.cpp`) obaluje
  `CSC88Core` (`src/synth/sc88/sc88core.cpp`, bez Circle, host test `tests/sc88`)
  nad portem MAME `roland/roland_sc88.cpp` + `sc88_sub.cpp` (BSD-3). Podrobně
  `README_SC88.md`.
  - **Sdílené jádro H8/500:** `h8500core.h`, `h8500.cpp`, `h8500.hxx` přesunuty z
    `src/synth/tg100/` do `src/synth/h8500/` (`include/synth/h8500/`), periferie
    (INTC, FRT, 8bit časovač, SCI, ADC, watchdog) vyčleněny z `tg100cpu.cpp` do
    `h8500periph.cpp` (`h8500_periph_host`: časování událostí a přístup k INTC).
    TG100 je používá beze změny chování (regresní host test s ROM ALL OK, stejné
    ladění a CC). Generátor `tests/tg100/gen_hxx.sh` píše do nové cesty.
  - **XP a LSP** jsou strojové porty (`tests/sc88/port_xp.py`, `port_lsp.py`) v
    `namespace SC88Emu`; `m_stream->update()` nahradila líná synchronizace podle
    cyklů CPU (512/625). Newlib (Circle) nemá `std::exp2` → `std::pow(2.0, …)`.
  - **HLE sub-CPU** jako v MAME (ROM M38881M2 není vyčtená). Konec náběhu =
    první sken tlačítek panelu přes port sub-CPU (SPCON režim 4, ~150 ms) +
    500 ms. Registr IPC mode 0xd8 firmware **nezapisuje** (první odhad podle
    `sc88_sub.cpp` byl špatně – ukázala to diagnostická kopie s výpisem přístupů).
    Host test s ROM: 6 firmwarů nabíhá a hraje.
  - **Jen Windows:** zátěž XP synteticky 0,25–0,68 jádra PC (`xp_bench`), na Pi 3
    150–400 %. `Initialize()` na Pi (`#ifndef _WIN32`) hned vrací chybu `Too slow
    for Pi 3`, engine zůstává v menu; kód se pro Pi překládá (kontrola
    `tests/sc88/check_aarch64.sh`, ~216 KB).
  - Výčet `default_synth` v `config.h` jde podle indexu `TSynth` (hat přetypovává),
    pořadí obou výčtů musí sedět (po sloučení 40 Ensoniq, 41 SC-88, 42 Guitar).
  - `CPanel::AddPlannedEngines`: po odebrání SC-88Pro je seznam prázdný; pole má
    zarážku `{nullptr, nullptr}` (prázdné pole `[] = {}` je v C++ chyba), smyčka ji
    přeskočí.
  - ROM se hledají ve složce `rom_path` podle velikosti a CRC32 (názvy souborů
    v sadách MAME se mezi verzemi mění). Firmware SC-88 1.02 / 1.03 / VL má
    prohozené bajty slov.
  - Poučení: firmware ze samých nul v testu bez ROM uteče do oblasti IO; čekací
    smyčka `BRA -2` na vektoru resetu dá stabilní stroj pro test sub-CPU.
- **AWE32** (2026-12-18): `CAwe32Synth` (`src/synth/awe32synth.cpp`, vzor AudioPCI)
  obaluje `CAwe32Core` (`src/synth/awe32/awe32core.cpp`, bez Circle, host test
  `tests/awe32`). Čip EMU8000 je `snd_emu8k.c/.h` z 86Box `397e850f` (GPL-2.0+)
  v `src/synth/awe32/emu8k/`, vybalený skriptem `tests/awe32/extract_86box_emu8k.py`
  ze ZIPu v `archive/src/86box/`; includy 86Boxu nahrazuje `emu8k_port.h` (stuby
  `io_sethandler`, `timer`, `snd_worker`, `rom_fopen` → NULL, `getenv` → NULL kvůli
  výpisu stavu `EMU8K_STATE_DUMP`). Přeloženo s `-w` (`Kernel.mk`, `AWE32EMU` ve
  `win/Makefile`).
  - **Ovládání čipu:** jen přes porty karty (`emu8k_outw`/`emu8k_inw`, PTR 0xE22
    = `(reg << 5) | hlas`, DATA0–3), jako ovladač – vnitřní struktury se nečtou
    kromě `voice[].env_engine_on` / `vol_*` (konec hlasu). Render: `emu8k->clock`
    ukazuje na vlastní čítač, `pos = 0`, vynulovat `buffer`, `chorus_in_buffer`,
    `reverb_in_buffer`, nastavit čítač na počet vzorků a volat `emu8k_update`
    (bloky po 64 vzorcích, výstup int32 stereo). Čip běží na 44 100 Hz, výstup
    se lineárně převzorkuje.
  - **GM přehrávač:** vlastní parser SF2 (`src/synth/awe32/sf2bank.cpp`,
    generátory nástroje + presetu, globální zóny, výchozí modulátory), 32 hlasů
    s kradením, exkluzivní třídy, bicí kanál 10 = banka 128. Vzorky banky se
    kopírují do RAM čipu za ROM (RAM zaokrouhlená na 128 KB, max. 28 MB);
    vzorky typu ROM (`sfSampleType` 0x8000) míří do 1 MB ROM `AWE32.RAW`.
    Banka se mění tak, že se čip znovu vytvoří (`emu8k_init` s novou velikostí
    RAM). Převody jednotek SF2 → registry jsou v hlavičce `awe32core.cpp`.
  - **Patch výkonu (`ACRSynth:` v `snd_emu8k.c`):** Chamberlinův filtr počítal
    koeficienty pro každý vzorek a hlas přes `pow`/`sin`/`log2` (gprof: ~74 %
    času). Při 44 100 Hz se berou z tabulky (256 kroků na oktávu, interpolace,
    odchylka < 0,1 centu); jinak původní vzorce. Spolu s flush-to-zero
    (`EnableFlushToZero`, jako Bristol – denormály v dozvuku) zátěž 32 hlasů
    na PC z 20–32 % na 8 % reálného času.
  - Bez ROM engine funguje s bankami s vlastními vzorky; chyba init jen bez
    hratelné banky (`Missing AWE32.RAW` / `Missing SF2 bank` / `Bad SF2 banks`).
  - Číslování: `TSynth::AWE32` = 44 (`F0 7D 03 2C F7`), na konci za Pd –
    koordinátor ho může přeřadit ke kartám (AudioPCI, OPL4, SoundScape).
- **GUS** (2026-12-18): `CGusSynth` (`src/synth/gussynth.cpp`, vzor AWE32) obaluje
  `CGusCore` (`src/synth/gus/guscore.cpp`) a `CGusPatchSet`
  (`src/synth/gus/guspatch.cpp`), obojí bez Circle (host test `tests/gus`).
  Čip GF1 je `src/synth/gus/gf1/gf1.c/.h` – ručně vybraná syntéza hlasů z
  `snd_gus.c` 86Box `397e850f` (GPL-2.0+): registry hlasů přes porty
  0x302–0x305 (`gf1_write`/`gf1_read`), `gf1_poll_wave` (jeden vzorek čipu),
  tabulky `gusfreqs` a `vol16bit`. Bez ISA, DMA, IRQ, časovačů, MIDI UART, kodeku
  (InterWave od 2026-12-21, viz níže). Přeloženo s `-w`.
  - **Úpravy GF1 (`ACRSynth:` v `gf1.c`):** 16bitové vzorky se čtou celé (86Box
    bere jen horní bajt), 8bitové `<< 8`; hlasitost a panorama v `double`
    (stejné tabulky, bez ořezu na 16 bitů na hlas); smyčka hlasů jen do
    aktivního počtu (`voices`). Výstup `out_l/out_r` místo bufferu karty.
  - **Přehrávač:** jako ovladač, jen přes registry čipu. Obálka = 6 bodů patche
    převedených na rampy (rychlost = registr 0x06 přímo z patche, cíl = offset
    + dB hlasitosti / 0,0235 dB na krok), stav hlasů každých 32 vzorků čipu
    (konec vzorku, další bod obálky, vibrato/tremolo zápisem FC / hlasitosti).
    Pravidla TiMidity 0.2i (sustain u smyčky, bicí bez smyčky a obálky, odhad
    podivných obálek: samé rychlosti 0x3F „??????“ obálku vypnou). Kmitočet
    čipu `gusfreqs[voices-14]`, výstup lineárně převzorkovaný.
  - **RAM 1 MB:** po jednotlivých vzorcích (ne celých patchích jako ovladač –
    patche freepats mají až 2,3 MB), zarovnání 32 B, 16bitový vzorek nepřekročí
    banku 256 kB (delší se při načtení převede na 8 bitů); nahrává se při
    note-on (program change: celý patch, pokud se vejde), uvolňují se nejdéle
    nepoužité vzorky, které nehrají. Celá sada (data patchů) je v RAM Pi
    (freepats 30–42 MB).
  - Číslování: `TSynth::GUS` = 45 (`F0 7D 03 2D F7`), na konci za AWE32.
  - Poučení: v kernelu Pi (newlib, `-ffreestanding`) `<cmath>` nemá `std::lround`,
    `std::fmin`, `std::fmax` (host g++ ano) – používat globální `lround`/`lroundf`,
    `fminf`, `fmaxf`.
  - **InterWave** (2026-12-21): `gf1_t` má navíc část `gus_t` InterWave
    (`interwave` = `type == GUS_INTERWAVE`, registry 0x10–0x1D, LFO, ROM);
    `gf1_init(..., rom, rom_size, interwave)`. Rozšířený režim zapíná přehrávač
    registrem 0x19 = 0x03 až **po** resetu 0x4C (náběžná hrana bitu 0 vrací
    InterWave do režimu GF1). `CGusCore::SetInterWave()` inicializuje čip znovu
    (RAM 8 MB alokovaná vždy, GF1 z ní bere 1 MB); varianty `CGusSynth` = sady
    × {GF1, IW}, přepnutí čipu sadu znovu nenačítá.
  - **Chyby 86Boxu v InterWave** (opraveno v `gf1.c`, `ACRSynth:`): bity řízení
    LFO `ctrl & 0x8000 >> 15` = `ctrl & 1` (priorita operátorů – všechny čtyři
    příznaky z bitu 0); výstup LFO `((m * d) >> 8) & 0x7f` přetéká pro hloubku
    > 2 (teď 14 × 13 bitů >> 20); záporné LFO hlasitosti ORuje `0x07 << 19`
    místo odečtení; rampa hloubky, jejíž krok trefí cíl přesně, se zastaví o
    krok před ním; u-law se po dekódování znovu bere jako 8bitový vzorek
    (256× hlasitější). Efektové hlasy 86Box nepočítá.
  - Nastavení LFO z přehrávače: jedno LFO za vzorek čipu → fáze 1× za 64
    vzorků (krok = Hz · 65536 / 689), rampa hloubky 1× za 512 vzorků; výstup
    ±127 se přičítá přímo k FC → hloubku vibrata přepočítávat se změnou FC
    (pitch bend). Vypnuté LFO nechává poslední výstup v registru 0x17/0x18 –
    při vypnutí ho vynulovat. Panorama útlumem má ve středu −3 dB na kanál
    (GF1 0 dB) → výstup ×√2.
  - Formát sad InterWave `.FFF`/`.DAT` a rozložení `IWROM.BIN` v archivu není
    (86Box je nemá) – viz `TODO_GUS.md`.
- **Paula** (2026-12-20): `CPaulaSynth` (`src/synth/paulasynth.cpp`, vzor GUS a
  Tape – varianty = podsložky) obaluje `CPaulaCore` (`src/synth/paula/paulacore.cpp`),
  `CModBank` (`modbank.cpp`) a `CPaulaChip` (`paulachip.cpp`), vše bez Circle
  (host test `tests/paula`). Čip i parser jsou vlastní kód uživatele z ACRComp
  (`src/sound/ChipPaula`, `ModPlayer`) – komentáře česky, bez `THIRD_PARTY.md`.
  - **Změny čipu proti ACRComp:** sdílená chip RAM volajícího (víc čipů = víc
    hlasů), LCH 8 bitů (RAM 16 MB), `Render` přičítá surový výstup do float a
    filtry (RC A500, LED) počítá jádro jednou na součet, počítadlo načtení
    LC/LEN (konec vzorku bez smyčky), zápis registrů po slovech.
  - **Přehrávač** píše registry jako replayer ProTrackeru (start vzorku, hned
    LC/LEN na smyčku nebo ticho na adrese 0). Perioda celé číslo, `base_note`
    (60) = nota s periodou 428. Hlasitost 0 v modulu → 64.
  - Číslování: `TSynth::Paula` = 46 (`F0 7D 03 2E F7`), na konci za GUS.
  - Poučení: v MOD bývají vzorky s výchozí hlasitostí 0 (hlasitost řídí skladba
    efektem Cxx) – kdo bere vzorky z modulů jako nástroje, musí to ošetřit.
    Doslovné „C-2 = MIDI 36“ (názvy not trackeru) nechá hratelné jen spodní
    oktávy, protože perioda < 124 nejde – proto střed klaviatury (FT2 / OpenMPT).
- **LinnDrum** (2026-12-20): `CLinnDrumSynth` (`src/synth/linndrumsynth.cpp`, vzor
  Paula) obaluje `CLinnDrumCore` (`src/synth/linndrum/linndrumcore.cpp`, vlastní
  MIDI vrstva) a `CLinnDrumAudio` (`linndrumaudio.cpp`, port MAME
  `linndrum_audio_device`, BSD-3, commit `148ff819`), vše bez Circle (host test
  `tests/linndrum`). Popis v `docs/README_LINNDRUM.md`.
  - **Bez firmwaru:** zvuková část MAME je samostatné zařízení, Z80 jen zapisuje
    latche 0x1F85–0x1F8F → MIDI vrstva je zapisuje přímo (jako CZ-101 / TX81Z
    bez CPU). Úder = latch 0, pak data se strobe (restart vzorku).
  - **Zjednodušení proti MAME:** lineární interpolace DAC místo zero-order
    hold, CEM3320 jako 4pólový TPT s tanh místo `va_vcf`, bez kliku a pípání.
  - EPROM: 31 souborů po 4 kB podle jmen MAME do jednoho bloku 124 KB;
    chybějící dumpnutý soubor = `Missing LinnDrum ROMs`, NO_DUMP (cabasa,
    tleskání, bass) jen mlčí; jiné CRC = varování.
  - Číslování: `TSynth::LinnDrum` = 47 (`F0 7D 03 2F F7`), na konci za Paula.
  - Poučení: kernel Pi (newlib) – v jádře jen globální `expf`, `tanf`, `tanhf`,
    `powf` z `<math.h>`. `for (T* p : {&a, &b})` potřebuje `<initializer_list>`
    (v kernelu bez STL nepoužívat, místo toho pole ukazatelů). Ztlumení v testu
    měřit RMS po doznění (výstupní propust a DC blok drží zbytek).
- **DMX** (2026-12-20): `CDmxSynth` (`src/synth/dmxsynth.cpp`, kopie
  `CLinnDrumSynth`) obaluje `CDmxCore` (`src/synth/dmx/dmxcore.cpp`, vlastní MIDI
  vrstva) a `CDmxAudio` (`dmxaudio.cpp`, port MAME `dmx_voice_card_device` a mixu
  z `oberheim/dmx.cpp`, BSD-3, commit `148ff819`), vše bez Circle (host test
  `tests/dmx`). Popis v `docs/README_DMX.md`.
  - **Sdílí LinnDrum:** tabulku DAC-76 (`CLinnDrumAudio::DecodeDac`) a
    `CLinnDrumCore::CRC32` – DMX se linkuje s `linndrumaudio.o` / `linndrumcore.o`.
    Soubory LinnDrumu se nezměnily.
  - **Bez firmwaru:** firmware jen spouští karty (TR0/TR1) → nota = karta +
    režim 1–3 (předpoklad: číslo tlačítka panelu = režim, neověřeno).
  - **Zjednodušení proti MAME:** lineární interpolace DAC místo zero-order
    hold, filtry Sallen-Key jako bilineární biquady na výstupním kmitočtu (jako
    `filter_biquad`), bez metronomu. Render po kartách v blocích po 64 vzorcích.
  - EPROM: 15 souborů po 4 kB podle jmen MAME do bloku 60 KB; chybějící =
    `Missing DMX ROMs`, jiné CRC = varování.
  - Číslování: `TSynth::DMX` = 48 (`F0 7D 03 30 F7`), na konci za LinnDrum.
  - Poučení: **denormály** – po konci vzorku čeká karta na doběhnutí pomalé
    RC horní propusti (C10 33 µF, tau ~100 ms) a biquady s nulovým vstupem
    mezitím padly do denormálních čísel: zátěž 5,6 % místo 2 % jádra PC.
    Řešení: ustálené biquady nečinné karty nepočítat, běží jen RC propust.
    Najít to pomohlo přepnutí FTZ/DAZ v host testu (`_mm_setcsr`) a počítání
    `fpclassify(FP_SUBNORMAL)` ve stavech. Kdo převádí obvody s pomalým
    oddělovacím kondenzátorem za filtry, má na to myslet. Bilineární biquady
    s Q ~7,6 a fc 10–16 kHz mají při 48 kHz nad 8 kHz výrazně nižší přenos než
    analogový obvod (MAME totéž) – viz `TODO_DMX.md`.
- **D-50** (2026-12-20): `CD50Synth` (`src/synth/d50synth.cpp`, vzor Paula)
  obaluje `CD50Core` (`src/synth/d50/d50core.cpp`, bez Circle, host test
  `tests/d50`), které nahrazuje `D5_Bridge.cpp` a `D5_Midi.cpp` z PicoFaceD5
  (závisí na Pico SDK). DSP jádro PicoFaceD5 je beze změny v
  `src/synth/d50/picofaced5/` (hlavičky `d5_engine/*.h`, presety, tabulka
  vzorků JSON → `d5_pcm_table.h` nástrojem `tests/d50/make_pcm_table.py`).
  - **C++17 jen pro jeden soubor:** PicoFaceD5 potřebuje C++17, Circle překládá
    s `-std=c++14`. V `Kernel.mk` cílová proměnná `d50core.o d50core.d:
    CPPFLAGS += -std=gnu++17 -isystem …` (pozdější `-std` vyhraje, `-isystem`
    potlačí varování převzatých hlaviček pod `-Werror`), ve `win/Makefile`
    `XFLAGS := -std=gnu++17 …`. Hlavičky PicoFaceD5 nesmí do `d50core.h`
    (vidí ho C++14 soubory) – proto pimpl `CD50Engine`.
  - **32 kHz uvnitř:** efekty PicoFaceD5 mají pevné délky linek pro 32 kHz
    (chorus `kMaxDelay` 1536, reverb 21000 / 16200) a vzorky D-50 jsou 32 kHz;
    engine běží na 32 kHz a `CD50Core::Render` převzorkuje Hermitem na
    kmitočet výstupu.
  - **ROM:** dekódování podle `d5_rom_convert.py` při startu (bity
    `reorder_bits`, log2 → int16), poznání podle CRC32, zdvojené výpisy se
    složí; EPROM jen pro názvy vzorků → nepotřebná. Tabulka vzorků (začátky,
    smyčky) je v JSON autora, z ROM se nebere.
  - **Governor** jako `D5_Bridge::fillBufferI32` (92 % / 86 % zátěže bloku →
    `shed_voice`), měřený `CTimer::GetClockTicks` kolem `Render`.
  - Číslování: `TSynth::D50` = **51** (`F0 7D 03 33 F7`). 47–50 patří enginům
    v jiných větvích (LinnDrum, DMX, Speech, SNES); aby seděly static_assert
    (`config.cpp`: pořadí `ENUM_SYSTEMDEFAULTSYNTH` = `TSynth`;
    `controllermap.cpp`: počet profilů = `LastSynth + 1`), drží je zástupci
    `Reserved47`–`Reserved50` (`synth.h`, `config.h`, `controllermap.cpp`,
    názvy v `tests/infoscreen/controllermap_test.cpp`). **Při sloučení je smaž.**
- **TR-707 a RZ-1** (2026-12-20, větev `engine-tr707-rz1`): bicí automaty ze
  zvukových obvodů MAME (BSD-3, commit `148ff819`), vzor LinnDrum (zkopírováno,
  nesdílí kód). `CTR707Synth` → `CTR707Core` (MIDI vrstva) → `CTR707Audio`
  (port `tr707_audio_device`: mux hlasy MB63H114, RC obálky = reference DAC08,
  VCA hi-hatu a činelů, pásmové propusti a mix z MAME). `CRZ1Synth` →
  `CRZ1Core` (MIDI, dekodér WAV) → `CRZ1Audio` (dva uPD934G, zapojení z
  `rz1.cpp`). Firmware (HD6303, uPD7811) se neemuluje – MIDI vrstva volá
  zápisy, které by dělal firmware; začáteční adresy zvuků RZ-1 (nastavuje je
  firmware) jsou podle rozložení ROM z R-Massive. Vše bez Circle (host testy
  `tests/tr707`, `tests/rz1`). Podrobnosti `docs/README_TR707.md`,
  `docs/README_RZ1.md`.
  - Číslování: ve větvi `TSynth::TR707` = 47, `RZ1` = 48 (za Paulou);
    **finálně 52 a 53** (`F0 7D 03 34/35 F7`) za enginy 47–51 z `main`.
  - Poučení: pásmová propust virblu TR-707 má střed ~28,6 kHz, nad Nyquistem
    při 48 kHz. Bilineární transformace s předzkreslením (`tan(π·fc/fs)`) pak
    dá b0 ≈ 0 nebo záporné koeficienty a hlas ztichne / je nestabilní – pro
    fc ≥ fs/4 se používá K = π·fc/fs bez předzkreslení.
  - Poučení: syntetická ROM v testu musí končit nulou DAC (0x80 u DAC bez
    znaménka) – čítač na konci stojí a DAC drží poslední hodnotu.
  - Poučení: `sed` s rozsahem `/a/,/b/c\` smaže vše do konce souboru, pokud
    předchozí substituce v témže skriptu změní koncový vzor – rozsahové
    příkazy dávat první.
  - Kontrola zapojení bez buildu kernelu: `tests/tr707/check_aarch64_integration.sh`
    přeloží `mt32pi.cpp`, `panel.cpp`, `controllermap.cpp`, `config.cpp`
    přepínači kernelu se svazkem `mt32pi-work` jen ke čtení (pro podsessiony,
    které nesmí dělat build Pi).
- **MKS-20** (2026-12-20): `CMKS20Synth` (`src/synth/mks20synth.cpp`, vzor Paula)
  obaluje `CMKS20Core` a `CMKS20RomSet` (`src/synth/mks20/mks20core.cpp`, bez
  Circle, host test `tests/mks20`) nad kopií **librdpiano** (giulioz/rdpiano
  `9f32e02`, GPL-3.0): `mcu.cpp/.h`, `mcu_ops.h` (HD63701 z MAME m6800),
  `sound_chip.cpp/.h` (čip SA), `mame_utils.h` (BSD-3) a chorus `spaced.cpp/.h`
  z `rdpiano_juce/Source` (CRLF jako upstream). JUCE, libresample a phaser
  vynechány; převzorkování (Hermite + Butterworth), středový EQ, jas a tremolo
  jsou vlastní.
  - **Patche převzatého kódu** (anglické komentáře `ACRSynth:`):
    `mame_utils.h` – `bitswap` bez `if constexpr` (kernel Pi je `-std=c++14`);
    `mcu.cpp`, `sound_chip.cpp` – `printf` vypnutý makrem (bare metal, audio
    vlákno), include cesty `synth/mks20/…`; `Mcu::loadSounds` dekóduje vlny
    jen při změně sady ROM (členy `loaded_ic5/6/7`), jinak by každá změna
    zvuku stála desítky ms; `SoundChip::load_samples` – buffery 3 × 128 kB
    z haldy místo zásobníku; `SoundChip::SA_Part` – všechny registry
    inicializované nulou a `waverom_addr &= 0x1ffff` (s neplatnými ROM /
    neinicializovanou pamětí četl čip mimo 128 kB pole vzorků → pád).
  - Kernel.mk: převzaté objekty `-w`, `mks20core.o` s
    `-Wno-missing-field-initializers` (`mcu.h` má `PAIR m_pc = {0,0};`).
  - **Číslování:** `TSynth::MKS20` = 54 (`F0 7D 03 36 F7`). Čísla 47–53 mají
    enginy z jiných větví, proto v `synth.h`, `ENUM_SYSTEMDEFAULTSYNTH`
    (`config.h`), `controllermap.cpp` (prázdné profily) a
    `tests/infoscreen/controllermap_test.cpp` (názvy) rezervace
    `Reserved47`–`Reserved53`. **Při sloučení** je nahradit skutečnými enginy
    47–53 (pořadí stejné ve všech čtyřech místech, static_assert v
    `config.cpp` a `controllermap.cpp` hlídá shodu); `SwitchSynth` pro
    rezervované číslo hlásí „Synth unavailable!“.
  - Poučení: firmware čte MIDI „hackem“ podle adres PC – funguje jen
    s `RD200_B.bin`. Zátěž dělá hlavně čip SA (náhodné čtení 768 kB tabulek
    vzorků; 160 aktivních částí ~0,3 s CPU / 1 s na PC) – na Pi 3 nejhorší
    případ přes jedno jádro, viz `docs/TODO_MKS20.md`.
  - Poučení (Docker z PowerShellu 5.1): vnořené `"` v argumentu `sh -c '…'`
    PowerShell zahodí a skript se tiše rozpadne – delší příkazy pro kontejner
    psát do souboru `.sh`.
- **MIDIverb** (2026-12-20): `CMidiverbSynth` (`src/synth/midiverbsynth.cpp`,
  vzor LinnDrum – ROM ze SD, CRC jen do logu) obaluje `CMidiverbCore`
  (`src/synth/midiverb/midiverbcore.cpp`: vestavěný zdroj 8 hlasů + MIDI) a
  `CMidiverbFx` / `CMidiverbDSP` (`midiverbdsp.cpp`: port
  `midiverb_dsp_device` a `configure_audio()` z MAME, BSD-3, anglické
  komentáře), vše bez Circle (host test `tests/midiverb`).
  - **Změny proti MAME:** mikrokód programu se dekóduje jednou při změně
    programu (`m_Op` / `m_Delta`), smyčka kroku je rozdělená podle řídicích
    signálů (krok 0 ADC, 0x60 / 0x70 DAC, ostatní ld_dsp) a registry jsou
    v lokálních proměnných – 4× rychlejší, test porovnává s doslovnou smyčkou
    MAME bit po bitu. Analogová cesta běží na kmitočtu hosta: biquady
    Sallen-Key podle `opamp_sk_lowpass_setup` (bilineární s předzkreslením,
    mezní kmitočet omezen na 0,45 fs), vstup DSP lineární interpolací mezi
    vzorky hosta, výstup DAC drží hodnotu (ZOH) do rekonstrukčního filtru;
    RC dolní propust 106 kHz za DAC vynechána (MAME ji také zpochybňuje).
  - Firmware 80C31 se neemuluje: program volí `CMidiverbCore::SetProgram`
    (s 50 ms tichého programu 63 jako originál při přepnutí).
  - `CMidiverbFx::Process` zpracuje stereo buffer na místě – připravené pro
    budoucí řetězení efektu za jiný engine (návrh v `TODO_MIDIVERB.md`).
  - Číslování: `TSynth::MIDIverb` = **55** (`F0 7D 03 37 F7`). Větev vznikla
    souběžně s enginy 47–54: v ní je enum zatím souvislý (MIDIverb = 47),
    komentář a dokumentace už uvádějí 55; při sloučení se 47–54 vloží před
    MIDIverb do `synth.h`, `config.h` (ENUM), tabulky `Profiles`, pole
    `Engines` v `controllermap_test.cpp` a seznamů v `mt32pi.cpp` / `hat.cpp`.
  - Poučení: krok resampleru = **vzorky hosta na vzorek DSP** (fs / 23 437,5);
    obrácený poměr pustil DSP na 98 kHz – zpoždění byla 4× kratší a zátěž 4×
    vyšší, odhalil to teprve test zátěže, ne test pipeline přímo na DSP.
- **Speech** (2026-12-20): `CSpeechSynth` (`src/synth/speechsynth.cpp`, vzor
  Paula) obaluje `CSpeechCore` (`src/synth/speech/speechcore.cpp`, bez Circle,
  host test `tests/speech`) a 4 porty čipů z ACRComp/MAME (`chipsp0256`,
  `chipvotrax`, `chiptms5220` vč. TMS5100, `chipmea8000`). Podrobnosti
  v `docs/README_SPEECH.md`.
  - **Zpěv:** čipy dostaly `setPitch(Hz)` (vrací skutečný kmitočet), zbytek
    výšky dorovná lineární převzorkování. TMS a MEA dostávají rámce počítané
    za běhu z tabulky formantů (A(z) → step-down → K kvantované na tabulku
    čipu), SP0256 a Votrax alofony / fonémy převedené z notace SAM.
  - Číslování: `TSynth::Speech` = 47 ve větvi, **49 po sloučení** (47 LinnDrum,
    48 DMX z jiných větví), SysEx `F0 7D 03 31 F7`.
  - Poučení: SP0256 s přepsanou periodou musí posouvat čítač pulzu až po
    kontrole opakování rámce (`rpt`), jinak hraje o 7 centů výš a vysoké noty
    o oktávu níž. Hlasitost LPC čipů roste s výškou (víc pulzů) – kompenzovat
    (220/f)^0,5. `enum` s názvem `ChipVotrax` uvnitř třídy zakryje stejnojmennou
    třídu čipu – kvalifikovat `acr::sound::`.
- **SNES** (2026-12-20): `CSnesSynth` (`src/synth/snessynth.cpp`, vzor Paula)
  obaluje `CSnesCore` (`src/synth/snes/snescore.cpp`, MIDI přehrávač nad
  S-DSP), `CSnesBank` (`snesbank.cpp`, 64 KB ARAM: adresář, vzorky BRR, echo;
  vestavěná sada a převod SoundFontu) a `SnesBrr` (`brr.cpp`, kodér /
  dekodér BRR), vše bez Circle (host test `tests/snes`). S-DSP je **beze
  změny** převzatý `SPC_DSP` z blargg snes_spc 0.9.0 (`src/synth/snes/spc_dsp/`,
  LGPL-2.1+), překládá se přes `snesdsp.cpp` s `SPC_NO_COPY_STATE_FUNCS`
  (Kernel.mk `-w`). Parser SF2 je sdílený `src/synth/awe32/sf2bank.cpp`
  (beze změny). Podrobnosti a strategie 64 KB: `docs/README_SNES.md`.
  - Číslování: `TSynth::SNES` = 50 (`F0 7D 03 32 F7`); 47–49 drží zástupci
    `Reserved47`–`Reserved49` v `synth.h`, `config.h` a `controllermap.cpp`
    (`src/config.cpp` hlídá shodné pořadí `default_synth` a `TSynth`), při
    sloučení je nahradí skutečné enginy.
  - Poučení (S-DSP bez SPC700): stav `SPC_DSP` po `init()` má v registrech
    KON = 0xD1 a FLG = 0xE0 → nahrát vlastní vynulované registry `load()`.
    KON se zpracuje jednou za 2 vzorky a čip ho po zpracování maže; **KOFF je
    trvalý registr** (dokud je bit nastavený, hlas se znovu uvolňuje) – před
    KON bit vymazat. Note off ve stejném běhu čipu jako note on → KON a KOFF
    se potkají a nota nezazní: uvolnění odložit až po běhu. Bit 7 ADSR1
    přebije GAIN – pro dlouhé uvolnění vymazat bit 7 a dát GAIN 0xA0 | rychlost.
    Vzorek BRR s příznakem konce bez smyčky umlčí hlas už na tom bloku →
    přidat tichý koncový blok. Čip ořezává součet hlasů na 16 bitů **před**
    MVOL, takže rezervu musí mít hlasitosti hlasů (VOL max. 56).
  - Poučení (host test v Dockeru): zápis WAV po 2 bajtech do sdílené složky
    Windows (`/out`) byl při zatíženém Dockeru extrémně pomalý (minuty na
    MB) – WAV sestavit v paměti a zapsat jedním `fwrite`.
  - `SPC_DSP` má vlastní `operator new` (malloc) bez varianty `nothrow` –
    `new (std::nothrow) SPC_DSP` se nepřeloží.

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

## Nedostupné enginy v menu (2026-12-09)

- `CSynthBase::m_pInitError` / `GetInitError()`: engine při selhání `Initialize()`
  nastaví krátký důvod (literál, max. 21 znaků), např. `"Missing ensoniq.2m"`.
  Nastavují ho MT-32, SoundFont, JV-880, SC-55, SoundScape, OPL4 a SID
  (`"Out of memory"`); ostatní
  Nastavují ho MT-32, SoundFont, JV-880, SC-55, SoundScape, OPL4, Sampler a AudioPCI; ostatní
  dostanou `"Init failed"`.
- Host (`CMT32Pi::Init*Synth`, `CHat::InitEngine`) před smazáním enginu volá
  `CPanel::SetInitError(TSynth, důvod[, co je potřeba])`; engine, který v buildu
  není (SoundFont ve Windows, JV-880 bez `JV880=1`), dostane důvod ručně.
- `CPanel::AddEngine(…, nullptr, …)` vytvoří tichého zástupce
  (`CUnavailableSynth` v `panel.cpp`, `IsUnavailable() == true`), který jde
  vybrat. Co je potřeba bere `CPanel::NeedFor(TSynth)` (cesta k ROM), jinak
  „See log for details“. `SwitchSynth` sáhne po zástupci přes
  `CPanel::GetEngine`, název a číslo enginu přes `CPanel::GetEngineName/ID`.
- OLED: `CPanel::DrawUnavailablePage` (engine + `N/A`, důvod, co je potřeba,
  pozice); informační displej: `TStatus::pUnavailableReason/Need` →
  `CInfoScreen::DrawUnavailable` místo sloupců kanálů. Selftest píše
  `N/A: <důvod>` a ukládá `<n>_<engine>_na.pbm`.
- `CPanel::MaxEngines` zvětšen z 20 na 32 – s OPL4 a JV-880 je enginů 21 a
  JV-880 by z menu tiše vypadl.
- Plánované enginy: `CPanel::AddPlannedEngines()` (seznam v `panel.cpp`) přidá
  na konec menu zástupce s `TSynth` = `CPanel::PlannedSynth` (0xFF, SysEx je
  nevybere, informační displej ukáže číslo `-`).
- **Nový engine:** při selhání nastavit `m_pInitError` a s ROM doplnit řádek do
  `CPanel::NeedFor`; když byl v plánovaných, odebrat ho z `AddPlannedEngines`.

## Chybějící volitelná ROM (2026-12-23)

- `CSynthBase::GetOptionalRomNote(pNeed)`: engine, který hraje i bez ROM, vrací
  krátkou poznámku (literál, max. 21 znaků) a co kam nahrát; `nullptr` = nic
  nechybí. Čte se z UI jádra bez zámku. Implementují FM Chips (rytmus YM2608 jen
  u YM2608 / YM2610 bez vlastní sady), AWE32 (`AWE32.RAW`), Speech (SP0256-AL2,
  SC-01-A) a Pico (nástroj bez dat: důvod z `GetInitError` a `pNeed` z tabulky).
- OLED: spodní řádek `CPanel::DrawEnginePresetPage` se po 2 s střídá – pozice
  „3/4: …“, poznámka inverzně, co kam nahrát. Informační displej:
  `TStatus::pOptionalRomNote/Need` → `CInfoScreen::DrawOptionalRom` (žlutý pruh
  přes horní okraj sloupců kanálů).
- Oprava: `CPicoSynth::MaxInstruments` byl 8 a konstruktor tabulku tiše ořízl –
  OB-X, reface YC, Mellotron, RD a Minimoog nebyly v menu. Teď 16 + `static_assert`.
- Oprava: `CPanel::MaxEngines` 64 → 128 (+ `static_assert` s rezervou 32 pro skupiny
  SoundFontů). 60 enginů a 7 skupin SoundFontů se nevešlo, `AddEngine` poslední
  volání tiše zahodil – ve Windows chyběly Speech a SNES.
- **Nový engine s volitelnou ROM:** přepsat `GetOptionalRomNote` a doplnit
  tabulku „ROM a data enginů“ v `docs/README_ACRSynth.md`.

## Číslování enginů (2026-12-17)
- Číslo enginu = hodnota `TSynth` (`include/synth/synth.h`) = SysEx `F0 7D 03 xx F7`; 0 MT-32 a 1 SoundFont
  zůstávají jako v mt32-pi. Enginy jsou seřazené podle druhu a ve skupině podle abecedy.
- Přečíslování = přeskládat jen `TSynth` a `ENUM_SYSTEMDEFAULTSYNTH` (`include/config.h`) ve stejném pořadí.
  `static_assert` v `src/config.cpp` hlídá shodu (Windows převádí `default_synth` číslem).
  `constexpr TSynth LastSynth` = poslední engine (meze smyček místo pevného enginu).
- `CPanel::AddEngine` řadí vkládání podle `TSynth` (stabilně, skupiny `SF …` zůstanou za SoundFontem),
  pořadí volání v `mt32pi.cpp` a `win/hat.cpp` nehraje roli.
- Profily `CControllerMap` nesou vlastní `TSynth Engine`, `GetProfile` hledá podle něj;
  `static_assert` hlídá počet profilů (`LastSynth + 1`), host test `tests/infoscreen` i přiřazení.
- Nástroje: `tests/renumber/renumber_code.py` (kód) a `tests/renumber/renumber_docs.py` (README,
  PREHLED/POPIS, web, `site/engines_en.json`); pak `site/build_site.py <verze>` a
  `site/tools/readme_engine_table.py`. Historické záznamy (deníky, starší oddíly tady) mají původní čísla.

## Plný build kernelu Pi (2026-12-17)
Buildy Pi byly od 8. 12. pozastavené a enginy si ověřovaly jen své soubory (`cc_check_aarch64.sh`).
První plný build našel chyby, které kontrola jednotlivých souborů nezachytí:
- **Soubory `.d`:** Circle je tvoří obecným pravidlem `%.d: %.c` jen s `CFLAGS`. Objekty s vlastním
  pravidlem (libpd s `LIBPD_FLAGS`) potřebují stejné příznaky i pro `.d` (`Kernel.mk`). Neúplné `.d`
  z chybného běhu zůstanou ve svazku (`No rule to make target 'arpa/inet.h'`): smazat je.
- **Matematika C99:** libstdc++ toolchainu nemá v `std::` `exp2`, `log2`, `lround`, `round`, `fmax`
  ani další funkce C99. V našem kódu volat globální funkce C (`exp2(...)`), ne `std::exp2`.
  Host g++ a MinGW je mají, chyba se ukáže jen v překladu pro Pi.
- **`-Werror=extra`:** výčet a číslo v podmíněném výrazu (`m_pCore ? Enum::Count : 0`) je chyba.
- **Linkování:** stejné stuby POSIX ve dvou enginech (`pipe`, `select` v Pd i Csound) kolidují, verze
  v `csoundcompat.c` jsou proto slabé. `fcntl` musí přijít z `libcirclenewlib` (je v `LIBS` před libc).
  `aligned_alloc` z newlib volá `posix_memalign`, který doplňuje `csoundcompat.c` nad Circle `memalign`.
- **Velikost:** viz „Velikost kernelu“.
- Nový engine má před odevzdáním projít plným buildem Pi (`docker/build_hammond.sh`), ne jen kontrolou
  vlastních souborů. Všechny chyby překladu najednou vypíše `tests/pibuild/make_k.sh`.

## Jednotné ovládání presetů (2026-12-11)

- Program change v enginech už nevolá `ReportStatus()` (přechodná hláška přes
  `CUserInterface::ShowSystemMessage`); OLED ukazuje preset z `GetPresetIndex()`.
  `ReportStatus()` zůstává u tlačítek a SysEx.
- Enginy, které program change nad počtem presetů ignorovaly (Bristol, CZ-101,
  Faust, Granular, Tape, TX81Z, Vector), ho berou modulo počet.
- `CMT32Synth`: preset = patch části 1 (`getPatchName(0)`), `SetPreset` pošle
  program change na kanál části 1 (paměť 0x4000D) přes `HandleMIDIShortMessage`,
  index = poslední program change na tom kanálu (Munt aktuální program části
  nevrací).
- `CPanel::Button(4)` = tlačítko 1 opačně; Windows (`win/main_win.cpp`) šipky,
  `Hat::Button(4)` → `CHat::ButtonBack`.

## Skupiny SoundFontů jako enginy (2026-12-11)

- `CSoundFontManager` prohledá kromě `soundfonts/` i podsložky o jednu úroveň
  (`ScanDirectory`, `FindOrAddGroup`, `SortGroups`): každá složka je skupina
  (stejný název na SD a USB = jedna skupina, max. `MaxGroups` = 16, složky
  s tečkou / skryté se přeskakují). Prázdné skupiny se zahodí, pořadí kořen
  („SoundFont“) a pak A–Z („SF <složka>“). Seznam se řadí podle (skupina, cesta),
  takže skupina je souvislý úsek: `GetGroupFirstSoundFont/Count`,
  `GetSoundFontGroup`. Názvy skupin jsou v pevných polích manažera, ukazatele
  platí i po novém prohledání (drží je menu).
- `CSynthBase::GetGroupIndex()` (-1 = bez skupin) a `SetGroup(n)`;
  `CSoundFontSynth` drží `m_nGroup`, varianty (`GetVariantCount/Index`,
  `SetVariant`) jsou jen ze skupiny, `SetGroup` ponechá aktuální SoundFont,
  pokud do skupiny patří, jinak načte první.
- `CPanel::AddEngine(…, nGroup)`: víc položek menu sdílí jeden engine
  (`m_pSoundFontSynth`). `FindEngine` vybere položku podle ukazatele a
  `GetGroupIndex()`, `StepEngine` volá `PanelSwitchSynth` jen při změně enginu,
  jinak jen `SetGroup`. `MaxEngines` zvětšen na 64.
- `CMT32Pi`: položky skupin vytvoří při startu podle manažera; název enginu
  SoundFont bere z panelu (aktuální skupina). Windows má od 2026-12-15 stejné
  položky skupin (`win/hat.cpp`).
- Host test `tests\soundfont\build_soundfont_test.sh` (FatFs nad POSIX ve
  `tests\soundfont\shim`).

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
  `win/build_win.sh`), Munt přes CMake.
- `WIN_WORK` / `WIN_OUT` v `win/build_win.sh`: vlastní pracovní a výstupní složka
  (souběžné sessiony ve worktree), výchozí `/work/win` a `/out/win`.

## SoundFont ve Windows (2026-12-15)

- FluidSynth 2.3.1 jako statická knihovna MinGW (`win/build_win.sh`): čistá kopie
  submodulu (`git archive` z `/work/hammond/external/fluidsynth`, tam bývá
  záplata kernelu už aplikovaná) do `$WIN_WORK/fluidsynth`, pak
  `patches/fluidsynth-2.3.1-circle.patch` (bez glib, vláken, časovačů, MIDI
  přehrávače a ovladačů) a `patches/fluidsynth-2.3.1-win.patch`. CMake se stejnými
  volbami jako kernel, `-DCMAKE_SYSTEM_NAME=Windows`. glib se jen hledá přes
  pkg-config hostitele (Linux) jako u kernelu, do knihovny se nepřekládá.
- Jediná překážka MinGW: ve větvi `MINGW32` používá `fluidsynth_priv.h`
  `g_snprintf` / `g_vsnprintf` (MSVCRT `_snprintf` neukončuje řetězec);
  `fluidsynth-2.3.1-win.patch` je nahrazuje `snprintf` / `vsnprintf` z MinGW-w64
  (C99). Vlákna a atomické operace řeší už záplata kernelu (makra `__atomic_*`,
  prázdné mutexy).
- `src/synth/soundfontsynth.cpp` (`_WIN32`): `fluid_alloc/realloc/free` přes haldu C
  (Windows nemá `CZoneAllocator`), `fluid_file_open` mapuje `SD:` přes
  `ACR_MapPath`. `default_fopen` a spol. zůstávají na FatFs (`win/shim` nad Win32).
- `win/Makefile`: `src/soundfontmanager.cpp`, `src/synth/soundfontsynth.cpp`,
  `FS_FLAGS` (include FluidSynthu) a `libfluidsynth.a`; `win/hat.cpp` jako
  `CMT32Pi`: `InitEngine(TSynth::SoundFont)`, položky skupin v `CPanel`, SysEx `02`
  = `SwitchSoundFont`.
- Render test `tests/soundfont/build_render_test.sh`: nezměněný `CSoundFontSynth`,
  `CSoundFontManager` a `CConfig` + FluidSynth s kernelovou záplatou přeložené
  nativně (Linux, `mt32pi-win`); `render_stubs.cpp` dává `CTimer`,
  `CZoneAllocator` (halda) a prázdné `CUserInterface`. `build_render_test_win.sh`
  tentýž test pro MinGW s `win/shim/winshim.cpp`.

## Velikost kernelu

- 2026-12-06: kód + data + BSS s Plaits (~2,05 MB) a s AMY (2,66 MB) přesáhly
  výchozí `KERNEL_MAX_SIZE` Circle (2 MB), nad kterým začínají zásobníky. `Makefile`
  teď do konfigurace Circle přidává `-DKERNEL_MAX_SIZE=0x800000` (8 MB); existující
  Docker svazek se přeloží skriptem `docker/rebuild_circle.sh`.
- 2026-12-08: s Piano (vzorky 1,17 MB) `kernel8.img` 5,64 MB nekomprimovaně
  (3,78 MB gzip) – pod limitem 8 MB, rezerva ~2,3 MB.
- 2026-12-17: 44 enginů s JV-880, Pd a Csound: konec kernelu (`_end` v `kernel8.map`) 0xE9CDB8
  (~14,6 MB), obraz 11,9 MB nekomprimovaně / 6,4 MB gzip. Linker limit nehlídá, kernel nad
  `MEM_KERNEL_END` by na desce spadl. `KERNEL_MAX_SIZE` zvýšen na 0x1800000 (24 MB),
  `docker/rebuild_circle.sh` hodnotu ve svazku přepíše a `docker/build_hammond.sh` porovná `_end`
  s limitem (build skončí chybou).

## Prophet-5 – hlasy Prophet-5 a Six-Trak z MAME, engine 56 (2026-12-22)

- `CProphet5Synth` (`src/synth/prophet5synth.cpp`, vzor MIDIverb: limiter,
  detekce ticha, log zátěže) obaluje `CProphet5Core`
  (`src/synth/prophet5/prophet5core.cpp`, bez Circle, host test `tests/prophet5`).
  Jádro je ruční port zapojení hlasů `prophet5_voice_device` /
  `prophet5_audio_device` a `sixtrak` z MAME (CEM3340, CEM3320, CEM3310,
  CEM3394, CA3280) bez frameworku MAME; konstanty součástek beze změny.
- **Firmware Z80 se neemuluje:** CV počítá jádro z MIDI (ideální autotune,
  přidělování hlasů, unison se zásobníkem not, glide); u Six-Traku jsou
  obálky a LFO vlastní (dělal je firmware). ROM netřeba.
- **Zátěž:** první verze 4,8 % / 11,9 % jádra PC (P5, 1× / 2×). Pomohlo
  počítat kroky VCO (exp převodník) a LFO / wheel-mod / glide v řídicím
  taktu 16 vzorků (osc A každý vzorek jen při poly-mod na frekvenci A),
  koeficienty filtru každé 4 vzorky (každý vzorek jen při audio FM filtru) a
  u Six-Traku vyhlazovat S/H v lineární doméně (zisk, fc) místo CV → 2,5 / 5,2 %.
- Poučení: **měření výšky průchody nulou** u signálů s pulzem / sync /
  filtrem dává falešné chyby (9,8 centu, unison „469 Hz“) – v testech ladění
  použít **autokorelaci** (`PitchAC` v `tests/prophet5/prophet5_wav_test.cpp`).
- Po `StartVoice` vynulovat řídicí čítač (`m_nControlCounter = 0`), jinak nová
  nota hraje až 16 vzorků starou výškou (slyšitelné v unisonu / legatu).

## Demoscene – WaveSabre a Tunefish 4, engine 59 (2026-12-23)

- `CDemosceneSynth` (`src/synth/demoscenesynth.cpp`, vzor ADPCM) obaluje
  `CDemosceneCore` (`src/synth/demoscene/demoscenecore.cpp`, bez Circle, host
  test `tests/demoscene`). Stroj = `CDemosceneEngine` (`CWaveSabreEngine` pro
  Falcon / Slaughter + řetězec efektů, `CTunefishEngine`); výběr patche
  `Prepare()` alokuje mimo zámek, `Install()` pod zámkem vymění ukazatel,
  `Free()` smaže starý mimo zámek. Program change vrací jádro jako `TRequest`,
  alokuje až obal po uvolnění zámku.
- Profil knobů podle syntezátoru: `DemosceneProfiles` v `controllermap.cpp`
  (jako Pico), `GetControllerProfile()` vrací variantu; host test ověří, že
  názvy sedí s `CDemosceneCore::GetKnobName`.
- **Úpravy WaveSabre (`ACRSynth:`):** `SynthDevice` – `VoiceLimit` a kradení
  nejstaršího hlasu (originál má 256 hlasů a nekrade), `PitchBend` přičtený
  v `GetNote()`, `GetActiveVoiceCount()`; `Helpers` – `Exp2` bez `pow`
  (Taylor + `ldexp`, chyba < 2e-6), `FastSin` přes `memcpy`, `M_PI` / `M_LN2`
  / `M_LN10` pro newlib; `Falcon` – `Square35` jen pro nenulovou vlnu,
  vibrato jednou na vzorek; `Slaughter::Oscillator::Next` bez `fmod`
  (výstup shodný). Globální `Helpers::CurrentTempo` nastaví `Activate()` podle
  tempa písně patche (Echo).
- **Úpravy Tunefish (`ACRSynth:`, makro `eACRSYNTH` v `types.hpp`, aby ho
  viděly všechny TU):** skalární `eF32x2` místo SSE / NEON intrinsik, bez
  MXCSR, bez `clock()` (pevné semínko) a `sstream`, `abs()` ze `stdlib.h`.
  Tunefish zpracovává pevné bloky 256 vzorků a efekty alokuje líně při
  zpracování – jádro proto při výběru patche vykreslí jeden tichý blok
  s `effectsInactiveTime = 0`, aby se alokace stala mimo audio vlákno.
- **Denormály:** oba originály zapínají flush-to-zero; `CFlushDenormals`
  (RAII) v `Render` nastaví FPCR.FZ (aarch64, bit 24) / MXCSR FTZ+DAZ (x86)
  a vrátí původní stav. Bez toho dozvuky efektů Tunefishe stály na PC až 88 %.
- **newlib v kernelu (`-std=c++14`):** chybí `M_*` konstanty a `math.h`
  nevkládá `stdlib.h` (`abs`) – ověří `tests/demoscene/check_aarch64.sh`.
- Hlasitost patchů: tabulka `demoscenegain.inc` z kalibrace host testu
  (`--calibrate`); zisk se při instalaci patche nastaví skokem (jinak by
  vyhlazování přeneslo zisk předchozího patche a špičky přetekly).
- Poučení: WaveSabre vlastní repozitář se přesunul na `logicomacorp/WaveSabre`
  (`logicoma/WaveSabre` → 404). Specimen / Adultery / Thunder potřebují
  Windows ACM nebo `gm.dls` – vynechány.

## ADPCM – arkádové ADPCM / PCM čipy z MAME, engine 58 (2026-12-23)

- `CAdpcmSynth` (`src/synth/adpcmsynth.cpp`, vzor Tape: sady = podsložky,
  načtení mimo zámek audia) obaluje `CAdpcmCore` + `CAdpcmRomSet`
  (`src/synth/adpcm/adpcmcore.cpp`, bez Circle, host test `tests/adpcm`).
  Porty čipů jsou v `src/synth/adpcm/adpcmchips.cpp` (`COkiAdpcmState`,
  `COkim6295`, `CUpd7759` jen stand-alone režim, `CAdpcmStream` pro MSM5205,
  MSM6258, YMZ280B, K053260, SegaPCM), dekódování beze změny, úpravy `ACRSynth:`.
- **Číslo 58, ne 57:** souběžně vznikal Geonkick (57). Ve větvi ADPCM je
  `TSynth::Adpcm` hned za `Prophet5` (tedy dočasně 57); po sloučení s Geonkickem
  (řádek `Geonkick` před `Adpcm`) vychází 58 = SysEx `3A`. Konflikty jsou jen
  v sousedních řádcích společných souborů.
- **Polyfonie = instance čipu:** MSM6295 4 hlasy na čip (příkazy stop / fráze /
  hlas+útlum jako od CPU), uPD7759 a proudy po jednom hlasu. Každý hlas má
  vlastní fázi převzorkování (výška fráze v presetu Pitched, takt CC 76) –
  odchylka od čipu, kde 4 hlasy MSM6295 sdílí takt.
- **uPD7759:** `start_w` ve stavu IDLE nastaví `m_clocks_left = 0`, jinak by
  start čekal na další takt; v `render()` podmínka `clocks_left <= 0` (stavy po
  DRQ mohou mít záporný zbytek, MAME to řeší stejně přes `clocks_this_time`).
  Hlavička každého bloku trvá 36 taktů navíc („just a guess“ v MAME), takže
  dlouhé vzorky jsou o ~0,2 % delší a fáze vůči originálu ujíždí – test SNR
  proto měří jen první blok.
- **MSM6295:** konec fráze je včetně bajtu `stop` (`2 * (stop - start + 1)`
  půlbajtů); fráze se nespustí na hrajícím hlasu („fixes Got-cha“), proto před
  startem vždy příkaz stop.
- **newlib v kernelu (C++14) nemá `std::exp2` / `std::log2`** – `std::pow(2, x)`.
- Poučení k úpravám skriptem: `str.index()` hledej od místa nahrazení, jinak
  se při shodě dřív v souboru zdvojí blok (stalo se v testu, opraveno).

## Úpravy upstream kódu

- `include/midiparser.h`: `SysExBufferSize` 1000 → 4104 (banka DX7) → 6400 (banka FB-01, TX81Z).
- `src/rommanager.cpp`: `ROMDirectory` `roms` → `mt32` (2026-12-11); s ním
  `sdcard/mt32/`, `win/build_win.sh`, `CPanel::NeedFor`, `ignore_list` updateru a
  text instalátoru v `scripts/`.
- `Makefile`: `KERNEL_MAX_SIZE=0x800000` v konfiguraci Circle (viz výše).
- `Kernel.mk`: volitelný blok `JV880=1` (`-D ACRSYNTH_JV880`); `docker/build_hammond.sh`
  ho zapíná (`JV880=${JV880:-1}`).
- `.github/workflows/ci.yml`: automatické buildy vypnuté (jen ruční spuštění),
  2026-12-07 na přání uživatele.
- `src/mt32pi.cpp`: inicializace a přepínání nových enginů, tlačítka 1/2,
  hlasitost hlášená na LCD pro všechny enginy mimo MT-32.
- `include/config.def`, `include/config.h`, `include/synth/synth.h`: sekce
  `[hammond]`, `[dexed]`, `[opl3]`, `[minisynth]`, `[open303]`, `[plaits]`, `[amy]`, `[physical]`, `[epiano]`, `[stk]`, `[aeolus]`, `[jx10]`, `[obxd]`, `[piano]`, `[imfc]`, `[sc55]`, `[soundscape]`, `[opl4]`, `[sid]`, hodnoty `default_synth`, `TSynth`.
- `.github/workflows/ci.yml`: artefakty v4, CMake 4 (`CMAKE_POLICY_VERSION_MINIMUM`),
  glib, GeneralUser GS z autorova GitHubu.

## M1 – Korg M1, engine PicoFaceM1 (2026-12-20)

- `CM1Synth` (`src/synth/m1synth.cpp`, vzor Paula) → `CM1Core`
  (`src/synth/m1/m1core.cpp`: paměť M1, banky `.syx`, MIDI, SysEx Korg, knoby,
  převzorkování Kaiser 32 bodů z 31 250 Hz) → `m1::Engine` z PicoFaceM1
  (`src/synth/m1/picofacem1/m1_engine/`, beze změn, GPL-3.0+, include kořen
  `-I src/synth/m1/picofacem1` jen pro objekty M1 v `Kernel.mk` a
  `win/Makefile`, převzatý kód s `-w`).
- **ROM se převádí offline:** tabulky efektů M1 nejsou v ROM jako tabulky –
  konvertor PicoFaceM1 (`m1_fx_tables.py`) je počítá aritmetikou firmwaru z kódu
  kompilátoru efektů OS. Přepis do C++ by bez ROM nešel ověřit, proto
  `tools/m1_extract/m1_make_sd.py` volá původní konvertor (MIT, beze změn) a
  zapíše binární `m1rom.bin`; `CM1Rom` (`m1rom.cpp`) ho čte pole po poli
  (formát v `docs/README_M1.md`). Rozložení `m1::FxTables` hlídá host test
  přes značky (`--synthetic`: hodnota = pořadí).
- Program se hraje z kopie (`m_ProgramEdit`), engine ji čte živě – knoby CC
  71–74 mění kopii relativně k `m_ProgramOrig` bez `allSoundOff`.
- Číslování: `TSynth::M1` = 56 (`F0 7D 03 38 F7`). Ve větvi
  `claude/engine-m1-6f12e2` je hned za Paulou (hodnota 47), enginy 47–55 se
  při sloučení vloží **před** M1 (`synth.h`, `config.h`, profily
  `controllermap.cpp`, `controllermap_test.cpp`, `mt32pi.cpp`, `win/hat.cpp`).
- Poučení: engine PicoFaceM1 nepotřebuje nic z `core/` ani `lib/` kolekce –
  stačí `m1_engine.*` a `m1_fx.*`, které jdou jako C++14 i v newlib (kernel Pi:
  `exp2f`, `lrintf`, `floorf`, `roundf` v libm jsou). Buffer SysExu mt32-pi
  (6 400 B) nestačí na bankové dumpy M1 (ALL PROGRAM 16 350 B) – banky jen
  jako soubory na SD. Host test se syntetickými tabulkami: obálky v obrazu
  musí mít rozumné časy, jinak selhávají testy uvolnění hlasů kvůli obrazu.

## Solina – ARP / Eminent String Ensemble, DSP PicoFaceSM (2026-12-20)

- `CSolinaSynth` (`src/synth/solinasynth.cpp`, vzor Combo) → `CSolinaCore`
  (`src/synth/solina/solinacore.cpp`, bez Circle: varianty, presety, CC →
  parametry, expression) → `Solina` z PicoFaceSM
  (`src/synth/solina/picofacesm/solina/`, GPL-3.0+, modely ze string-machine
  pod BSL-1.0 – `LICENSE_BSL-1.0.txt` vedle).
- Překlad převzatého DSP: `-DSOLINA_HOST_BUILD -DSAMPLES_PER_BUFFER=64`
  (nahrazuje `audio_subsystem.h` Pico SDK, blok 64 vzorků) a include kořen
  `-I src/synth/solina/picofacesm` jen pro objekty Soliny (`Kernel.mk`
  `SOLINA_OBJS`, `win/Makefile` `SOLINA_FLAGS`), DSP s `-w`.
- Patche PicoFaceSM (komentáře `ACRSynth:`): registry jako úrovně 0..1
  (táhla), `SOLINA_OUTPUT_SCALE` +6 dB, getter počtu znějících kláves.
- Linky ensemble mají statický buffer pro 48 kHz → `Initialize()` nad 48 kHz
  selže s „Sample rate > 48 kHz“.
- Číslování: `TSynth::Solina` = 57 (`F0 7D 03 39 F7`), na konci výčtu.
- Poučení: z PicoVintageSynthCollection stačí u PicoFaceSM jen `solina/*` –
  žádná závislost na `core/` ani `lib/`, C++14 i newlib (jen `expf`, `powf`,
  `sinf`, `cosf`, `tanf`, `tanhf`, `sqrtf`). Kolekce staví na 44,1 kHz, ale
  všechny bloky berou vzorkovací kmitočet z `setSampleRate()`. Odhad výšky
  autokorelací přes jednu periodu má u 880 Hz chybu ~0,2 Hz; přesně až přes
  desítky period.

## Pico – nástroje PicoVintageSynthCollection v jednom enginu (2026-12-21)

- D-50 (51), M1 (56) a Solina (57) jsou jeden engine **Pico** (`TSynth::Pico`
  = 51, `LastSynth = MIDIverb` 55). `CPicoSynth` (`src/synth/picosynth.cpp`)
  drží jen **vybraný nástroj** (`CSynthBase*`), dosavadní `CD50Synth`,
  `CM1Synth`, `CSolinaSynth` jsou nástroje beze změny (jen klíče cfg).
  Tabulka `PicoInstruments` (`src/synth/picoinstruments.cpp`: název, klíč cfg,
  co nahrát, továrna) v pořadí `TPicoInstrument` (`include/synth/picoinstrument.h`,
  lehká hlavička pro `controllermap.cpp`). Postup přidání nástroje (Prophet VS):
  `docs/README_PICO.md`, oddíl „Přidání nástroje“.
- **Přepnutí nástroje:** pod `m_Lock` se ukazatel vynuluje (Render hraje ticho,
  UI vidí „žádný nástroj“), mimo zámek se starý smaže a nový vytvoří
  a inicializuje (dlouhé načtení ROM nesmí držet spinlock – audio jádro by na něm
  viselo), pak se pod zámkem zveřejní. Ukazatel mění jen vlákno tlačítek, proto
  varianta / preset téhož nástroje jdou bez zámku Pico. Get…() jsou `const`
  a zámek berou přes `const_cast` (CSpinLock na Pi není rekurzivní – uvnitř
  zamčené části nevolat jiné zamykající metody Pico; `GetNeed()` je bez zámku).
- **Varianty** = nástroje, vybraný rozvinutý do svých variant (`Decode()`
  index → nástroj + varianta nástroje); počet variant se mění s nástrojem.
  Nedostupný nástroj: jeden „preset“ s textem `pNeed`, varianta „<název> N/A“.
- **Knoby podle nástroje:** nová virtuální `CSynthBase::GetControllerProfile()`
  (výchozí −1), host volá `CControllerMap::Translate(engine, zpráva, profil)`;
  `TProfile::nVariant` (výchozí −1, inicializátor člena – agregát C++14 to
  dovolí) a pole `PicoProfiles` se static_assert na `PicoInstrumentCount`.
  Hlavní tabulka profilů dál static_assert na `LastSynth + 1`.
- `SetUserInterface()` není virtuální – Pico ho předá nástroji až v
  `ReportStatus()` (hostitel ho nastavuje po `Initialize()`).
- `[pico]` v `config.def` přejmenovává klíče (`d50_path` …) na stejné členy
  `CConfig` (`D50Path` …), nástroje se proto nemusely měnit. Staré hodnoty
  `default_synth = d50 | m1 | solina` převádí `CConfig::INIHandler` na `pico`
  + `PicoInstrument` (makro CFG neumí dvě sekce pro jeden člen).
- Host test `tests/pico` překládá `picosynth.cpp` s `win/shim` a falešnými
  nástroji; `picoinstruments.cpp` (CConfig, skutečné nástroje) v testu není.

## Prophet VS – jádro nástroje enginu Pico, PicoFaceVS (2026-12-21)

- `CProphetVSCore` (`src/synth/prophetvs/prophetvscore.cpp`, bez Circle a
  `CSynthBase`: banky, MIDI, knoby, SysEx VS, 16 vlastních programů jako změny init
  programu, `Render(L, R, n)`) → `provs::Engine` z PicoFaceVS
  (`src/synth/prophetvs/picofacevs/`, GPL-3.0+). Obal je nástroj „Prophet VS“
  společného enginu Pico (51); samostatný engine 58 s obalem `CProphetVSSynth` je
  ve větvi `backup/prophetvs-standalone` (a4552b8).
- **C++17:** hlavičky PicoFaceVS (`inline constexpr` proměnné) potřebují
  `-std=gnu++17` – jen `provs_engine.o` a `prophetvscore.o` (v `Kernel.mk` přes
  `CPPFLAGS`, ve `win/Makefile` přes `XFLAGS`, jako D-50); jádro bere hlavičky přes
  `-isystem`, aby `-Werror` nehlídalo převzatý kód. Hlavička jádra hlavičky enginu
  nevkládá (jen dopředná deklarace `provs::Engine`), obal může zůstat C++14.
- **Data bez ROM:** `provs/gen/*.h` (vlny 32–126 × 4 mip úrovně, tabulky obálek,
  LFO, velocity, glide, init program) vygeneroval `tools/vs_data/gen_data.py
  --no-rom` (PicoFaceVS, numpy) z harmonické tabulky `vs_wave_harmonics.txt`;
  generátor i tabulka jsou v repozitáři kvůli opakovatelnosti. Hlavička generátoru
  „do not commit“ platí pro výstup z ROM, ne pro režim bez ROM. Generátor na
  Windows zapisuje CRLF – hlavičky jsou v repozitáři převedené na LF. Behringer
  část (`PROVS_HAS_PVM` = 0, `pvm_map.h`) se nepřebírá.
- **Patche (`ACRSynth:`):** `provs_engine.cpp` – `std::exp2` / `std::lround` →
  globální `exp2f` / `lroundf` (newlib). Nic jiného se neměnilo.
- Banka programů i uživatelské vlny jsou v enginu **statické** (sdílené všemi
  instancemi) – jedna instance jádra, banka se při změně přepíše.
- **Flush-to-zero** v `CProphetVSCore::Render`: doznívající filtry vyráběly
  denormály (PLUCK na x86 6,7 % místo 3 % reálného času).
- Poučení: **Python heredoc přes stdin** v Git Bash na Windows čte `sys.stdin`
  v cp1250 – české texty se rozbijí a skript může soubor zkrátit. Náhrady
  v dokumentaci psát jako `.py` soubor v UTF-8 (zdroj Pythonu se čte jako UTF-8)
  a soubory otevírat s `newline=''`, jinak se LF přepíše na CRLF.
- **Prophet VS (2026-12-22):** čtvrtý nástroj. `CProphetVSSynth`
  (`src/synth/prophetvssynth.cpp`) je převzatý ze zálohy samostatného enginu
  (`backup/prophetvs-standalone`, a4552b8) a přepsaný na nové rozhraní jádra
  `CProphetVSCore` (konstruktor bez parametrů, `Initialize(rate)` vrací krátkou
  chybu do `m_pInitError`, `Render(L, R, n)` – obal prokládá po 64 vzorcích).
  Klíče `[pico] prophetvs_gain / prophetvs_path` mapují na dřívější členy
  `ProphetVSGain / ProphetVSPath`. Jádro a engine (`prophetvscore.cpp`,
  `provs_engine.cpp`) jsou C++17 (`-std=gnu++17 -isystem
  src/synth/prophetvs/picofacevs`, engine `-w`) v `Kernel.mk` i `win/Makefile`,
  obal zůstává C++14.
- Host test nástroje se skutečnou třídou v Pico (`tests/pico/pico_vs_test.cpp`)
  potřebuje `config.h` → hlavičky munt a inih ze svazku `mt32pi-work`; `CConfig`
  (konstruktor přes `config.def`), `CString` a FatFs jsou v testu nahrazené.
  Uvolnění nástroje hlídá vlastní globální `operator new/delete` s počítadlem
  živých bajtů (nutné i `operator delete(void*, nothrow_t)`, jinak GCC hlásí
  `-Wmismatched-new-delete` u `new (std::nothrow)`).
- **Konce řádků:** `pathlib.Path.write_text()` v Pythonu na Windows píše CRLF
  (textový režim) – úpravy souborů repozitáře skriptem psát přes
  `write_text(..., newline="")` nebo `write_bytes`, jinak commit přepíše celý soubor.
  2026-12-22 tak vznikly CRLF v `THIRD_PARTY.md`, `engines_en.json` a přehledech enginů
  (vráceno na LF; `site/build_site.py` zpět na původní CRLF).

## JV-880 – nástroj enginu Pico, PicoFaceJV (2026-12-22)

- Pátý nástroj Pico: `CJVPicoSynth` (`src/synth/jvpicosynth.cpp`, obal jako M1)
  → `CJVPicoCore` (`src/synth/jvpico/jvpicocore.cpp`, bez Circle) →
  `jv::Engine` z PicoFaceJV (`src/synth/jvpico/picofacejv/`, include root
  `jv_engine/…`, `jv_calibration.h` a `jv_tone_map.h` z `tools/jv_extract/`).
  Engine je C++14-kompatibilní (žádné `-std=gnu++17`), v `Kernel.mk` jen `-w`
  a `-I src/synth/jvpico/picofacejv` (jádro i engine), newlib bez patchů.
- **Patch (`ACRSynth:`):** `kMaxVoices` 24 → 28 v `jv_engine.h` (JV-880 má 28
  hlasů; 24 bylo omezení RP2350). Nic jiného se neměnilo.
- **32 kHz + převzorkování:** koeficienty filtru (`JV_TVF_F` = hodnota z čipu),
  délky combů dozvuku a chorusu jsou ve vzorcích při 32 kHz – engine proto běží
  na 32 kHz (jako PicoFaceJV) a jádro převzorkuje na výstup (Kaiser 32 tapů ×
  256 fází, kód jako `CM1Core`).
- **ROM:** wave ROM se rozšifruje v jádru (permutace 20 adresních bitů a 8
  datových bitů z `tools/jv_extract/jv_rom.py`; adresa = OR permutací dolní a
  horní 10bitové půlky → dvě tabulky po 1024, 4 MB za ~10 ms na PC). Obal čte
  wave ROM po jedné (špička RAM +2 MB při načítání). Rom2 1.0.0 i 1.0.1 mají
  tabulky na stejném místě; jiná rom2 se pozná podle nečitelných názvů patchů
  (`Unknown jv880_rom2`).
- **Knoby bez resetu efektů:** `Engine::setPatch()` resetuje chorus a dozvuk
  (useknutý dozvuk při každém pohybu knobu). Engine ale čte patch přes ukazatel
  do rom2, kterou drží jádro v RAM – knoby proto přepisují bajty tónů přímo
  v kopii rom2 (posun proti `m_PatchOrig`), při změně patche se originál vrátí.
  Engine si tóny kopíruje do hlasu při note-on → změna platí od další noty.
- Úroveň: medián akordu 4 not přes 192 patchů 0,35, plochy přes 2 → obal −6 dB
  a měkký limiter.
- Host test nástroje v Pico s ROM (`tests/pico/pico_jv_test.cpp`): `f_open`
  testu mapuje `SD:jv880/` na složku z příkazové řádky (FIL shimu má `FILE*`).
  `std::string` delší než 15 znaků alokuje na haldě – v testu s počítadlem paměti
  mezi dvěma měřeními haldy použít `char[]`.

## Juno-60 – nástroj enginu Pico, PicoFaceJ6 (2026-12-23)

- Šestý nástroj Pico: `CJuno60Synth` (`src/synth/juno60synth.cpp`) přímo nad
  `Juno` z PicoFaceJ6 (`src/synth/juno60/picofacej6/juno/`, include root `juno/…`),
  bez vlastního jádra – engine nezávisí na Circle ani Pico SDK, host test
  (`tests/pico/pico_juno_test.cpp`) bere skutečný obal. Hlavička obalu má jen
  `class Juno;`, takže `-I` enginu potřebuje jen `juno60synth.cpp`.
- **C++17:** `juno_filter.h` má `inline` statické proměnné → engine i obal
  `-std=gnu++17` (Kernel.mk `CPPFLAGS`, win/Makefile `XFLAGS`); s `-w` by se
  chyba v gnu++14 skryla jen u enginu, obal s `-Werror` ji odhalil.
- **Patche (`ACRSynth:`):** `juno_defs.h` vždy `JUNO_HOST_BUILD` (jinak
  `#include "audio_subsystem.h"` z Pico SDK); `juno_fx.h` délka linek chorusu
  pro 96 kHz místo `SAMPLING_RATE` (44,1 kHz konstanta; kmitočet se nastaví až
  `setSampleRate`, delší zpoždění by se ořízlo na délku linky).
- Engine sám mapuje CC na ovladače panelu (`junoParamForCc`), obal jen přidá
  CC 11 expression. Výstup Juna obsahuje šum (`JUNO_HISS_LEVEL` 3e-5): práh ticha
  pro `IsActive` je 1e-4, jinak by nástroj nikdy nebyl nečinný.
- Test jasu filtru: poměr první diference k úrovni při zavřeném filtru ovládne
  šum výstupu – měřit absolutní energii vysokých kmitočtů a vypnout obálku VCF.

## reface DX – nástroj enginu Pico, PicoFaceDX (2026-12-23)

- Šestý nástroj Pico: `CRefaceDXSynth` (`src/synth/refacedxsynth.cpp`, obal jako
  Prophet VS) → `CRefaceDXCore` (`src/synth/refacedx/refacedxcore.cpp`, bez Circle)
  → `RDX_Synth` + `DX_FXHost` z PicoFaceDX (`src/synth/refacedx/picofacedx/`,
  header-only, C++17, include root `dx_engine/…`). Z firmwaru se nebere GUI, IPC,
  persistence ani `DX_Synth_Bridge` (jádro dělá totéž: bloky 64, `updateCache`,
  efekty).
- **Patche (`ACRSynth:`):** `RDX_Constants.h` bez `__attribute__((section(".time_critical.*")))`
  (RP2350 RAM; v PE/COFF MinGW a Circle zbytečné), `presets.{h,cpp}` bez funkcí IPC.
- **Pořadí hlaviček:** `RDX_Synth.h` musí být před `DX_FXHost.h` – jen ta přinese
  `dx_engine_config.h` (`SAMPLE_RATE`, `DMA_BUFFER_LEN`).
- **`-fbuiltin` na Pi:** tabulky `RDX_Constants.h` jsou `constexpr` přes `powf` /
  `expf`; Circle překládá s `-ffreestanding` (= `-fno-builtin`), GCC pak volání
  nespočítá a `constexpr` selže. Cílové `CPPFLAGS += -fbuiltin` v `Kernel.mk`
  (za `-ffreestanding` z `CFLAGS`) to vrátí; MinGW i host build jsou hosted.
- **44,1 kHz + převzorkování:** `SAMPLE_RATE` je makro použité v konstantách
  (`DIV_SAMPLE_RATE`), délkách linek efektů a scratch bufferu reverbu – změna na
  48 kHz by přetekla `FX_SCRATCH_FLOATS`. Engine proto běží na 44,1 kHz a jádro
  převzorkuje (Kaiser 32 tapů jako JV-880 Pico).
- **Globální stav:** engine drží patch a ovladače v `RDX_State::getState()`
  (statická instance) – smí existovat jen jeden `CRefaceDXCore` naráz (Pico tak
  funguje). `Initialize` stav ovladačů vrátí na výchozí (jinak by po návratu
  k nástroji zůstal např. sustain).
- CC ACRSynth 12–15 (zpětná vazba ± jedním knobem: velikost CC 86… a typ CC 87…)
  a 16–19 (hrubé ladění 0–127 → 0–31) – CC reface DX zapisují hodnoty Data List
  přímo do patche, knob přes celý rozsah by u ladění skončil na poměru 127.
- Zátěž: efekty jsou levné (~1 ms / s na PC), cenu dělají hlasy (8 × 4 operátory
  ~33 ms / s); po note-off hlasy s dlouhým release běží dál (proto „naprázdno“
  po padu stojí skoro jako hraní).

## reface CP – nástroj enginu Pico, PicoFaceCP (2026-12-23)

- Sedmý nástroj Pico: `CRefaceCPSynth` (`src/synth/refacecpsynth.cpp`) nad
  `mdaEPiano` a `RefaceCpChain` z PicoFaceCP (`src/synth/refacecp/picofacecp/`),
  hlavička obalu jen s dopřednými deklaracemi. `mdaEPiano::process` počítá pevně
  16 vzorků (`SAMPLES_PER_BUFFER` host buildu) jako int16 (R, L) – obal bufferuje
  bloky po 16 (`static_assert(I2S_BUFFER_WORDS == 16)`), převede na float a pustí
  řetězec efektů.
- **Kolize ODR s Aeolem:** Aeolus má globální `class Reverb` s neinline
  `Reverb::init(float)`, PicoFaceCP `class Reverb` s inline metodami stejných jmen –
  linker by mohl jednu z nich nahradit druhou (bez chyby). Efekty PicoFaceCP
  jsou proto v `namespace picofacecp` (patch `ACRSynth:` v každém `effects/*.h`
  kromě `cp_hot.h`). **Poučení:** u převzatého kódu s obecnými jmény tříd
  (`Reverb`, `Chorus`, `Delay`, `Filter`…) hledat kolize ve všech enginech
  (`grep -rn "class Reverb"` přes `src`, `include`, `external`).
- **Data Rd I:** `mdaEPianoData.h` z mda-lv2 (`-idirafter $(MDALV2HOME)/src`, aby
  `#include "mdaEPiano.h"` vzal hlavičku PicoFaceCP, ne mda-lv2); crossfade smyček
  dělá konstruktor jednou (statický příznak), jako mda-lv2 / engine ePiano.
  Data jsou tak v kernelu podruhé (ePiano má svou `static` kopii) – viz TODO.
- **Sady Rd II–CP ze SD:** `mdaInstruments[6]` (globální tabulka PicoFaceCP)
  plní obal po načtení souborů `RCPS` (verze 1, keygroupy 5 × i32 {root, high,
  pos, end, loop}, vzorky i16 32 kHz); chybějící sada má `data = nullptr`
  a `setInstrument` hraje Rd I. Destruktor tabulku vyprázdní. Formát vyrábí
  `tests/pico/make_refacecp_sets.py`, do gitu jdou jen skripty (licence nahrávek).
- **Délky bufferů** byly pro 44,1 kHz: chorus 1024 → 2048, delay 22080 → 48002
  (500 ms při 96 kHz), comby / allpassy dozvuku 1700 / 600 → 3600 / 1300; řetězec
  efektů pak zabírá 345 kB. Engine potřebuje C++17 (`-std=gnu++17`), mda soubory
  `-w` (staré varování).

## OB-X – nástroj enginu Pico, PicoFaceOB / OB-Xf (2026-12-23)

- Osmý nástroj Pico: `CObxPicoSynth` (`src/synth/obxpicosynth.cpp`) přímo nad
  `OB_Engine` z PicoFaceOB (`src/synth/obx/picofaceob/`), hlavička obalu jen
  s dopřednou deklarací. Engine mono, obal kopíruje na oba kanály, ×0,4 (patche
  OB-Xf jsou hlasité) a měkký limiter.
- **Kolize ODR s OB-Xd:** `include/obxdcompat/obxd_juce.h` má `juce::Random`,
  `juce::jmax`, `juce::jlimit` s jinými těly než shim `ObxfPort.h`; obě jsou inline
  → linker by nechal jednu verzi pro oba enginy bez chyby. Celý PicoFaceOB (každý
  header za include, `OB_Engine.cpp`) je proto v `namespace picofaceob`. Stejné
  poučení jako reface CP / Aeolus: převzatý kód s obecnými jmény zabalit.
- Varianty = 18 kategorií `obPresetCategories` (okna do ploché tabulky 351 patchů),
  program change jako PicoFaceOB (CC 32 × 128 + program, CC 0 ignorován).
- Polyfonie: `MAX_VOICES` je `constexpr` (pole hlasů) → makro
  `PICOFACEOB_MAX_VOICES` (výchozí 8); host test měří 6 / 12 / 16 překladem s jinou
  hodnotou. 8 hlasů na PC 0,048 s/s (Pi 3 odhad ~50 %).

## reface YC – nástroj enginu Pico, PicoFaceYC (2026-12-23)

- Devátý nástroj Pico: `CRefaceYCSynth` (`src/synth/refaceycsynth.cpp`) nad
  header-only enginem PicoFaceYC (`src/synth/refaceyc/picofaceyc/include/yc_engine/`);
  stav enginu (`yc_engine_state_t`, rotary, vibrato, perkuse, dozvuk) v jedné
  struktuře `TEngine` na haldě (27 kB). MIDI vrstvu (`midi_reface.cpp`,
  `YC_Synth_Bridge`) obal přepisuje sám (stejné kvantování CC).
- **Pevných 44,1 kHz:** `YC_SAMPLE_RATE` je `constexpr` a z něj jsou spočítané
  další `constexpr` (rampa rotary, crossover předpočítaný pro 44,1 kHz, délky
  linek vibrata a dozvuku ve vzorcích). Místo patchování obal nechá engine na
  44,1 kHz a převzorkuje na výstup Hermitem (4 body, bloky 64 vzorků). Stejný
  postup se hodí pro další převzatý kód s pevným kmitočtem.
- Engine se vkládá přes `-isystem` (Kernel.mk, win/Makefile, testy), aby obal mohl
  mít `-Werror` a převzaté hlavičky nehlásily varování. Globální `inline`
  tabulka aktivní vlny (`yc_wavetable_ram`) je jedna na program – v paměti je
  jen jeden nástroj Pico, takže nevadí.
- `YC_MAX_VOICES` z makra `PICOFACEYC_MAX_VOICES` (výchozí 16); host test měří
  32 / 64 překladem s jinou hodnotou.

## Mellotron – nástroj enginu Pico, PicoFaceMT (2026-12-23)

- Jedenáctý nástroj Pico: `CMellotronSynth` (`src/synth/mellotronsynth.cpp`) nad
  enginem PicoFaceMT (`src/synth/mellotron/picofacemt/`, `mello::Engine`, C++17,
  překlad s `-w`). Adaptér `MT_Instrument.cpp` (MIDI, GUI) přepsaný v obalu.
- **Data za běhu místo generovaného kódu:** PicoFaceMT má pásky jako 22 MB zdrojáku
  (`mello_*.cpp`, CC BY). Patch `bank.h` (`ACRSynth:`) mění `kBank` / `kBankSize`
  na ukazatel a počet; obal je nastaví po načtení sad WAV enginu Tape z `tape/`
  (`make_ccby_sets.py` píše kořen a původní smyčku do `smpl`, takže se čte jen
  začátek souboru do konce smyčky + 1 vzorek). Host test s `MELLO_REFERENCE`
  překládá původní data a porovná vzorky, kořeny i smyčky (shodné). Rozsahy kláves
  se skládají po třech od G2 – v jedné zóně PicoFaceMT jde horní mez až na G5
  (79), obal končí na F5. Stejný postup (sdílet sady s jiným enginem místo
  přibalení dat) se hodí i pro další nástroje s velkými daty.
- `kBank` je globální – v paměti je jen jeden nástroj Pico, takže nevadí;
  destruktor ho nuluje.
- Cvaknutí klávesy (`mello_click.cpp`, 3,5 kB, CC BY) je přeložené v kernelu.

## RD – nástroj enginu Pico, PicoFaceRD (2026-12-23)

- Dvanáctý nástroj Pico: `CRDPicoSynth` (`src/synth/rdpicosynth.cpp`) nad přehrávačem
  PicoFaceRD (`src/synth/rd/picofacerd/`, `RdNewEngine` + `RD_VintageFX`, C++17, `-w`).
  Most `RD_Synth_Bridge_v2.cpp` a `RD_Midi.cpp` přepsané v obalu (kmitočty a limit hlasů
  patchů, trim 0,5, odložené note-off pod pedálem, CC přes `rd_cc_map.h`).
- **Převod ROM za běhu místo blobu ve firmwaru:** PicoFaceRD čte banky a tabulky z blobu
  vyrobeného offline (`tools/rd_extract`) a balíčky `.rdp` z flash. Patch `rom_tables.h`
  (`ACRSynth:`) mění pět polí na ukazatele; `CRDPicoData` (`src/synth/rdpicodata.cpp`,
  bez Circle) je naplní z ROM uživatele ve složce `mks20/` (načtení přes `CMKS20RomSet`
  enginu 54): descramble programu a IC18 (tabulky z `rd_descramble.py`), banky po 4 B
  z dekódování vln **`SoundChip` enginu 54** (nové čtecí gettery `ACRSynth:` v
  `sound_chip.h`) a jeho tabulky phase_exp / samples_exp, balíček patche při výběru
  (port `rd_make_packs.py` + části `rd_parse.py`, včetně kontrol, kde skript končí chybou).
- **Ověření bez ROM:** `tests/pico/make_rd_fake_roms.py` vyrobí syntetickou sadu (náhodné
  vlny, IC18 se strukturou zón / bloků / řetězců rohů, ukazatele křivek), zapíše ji
  rozházeně (inverzní permutace) a pustí na ni **originální skripty beze změny**; host
  test porovná C++ bajt po bajtu (16 balíčků, 3 banky, obě tabulky – shodné). Pozor:
  řetězce rohů se generují před tabulkami patchu, jinak je náhodná pozice přepíše.
  Postup (fake ROM + upstream skript jako orákulum) se hodí pro další převody ROM.
- Globální ukazatele `rd_*` a statika enginu (`s_rdn_exp_base`) – v paměti je jen jeden
  nástroj Pico; destruktor ukazatele nuluje.

## Minimoog – nástroj enginu Pico, PicoFaceMD (2026-12-23)

- Třináctý nástroj Pico: `CMinimoogSynth` (`src/synth/minimoogsynth.cpp`) nad `Moog`
  z PicoFaceMD (`src/synth/minimoog/picofacemd/`, C++17, `-w`, beze změny). Most
  `MD_Synth_Bridge.cpp` / `MD_Midi.cpp` přepsaný v obalu (CC přes
  `Moog::processMidiController`, který zná tabulku panelu i 64 / 120 / 121 / 123).
- `-DMOOG_HOST_BUILD -DSAMPLES_PER_BUFFER=64`: bez hlavičky `audio_subsystem.h` z Pico SDK.
- **Pevný kmitočet 44,1 kHz:** `setSampleRate` by šel, ale zpožďovací linky efektů mají
  délku `kLen` z konstanty `SAMPLING_RATE`; obal proto drží engine na 44,1 kHz
  a převzorkuje Hermitem (jako reface YC).
- `Moog::resetVoices` (all sound off) nuluje i pitch bend – host test proto posílá bend
  až po notě.
- Jména tříd `Moog*` se nekříží: STK má `stk::Moog` v namespace, Bristol je C.

## Geonkick – perkusní syntéza, engine 57 (2026-12-23)

- `CGeonkickSynth` (`src/synth/geonkicksynth.cpp`, vzor Prophet-5: limiter,
  detekce ticha, log zátěže) → `CGeonkickCore` (`src/synth/geonkick/geonkickcore.cpp`,
  bez Circle, host test `tests/geonkick`) → DSP Geonkicku 3.9.3 v C
  (`src/synth/geonkick/dsp/`: `envelope`, `oscillator`, `filter`, `distortion`,
  `gkick_buffer`, `qx_math.h`). `gkick_synth_process` / `get_value` (synthesizer.c,
  vlákna a atomiky) jsou přepsané do `CGeonkickRenderer` v jádru.
- **Patche DSP (`ACRSynth:`):** `geonkick_internal.h` bez synthesizer.h,
  gkick_audio.h, worker.h, pthread a stdatomic (místo nich `gkick_pthread.h` =
  prázdné mutexy, které DSP volá, a přímý `#include "distortion.h"`, který
  oscillator.c dřív dostal přes synthesizer.h); `RAND_MAX` → `GKICK_RAND_MAX`
  (`geonkick_rand` vrací 31 bitů jako glibc, ale MinGW má `RAND_MAX` 0x7FFF – šum by ve Windows byl 65 536× silnější); Bézier v
  `envelope.c` bez `pow()` (beze změny rychlosti). `geonkick_rand` (algoritmus
  `rand_r` z glibc) a prázdný `gkick_log_msg` jsou v `gkick_acrsynth.c`.
  DSP se překládá s `-w` (Kernel.mk, win/Makefile, host test).
- **Presety → kód:** `tools/geonkick_kits.py` čte archivy presetů z
  `archive/banks/geonkick/` a píše `geonkickkits.inc` (obálky, parametry a
  vzorky jako `int16_t` + měřítko). Načítání musí kopírovat sémantiku GUI
  (`InstrumentState.cpp`, `DspProxy::setPercussionState`), ne jen klíče JSON:
  přísné typy (IsDouble / IsInt – `1` není double), prázdná nebo chybějící
  obálka = výchozí obálka DSP, chybějící `apply_type` = lineární, ale chybějící
  objekt obálky frekvence / filtru = logaritmická, `fm_k` = 10, jen pokud klíč
  existuje, klíč `volume` distorze přepisuje `out_limiter`, délka v ms, vzorky
  base64 float32. Limiter perkuse = zesílení při přehrávání.
- **Filtr DSP:** `gkick_filter_set_factor` odmítne hodnotu < 0,5 a ukládá
  10/factor – před každou perkusí se proto filtr nastaví na výchozí hodnotu,
  jinak by si perkuse „pamatovala“ faktor předchozí.
- **Render mimo audio:** syntéza kitu trvá na PC 10–400 ms (Pi odhad 1–5 s) –
  nesmí být pod `m_Lock` (audio by vypadlo). Kit se renderuje líně při prvním
  použití pod vlastním `m_RenderLock` do cache (16 ukazatelů, všechny kity ~18 MB),
  pod `m_Lock` se jen vymění ukazatel banky (`InstallKit` vrací starou). Malloc je
  jen při renderu, přehrávání nealokuje. Šum (brownian, `geonkick_rand`) se před
  každou perkusí resetuje → render je deterministický (test porovnává dva rendery).
- Velocity je lineární (vel/127) jako v Geonkicku, note off se ignoruje,
  přehrává se celá délka. Hi-hat má skupinu dusení (5 ms fade).

## Přehrávač MIDI souborů (2026-12-24)

- `CMIDIPlayer` (`src/midiplayer.cpp`, `include/midiplayer.h`) – seznam složek a
  souborů, SMF 0/1 za běhu slévaný ze stop, čas v celých číslech (tiky × tempo proti
  µs × dělení, bez zaokrouhlování). Tlačítka a stránky OLED má `CPanel`
  (`TDisplayMode::Player`, `TPlayerField`); vlastní ho `CMT32Pi` a `CHat`, události
  berou přes `CMIDIPlayer::IHost`.
- **Události souboru nejdou přes `OnShortMessage` / `OnSysExMessage`:** ty převádějí
  CC 20–27 a 70–78 (knoby klávesnice; soubory běžně používají CC 71–74) a provádějí
  `F0 7D` (restart).
- Volání: Pi `MainTask` vedle `UpdateMIDI()`, Windows vlastní vlákno po 2 ms pod
  `m_MIDIMutex` (časovač okna 16 ms je hrubý). Krok času je nejvýš 100 ms, takže
  načítání banky skladbu zdrží, ale nepošle zameškané události najednou.
- Výměnu enginu pozná `Update()` podle ukazatele: starému `AllSoundOff()` (na Pi to
  `SwitchSynth` nedělá), novému se pošle bank select, program, hlavní CC a bend.
- `CPanel::IsSinglePart` – enginy s jedním zvukem pro všechny kanály. **Nový engine
  bez programů po kanálech sem patří**, jinak mu GM soubor přepíše preset a parametry.
- UI jádro čte jména bez zámku, proto leží v pevných polích, která se nerealokují.

## ACRMidiPlayer – samostatný přehrávač (2026-12-31)

Popis: `docs/README_MIDIPLAYER.md`, otevřené body: `docs/TODO_MIDIPLAYER.md`.

- **Jeden engine najednou:** `CEngineHost` (`player/enginehost.cpp`) vytváří engine až
  při výběru a starý ruší (`delete`). V ACRSynth se inicializované enginy nikdy neruší,
  destruktory proto dřív běžely jen po neúspěšném `Initialize()`. Host test
  `player_core_test` každý z 16 enginů vytvoří a zruší dvakrát.
- **`CMIDIPlayer` si pamatuje ukazatel na engine** (`m_pLastSynth`, kvůli
  `AllSoundOff()` při výměně). Před zrušením enginu se proto musí zavolat
  `Update(nTicks, nullptr, …)` (`CPlayerCore::SelectEngine`): přehrávač starý engine
  utiší a pustí. Nový engine pak pozná podle ukazatele různého od `nullptr`, i když ho
  alokátor umístí na stejnou adresu jako starý.
- **Čas skladby podle vzorků:** `CPlayerCore::Render` posouvá `Update()` umělými
  tiky po 128 vzorcích (zlomek µs se přenáší). Stejný kód tak hraje do zvukové karty
  i do souboru a posun (`Seek`) nepotřebuje hodiny.
- **Nové metody `CMIDIPlayer`** (`PlayFile`, `PlayData`, `Resume`, `Stop`, `Seek`,
  `SetLoop`) ACRSynth nevolá; `Play()` / `Pause()` / `Update()` se chovají stejně
  (`tests/midiplayer/build_midiplayer_test.sh`). `Seek` přeskočené události jen
  zapíše do stavu kanálů (`TMode::Skip`) a nastaví `m_bChase`; zpět se jde přes
  `ResetChannels()` + `Rewind()`.
- **`ACR_HOST_FATFS`** (`win/shim/fatfs/ff.h`): makro pro „hostitelský build“ (Windows
  i POSIX). Enginy, které se ptaly `_WIN32` jen proto, že neběží na Pi
  (`soundfontsynth.cpp`: halda C a mapování cesty; `sc88synth.cpp`: engine povolen),
  testují i toto makro. **Nový engine: pro rozdíl Pi × PC používej `ACR_HOST_FATFS`,
  `_WIN32` jen pro skutečné volání Windows.**
- **`ACR_SetLogName`** (`winshim.cpp`, `posixshim.cpp`): jméno logu v kořenové složce;
  výchozí zůstává `ACRSynth.log`.
- **`CUserInterface`** přehrávač nemá: enginy mají `m_pUI == nullptr` (každé volání si
  hlídají), `src/lcd/ui.cpp` a `src/panel.cpp` se nelinkují, symboly dodává
  `player/uistubs.cpp`. Engine, který by `m_pUI` použil bez kontroly, v přehrávači spadne.
- **`player/posix/posixshim.cpp`** nahrazuje `winshim.cpp` mimo Windows. FAT nerozlišuje
  velikost písmen a enginy otevírají ROM pevnými jmény, proto shim hledá cestu po
  složkách bez ohledu na velikost písmen (`ResolveCase`).
- **`player/Makefile` opisuje seznamy souborů enginů z `win/Makefile`** (stejné cesty
  objektů `$(OBJ)/core/...` a přepínače, aby se objekty buildů sdílely). Při změně
  souborů enginu upravit oba.
- Zkopírovaný kód ACRComp (`player/acrcomp/`) je beze změn; `Win32Display.cpp` potřebuje
  `-D_WIN32_WINNT=0x0601` (MinGW jinak nezná `SetProcessDPIAware`), řeší Makefile.
