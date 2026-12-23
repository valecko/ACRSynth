# TODO – Pico (D-50, M1, Solina, Prophet VS, JV-880, Juno-60, reface DX, reface CP, OB-X, reface YC, Mellotron, RD, Minimoog – PicoVintageSynthCollection)

Engine Pico (51) od 2026-12-21; dřívější TODO nástrojů jsou níž v oddílech
D-50, M1, Solina, Prophet VS, JV-880, Juno-60, reface DX, reface CP, OB-X, reface YC, Mellotron, RD a Minimoog.

## Pico – bugs / neověřeno
- (2026-12-21) **Windows build a exe:** přepínání nástrojů tlačítky 1/3/4,
  OLED (varianta „D-50 N/A“ a text „PCM ROMs -> d50/“ místo presetu), knoby
  podle nástroje, `default_synth = d50` ze starého cfg.
- (2026-12-21) **Pi 3:** doba přepnutí na D-50 / M1 (načtení a dekódování ROM
  ze SD, ticho po dobu načítání), paměť po opakovaném přepínání nástrojů
  (fragmentace haldy), zátěž beze změny proti samostatným enginům.
- (2026-12-21) Při přepnutí nástroje drží `SelectInstrument()` jen krátce
  zámek; načítání ROM běží na vlákně tlačítek (hlavní jádro) – MIDI během
  něj čeká. Ověřit, že dlouhé načtení M1 (4,3 MB) nevadí MIDI vstupu.

## Pico – new features
- (2026-12-21) Zapamatovat nástroj, variantu a preset přes restart (dnes jen
  do dalšího startu; `[pico] instrument` určuje start).
- (2026-12-21) Další nástroje kolekce PicoVintageSynthCollection podle
  `RESERSE_DALSI_ENGINY.md`, oddíl 4a.

## Pico – recommended
- (2026-12-21) Sjednotit převzorkování D-50 (Hermite z 32 kHz), M1 (Kaiser
  z 31 250 Hz) a CZ-101 do sdílené třídy (z předávky M1).
- (2026-12-21) Doplnit do repozitáře `tools/tests_index.py` z ACRComp (CLAUDE.md
  na něj odkazuje, v repozitáři chybí; index `TESTS_PICO.md` byl vygenerován
  skriptem z ACRComp jen pro tento deník).

## Pico – deník
- 2026-12-23: opraveno – `MaxInstruments` (8) ořezával tabulku 13 nástrojů, OB-X, reface YC,
  Mellotron, RD a Minimoog nebyly v menu; nově 16 a `static_assert`. Nástroj bez dat ukazuje
  poznámku a co kam nahrát i na spodním řádku OLED a na informačním displeji.
- 2026-12-23: Minimoog (PicoFaceMD) přidán jako třináctý nástroj (`CMinimoogSynth`, Model D mono
  podle manuálu, 25 presetů, engine na 44,1 kHz s převzorkováním, CC pro každý ovladač panelu,
  klíč `[pico] minimoog_gain`, profil knobů, host test `pico_minimoog_test`). Bristol beze změny.
- 2026-12-23: RD (PicoFaceRD) přidán jako dvanáctý nástroj (`CRDPicoSynth`, ROM MKS-20 / MK-80
  ze složky `mks20/` enginu MKS-20 (54), převod za běhu v C++ `CRDPicoData` místo skriptů
  `tools/rd_extract` – ověřen bajt po bajtu na syntetické sadě ROM; patch = preset, 20 / 32 kHz
  s převzorkováním, klíče `[pico] rd_gain / rd_path`, profil knobů, host test `pico_rd_test`).
  Engine MKS-20 (54) beze změny (jen čtecí gettery `SoundChip`).
- 2026-12-23: Mellotron (PicoFaceMT) přidán jako jedenáctý nástroj (`CMellotronSynth`, pásky M400S
  CC BY 4.0 za běhu ze sad WAV enginu Tape v `tape/` – smyčky ze `smpl`, nic v gitu ani v kernelu;
  16 hlasů, tři stopy s voličem, preset = pásek na stopě A, klíče `[pico] mellotron_gain /
  mellotron_path`, profil knobů, host test `pico_mellotron_test`). Engine Tape beze změny.
- 2026-12-23: reface YC (PicoFaceYC) přidán jako devátý nástroj (`CRefaceYCSynth`, engine na
  44,1 kHz s převzorkováním, 16 hlasů, 14 registrací ACRSynth, táhla = stopy CC 102–110,
  klíč `[pico] refaceyc_gain`, profil knobů, host test `pico_refaceyc_test`).
- 2026-12-23: OB-X (PicoFaceOB, port OB-Xf) přidán jako osmý nástroj (`CObxPicoSynth`,
  namespace `picofaceob` kvůli OB-Xd, 8 hlasů, varianty = 18 kategorií, 351 patchů OB-Xf,
  klíč `[pico] obx_gain`, profil knobů, host test `pico_obx_test`). Engine OB-Xd beze změny.
- 2026-12-23: reface DX (PicoFaceDX) přidán jako šestý nástroj (`CRefaceDXSynth` +
  jádro `CRefaceDXCore`, 32 továrních hlasů, banky `.syx` ze složky `refacedx/`,
  klíče `[pico] refacedx_gain / refacedx_path`, profil knobů, host testy
  `tests/refacedx` a `pico_dx_test`). Licence převzatého kódu nejasná (upstream
  RDX-Reface-DX-emu bez licence), převzato na rozhodnutí uživatele. Zrealizována
  položka PicoFaceDX z `RESERSE_DALSI_ENGINY.md` 4a.
- 2026-12-23: reface CP (PicoFaceCP) přidán jako sedmý nástroj (`CRefaceCPSynth`
  nad mda-EPiano a řetězcem efektů PicoFaceCP, 16 presetů = 6 typů piana
  + 10 kombinací efektů, 64 hlasů, klíče `[pico] refacecp_gain / refacecp_path /
  refacecp_voices`, profil knobů, host test `pico_refacecp_test`). Rd I z mda-lv2,
  sady Rd II–CP (neznámý původ nahrávek) jen na SD kartu přes `install_banks.py`.
- 2026-12-23: Juno-60 (PicoFaceJ6) přidán jako šestý nástroj (`CJuno60Synth`
  přímo nad enginem, bez ROM, 6 hlasů, 56 továrních patchů, klíč
  `[pico] juno60_gain`, profil knobů, host test `pico_juno_test`). Zadání znělo
  „Juno-6“: PicoFaceJ6 je Juno-60 (Juno-6 s pamětí, stejné obvody).
- 2026-12-22: JV-880 (PicoFaceJV) přidán jako pátý nástroj (`CJVPicoSynth` +
  jádro `CJVPicoCore`, ROM ze složky `jv880/` enginu JV-880, klíče
  `[pico] jv880_gain / jv880_path / jv880_voices`, profil knobů, host testy
  `pico_jv_test` a `tests/jvpico`). Zrealizován „lehčí JV-880 pro Pi 3“ z
  `RESERSE_DALSI_ENGINY.md` 4a.
- 2026-12-22: Prophet VS přidán jako čtvrtý nástroj (`CProphetVSSynth` ze zálohy
  samostatného enginu na nové rozhraní jádra, klíče `[pico] prophetvs_gain /
  prophetvs_path`, profil knobů, host test `pico_vs_test`). Zrealizována položka
  „Prophet VS jako čtvrtý nástroj“ (new features, 2026-12-21) a „integrace do
  enginu Pico“ z TODO_PROPHETVS.md.
- 2026-12-21: D-50 (51), M1 (56) a Solina (57) sloučeny do enginu Pico (51),
  přečíslování souvislé (`LastSynth = MIDIverb` 55), sekce `[pico]`, profily
  knobů podle nástroje. README / TODO / TESTS nástrojů přesunuty sem.

## D-50 (PicoFaceD5)

### bugs / neověřeno
- (2026-12-20) **Pi 3 neověřeno – hlavně zátěž.** Na PC 16 hlasů 10–16 %
  reálného času (1 hlas ~2,4 % = efekty). Odhad Pi 3 podle poměru PC : Pi 3
  (7–10×) je 100–140 % jádra pro 16 hlasů, podle RP2350 autora (12 hlasů na
  150 MHz) by Pi 3 mělo stačit s rezervou – rozhodne až log „Render load …“.
  Pokud nestačí: `[pico] d50_voices` 8–12, governor, případně `-O3` / `-ffast-math`
  pro `d50core.o`, nebo reverb a chorus na nižším kmitočtu.
- (2026-12-20) **Skutečná ROM D-50 a skutečné banky `.syx` neověřeny** (v
  archivu nejsou). Ověřeno jen falešnou ROM (inverzní kódování) a
  syntetickými bankami. Až budou: `tests\d50\run_d50_test.ps1 <složka>`.
- (2026-12-20) Windows build neproběhl (podsession buildy nespouští, udělá
  ho hlavní session po sloučení do main); exe neposlechnuto,
  poslech jen přes `out\d50\d50_norom.wav` z host testu.
- (2026-12-20) OLED: řádek 2 „banka struktura hlasy“ na 128×32 ověřit, jestli
  se vejde (banka zkrácena na 9 znaků).

### new features
- (2026-12-20) Odpovědi na RQ1 (čtení patche / bulk dump) – PicoFaceD5 je
  umí, ACRSynth nemá MIDI výstup. Až bude MIDI OUT, doplnit.
- (2026-12-20) Ukládání editací (DT1 do paměti patchů) zpět do `.syx` na SD.
- (2026-12-20) Joystick D-50 (balance + LFO) – teď jen CC 8 balance a CC 1.
- (2026-12-20) Formát banky D-550 / PG-1000 a jiné výpisy (např. `.d50`,
  `.bin` z editorů) – teď jen SysEx bulk dump DT1.
- (2026-12-20) Volitelná programová EPROM: názvy vzorků PCM pro displej
  při editaci (teď z tabulky JSON).

### recommended
- (2026-12-20) Výchozí `voices = 16` podle D-50; po měření na desce případně
  snížit výchozí hodnotu.
- ~~(2026-12-20) Číslo 51 předpokládá, že 47–50 obsadí LinnDrum, DMX, Speech a
  SNES. Při sloučení smazat zástupce `Reserved47`–`Reserved50` v
  `include/synth/synth.h`, `include/config.h` (`reserved47`–`reserved50`),
  `src/controllermap.cpp` a `tests/infoscreen/controllermap_test.cpp`.~~ **Hotovo
  2026-12-20** (sloučeno do `main`).

### optimalization
- (2026-12-20) PCM se drží jako 512 kB `int16` v RAM (dekódováno při startu);
  ROM soubory se po dekódování uvolní.
- (2026-12-20) Převzorkování 32 → 48 kHz Hermite stojí málo; pokud by bylo
  třeba, výstup na 32 kHz (I2S) by ho ušetřil.

## M1 (PicoFaceM1)

### bugs / neověřeno
- (2026-12-20) **S ROM neověřeno:** uživatel dodá ROM set do `archive\roms\m1\`
  (IC36–IC43, IC30, OS Rev 19, `M1preld.syx`), pak
  `powershell -ExecutionPolicy Bypass -File tests\m1\run_m1_test.ps1` převede
  ROM (`out\m1\rom\m1rom.bin`) a spustí část 3 testu: 200 presetů (ticho, NaN,
  špička), zátěž 16 hlasů s efekty, `out\m1\m1_demo.wav` k poslechu.
  Zkontrolovat i výpis konvertoru (odhadnuté hodnoty efektů).
- (2026-12-20) **Pi 3 neověřeno:** zvuk, OLED (název programu / kombinace,
  banka, hlasy), doba načtení `m1rom.bin` (4,3 MB) při startu, zátěž z logu
  („Render load …“, odhad 15–25 % jádra s efekty), přepnutí banky `.syx`.
- (2026-12-20) Windows exe neposlechnuto (GUI se v podsession nespouští);
  `m1rom.bin` patří do `out\win\m1\`.
- (2026-12-20) Úroveň výstupu (× 2 jako PicoFaceM1) ověřit s ROM proti
  ostatním enginům (`m1_demo.wav`, RMS).

### new features
- (2026-12-20) Převod ROM přímo na desce (C++ port `m1_rom.py` +
  `m1_fx_tables.py`), aby stačilo nahrát ROM soubory na SD bez PC – port
  efektových tabulek je ~300 řádků aritmetiky firmwaru; ověřit bajt po bajtu
  proti `m1rom.bin` z Python konvertoru.
- (2026-12-20) Multitimbrální režim: timbry kombinací na vlastních MIDI
  kanálech (bajt 10 timbru), volba `[pico] m1_channel_mode = omni | multi`.
- (2026-12-20) Bankové dumpy přes MIDI (4Ch 16 kB, 50h ~28 kB) – buffer SysExu
  mt32-pi má 6 400 B; buď větší buffer pro M1, nebo proudové zpracování.
- (2026-12-20) Knoby pro efekty (balance efektu 1 / 2): `refreshEffects` maže
  paměť zpoždění → nutná funkce jen pro balance bez rekonfigurace.
- (2026-12-20) Knoby i v kombinacích (kopie programů timbrů).
- (2026-12-20) Odpovědi SysEx (data load completed / error, dump request) –
  chybí MIDI výstup enginu v ACRSynth.

### recommended
- (2026-12-20) **Sjednotit s D-50 (PicoFaceD5)** po sloučení: oba enginy jsou
  z jedné kolekce, ale nesdílejí kód (M1 nepotřebuje `core/` kolekce).
  Společné by mohly být: převzorkování z nativního kmitočtu (M1 31 250 Hz, D-50
  32 000 Hz; tady kopie z CZ-101 – kandidát na sdílenou třídu `CResampler`),
  čtení `.syx` s více zprávami a 7bitové balení Korg/Roland se liší, a jeden
  README archivu `archive\src\picovintage\`.
- (2026-12-20) Číslo 56: ve větvi je `TSynth::M1` hned za Paulou (hodnota 47);
  po sloučení se 47–55 vloží před M1 do `TSynth`, `ENUM_SYSTEMDEFAULTSYNTH`,
  profilů `controllermap.cpp`, pole `Engines` v `controllermap_test.cpp` a
  seznamů v `mt32pi.cpp` / `win/hat.cpp`. **Hotovo 2026-12-20:** sloučeno do `main`, M1 = 56.

### optimalization
- (2026-12-20) Převzorkování 32 bodů stereo na 48 kHz (~3 M násobení/s):
  změřit jeho podíl na zátěži; 16–24 bodů by stačilo (signál M1 končí pod
  15,6 kHz).
- (2026-12-20) Paměť: `m1rom.bin` se při startu načte celý do RAM (4,3 MB)
  a pak zkopíruje do tabulek (dočasně 8,6 MB) – lze číst po částech.

## Solina (PicoFaceSM)

### bugs / neověřeno
- (2026-12-20) **Pi 3 neověřeno:** zvuk, OLED (preset, varianta, počet kláves),
  zátěž z logu („Render load …“) při 49 klávesách, všech 6 registrech a
  phaseru (odhad z PC 20–50 % jádra; host test: 4,7 % jádra PC při 49
  klávesách, 2,1 % při 10).
- (2026-12-20) Windows exe neposlechnuto (GUI se v podsession nespouští):
  ensemble, crescendo, varianty, knoby a táhla z MIDI klávesnice.
- (2026-12-20) Úroveň výstupu (+6 dB proti PicoFaceSM, akord −23 až −16 dBFS
  RMS, špička 0,16–0,6) porovnat poslechem s ostatními enginy.

### recommended
- (2026-12-20) Pitch bend range z `[pico]` (klíče `solina_…`) (PicoFaceSM má pevně ±2 půltóny,
  `Solina::setPitchBend`) – doplnit parametr do převzatého kódu.
- (2026-12-20) Zvážit knob / CC pro Tune (±1 půltón, parametr `SOLINA_TUNE`)
  a Ensemble Tone (rekonstrukční filtr) – teď jen přes variantu.

### optimalization
- (2026-12-20) Při zátěži na Pi nad ~50 %: zmenšit `SOLINA_MAX_ACTIVE_KEYS`
  nebo zrychlit `SolinaKeyboard::process` (pila s polyBLEP na klávesu je
  hlavní náklad), případně phaser jen při zapnutí (už se přeskakuje).

### deník
- 2026-12-20: engine hotový ve větvi `claude/engine-solina-824c88` (DSP
  PicoFaceSM, 4 varianty, 10 presetů, mapa knobů / táhel, host test a
  kontrola aarch64 OK). Build Windows / Pi dělá hlavní session po sloučení.

## Prophet VS (PicoFaceVS)

### bugs / neověřeno
- (2026-12-21) **Pi 3 neověřeno:** zvuk, zátěž (odhad 25–40 % jádra při
  8 hlasech), přepnutí banky `.syx` (integrace do Pico hotová 2026-12-22).
- (2026-12-22) **Windows build neověřen:** VS v menu Pico, OLED, banky `.syx`
  ze složky `prophetvs/`, knoby (joystick K1/K2).
- (2026-12-21) Neposlechnuto; poslechnout vlastní programy
  (`out\prophetvs\prophetvs_presets.wav` z host testu) a úroveň proti
  enginu Vector (24).
- (2026-12-21) Tovární banky VS (`.syx` uživatele) neověřeny – test používá
  jen syntetickou banku 100 programů. Po dodání banky do `archive\banks\prophetvs\`
  projít všechny programy (ticho, NaN, špička, Split / Double s linked programem).

### new features
- (2026-12-21) Arpeggiátor VS: engine ho má (`Engine::setArp`, latch,
  clocks/step, MIDI clock `arpTick`), ACRSynth ho nezapíná. Návrh: CC 80 =
  off / on / latch, MIDI clock (0xF8) do `arpTick` při externím hodinovém
  signálu, volba v `mt32-pi.cfg` (internal / midi) podle enginu Pico.
- (2026-12-21) Vlny z vlastní ROM VS OS r1.2 (přesné místo harmonické
  tabulky): přečíst soubor ROM ze složky nástroje na SD (např. `vs_os12.bin`, 64 KiB nebo dvě EPROM), vlny
  na 0xA0C0 + n·0xC0, mip úrovně spočítat jako `Engine::buildUserWaves`; engine
  má `kWaveDataVS` jako `constexpr` – patch na RAM pole.
- (2026-12-21) NRPN parametrů VS (CC 98/99 + 6/38, tabulka 14-1) – PicoFaceVS
  to má ve `vs_params.cpp` (s editorem); převzít jen příjem.
- (2026-12-21) MIDI režimy VS 3 (dva kanály pro Split / Double) a 4 (kanál na
  hlas): `Engine::layerOn`, `voiceOn` existují.
- (2026-12-21) Dump banky a vln přes MIDI (16 405 / 12 293 B) – buffer SysExu
  mt32-pi má 6 400 B; řešit společně s M1 (větší buffer nebo příjem po částech).
- (2026-12-21) Informační displej: joystick (poloha v kosočtverci a podíly A–D
  jako PicoFaceVS), `CProphetVSCore::GetJoystickX/Y` už existují.

### recommended
- (2026-12-21) Doladit vlastní programy po poslechu (úrovně jsou −4 až
  −14 dBFS špička; WIND a VS BRASS nejtišší).

### optimalization
- (2026-12-21) Po měření na Pi: pokud zátěž > 50 %, zvážit `kControlSamples`
  (32) nebo levnější výpočet koeficientu filtru (`tan`/`sin`/`cos` za řídicí
  takt a hlas).

## JV-880 (PicoFaceJV)

### bugs / neověřeno
- (2026-12-22) **Pi 3 neověřeno:** zvuk, zátěž (odhad ~4 % naprázdno + ~1 %
  na hlas, ~30 % jádra při 28 hlasech; zkusit B33 Arasian Morn s plnou
  polyfonií, log „Render load“), doba načtení 4,3 MB ROM ze SD a paměť po
  opakovaném přepínání nástrojů.
- (2026-12-22) **Windows build neověřen:** JV-880 v menu Pico, varianty
  Preset A / B / Internal, OLED, knoby K1–K8, chybějící ROM („JV-880 N/A“).
- (2026-12-22) Neposlechnuto: WAV z host testu (`out\jvpico\jvpico_*.wav`)
  a poslech proti enginu JV-880 (12) se stejným patchem (úroveň, dozvuk,
  ladění). Engine 12 ladí A4 na 443 Hz (TESTS_JV880) – porovnat.

### new features
- (2026-12-22) Performance JV-880 (8 partů, multitimbrál): engine má jeden
  patch; šlo by víc instancí `jv::Engine` (každá ~140 kB, sdílená ROM) a
  rozdělení hlasů podle performance z rom2 / NVRAM.
- (2026-12-22) SysEx JV-880 (DT1 patche / tónu, jako Roland) → editace kopie
  patche (`Engine::setPatch` nebo přímo bajty v kopii rom2 jako knoby).
- (2026-12-22) Vnitřní banka z `jv880_nvram.bin` enginu JV-880 (uživatelovy
  patche místo továrního obsahu rom2), pokud soubor ve složce je.
- (2026-12-22) Rozšiřující karty / PCM karta (`jv880_waverom_expansion.bin`,
  `…_pcmcard.bin`) – PicoFaceJV je nečte.
- (2026-12-22) Knoby s okamžitou změnou i u znějících not (dnes od další
  noty): engine čte cutoff / obálky při note-on do hlasu.

### recommended
- (2026-12-22) Po poslechu doladit `OutputGain` (0,5): medián akordu 0,35,
  plochy přes 2 (B33, I86) jdou do limiteru.

### optimalization
- (2026-12-22) Načítání: zašifrovaná wave ROM se čte celá (2 MB) a rozšifruje
  do 4 MB – šlo by po blocích 1 MB (stránka permutace) a ušetřit 2 MB špičky.

## Juno-60 (PicoFaceJ6)

### bugs / neověřeno
- (2026-12-23) **Windows a Pi build** (engine C++17 přes `-std=gnu++17` jen pro
  soubory Juna v `Kernel.mk` a `win/Makefile`), OLED a menu ve Windows.
- (2026-12-23) **Zátěž na Pi 3:** odhad ~20 % jádra při 6 hlasech (PC 0,016–0,023 s
  na 1 s zvuku), ověřit na desce.
- (2026-12-23) **Poslech:** porovnat s Junem v enginu **Bristol** (Juno-60)
  a **AMY** (Juno-6, kanál 1) – stejné patche (Strings, Brass, Bass, PWM
  Chorus), chorus I / II / I+II, rezonance a filtr; zapsat rozdíly.
- (2026-12-23) Piano 1 a Clavichord 1 mají v PicoFaceJ6 DCO LFO 0 proti tabulce
  manuálu (autor kolekce podle poslechu) – při poslechu posoudit.

### new features
- (2026-12-23) **Víc hlasů:** `JUNO_VOICES` je v enginu pevně 6 (pole semínek
  `kSeeds` v `juno.cpp`); 6 hlasů stojí na PC ~0,02 s/s, 12 hlasů by na Pi 3
  bylo ~40 % jádra. Volba `juno60_voices` = patch enginu (semínka, pole hlasů).
- (2026-12-23) **Arpeggiator** je v enginu (CC 107–110, HOLD CC 69), jen bez
  knobu v profilu – případně přidat do profilu nebo varianty.
- (2026-12-23) Uživatelské paměti (56 zapisovatelných v originálu): ukládání
  patche z knobů na SD kartu (SysEx / soubor), jako banka = varianta.
- (2026-12-23) Pitch bend a DCO / VCF LFO na páce (Juno-60 má páku s LFO):
  CC 1 jako hloubka LFO.

### recommended
- (2026-12-23) Velocity Juno ignoruje (originál nemá); případně volba citlivosti
  VCA / VCF na velocity, jako mají novější klony.


## reface DX (PicoFaceDX)

### bugs / neověřeno
- (2026-12-23) **Licence:** PicoFaceDX je port
  [copych/RDX-Reface-DX-emu](https://github.com/copych/RDX-Reface-DX-emu)
  (commit `c37c7f7`), který **nemá žádnou licenci**; GPL-3 v PicoFaceDX není
  autorem originálu podložená a 32 továrních hlasů jsou data Yamaha. Převzato na
  výslovné rozhodnutí uživatele (2026-12-23). Doporučeno: požádat autora copych
  o licenci (issue na GitHubu); kdyby nesouhlasil, nástroj odebrat nebo nahradit
  vlastním jádrem podle Yamaha reface DX Data List.
- (2026-12-23) **Pi 3 neověřeno:** zvuk, zátěž (odhad ~35–40 % jádra při
  8 hlasech, log „Render load“; zkusit 4-4 StarPad / 4-1 SolPhase s 8 notami),
  překlad kernelu s `-fbuiltin` (zkontrolováno jen `tests/refacedx/check_aarch64.sh`).
- (2026-12-23) **Windows build neověřen:** reface DX v menu Pico, varianty
  „reface DX Factory“ / soubory `.syx`, OLED, knoby K1–K8 a táhla F1–F9.
- (2026-12-23) Neposlechnuto: `out\refacedx\refacedx_presets.wav` (32 továrních
  hlasů), `refacedx_feedback.wav` (sinus, pila, obdélník), `refacedx_algorithms.wav`.
  Srovnat s nahrávkami reface DX (úroveň, efekty, zpětná vazba).
- (2026-12-23) Banky `.syx` ověřené jen na vlastních datech z `patchToSyx`;
  ověřit na souborech ze Soundmonda a bulk dumpu skutečného reface DX
  (pořadí bloků, číslo zařízení, víc hlasů v souboru).

### new features
- (2026-12-23) SysEx reface DX po MIDI: bulk dump hlasu (hlavička / common /
  operátory / patička → aktuální hlas, jako `midi_reface.cpp` přes stage),
  parametry common / operátorů (`F0 43 1n 7F 1C 05 …`), identity reply – pro
  editory a Soundmondo.
- (2026-12-23) Master tune a transpose ze SYSTEM bloku (engine má `setMasterTune`).
- (2026-12-23) Ladění knobem (CC 16–19) i u znějících not – engine počítá
  frekvenci operátoru jen při note-on.

### recommended
- (2026-12-23) Po poslechu doladit `OutputGain` (0,7): akord 4 not 0,20–1,39.
- (2026-12-23) Brána „MIDI control“ reface DX se nepoužívá (CC 80 / 85–119
  platí vždy); kdyby klávesnice posílala CC 85–119 k jiným účelům, přidat
  přepínač do `[pico]`.

### optimalization
- (2026-12-23) Převzorkování 44,1 → 48 kHz (Kaiser 32 tapů, ~3–4 ms / s na PC)
  běží i bez hlasů; šlo by ho přeskočit při tichu (pozor na doznění efektů).

## reface CP (PicoFaceCP)

### bugs / neověřeno
- (2026-12-23) **Windows a Pi build** (engine C++17, `mdaEPianoData.h` z mda-lv2 přes
  `-idirafter`, efekty v `namespace picofacecp`), OLED a menu ve Windows; kernel
  naroste o ~0,85 MB (druhá kopie dat Rd I vedle enginu ePiano).
- (2026-12-23) **Sady na kartě:** `tools/install_banks.py` (hlavní session) zapíše
  `out\sdcard\refacecp\` a `out\win\refacecp\`; ověřit načtení na Pi (3 MB ze SD,
  doba přepnutí na reface CP) a log „5/5 sample sets“. `win/build_win.sh` kopíruje jen
  vyjmenované složky `sdcard/` – `refacecp/README.txt` (stejně jako `tape/`) do
  `out\win\` nedá; doplnit seznam.
- (2026-12-23) **Zátěž na Pi 3:** odhad ~35 % jádra při 64 hlasech s chorusem, delayem
  a dozvukem (PC 0,033 s na 1 s zvuku), běžně ~10 %; ověřit na desce, případně snížit
  `refacecp_voices`.
- (2026-12-23) **Poslech:** porovnat s enginem **ePiano** (mda-EPiano; Rd I jsou stejné
  vzorky, ePiano má vlastní tremolo / autopan a overdrive mda, reface CP řetězec
  efektů PicoFaceCP) – Rd I čistě, s tremolem a s drive; zapsat rozdíly.
- (2026-12-23) **Clavinet:** vzorky A3, A4, D5 aj. mají silnou složku o oktávu níž
  (špičky na 1,5 × f0, `tests/pico/check_refacecp_data.py`); je v datech PicoFaceCP.
  Poslechem posoudit, jestli je to chyba nahrávky (pak sadu Clv opravit nebo vynechat
  dotčené keygroupy).
- (2026-12-23) **Licence sad Rd II–CP:** původ nahrávek nezná ani autor kolekce;
  zůstávají jen na vlastní kartě (ne do gitu ani do releasu). Pokud by se sady
  měly šířit, nahradit je nahrávkami s jasnou licencí (formát v
  `tools/cp_sampleprep/README.md` kolekce, převod `make_refacecp_sets.py`).

### new features
- (2026-12-23) **Toy piano** (typ reface CP, v PicoFaceCP nahrazený akustickým pianem):
  sada z volně šiřitelných nahrávek jako sedmý typ.
- (2026-12-23) SysEx reface CP (blok TG 30 00 00, bulk dump) – PicoFaceCP ho umí
  (`midi_reface.cpp`), obal ho nepřevzal.
- (2026-12-23) Uložení vlastního zvuku (typ + efekty + parametry mda) jako preset na
  SD kartu.

### recommended
- (2026-12-23) Data Rd I jsou v kernelu dvakrát (`static short epianoData[]` v
  `epianocore.cpp` a v `mdaEPiano.cpp`); sdílet jednu kopii (crossfade dělají oba
  stejně) ušetří ~0,85 MB obrazu.
- (2026-12-23) Hlasitost presetů: Wr Drive a Wurli Trem / Piano Hall jsou nejhlasitější
  (špička akordu 0,74–0,93), Clv Phaser nejtišší (0,17); případně vyrovnat
  hlasitostí v presetu (`setVolume` řetězce).

### optimalization
- (2026-12-23) Engine převádí výstup na int16 před řetězcem efektů (jako PicoFaceCP);
  float cesta by ušetřila převod a 16bitové zaokrouhlení (patch `mdaEPiano::process`).

## OB-X (PicoFaceOB, OB-Xf)

### bugs / neověřeno
- (2026-12-23) **Windows a Pi build** (engine C++17 v `namespace picofaceob`), OLED
  a menu ve Windows (varianty = 18 kategorií).
- (2026-12-23) **Zátěž na Pi 3:** odhad ~50 % jádra při 8 hlasech (PC 0,048 s na
  1 s zvuku); při přetížení `PICOFACEOB_MAX_VOICES` 6 (0,035) v `Kernel.mk`.
- (2026-12-23) **Poslech:** porovnat s enginem **OB-Xd** (22) – stejné typy zvuků
  (brass, pad, bass, lead), filtr a rezonance, slop; zapsat rozdíly.
- (2026-12-23) **Licence patchů:** `ob_presets.h` je převod továrních `.fxp` OB-Xf
  („largely CC0“, licence u každého patche v `.fxp`); ověřit ve stažení OB-Xf
  (stažení zatím neschváleno), případně vyřadit patche s nevhodnou licencí.
- (2026-12-23) Patche jsou různě hlasité (akord: 0,008 JX E. Piano 1 … 1,0 v limiteru);
  případně normalizace hlasitostí v tabulce.

### new features
- (2026-12-23) Stereo: panorama hlasů jako OB-X (engine dnes sčítá do mona).
- (2026-12-23) Druhé LFO a modulační matice OB-Xf (PicoFaceOB je vynechal kvůli CPU
  RP2350; Pi 3 by je zvládl) – 137 patchů OB-Xf, které autor vyřadil.
- (2026-12-23) Uložení vlastního zvuku (49 parametrů) jako patch na SD kartu.

## reface YC (PicoFaceYC)

### bugs / neověřeno
- (2026-12-23) **Windows a Pi build** (header-only engine C++17 přes `-isystem`),
  OLED a menu ve Windows.
- (2026-12-23) **Zátěž na Pi 3:** odhad ~30 % jádra při 16 hlasech (PC 0,030 s na
  1 s zvuku včetně převzorkování); změřit, případně víc hlasů (`PICOFACEYC_MAX_VOICES`).
- (2026-12-23) **Poslech:** porovnat s enginy **Hammond** (setBfree; vlna H, perkuse,
  Leslie) a **Combo** (vlny V a F); kliky při změně stop za hry (engine stopy
  nevyhlazuje), rotary STOP.
- (2026-12-23) Velocity mění hlasitost (PicoFaceYC); reface YC je bez dynamiky –
  případně přepínač v `mt32-pi.cfg`.

### new features
- (2026-12-23) SysEx reface YC (Data List, blok TG) a octave (CC chybí, parametr
  v enginu je).
- (2026-12-23) Engine na výstupním kmitočtu místo převzorkování (konstanty
  `YC_SAMPLE_RATE` jsou `constexpr`, patch převzatého kódu).
- (2026-12-23) Vlastní registrace (uložit na SD), víc hlasů na Pi 3, pokud zátěž dovolí.

## Mellotron (PicoFaceMT)

### bugs / neověřeno
- (2026-12-23) **Windows a Pi build** (engine C++17), OLED a menu ve Windows.
- (2026-12-23) **Pi 3:** doba načtení 7,8 MB pásek ze SD při výběru nástroje (čte se
  jen začátek každého WAV do konce smyčky), RAM, zátěž (PC 16 hlasů 0,0033 s na 1 s
  zvuku → odhad ~3–4 % jádra).
- (2026-12-23) **Poslech:** porovnat s enginem **Tape** se stejnými pásky (smyčky proti
  rozvinutým 12 s, volič stop, cvaknutí, tah pásku), výchozí hodnoty wow / flutter.

### new features
- (2026-12-23) Načíst i jiné sady z `tape/` než 10 pásků M400S (dnes se hledají
  jen názvy PicoFaceMT; obecná sada by potřebovala smyčky v `smpl` a zóny podle kořenů).
- (2026-12-23) Stereo (PicoFaceMT je mono), uložení rámečku stop A / B / C přes restart.

## RD (PicoFaceRD)

### bugs / neověřeno
- (2026-12-23) **Se skutečnými ROM MKS-20 / MK-80** (uživatel je zatím nemá, ani pro engine 54):
  zvuk všech 16 patchů, ladění A4, velocity, sustain, přechody zón. Převod je ověřený jen na
  syntetické sadě (bajtová shoda se skripty `tools/rd_extract`, ne zvuk).
- (2026-12-23) **Úrovně:** `OutputGain` 1,0 a trim 0,5 mostu PicoFaceRD neověřené – změřit
  akordy 16 patchů s ROM a nastavit jako u ostatních nástrojů (medián špiček ~0,4).
- (2026-12-23) **Windows a Pi build** (engine C++17), OLED a menu ve Windows.
- (2026-12-23) **Pi 3:** doba převodu při výběru nástroje (descramble 2× 128 kB, dekódování
  vln přes SoundChip ~1,1 MB dočasně, balíček patche 30–55 kB při změně presetu – ten běží
  pod zámkem zvuku, může cvaknout), RAM 2,3 MB, zátěž (PC 0,025 s na 1 s zvuku → ~25 % jádra).
- (2026-12-23) **Poslech:** porovnat s enginem **MKS-20 (54)** se stejnými ROM (firmware proti
  přehrávači popisů not: přidělování hlasů, obálky, velocity, chorus SpaceD proti BBD).

### new features
- (2026-12-23) SysEx MK-80 (editace patchů) PicoFaceRD nemá – balíčky jsou pevné.
- (2026-12-23) Uložení nastavení efektů (chorus, tremolo, phaser) do `[pico]` – dnes výchozí
  hodnoty `RD_VintageFX` po každém startu.

### optimalization
- (2026-12-23) Balíček patche stavět mimo zámek zvuku (jako načítání bank M1), případně všech
  16 předem (~0,6 MB).

## Minimoog (PicoFaceMD)

### bugs / neověřeno
- (2026-12-23) **Windows a Pi build** (engine C++17), OLED a menu ve Windows.
- (2026-12-23) **Pi 3:** zátěž (PC 0,011–0,015 s na 1 s zvuku, s efekty 0,016 → odhad ~10–15 % jádra;
  engine počítá i v klidu – jeden hlas s 2× převzorkováním a šumem výstupního stupně).
- (2026-12-23) **Poslech:** porovnat s Minimoogem v **Bristolu (18)** (priorita nejnižší / vyšší
  noty, single trigger / retrigger, přebuzení mixéru, ladder), úrovně presetů (Sixth Source 0,14).

### new features
- (2026-12-23) Velocity (originál nemá; Bristol ano) – volitelně na konturu hlasitosti.
- (2026-12-23) Uložení upraveného panelu (PicoFaceMD ukládá „settings record“ do flash).

### optimalization
- (2026-12-23) Engine na kmitočtu výstupu bez převzorkování by šel jen s většími linkami efektů
  (`kLen` podle `SAMPLING_RATE`, patch převzatého kódu) – dnes Hermite 44,1 → 48 kHz.
