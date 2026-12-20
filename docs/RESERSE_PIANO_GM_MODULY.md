# Rešerše: samplované piano, retro GM a MIDI moduly, Proteus pro ACRSynth

Stav k 2026-12-08. ACRSynth běží na Raspberry Pi 3 **bez operačního systému**
(Circle): 4× Cortex-A53 1,2 GHz, 1 GB RAM, soubory na kartě FAT. Kód musí být
čisté C/C++ a licence slučitelná s GPL-3. Data (SoundFonty, ROM) si uživatel může
nahrát sám, pak licence dat neomezuje šíření kernelu.

Už máme: SoundFont (FluidSynth), MT-32 (Munt, ROM uživatele), JV-880
(mini-jv880 na bázi Nuked-SC55, ROM uživatele, jen lokální build), OPL3,
ePiano (Rhodes podle mda ePiano).

---

## Část A · Samplované akustické piano

### A1 · Enginy (kód)

| Engine | Licence | Kód / data | Závislosti | Vhodnost |
|---|---|---|---|---|
| **mda Piano** (Paul Kellett, sourozenec mda ePiano) | MIT nebo GPL-2+ (port mda-lv2: GPL-3+) | `mdaPiano.cpp` ~16 kB, vzorky `mdaPianoData.h` ≈ **1,17 MB** (586 349 × int16), 15 skupin kláves, mono, smyčky | žádné | **výborná** – skoro stejná struktura jako náš ePiano, ~1 den práce. Jen 1 vrstva síly úhozu (dynamika přes obálku a filtr), zvuk „ROM piano z 90. let“: tenčí, ale lehký. Zdroj už máme (mda-lv2 `fb85abe`). |
| FigBug/Piano (fork qiano), fyzikální model vlnovodu | GPL-3 (qiano GPL-2) | malý kód, bez vzorků | obal JUCE (DSP oddělitelné) | experimentální, riziko CPU na A53 a ladění |
| STK Piano / Faust `piano.dsp` (commuted waveguide) | STK (MIT-like) | malé tabulky | žádné | levné, ale zní synteticky |
| OpenPiano (JUCE) | otevřený | malý | JUCE | nepoužitelné (autor: rozladěné, 1 struna, bez desky) |
| sfizz + Salamander SFZ | BSD-2 / CC-BY-3.0 | 394 MB – 1,18 GB, streamování z disku | C++17, vlákna, abseil | **příliš těžké** pro Circle a FAT |

Otevřená obdoba Pianoteq (kvalitní model a zároveň lehký pro Pi 3) neexistuje.

### A2 · SoundFonty pro náš engine SoundFont (FluidSynth)

| SF2 | Licence | Velikost | Vrstvy | Šířit? |
|---|---|---|---|---|
| **Upright Piano KW** (Kawai upright, FreePats 2022-02-21) | **CC0** | 27 MiB 7z → **56 MiB** | 2, stereo | **ano, bez podmínek** |
| Upright Piano KW small / small bright | CC0 | 10 MiB | malá verze | ano |
| **YDP Grand Piano** (Yamaha Disklavier, FreePats) | CC-BY-3.0 | 36 MiB | několik | ano, s uvedením autora |
| **SalC5Light** (odvozený ze Salamander) | CC-BY-3.0 | ~25 MB | zredukované | ano, s uvedením autora (přímý odkaz neověřen) |
| Salamander Grand Piano SF2 V3+ (Yamaha C5) | CC-BY-3.0 | 296 MiB archiv, rozbaleno odhadem 400 MB+ | 16 | ano, ale **na 1 GB RAM příliš velký** |
| Splendid Grand Piano (Akai Steinway) | „public domain“ bez licenčního textu | 77–256 MB, jen SFZ | 4 | **nejasné** |
| Headroom Piano (Yamaha C3) | CC-BY-4.0 | 156 MB, jen SFZ | – | ano, nutný převod do SF2 |
| FluidR3_GM (piano v GM sadě) | MIT | 141 MB | – | ano |
| Keppy's Steinway, Arachno, SGM-V2.01, jRhodes (NC) | nejasná / nekomerční | – | – | **nepoužívat** |

Odkazy: https://freepats.zenvoid.org/Piano/acoustic-grand-piano.html,
https://freepats.zenvoid.org/Piano/UprightPianoKW/UprightPianoKW-SF2-20220221.7z,
https://freepats.zenvoid.org/Piano/YDP-GrandPiano/YDP-GrandPiano-SF2-20160804.tar.bz2,
https://musescore.org/en/handbook/soundfonts, https://sfzinstruments.github.io/pianos

### A3 · Doporučení

1. ✅ **Hotovo 2026-12-08** – engine 16 · Piano (SysEx `F0 7D 03 10 F7`,
   `[piano]`), viz `README_ACRSynth.md` a `TESTS_PIANO.md`.
   **Engine „Piano“ podle mda Piano.** Kopie postupu ePiano, vzorky v kernelu
   (+1,2 MB), žádné soubory na kartě, minimální zátěž. Polyfonie 32.
2. **Piano SoundFont do `tools/install_banks.py`:**
   - jako výchozí **Upright Piano KW** (CC0, 56 MiB, smí být i na SD obrazu);
   - volitelně YDP Grand a SalC5Light (CC-BY, do `CREDITS`);
   - stažené originály uložit do `archive/banks/` s README.
3. **Nastavení FluidSynth pro piano:**
   - polyfonie 64–96 (pedál a stereo vzorky rychle spotřebují hlasy);
   - interpolace 4. řádu;
   - reverb ano, chorus ne;
   - vzorky načíst celé do RAM (žádné dynamic sample loading);
   - nastavitelná křivka velocity.
   - Rezonance strun při sešlápnutém pedálu FluidSynth nemá. Jednoduchá náhrada je víc reverbu při pedálu.

---

## Část B · Retro GM moduly

### B0 · Důležité: Nuked-SC55 je od 2026-09-03 pod GPL-2.0-or-later

Ověřeno přímo na GitHubu:
- commit `f6e5022` „the time has come“ (2026-09-03) změnil `LICENSE` na GNU GPL v2;
- README: „Nuked SC-55 can be distributed and used under the GPL v2.0 or later license“.

GPL-2+ je slučitelná s GPL-3, takže **kernel s jádrem Nuked-SC55 z nové verze se smí šířit**. ROM dodává dál uživatel.

**Pozor:** náš JV-880 používá **mini-jv880** (`126bf6e`, 2024-09-13), tedy odnož staršího kódu se starou nekomerční licencí. Pro ni dosavadní pravidlo „kernel s JV-880 nešířit“ platí dál. Změní se jen tehdy, když jádro přeneseme na nový upstream Nuked-SC55 a ověříme hlavičky souborů.

### B1 · Přehled modulů

| Modul | Emulace (projekt, licence, stav) | SoundFont | Pi 3 bare-metal | Verdikt |
|---|---|---|---|---|
| **Roland SC-55 / SC-55mk2** | **Nuked-SC55** (LLE H8/532 + PCM, GPL-2+, zralý; mk1, mk2, SC-155, CM-300/SCC-1) | Trevor0402 SC-55 (licence nejasná), NitroShoe (uvést autora) | stejné jádro jako náš JV-880. Ten běží s vyšší vzorkovací frekvencí než mk2 (33,1 kHz), takže by SC-55 měl stačit (odhad, změřit) | **proveditelné hned** |
| Roland SC-88 / 88Pro | MAME `roland_sc88.cpp` (BSD-3; 88/88Pro bez příznaku „not working“, wave ROM 88Pro je BAD_DUMP); Nuked plánuje SC-88 | – | vytažení z MAME (H8/510, XP, LSP), zátěž nejistá | s úsilím / později |
| **Ensoniq SoundScape** (S-2000, OTTO ES5506) | **86Box** `snd_sscape.c` + `snd_es5506.c` + Musashi 68000 (GPL-2+) | žádný | čisté C; 68000 ~15 MHz + 32 hlasů OTTO, odhad 1 jádro A53. Potřeba ROM 2 MB (`ensoniq.2m`) + firmware `.COD` z ovladače (dodá uživatel) | **s úsilím** – nejlepší kandidát mimo Roland |
| Korg 01R/W | žádná (MAME má jen kostru M1 bez zvuku) | žádný věrohodný | – | **neproveditelné** |
| Kawai G-Mega | žádná | žádný | – | **neproveditelné** |
| **Yamaha TG100** | MAME `tg100.cpp` (BSD-3, IMPERFECT_SOUND; H8 + YMW258-F/MultiPCM + YM3413) | žádný | nízká zátěž, ale nutné vytáhnout z MAME | ✅ **Hotovo 2026-12-11** – engine 36 · TG100 |
| **Yamaha XG – MU50 / DB50XG** | MAME `ymmu50.cpp` (BSD-3, funguje; SWP00; ROM stejné jako DB50XG) | DB50XG SF2 (jen GM), OmegaGMGS2 | vytáhnout H8/300H + SWP00; zátěž odhadem 1 jádro | **s úsilím** |
| Yamaha MU80 / MU100 / SW1000XG / S-YXG50 | MAME not working / nic / proprietární | – | – | neproveditelné nyní |
| **E-mu Proteus 1/2/3** | MAME `emu68k.cpp` + `proteus_snd.cpp` (BSD-3, velmi nové, NOT_WORKING, zvuk jen XR) | **Proteus 1 Presets/Instruments SF2** (~4,3 MB, E-mu Sound Central, uvést autora), Proteus 2/3 | emulace nezralá | **SF2 hned**, emulace ne |
| Creative AWE32 (EMU8000) | 86Box `snd_emu8k.c` (GPL-2+) | 1/2/8MBGM.sf2 (proprietární, nešířit) | jako modul bez ovladače nemá smysl | přes SoundFont hned |
| **Ensoniq AudioPCI / Creative SB128 / SB PCI64** (ES1370 / ES1371) | 86Box emuluje jen PCM kodek karty. MIDI hrál **softwarový wavetable syntezátor v ovladači** (na CPU počítače), karta žádný syntezátor nemá. Banky ve formátu **ECW**: `EAPCI2M` / `4M` / `8M` (2/4/8 MB, z ovladače). Převod `ecw2sfz` (ECW → SFZ), dál do SF2 | SF2 převedené z ECW (z ovladače, proprietární, nešířit) | jako SoundFont nízká zátěž | **přes SoundFont** – převést ECW banku (2026-12-09); **realizováno přímo: engine 25 AudioPCI** hraje banky ECW bez převodu (2026-12-09, `README_ACRSynth.md` kap. 25) |
| **Creative Sound Blaster Live!** (EMU10K1) | Emulace karty nenalezena (86Box, MAME, PCem). Syntezátor je hardwarový **přehrávač SoundFontů** (64 hlasů) + DSP FX8010 (reverb, chorus) | `8MBGMSFX.SF2` / `2GMGSMT.SF2` / `4GMGSMT.SF2` z ovladače (proprietární, nešířit) | jako SoundFont nízká zátěž, efekty z FluidSynth | **přes SoundFont** – zvuk ≈ banka Creative ve FluidSynth (2026-12-09) |

Všechny cesty přes MAME znamenají vyjmout jádro CPU, zvukový čip a lepidlo z
frameworku MAME (zařízení, plánovač, adresové mapy). Je to větší práce, ne jen
přeložení.

### B1a · Wavetable ISA karty a daughterboardy (doplněno 2026-12-09)

| Karta / čip | Syntezátor | Emulace | Banka / ROM | Verdikt |
|---|---|---|---|---|
| **Sierra Aria** (Diamond SonicSound, Prometheus Aria16) | DSP Aria 9246/9248 s ROM nástrojů, syntéza ve firmwaru DSP | žádná (86Box ani MAME ji nemají) | ROM karty, žádný SF2 | **neproveditelné** |
| **Turtle Beach MultiSound Classic** | modul **E-mu Proteus 1/XR** s vlastní GM sadou (SysEx) | MAME `proteus_snd` (NOT_WORKING, viz Proteus v B1) | Proteus 1 SF2 (viz část D) | **přes SoundFont** – Proteus 1 SF2 + GM mapování |
| **Turtle Beach Pinnacle / Fiji** | **Kurzweil MA-1** (2 MB ROM, 32 hlasů, reverb, chorus) | žádná (Kurzweil v MAME nefunguje) | jen ROM karty | **neproveditelné** |
| **Turtle Beach Maui / Tropez / Rio** | **ICS WaveFront** ICS2115 + 68EC000 s OS `OSWF.MOT` (Rio: 4 MB ROM, jiný firmware) | MAME má jen čip `ics2115` (BSD-3), kartu nikdo | ROM Rio / banky `.WFB` | **neproveditelné nyní** – chybí emulace 68000 části karty a firmware |
| **Yamaha OPL4** (YMF278B + YRW801) | viz C1: 86Box `midi_opl4.c` + ymfm | GPL-2+ / BSD-3 | YRW801 2 MB | **dobrý** – viz C2 bod 2 |
| **ESS ES689 / ES690 + ES981P / ES982** | samostatný GM syntezátor (ES689 bez efektů, ES690 s reverb/chorus) | žádná; komunita dumpuje ROM ES981 (1 MB) a ES982 (2 MB) | dump ROM | **neproveditelné** (jen ROM, chybí jádro) |
| **QSound QS1000 / QS700** (QWave, McQub, Audician) | QS1000 = 8051 + wavetable, ROM QS1001A (512 kB), QS1002 (1 MB), QS1003 (2 MB) | MAME `qs1000.cpp` (BSD-3, funguje „okay“, z arkád Eolith) | dump QS1001/QS1003 | **možná** – čip je v MAME, chybí GM firmware a ROM daughterboardu |
| **Crystal CS4237B** (-XQ3) | sám má jen FM (OPL3 kompatibilní) + rozhraní pro wavetable čip **CS9236** (Dream) | FM = OPL3 (máme engine OPL3), CS9236 žádná | ROM CS9236 | **FM už máme**, wavetable neproveditelné |
| **Dream SAM** (SAM9233/9236 v Crystal CS9233/CS9236, SAM9407 v Terratec EWS64 / Guillemot Maxi Sound 64, SAM2195 v DreamBlaster S1/S2) | DSP Dream s firmwarem a GM ROM; SAM9407 umí banky `.94B` v RAM | žádná otevřená emulace (ani MAME, ani 86Box) | ROM / banky `.94B` (bez převodníku do SF2) | **neproveditelné** – DreamBlaster S2/X2 existují jako nový hardware na MIDI výstup |
| **Creative AWE32 / AWE64** (EMU8000) | EMU8000: 32 hlasů, 1 MB ROM GM (AWE64 = EMU8000 v jednom čipu, Gold 4 MB RAM) | 86Box `snd_emu8k.c` (GPL-2+), ROM `awe32.raw` | 1/2/4/8MBGM.sf2 z ovladače | **přes SoundFont** – EMU8000 přehrává SF2, jádro z 86Box jen pro věrnost (filtr, efekty) |

Shrnutí: z karet má reálnou cestu jen **OPL4** (emulace) a **AWE32/64,
MultiSound Classic** (SoundFont). QS1000 je v MAME, ale bez firmwaru GM
daughterboardu by šlo jen o čip. Aria, Pinnacle, WaveFront, ESS a Dream SAM nemají
emulaci.

### B2 · Doporučené pořadí

1. **Hned:** engine **SC-55** (mk2 / mk1) na upstream **Nuked-SC55 (GPL-2+)**.
   - Sdílí H8/PCM jádro s JV-880.
   - Zároveň zkusit převést JV-880 na stejné upstream jádro. Pak by šlo šířit i JV-880 (ověřit hlavičky).
   - ✅ **Hotovo 2026-12-08:** engine **18 · SC-55** (SysEx `F0 7D 03 12 F7`) nad
     Nuked-SC55 `0410d61`, hlavičky všech použitých souborů ověřeny (GPL-2.0-or-later).
     Varianty = modely s kompletními ROM: SC-55mk2, SC-55st, SC-55, CM-300/SCC-1,
     SC-155(mk2), SCB-55, RLP-3237 a **JV-880** (tady šiřitelný; engine JV-880 nad
     mini-jv880 zůstává beze změny). Zátěž na PC: mk2 ~550 ms CPU na 1 s zvuku,
     SC-55 / CM-300 ~330–360 ms – SC-55 tedy **není** lehčí než JV-880, na Pi 3
     zatím neověřeno (`README_ACRSynth.md`, kapitola 18, `TESTS_SC55.md`).
2. **Hned:** **profily SoundFontů** v enginu SoundFont pro SC-55, Proteus 1, DB50XG/XG, AWE,
   **SB Live!** (`8MBGMSFX.SF2`) a **AudioPCI / SB128** (ECW převedená na SF2;
   od 2026-12-09 hraje banky ECW přímo engine 25 AudioPCI).
   - SF2 dodá uživatel. Volné SF2 přidat do `install_banks.py`.
3. **Další:** **Ensoniq SoundScape** z 86Box (GPL-2+).
   - ✅ **Hotovo 2026-12-09 (bez vzorkové ROM):** engine **19 · SoundScape** (SysEx
     `F0 7D 03 13 F7`) nad 86Box `397e850f` (Musashi + ES5506 beze změny, deska
     upravená z `snd_sscape.c`), nahrání firmwaru jako ovladač ALSA. Originální
     firmware uživatele (SCOPE.COD → SNDSCAPE.CO4) nabootuje a hraje noty, zátěž na
     PC ~45–55 ms CPU na 1 s – výrazně lehčí než SC-55. Zvuk se vzorkovou ROM
     `ensoniq.2m` a Pi 3 neověřeny (`README_ACRSynth.md`, kapitola 19,
     `TESTS_SOUNDSCAPE.md`).
4. **Další:** **Yamaha MU50 / DB50XG** z MAME (BSD-3).
   ✅ **Hotovo 2026-12-11:** engine **35 · XG** (SysEx `F0 7D 03 23 F7`) – DB50XG,
   MU10 a MU50 z MAME (BSD-3): sdílené jádro H8 (H8/300H), periferie H83002 / H83003,
   SWP00 s opravou souběhu obálky; model = varianta podle ROM na SD. Host test všech
   tří modelů OK, zátěž na PC ~90 ms bez not / ~135–160 ms se 16 notami (odhad
   „1 jádro“ se nepotvrdil). Pi 3 neověřen (`README_ACRSynth.md`, kapitola 35,
   `README_XG.md`, `TESTS_XG.md`).
5. **Později:**
   - TG100 z MAME.
     ✅ **Hotovo 2026-12-11:** engine **36 · TG100** (SysEx `F0 7D 03 24 F7`) – port
     z MAME (BSD-3, IMPERFECT_SOUND): vlastní jádro H8/500 (H8/520 se s H8/300H
     nesdílí, jde o jinou rodinu CPU), GEW8 / MultiPCM a efektový DSP YM3413.
     Ověřeno host testem (ladění, bicí, pan, 16 hlasů, CC), zátěž na PC
     ~110 / ~120 ms bez not / se 16 notami. Pi 3 neověřen (`README_ACRSynth.md`,
     kapitola 36, `README_TG100.md`, `TESTS_TG100.md`).
   - SC-88Pro (MAME nebo Nuked, až přidá SC-88).
6. **Vynechat:**
   - Korg 01R/W, Kawai G-Mega;
   - MU80 a vyšší;
   - emulaci Proteus.

Odhady zátěže na Pi 3 jsou odhady, kromě citovaných zkušeností z fór. Každé jádro je
nutné změřit na jednom A53 (host test jako u ostatních enginů).

---

## Část C · Další MIDI moduly v MAME, 86Box, DOSBox a jinde

Stav MAME (master, kontrola 2026-12-08). Zkratky: OK = bez varovných příznaků,
IS = nedokonalý zvuk, NW = nefunguje, NS = bez zvuku. Ovladače MAME jsou téměř
všechny **BSD-3** (slučitelné s GPL-3). Výjimky s GPL-2+ jsou `alesis/qs.cpp`,
`yamaha/ymqy70.cpp` a `matsushita/kn*`. Zvuková jádra čipů v `src/devices/sound`
(swp00/20/30, gt913, upd933, es5506, multipcm, roland_lp, ics2115) jsou BSD-3.

Upřesnění k části B: MAME má nově **SC-88 a SC-88Pro** bez příznaku „not working“,
**MU10 a MU50** fungují. MU80, MU100 a SC-8850 nefungují.

### C1 · Kandidáti

| Modul / zařízení | Kde | Licence / stav | ROM | Zátěž Pi 3 (odhad) | Verdikt |
|---|---|---|---|---|---|
| **IBM Music Feature Card** (FM modul pro hry Sierra; jádro = Yamaha FB-01) | DOSBox Staging `imfc.cpp` (firmware Z80 přepsaný do C++), i 86Box | GPL-2+ | **žádná** (tabulky v kódu) | velmi nízká | **dobrý** – snadné, bez ROM |
| **Yamaha FB-01** | MAME `yamaha/fb01.cpp` (Z80 + YM2164 přes ymfm) | BSD-3, OK | 32 kB firmware | < 10 % jádra | **dobrý** |
| **Yamaha OPL4 GM** (YMF278B + GM ROM YRW801, např. karty SW20, SoundMan Wave) | 86Box `midi_opl4.c` (GM přehrávač podle ROBOPLAY), čip ymfm | GPL-2+ / BSD-3 (licence ROBOPLAY neověřena) | YRW801 2 MB | nízká | **dobrý** – další GM modul |
| **Yamaha DB50XG / DB60XG / MU10** (XG bez displeje) | MAME `bus/waveblaster/db50xg.cpp`, `ymmu10.cpp` (H8 + SWP00) | BSD-3, OK | 512 kB + 4 MB | ~1 jádro | **dobrý** – nejčistší XG, stejná práce jako MU50 |
| **Casio CZ-101 / CZ-230S** (phase distortion) | MAME `casio/cz101.cpp` (uPD7810 + uPD933) | BSD-3, OK | 4 kB + obsah RAM | < 15 % | **dobrý** – zajímavý engine |
| **Yamaha TX81Z** (8 částí, FM OPZ) | MAME `ymtx81z.cpp` (HD6303 + YM2414 přes ymfm); DX100 podobně | BSD-3, IS | 64 kB | nízká | dobrý / možná |
| **Casio GZ-70SP** (levný GM modul), CTK-530/551 | MAME `casio/ctk551.cpp` (GT913 = H8 + 24 hlasů) | BSD-3, OK | 2 MB | 30–60 % | možná |
| **SID** (Commodore 64) | reSIDfp (libsidplayfp) | GPL-2+ | žádná | nízká | **dobrý (zábava)** – dopsat MIDI vrstvu |
| ESS ESFM (rozšířené OPL3) | ESFMu | LGPL-2.1 | žádná | nízká | možná (v podstatě OPL3+) |
| Roland D-110 | Munt LA32 + originální firmware (projekt d110-vst-emulator) | licence neznámá | firmware D-110 | jako Munt | možná – ukazuje cestu „D-110 = Munt + firmware“ |
| Ensoniq VFX / SD-1 | MAME `esq5505.cpp` (68000 + ES5506 + ES5510 DSP) | BSD-3, IS | ~1,6 MB | 2–3 jádra | možná, později |
| Roland CM-32P (s Munt CM-32L = CM-64) | MAME `roland_cm32p.cpp` | BSD-3, NW (zamrzne na 32. notě) | 64 kB + 1,5 MB | – | sledovat |
| Bicí: Casio RZ-1 (OK), LinnDrum (IS) | MAME | BSD-3 | malé | nízká | LinnDrum: ✅ **Hotovo 2026-12-20** – engine 47 · LinnDrum (jen zvukové obvody, bez firmwaru); RZ-1 možná |

**Nepoužitelné (NW/NS):**
- **Roland:** D-10/110, D-50, U-110/220/20, JD-800, R-8, SC-8850.
- **Yamaha:** DX7 (máme Dexed), VL70-m, MU80 a vyšší.
- **Korg:** M1, Wavestation, DW-8000.
- **Kawai:** K1, K4, K5.
- **Ostatní:** Kurzweil K2000, Alesis QS, Akai.
- **Turtle Beach WaveFront:** nikde emulace karty, jen čip.

Gravis Ultrasound v DOSBoxu a 86Boxu je bez ovladače jen slabší obdoba FluidSynth.

### C2 · Pořadí (C)

1. **IBM MFC / FB-01:** FM, žádná nebo malá ROM, skoro nulová zátěž.
   **Hotovo 2026-12-08:** engine **IMFC** (#17, SysEx `11`) – port firmwaru
   z DOSBox Staging + YM2164 z ymfm, 240 hlasů bez ROM (`README_ACRSynth.md`,
   kapitola 17, `TESTS_IMFC.md`). FB-01 z MAME zatím ne.
2. **OPL4 GM** (86Box + ymfm): levné GM, ROM 2 MB.
3. **DB50XG / MU10** (MAME): XG.
   ✅ **Hotovo 2026-12-11:** engine **35 · XG** (SysEx `F0 7D 03 23 F7`) – DB50XG,
   MU10 a MU50 z MAME (BSD-3): sdílené jádro H8 (H8/300H), periferie H83002 / H83003,
   SWP00 s opravou souběhu obálky; model = varianta podle ROM na SD. Host test všech
   tří modelů OK, zátěž na PC ~90 ms bez not / ~135–160 ms se 16 notami (odhad
   „1 jádro“ se nepotvrdil). Pi 3 neověřen (`README_ACRSynth.md`, kapitola 35,
   `README_XG.md`, `TESTS_XG.md`).
4. **Casio CZ-101** (MAME).
   ✅ **Hotovo 2026-12-11:** engine **33 · CZ-101** (SysEx `F0 7D 03 21 F7`) – bez
   firmwaru a ROM: port čipu uPD933 z MAME (BSD-3) s vlastní MIDI vrstvou (obálky,
   vibrato, key follow, 8 hlasů / 4 u tónů 1+2'), tóny SysEx CZ-101 / CZ-1000 /
   CZ-1 ze SD karty nebo SysExem, vestavěné vlastní tóny (`README_ACRSynth.md`,
   kapitola 33, `README_CZ101.md`, `TESTS_CZ101.md`). Vibrato a key follow odhadem,
   bez nahrávky originálu.
5. **TX81Z** (MAME / ymfm).
   ✅ **Hotovo 2026-12-11:** engine **32 · TX81Z** (SysEx `F0 7D 03 20 F7`) – bez
   firmwaru MAME: vlastní MIDI vrstva nad ymfm YM2414 (TX81Z / DX11) a YM2164
   (FB-01, tím i bod 1 „FB-01“), banky SysEx VMEM / VCED + ACED / FB-01 ze SD karty
   nebo SysExem, vestavěné vlastní hlasy (`README_ACRSynth.md`, kapitola 32,
   `TESTS_TX81Z.md`). Bez multitimbrálních performance TX81Z / konfigurací FB-01.
6. **Casio GZ-70SP** (MAME).
   ✅ **Hotovo 2026-12-11:** engine **34 · GZ-70SP** (SysEx `F0 7D 03 22 F7`) –
   emulace celého stroje z MAME (BSD-3): CPU GT913 (H8/300, 15 MHz) s původním
   firmwarem a 24hlasý zvuk DPCM, ROM `romsxgm.bin` ze softsyntu Casio SW-10 na SD
   kartě (`README_ACRSynth.md`, kapitola 34, `README_GZ70SP.md`, `TESTS_GZ70SP.md`).
   Zátěž na PC ~120 ms CPU / 1 s (odhad 30–60 % z tabulky výše na Pi 3 zatím
   neověřen).
7. **SID** (reSIDfp).
   ✅ **Hotovo 2026-12-09:** engine **21 · SID** (SysEx `F0 7D 03 15 F7`) –
   reSIDfp z libresidfp 1.3.0 (od libsidplayfp 3.0 samostatná knihovna), 6581 /
   8580 jako varianty, 3 hlasy, 9 programů (`README_ACRSynth.md`, kapitola 21,
   `TESTS_SID.md`). Odhad zátěže „nízká“ neplatí: emulace cyklus po cyklu stojí
   na PC ~65–85 ms CPU / 1 s, na Pi 3 odhadem 45–70 % jádra → jen jeden čip.

Synth_Dexed z MiniDexed už máme (engine DX7). mini-jv880 je předloha našeho JV-880.

---

## Část D · E-mu Proteus VX / Proteus X / X2

### D1 · Co to je

**Proteus X, X2 a VX** jsou softwarové moduly E-mu pro Windows na jádru Emulator X:
- **Filtry:** Z-plane.
- **Formáty:** banky `.exb` a vzorky `.ebl` ve složce SamplePool (IFF, 16 bit PCM).
- **Kopírovací ochrana:** X a X2 jako hardwarový klíč vyžadují zvukovou kartu E-mu.
- **Proteus VX** byl od 08/2008 **zdarma** (bez ochrany). Obsahuje banku **Proteus X Composer v2.01**: přes 1000 presetů z Proteus 2000.
- **Stav:** E-mu (Creative) stránky ke stažení i podpora zanikly.

### D2 · Převod softwaru

**Nelze.** Zdrojový kód nebyl nikdy zveřejněn. Je to uzavřený x86 kód pro Windows (VST2), na bare-metal ARM nepoužitelný.

### D3 · Samply jako SoundFont

| Nástroj | Licence | EXB → | Poznámka |
|---|---|---|---|
| **ConvertWithMoss** (git-moss) | LGPL-3, Java, zdarma | **SF2, SFZ** | od verze 20.0.0 (2026) čte Emulator X (EXB + EBL); nejlepší kandidát, neotestováno |
| Extreme Sample Converter | komerční | SF2, SFZ | EXB od v3.0; SFZ věrnější než SF2, hlášené chyby |
| misaim/ebl-reading | MIT, Python | WAV | jen vzorky, bez presetů |
| Polyphone | GPL | – | EXB nečte; dobrý na úpravu SF2 a kompresi SF3 |

**Co převod zachová:**
- **Zachová:** vzorky, zóny, smyčky a obálky hlasitosti.
- **Ztratí se:**
  - Z-plane filtry (kaskáda 7 bikvadů s morfováním mezi 8 odezvami); v SF2 je jen jedna dolní propust;
  - většina modulačních „cords“;
  - efekty.
- **Výsledek:** zvuky jsou poznatelné, ale plošší, hlavně morfující pady a leady.

### D4 · Licence a co smíme

- **EULA:** text Proteus VX se nepodařilo dohledat. Platí předpoklad proprietární licence pro vlastní tvorbu.
  - **Šířit** originál ani převedený SF2 **nesmíme**.
  - **Převod pro vlastní potřebu** na vlastním zařízení je šedá zóna, běžně tolerovaná.
- **Práva:** vlastní je Creative (E-mu). **Digital Sound Factory (DSF)** je výhradní licenciát a prodává přepracované knihovny Proteus.
  - Proteus Orbit Phatt (P1, P2, P3, Orbit, Planet Phatt) je **i v SF2** za 49,95 USD.
  - Proteus Rack Library (Proteus 2000, Mo' Phatt, Virtuoso…) stojí 99,95 USD a má být i v SoundFontu.
  - Ceny a dostupnost SF2 ověřit v obchodě.

### D5 · Doporučení

1. **Žádný engine Proteus.** Proteus = obsah pro náš engine SoundFont.
2. **Popsat postup „vlastní obsah“:**
   - uživatel převede svou banku Proteus VX nástrojem ConvertWithMoss na SF2;
   - případně ji v Polyphone upraví a zkomprimuje na SF3;
   - nahraje ji na kartu. Pozor na RAM: banky do ~300–500 MB.
   - My nic nešíříme ani neodkazujeme na instalátor VX.
3. **Alternativa:** koupit SF2 od DSF a načíst ho přímo.
4. **Volitelně vlastní „morph“ filtr ve stylu Z-plane** pro engine SoundFont:
   - kaskáda 6–7 bikvadů s interpolací mezi rámci;
   - vlastní implementace, nebo podle Airwindows ZLowpass/ZBandpass (MIT);
   - nebude bit-exact, ale vrátí část charakteru Proteus.

---

## Část E · Samplery Akai a E-mu, Fairlight (doplněno 2026-12-09)

### E1 · Stav emulace v MAME (master, kontrola 2026-12-09)

| Ovladač | Modely | Stav | Co funguje / chybí |
|---|---|---|---|
| `akai/s3000.cpp` (BSD-3, R. Belmont) | S2000, S3000, CD3000i, S3000XL, CD3000XL | `MACHINE_NOT_WORKING` | **funguje:** panel, LED, MIDI I/O, SCSI CD-ROM a HD, **načítání a přehrávání zvuků z CD**, boot S2000 z diskety / HD; **chybí:** nahrávání, efektová karta EB16 a filtr IB304F (zápisy se zahazují) |
| `devices/sound/l7a1045_l6028_dsp_a.cpp` (BSD-3, Belmont, Galibert) | zvukový čip S2000/S3000/XL, MPC2000/3000, Hyper NeoGeo 64 | rozluštěný | 32 hlasů, 8bodová sinc interpolace, formát registrů hlasů popsán |
| `akai/s1000.cpp` (BSD-3, D. Acker) | S1000, S1000PB, S1100 | `NOT_WORKING`, `IMPERFECT_SOUND` | CD otestovaná, HD ne; zvuk čip L6009 (detaily chybí), efekty S1100 (DSP56001) ne |
| `akai/s900.cpp`, `mpc60/2000/3000.cpp`, `x7000.cpp` | další Akai | – | neprověřeno |
| `emu/emu3.cpp` | E-mu Emulator III | kostra | bez zvuku |
| `cmi.cpp` (BSD-3, P. Bennett) | Fairlight CMI IIx | neověřeno | celý počítač (2× 6809, 8 hlasových karet, světelné pero), potřebuje systémové a hlasové diskety |

ROM se systémem S3000 (v1.50, 2.0), S3000XL (v1.06–2.0), S2000 (v1.0, 1.5)
jsou chráněné – dodá uživatel.

### E2 · Čtení CD a disků samplerů (převod)

| Nástroj | Licence | Formáty |
|---|---|---|
| **ConvertWithMoss** (J. Moßgraber) | open source | Akai S1000/S3000 obrazy (ISO), E-mu EIII/IIIX/ESI (E3B, E3X, ESI), **EIV / EOS (E4B, obrazy CD a HD: ISO, IMG, HDA)**, Emulator I / II, Emax; výstup SF2, SFZ… |
| akaiutil (K. M. Indlekofer) | GPL-2 | Akai S900/S1000/S3000 souborový systém, WAV ↔ vzorky, vytváří obrazy |
| akaiextract (gigtools / libgig) | GPL-2 | vzorky z CD Akai do WAV |
| EMU3 Filesystem Tools, emu3fs | open source | souborový systém E-mu EIII |
| Translator, CDXtract, Awave Studio, SMPL2WAV | komerční | Akai, E-mu, Roland… |

### E3 · Dvě cesty pro ACRSynth

1. **Vlastní přehrávač obrazů CD (engine „Sampler“) – zkusit první.**
   Čte obraz CD / disku (`.iso` na SD kartě) přímo: souborový systém Akai
   S1000/S3000 a E-mu EIII / EIV (EOS), varianta = obraz / svazek, preset =
   program (Akai) / preset (E-mu). Přehrává vzorky s keygroupy / zónami, smyčkami,
   obálkami, filtrem a LFO podle parametrů programu.
   - Výhody: bez ROM, malá zátěž, na Pi 3 reálné, hned hratelné z MIDI.
   - **Věrnost:** nebude přesná (vlastní interpretace parametrů, filtr, obálky,
     efekty). Přiblížit ji jde převzetím algoritmů z MAME (BSD-3): 8bodová sinc
     interpolace L7A1045 (S3000), filtr a obálky podle dokumentace Akai, u E-mu
     Z-plane filtry jen přibližně (viz D5, bod 4).
2. **Emulace celého S3000 z MAME – později, pro věrnost.**
   Vytáhnout z MAME V53 (DMA, časovače, sériová linka), SCSI MB89352 s CD-ROM
   (obraz ze SD karty), disketu, LCD a L7A1045. Hraje originální CD přesně jako
   přístroj, ale: ROM se systémem od uživatele, ovládání přes emulovaný panel
   Akai (programy z CD se vybírají jeho menu), velká práce a na Pi 3 nejistá
   zátěž (V53 32 MHz + 32 hlasů se sinc interpolací ≈ celé jádro, změřit).
   E-mu takto nejde (EIII v MAME je jen kostra).

**Fairlight:** realisticky jen zvuky (samply / SoundFont); emulace CMI IIx z
MAME je celý počítač, na Pi 3 a jako MIDI modul nevhodná. Komerční náhrady:
aplikace Fairlight (iOS), QasarBeach.

---

## Část F · Granulární a vektorová syntéza, experimentální projekty, staré nástroje (doplněno 2026-12-09)

Omezení jako všude: Pi 3 bez OS (Circle), čisté C/C++, licence slučitelná s
GPL-3. Hat nemá audio vstup – granulární syntéza tedy zpracovává vzorky ze SD
karty nebo vlastní tabulky, ne živý signál.

### F1 · Granulární syntéza

| Projekt | Licence | Co umí | Pi 3 | Verdikt |
|---|---|---|---|---|
| **Mutable Instruments Clouds** (`external/eurorack/clouds`, už máme submodul) | MIT (kód), hardware CC-BY-SA | granulátor, pitch-shifter, „looping delay“, spektrální režim; běžel na STM32F4 168 MHz | jedno jádro A53 bohatě stačí | **dobrý** – nejvěrohodnější, ověřený kód |
| **Mutable Instruments Beads** (nástupce Clouds, od 2026-10 open source) | MIT | granulátor s plynulou hustotou zrn, reverb, vestavěné „wavetable“ zdroje bez vstupu | dtto | **dobrý** – umí hrát i bez vstupu (vestavěné vlny) |
| DaisySP `GranularPlayer` (Electrosmith) | MIT (část modulů v DaisySP-LGPL) | jednoduchý granulární přehrávač vzorku | velmi nízká | dobrý jako jednodušší varianta |
| Soundpipe (P. Batchelor) | MIT (ověřit LICENSE) | FOF / FOG – granulární formantová syntéza (porty z Csoundu) | nízká | možná – zajímavé pro „zpívající“ zvuky |
| Csound `partikkel`, `syncgrain`, `grain` | LGPL-2.1+ | nejbohatší granulární opcody | jen s celým Csoundem (F3) | viz F3 |

Návrh enginu **„Granular“**: jádro Clouds / Beads, zdroj = WAV ze SD karty
(varianta = soubor nebo sada), vestavěné vlny Beads pro hraní bez souborů, nota
= výška zrn, knoby = hustota, velikost, pozice, rozptyl, textura, zpětná vazba.

### F2 · Vektorová syntéza

| Projekt | Stav | Verdikt |
|---|---|---|
| Sequential **Prophet VS** (1986, 4 oscilátory s tabulkami vln, joystick míchá A/B/C/D, obálka směsi) | otevřená emulace nenalezena; komerční Arturia Prophet-VS V, DenverSynthLabs Victory; freeware Augur (ukončený) | **vlastní engine** |
| Korg **Wavestation** (vektor + wave sequencing), Yamaha **SY22 / TG33** | otevřená emulace nenalezena (MAME Wavestation nefunguje, viz C1) | vlastní engine |

Návrh enginu **„Vector“** (vlastní kód, bez ROM, nízká zátěž): 4 zdroje A–D
(tabulky vln: vlastní, z Plaits / Braids (MIT), nebo jednocyklové vlny ze SD),
pozice X/Y = 2 knoby nebo mod wheel + aftertouch, **obálka vektoru** (dráha
mezi body v čase, smyčka), filtr a VCA jako Prophet VS, volitelně
**wave sequencing** ve stylu Wavestation. Presety ve stylu VS (pady, „glass“
zvuky, evoluce).

### F3 · Experimentální, univerzitní a open-source DSP projekty

| Projekt | Původ / licence | Na Pi 3 bez OS | Verdikt |
|---|---|---|---|
| **Csound** | MIT Media Lab (B. Vercoe, 1985), LGPL-2.1+ | běží na Bela a RPi (Linux); fórum hlásí sestavení **bez OS** na dvou platformách, Csound 7 cílí i na bare-metal | **s úsilím, unikátní** – engine „Csound“: orchestry `.csd` ze SD karty (varianta = soubor, preset = instrument); závislosti (soubory, vlákna) pokrýt circle-stdlib; licence LGPL = šířit i zdroj kernelu (už děláme, GPL) |
| **Soundpipe** | P. Batchelor, porty Csound opcodů, MIT (ověřit) | čisté C, jediná statická knihovna | **dobrý** jako zásobárna modulů (FOF, filtry, fyzikální modely) pro vlastní enginy |
| **DaisySP** | Electrosmith, MIT (+ DaisySP-LGPL) | psané pro Cortex-M7 bez OS | **dobrý** – Karplus-Strong, modální syntéza, rezonátory, analogové bicí (808), granulární přehrávač |
| **Faust** + `physmodels.lib` | GRAME (Lyon) / CCRMA Stanford; kompilátor generuje C++, knihovny ověřit (část STK = MIT styl) | vygenerovaný C++ běží kdekoli | **velmi dobrý** – housle, flétny, zvony (`englishBell`), kytary, modální nástroje; jeden engine „Faust“ s předgenerovanými nástroji |
| Pure Data (libpd) | M. Puckette (UCSD), BSD | přenositelné C, patche ze SD | možná – engine „Pd“, náročnější na paměť |
| SuperCollider, ChucK, pyo (Python) | GPL / LGPL | potřebují OS, vlákna, sítě | **neproveditelné** bez Linuxu |
| **Bristol** (N. Nicol) | GPL | Linux aplikace; vytáhnout jen DSP jádro | **s úsilím** – viz F4 |

### F4 · Emulátory starých syntezátorů, modulů a mechanických nástrojů

| Projekt / nástroj | Licence / stav | Verdikt |
|---|---|---|
| **Bristol**: Moog Mini, Explorer/Voyager, Memory, Sonic 6, Realistic MG-1, Sequential Prophet-5/5FX/10, Pro-One, Hammond, Rhodes, DX-7, Juno, ARP, Oberheim OB-X, Korg MS-20 a další | GPL, Linux (JACK/ALSA), engine v C | **s úsilím** – vytáhnout DSP vybraných modelů (Minimoog, Prophet-5, Juno, ARP Odyssey) jako engine „Bristol“ s variantou = model |
| **MAME – syntezátory na úrovni čipů** (Autodafe Vintage Emulator Studio 2026 jich běží 44: syntezátory, samplery, bicí automaty, moduly) | BSD-3 / GPL, ROM od uživatele | případ od případu (jako SC-55, C1) – stav jednotlivých ovladačů ověřit |
| **Hrací strojek (music box)** | vlastní modální model (nebo Faust / DaisySP modal), Twinklr (GPL) je jen přehrávač | **dobrý** – snadný vlastní engine nebo preset modálního enginu |
| **Zvony, zvonkohra (carillon)** | Faust `englishBell` (CCRMA), STK `TubeBell` (máme) | **dobrý** – Faust |
| **Mellotron / Chamberlin** | otevřená emulace nenalezena; jde o pásky → vzorky (Sampler / SoundFont) + simulace pásku (wow & flutter, náběh, 8 s limit) | **dobrý** – engine „Tape“ nad vzorky uživatele |
| **Pianola, flašinet, calliope** | otevřené modely nenalezeny; pianola = Piano engine + „děrný pás“ (MIDI soubor), calliope / flašinet = varhanní píšťaly (Aeolus) s mechanickým laděním | možná – jako presety existujících enginů |
| Wurlitzer (OpenWurli), RipplerX (modální syntéza ve stylu Chromaphone), Piano (waveguide, GPL-3) | GitHub, licence ověřit | možná – doplnit ePiano / Physical |

### F5 · Doporučené pořadí (F)

1. **Granular** na Clouds / Beads (MIT, kód už částečně v projektu) – zdroj WAV ze
   SD a vestavěné vlny Beads.
2. **Vector** (vlastní, Prophet VS / Wavestation styl) – málo práce, bez ROM. **Realizováno: engine 28 Vector** (2026-12-10, `README_ACRSynth.md` kap. 28).
3. **Faust** – předgenerované fyzikální modely (housle, flétna, zvony, hrací
   strojek, kytara) jako jeden engine s variantami. **Realizováno: engine 29 Faust** (2026-12-10, `README_ACRSynth.md` kap. 29).
4. **Tape** (Mellotron / Chamberlin) nad vzorky uživatele. **Realizováno: engine 30 Tape** (2026-12-10, `README_ACRSynth.md` kap. 30, `README_TAPE.md`).
5. **Csound** – orchestry `.csd` ze SD karty; velký, ale jedinečný.
6. **Bristol** – vybrané analogové modely. **Realizováno: engine 31 Bristol** (2026-12-10,
   `README_ACRSynth.md` kap. 31): Minimoog, Moog Voyager, Prophet-5, OB-X, Juno-60, ARP
   Odyssey; převzaté jádro syntézy + originální GUI soubory bez oken (mapování panelu a
   pamětí), 165 pamětí Bristolu jako presety.

---

### Zdroje

- Proteus VX: https://www.kvraudio.com/news/e_mu_releases_proteus_vx_as_free_download_with_included_v2_proteus_x_composer_bank_9758,
  https://en.wikipedia.org/wiki/E-mu_Proteus_X; EBL: https://github.com/misaim/ebl-reading
- ConvertWithMoss: https://github.com/git-moss/ConvertWithMoss; DSF: https://digitalsoundfactory.com/product/e-mu-proteus-rack,
  https://digitalsoundfactory.com/?p=1074; Z-plane: https://archive.symbolicsound.com/cgi-bin/bin/view/How/CreateEMUZ.html, https://airwindows.com/zlowpass2
- DOSBox Staging IMFC: https://github.com/dosbox-staging/dosbox-staging/blob/main/src/hardware/audio/imfc.cpp;
  86Box: https://github.com/86Box/86Box/tree/master/src/sound; ymfm: https://github.com/aaronsgiles/ymfm;
  reSIDfp: https://github.com/libsidplayfp/libsidplayfp; ESFMu: https://github.com/Kagamiin/ESFMu
- Nuked-SC55: https://github.com/nukeykt/Nuked-SC55 (LICENSE, commit `f6e5022`)
- MAME: https://github.com/mamedev/mame/tree/master/src/mame/roland, `.../yamaha`,
  `.../emusys` (licence v hlavičce každého souboru)
- Ensoniq AudioPCI a banky ECW: https://en.wikipedia.org/wiki/Ensoniq_AudioPCI,
  https://www.dosdays.co.uk/topics/software_wavetables_pt2.php, https://sourceforge.net/projects/ecw2sfz
- Sound Blaster Live! (EMU10K1): https://en.wikipedia.org/wiki/Sound_Blaster_Live!
- Část F: https://cdm.link/beads-is-now-open-source/, https://github.com/electro-smith/DaisySP-LGPL,
  https://github.com/paulbatchelor/soundpipe, https://paulbatchelor.github.io/proj/soundpipe,
  https://forum.csound.com/t/csnd-csound-running-on-bare-metal/1460, https://learn.bela.io/using-bela/languages/csound,
  https://Www.wikipedia.org/wiki/Csound, https://faustlibraries.grame.fr/libs/physmodels,
  https://ccrma.stanford.edu/~rmichon/pmFaust, https://bristol.sourceforge.net/about.html,
  https://dyn.manpages.debian.org/trixie/bristol/bristol.1,
  https://www.matrixsynth.com/2005/10/three-prophet-vs-emulations.html,
  https://www.tomshardware.com/video-games/retro-gaming/vintage-emulator-studio-recreates-44-legendary-synths-down-to-the-chip-level-free-mame-powered-component-level-emulation-should-offer-exceedingly-accurate-sound,
  https://twinklr.github.io, https://github.com/hal0zer0/openwurli, https://github.com/tiagolr/ripplerx
- Samplery (část E): https://raw.githubusercontent.com/mamedev/mame/master/src/mame/akai/s3000.cpp,
  https://raw.githubusercontent.com/mamedev/mame/master/src/devices/sound/l7a1045_l6028_dsp_a.cpp,
  https://raw.githubusercontent.com/mamedev/mame/master/src/mame/akai/s1000.cpp,
  https://newreleases.io/project/github/git-moss/ConvertWithMoss/release/20.0.0,
  https://synthanatomy.com/2026/08/convertwithmoss.html, https://sourceforge.net/projects/akaiutil/,
  https://sourceforge.net/p/emu3fstools/code, https://git.redump.net/hbmame/plain/src/mame/drivers/cmi.cpp
- Wavetable karty: https://www.dosdays.co.uk/topics/Manufacturers/diamond/diamond_sonic_sound.php,
  https://www.dosdays.co.uk/topics/Manufacturers/turtlebeach/multisound.php,
  https://www.dosdays.co.uk/topics/Manufacturers/turtlebeach/multisound_pinnacle.php,
  https://dosdays.co.uk/topics/Manufacturers/turtlebeach/maui.php, https://alsa.opensrc.org/Wavefront,
  https://www.vogons.org/viewtopic.php?p=981237 (QS1000 v MAME),
  https://electronix.org.ru/datasheet/ESS-tech/PB689.PDF (ES689),
  https://sunsite2.icm.edu.pl/Linux/alsa/manuals/cirrus/4237b.pdf (CS4237B),
  https://www.vogons.org/viewtopic.php?p=870174 (Dream SAM, DreamBlaster)
- 86Box SoundScape: https://github.com/86Box/86Box/blob/master/src/sound/snd_sscape.c,
  dumper ROM: https://www.os2museum.com/wp/?p=3975
- XG v MAME: https://www.vogons.org/viewtopic.php?p=1205363
- SC-55 SF2: https://doomworld.com/forum/topic/118828-trevor0402s-sc-55-soundfont,
  https://www.polyphone.io/en/soundfonts/instrument-sets/919-nitroshoe-s-lightweight-roland-sc-55-soundfont
- Proteus SF2: https://www.polyphone.io/en/soundfonts/instrument-sets/369-proteus-1-pop-rock
- Kawai GMega: https://dtm.noyu.me/wiki/Kawai_GMega; Korg 01/W GM: https://indra.com/~cliffcan/01gmms.htm
