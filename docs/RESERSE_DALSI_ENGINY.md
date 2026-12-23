# Rešerše: další enginy po Paule (2026-12-20)

Výchozí stav: 47 enginů (0 MT-32 … 46 Paula), rozpracovaný 47 LinnDrum (MAME
`linn/linndrum.cpp`). Prošlo se: zvukové čipy v ACRComp (`D:\Sources\CPP\ACRComp\src\sound`),
ovladače MAME (master k 2026-12-20, příznaky strojů z řádků `SYST`/`CONS`), čipy v trackeru
Furnace a přenositelné softsyntezátory. Údaje označené „neověřeno“ je třeba před prací zkontrolovat.

## 1 · ACRComp (vlastní kód uživatele, převzetí jako u Pauly)

| Kandidát | Co | V ACRSynth | Práce | Závěr |
|---|---|---|---|---|
| **Řečové čipy**: TMS5220/5100 (LPC, port MAME BSD-3), SP0256-AL2, Votrax SC-01-A, MEA 8000, SAM (text → řeč) | zpívající / mluvící engine: nota = výška, text nebo fonémy z presetů nebo SysEx | nic | střední (MIDI vrstva: výška, legato, texty) | **dobrý** – ROM AL2 a Votrax jsou vložené, nic nestahovat |
| YM2610/YM2610B (Neo Geo), YM3526 (OPL) | ymfm, ACRComp je má v `ChipFm` | FM Chips je nemá | malá (varianty FM Chips; ADPCM YM2610 bez vzorků jen FM + SSG) | doplněk FM Chips |

## 2 · MAME (BSD-3)

| Ovladač | Zvuk | ROM | Práce, zátěž | Závěr |
|---|---|---|---|---|
| **Oberheim DMX** (`oberheim/dmx.cpp`) | funkční (bez IMPERFECT) | firmware Z80 + 15 malých vzorkových ROM | malá – stejný autor i stavba jako LinnDrum; levné | **hotovo 2026-12-20** jako engine 48 DMX (vzorkové EPROM uživatele, firmware netřeba; `docs/README_DMX.md`) |
| Roland TR-707 (`roland/roland_tr707.cpp`) | IMPERFECT_SOUND (lineární VCA činelů) | firmware + 4 × HN61256P | malá–střední, levné | dobrý; TR-727 bez ROM (NO_DUMP) |
| Casio RZ-1 (`casio/rz1.cpp`) | funkční, 2 × uPD934G | interní ROM uPD7811, program, 2 zvukové ROM | malá, levné | dobrý |
| Alesis MIDIverb / MIDIFEX (`alesis/midiverb.cpp`) | funkční, DSP z mikrokódu, 63 programů | MCU + mikrokód 16 KB | malá–střední | **společný efekt** pro všechny enginy, ne engine |
| Prophet-5 rev 3, Six-Trak (`sequential/`) | IMPERFECT, analogové modely hlasů | firmware Z80 (netřeba) | střední; PC 2,5 % (P5 5 hlasů) / 1,3 % (Six-Trak 6 hlasů) | **hotovo 2026-12-22** jako engine 56 Prophet-5 (hlasy z MAME, CV z MIDI bez firmwaru; `docs/README_PROPHET5.md`) |
| DX100, CM-32P, SC-8850, ESQ-1/SQ-80, Proteus/1 XR | duplicita nebo NOT_WORKING | – | – | ne |
| TR-808/909/606, Juno, D-50/D-110, Korg M1, Kawai K1/K4, RX15, VL1, Oberheim OB-8/Matrix… | NO_SOUND / kostry | – | – | nepoužitelné |

Linn LM-1, E-mu Drumulator, DrumTraks, Korg DDD-1 a CR-78 v MAME ovladač nemají (část výpisu neověřena).

## 3 · Čipy z Furnace (pro engine Chips, bez ROM)

- **Rozšíření NES**: VRC6, N163, FDS, MMC5 – jádra z puNES (GPL-2+) nebo **vgsound_emu** (cam900, zlib:
  K005289, K007232, K053260, SCC, VRC VI, N163, MSM6295, X1-010, ES5504/5/6). Licence NSFplay neověřena – nepoužít bez kontroly.
- **WonderSwan, Virtual Boy VSU, Atari Lynx, PC speaker, VIC-20, TED, VERA PSG**: zanedbatelná zátěž,
  část asi z Mednafen (GPL-2+, neověřeno).
- **SNES S-DSP** (blargg `snes_spc` 0.9.0, LGPL-2.1+ – ověřit): 8 hlasů + echo/FIR; vzorky BRR by se
  dělaly z SF2/WAV při načtení → samostatný engine bez ROM.
- Vzorkové arkádové čipy (QSound, SegaPCM, C140, MSM6295, YMZ280B…) bez dat nemají smysl
  (výjimky a lo-fi sampler viz 3a).
- Nuked LLE (hradlová úroveň) – na Pi 3 příliš těžké.

### 3a · Další čipy podle vgmrips.net (doplněno 2026-12-21)

Zdroj: seznam čipů na https://vgmrips.net/packs/chips (stav 2026-12-21, v závorce počet packů).
Už máme (Chips, FM Chips, OPL3): YM2612/3438, SN76489, YM2151, NES APU (+FDS, VRC6, N163, MMC5),
YM2203, AY-3-8910/YM2149, Game Boy, YM3812/YMF262, HuC6280, YM2610/B, YM2608, YM2413, K051649 (SCC),
YM3526, Y8950, VSU, WonderSwan, Mikey, Pokey, SAA1099. ACRComp nové čipy neemuluje (`VgmPlayer.cpp`
je má jen v seznamu nepodporovaných). Jádra: MAME (BSD-3), část i vgsound_emu (zlib, viz výše).
Hry a stroje u čipů jsou z paměti, **neověřeno**. Podrobný přehled všech čipů podle typu
(schopnosti, rok, použití): `docs/PREHLED_CIPU.md`.

**a) Bez ROM nebo s RAM vzorků – hrají i bez dat z her**

*Stav 2026-12-23:* MSM5232, X1-010 (vlnový režim), ES5503, RF5C164 a K005289 jsou varianty enginu 30 Chips.

| Čip | Co | Kde | Závěr |
|---|---|---|---|
| **X1-010** (20) | Seta, 16 kanálů: vlnová tabulka 128 B + obálka, nebo 8bit PCM | arkády Seta | **varianta Chips** v režimu vlnové tabulky (vgsound_emu / MAME); PCM jen se vzorky |
| **RF5C68 / RF5C164** (43 / 17) | Ricoh, 8 kanálů 8bit PCM z 64 KB RAM se smyčkami | FM Towns, Sega CD, Sega System 18 | vzorky z SF2/WAV při načtení jako u SNES → **varianta Chips** nebo „PCM RAM“ engine |
| **ES5503 DOC** (11) | Ensoniq, 32 oscilátorů s vlnami z RAM | Apple IIGS, Ensoniq Mirage / ESQ-1 | vlastní vlny bez ROM; dobrý kandidát (vlnové tabulky) |
| **MSM5232** (1) | OKI, 8 hlasů tónový generátor se stopami 2′/4′/8′/16′ a obálkami | arkády Taito | **bez ROM, varhanní / strunný charakter** – dobrý pro Chips |
| K005289 (2) | Konami, 2 kanály 32krokových vln z PROM | Bubble System (Gradius) | malý; vlastní vlny jako ve Furnace (vgsound_emu) |
| YMF271 OPX (20) | 4op FM, 48 slotů + PCM z ROM | arkády Jaleco / Seta | **hotovo 2026-12-23:** varianta FM Chips, jen FM část (port MAME `ymf271`, ymfm ho nemá; PCM z ROM vyříznuto) |
| T6W28 (20), NCR8496 (3), YMZ284 (1) | klony SN76489 (T6W28 stereo, Neo Geo Pocket) a AY | – | nic nového; T6W28 nanejvýš stereo varianta SN76489 |
| PC Speaker (6), DAC (13), PWM 32X (11) | 1bit / přímý DAC | PC, 32X | triviální; PC Speaker už je v plánu Chips |

**b) ADPCM / PCM s ROM vzorků her** – OKIM6295 (191), OKIM6258/MSM6258 (152/15), C352 (56), QSound (47),
K054539 (32), C140/C219 (29/11), YMZ280B (23), SegaPCM (21), **uPD7759** (19), K053260 (14), K007232 (12),
MSM5205 (11), GA20 (11), YMW258 MultiPCM (10), YMF278B OPL4 (21, FM = OPL3, vlnová část potřebuje ROM YRW801).

- Bez vzorků nehrají. Smysl má jen **„arkádový lo-fi sampler“**: vlastní vzorky (SF2/WAV) se při
  načtení zakódují do formátu čipu (4bit ADPCM OKI / NEC, 8bit PCM) a přehrají jeho kodekem a
  kmitočtem (7–32 kHz). Typický zvuk čipu je pak v šumu a zkreslení ADPCM.
- Jeden engine s variantami podle čipu: **OKIM6295** (4 kanály, nejčastější), **MSM5205 / OKIM6258**
  (1 kanál), **uPD7759** (1 kanál, hlasy Sega System 16), K053260 / K007232 (Konami), C140 / C352
  (Namco), SegaPCM, YMZ280B (8 kanálů). Vzorky z ROM her nejsou volně šiřitelné, jen data uživatele.
- QSound (DSP16, HLE v MAME) a OPL4 / MultiPCM (ROM nástrojů) jsou samostatné větší práce.
- **Hotovo 2026-12-23: engine 58 ADPCM** (`docs/README_ADPCM.md`) – OKIM6295, uPD7759, MSM5205 / MSM6585,
  MSM6258, YMZ280B, K053260 (KADPCM i PCM) a SegaPCM z MAME. Hraje ROM her uživatele (sada = podsložka
  `adpcm/`), ne zakódované vlastní vzorky; kódování WAV do formátu čipu je v `TODO_ADPCM.md`. Zbývá
  K007232, C140 / C219, GA20 (stejný engine, jednoduché PCM).

## 4 · Softsyntezátory

Už máme: Elements + Rings (Physical), Beads (Granular), Prophet VS (Vector), Minimoog / Juno-60 / OB-X
(Bristol, OB-Xd), Mellotron (Tape), JV-880, CM-32L (MT-32).

| Projekt | Licence | Nové pro nás | Závěr |
|---|---|---|---|
| **PicoVintageSynthCollection** (Michi71, 2026, C++17 pro RP2350) | GPL-3 | **D-50** (PicoFaceD5, vlastní LA, ROM uživatele), **Korg M1** (ROM), MKS-20/RD piano, Solina, reface YC/CP | **vysoká hodnota**, nový projekt – věrnost ověřit poslechem |
| giulioz/rdpiano | GPL-3 | Roland MKS-20 / RD (SA piano), ROM | dobrý, střední práce |
| Mutable Clouds / Warps / Tides | MIT | Clouds jako efekt | malá práce – **Warps a Tides hotovo 2026-12-23** jako moduly (varianty) 3 a 4 enginu 34 Physical (modely 13–36, hratelné z MIDI; `docs/README_ACRSynth.md`, sekce 34); Clouds zbývá |
| Geonkick | GPL-3 | perkusní syntéza bez ROM (kopák, virbl, hi-hat) | střední (oddělit DSP od GUI) – **hotovo 2026-12-23** jako engine 57 Geonkick (DSP 3.9.3 bez GUI, presety → 9 kitů; `docs/README_GEONKICK.md`) |
| sfizz | BSD-2 | přehrávač SFZ | střední–vysoká (vlákna, streamování) |
| WaveSabre, Tunefish 4 | MIT / GPL-3 | demoscénové syntezátory | skromná hodnota – **hotovo 2026-12-23** jako engine 59 Demoscene (WaveSabre Falcon + Slaughter s efekty, Tunefish 4; 286 patchů; `docs/README_DEMOSCENE.md`) |
| Surge XT, Vital, Odin2, Helm, ZynAddSubFX | GPL | – | na jedno jádro A53 příliš těžké |

V ekosystému Circle kromě MiniDexed, MiniSynth Pi a mt32-pi nic nového.

### 4a · PicoVintageSynthCollection – všech 14 nástrojů (doplněno 2026-12-20)

Zdroj: README a strom repozitáře `Michi71/PicoVintageSynthCollection` (větev main, poslední commit
523cf0d ze 7. 12. 2026, v1.26.1). Celek GPL-3.0-or-later. Cíl RP2350 (520 KB RAM, 444 MHz), Pico SDK,
TinyUSB, OLED a enkodéry: vše hardwarové je třeba vyříznout a ponechat jen DSP. Polyfonie ani roky
originálů v README nejsou. Licence jednotlivých složek je třeba ověřit v hlavičkách souborů.

| Složka | Originál | Původ kódu / licence | Data | Pro ACRSynth |
|---|---|---|---|---|
| PicoFaceYC | Yamaha reface YC (varhany s táhly) | vlastní engine (koncepty z OpenB3, bez kódu) – GPL-3 | žádná | **hotovo 2026-12-23** jako nástroj enginu Pico (51) „reface YC“: 16 hlasů, 5 typů varhan, táhla F1–F9 = stopy, 14 registrací; porovnat s Hammondem a Combem |
| PicoFaceYC | Yamaha reface YC (varhany s táhly) | vlastní engine (koncepty z OpenB3, bez kódu) – GPL-3 | žádná | malá hodnota (máme Hammond, Combo); případně jako **varianta Combo** |
| PicoFaceCP | Yamaha reface CP (el. piano) | mda-EPiano (GPL-3+) | vestavěné vzorky (zkrácené na 4 MB) | máme ePiano (mda) – jen nové sady vzorků / modely reface jako **varianty ePiana** |
| PicoFaceDX | Yamaha reface DX (4 op FM) | port [copych/RDX-Reface-DX-emu](https://github.com/copych/RDX-Reface-DX-emu) (ESP32) – **upstream bez licence** (ověřeno 2026-12-23: žádný LICENSE ani hlavičky, GitHub `license: null`); GPL-3 v PicoFaceDX není autorem originálu podložené | 32 továrních hlasů převedených z `.syx` Yamaha | **hotovo 2026-12-23** jako nástroj reface DX enginu Pico (51) na rozhodnutí uživatele přes nejasnou licenci (riziko v `THIRD_PARTY.md`, `TODO_PICO.md`): 32 továrních hlasů, banky `.syx`, 8 hlasů, efekty; odhad Pi 3 ~35–40 % jádra |
| PicoFaceJ6 | Roland Juno-6 | tabulka patchů a škálování z junox (GPL-3) | žádná | máme Juno v Bristolu a AMY; **nový engine Juno-6** jen pokud je věrnější (poslech) |
| PicoFaceCP | Yamaha reface CP (el. piano) | mda-EPiano (GPL-3+) | vestavěné vzorky (zkrácené na 4 MB) | **hotovo 2026-12-23** jako nástroj enginu Pico (51) „reface CP“: 6 typů, řetězec efektů, 16 presetů; Rd I z mda-lv2, sady Rd II–CP (neznámý původ nahrávek) jen na SD přes `install_banks.py` |
| PicoFaceDX | Yamaha reface DX (4 op FM) | port emulace pro ESP32 – licence převzatého projektu **ověřit** | žádná | středně nová (máme DX7, TX81Z); případně **varianta TX81Z** nebo nový engine |
| PicoFaceJ6 | Roland Juno-6 | tabulka patchů a škálování z junox (GPL-3) | žádná | **hotovo 2026-12-23** jako nástroj Juno-60 enginu Pico (51): PicoFaceJ6 je Juno-60 (Juno-6 s pamětí), 6 hlasů, 56 továrních patchů, bez ROM, na PC ~0,02 s CPU na 1 s při 6 hlasech (odhad Pi 3 ~20 % jádra); při poslechu porovnat s Junem v Bristolu a AMY |
| PicoFaceMD | Minimoog Model D | ladder filtr z BelaMiniMoogEmulation (bez copyrightu) | žádná | **hotovo 2026-12-23** jako nástroj enginu Pico (51) „Minimoog“ (mono podle manuálu, 25 presetů, CC pro každý ovladač); Minimoog v Bristolu (18) zůstává – porovnání v `README_PICO.md` |
| PicoFaceSM | ARP / Eminent Solina String Ensemble | DSP ze string-machine (BSL-1.0) | žádná | **nové** – engine string ensemble (divide-down, chorus „ensemble“), bez ROM |
| PicoFaceOB | Oberheim OB-X | port OB-Xf (GPL-3+) | žádná | **hotovo 2026-12-23** jako nástroj enginu Pico (51) „OB-X“: 8 hlasů, 18 kategorií = varianty, 351 patchů OB-Xf; engine OB-Xd (22) beze změny |
| PicoFaceVS | Sequential Prophet VS | vlastní engine podle disassembly OS VS, servisního manuálu a CEM3379; bez cizího kódu | žádná – vlny 32–126 z harmonické tabulky v repozitáři (GPL), ROM jen volitelně | **jádro hotovo 2026-12-21** (`CProphetVSCore`) jako nástroj Prophet VS enginu Pico (51), vedle Vector 24; banky `.syx` VS |
| PicoFaceMT | Mellotron (páskové klávesy) | vlastní kód; nahrávky Mellotron M400S (Taijiguy, CC BY 4.0) | 10 pásků, 7,9 MB, **šiřitelné (CC BY)** | **hotovo 2026-12-23**: 10 pásků jako přibalené sady Tape (`tests/tape/make_ccby_sets.py`, smyčka rozvinutá do 12 s, `CREDITS.txt` s autorem), výchozí `MKII Flute`; **hotovo 2026-12-23** i jako nástroj enginu Pico (51) „Mellotron“: engine PicoFaceMT (smyčky, 3 stopy s voličem, cvaknutí) nad stejnými sadami v `tape/`, engine Tape beze změny |
| PicoFaceRD | Roland RD / MKS-20 (SA piano) | rdpiano a MAME jen jako reference; vlastní přehrávač balíčků `.rdp` | ROM MKS-20 + MK-80 (IC5–7), převod `tools/rd_extract` | **hotovo 2026-12-23** jako nástroj enginu Pico (51) „RD“: přehrávač PicoFaceRD, převod ROM za běhu v C++ ze složky `mks20/` enginu MKS-20 (54, librdpiano s firmwarem, zůstává); bez ROM ověřen jen převod (syntetická sada) |
| PicoFaceJV | Roland JV-880 | vlastní engine nad originálním PCM (ne emulace CPU) | `jv880_rom2.bin`, `jv880_waverom1/2.bin` | **hotovo 2026-12-22** jako nástroj JV-880 enginu Pico (51), vedle enginu JV-880 (Mini-JV880, emulace – těžká na Pi 3): ROM ze stejné složky `jv880/`, 28 hlasů, na PC ~7× méně CPU než emulace při plné polyfonii (odhad Pi 3 ~30 % jádra) |
| PicoFaceD5 | Roland D-50 (LA) | vlastní LA engine (podle popisu munt a firmwaru D-50) | 2 PCM ROM + programová EPROM, volitelně `.syx` | **rozpracováno** v podsession D-50 (51) |
| PicoFaceM1 | Korg M1 | vlastní engine nad originálním PCM a tabulkami (disassembly OS Rev 19) | IC36–43, IC30, 2 poloviny OS, `M1preld.syx` | **nový engine M1** (ROM uživatele) – po D-50, stejný postup |
| PicoFaceCM | Roland CM-32L | mt32emu 2.8.6 (LGPL-2.1+, upravená kopie) | control + PCM ROM | máme MT-32 (munt) – nic nového |

**Závěr – nové enginy z kolekce:** M1 (ROM), Solina / string ensemble (bez ROM), věrnější Prophet VS
(bez ROM), lehčí JV-880 pro Pi 3 (ROM). **Varianty / vylepšení stávajících:** Juno-6 (porovnat s Bristol
a AMY), reface DX (TX81Z), reface CP (ePiano), YC (Combo), OB-Xf (OB-Xd), nahrávky Mellotronu CC BY
(Tape). **Nic nového:** Minimoog (Bristol), CM-32L (MT-32). D-50 a RD/MKS-20 už běží v podsessions.

## 5 · Doporučené pořadí

1. ~~**Oberheim DMX** – hned po LinnDrum, sdílí jeho kód (ROM uživatele).~~ – **hotovo 2026-12-20** (engine 48).
2. **D-50 (PicoFaceD5)**, případně Korg M1 ze stejného zdroje – ROM uživatele, ověřit věrnost.
3. **Rozšíření engine Chips** o čipy bez ROM (VRC6, N163, FDS, WonderSwan, VSU, Lynx) z vgsound_emu / puNES.
4. **Řečový / zpívající engine** z ACRComp (SP0256, Votrax, TMS5220, SAM) – bez ROM.
5. **SNES S-DSP** – vzorky BRR z SF2.
6. **TR-707** a **RZ-1** (MAME, ROM) – mohou být varianty bicího enginu s LinnDrum a DMX.
7. **MKS-20 / RD piano** (rdpiano, ROM).
8. **Alesis MIDIverb** jako společný efekt (ROM), YM2610/YM3526 do FM Chips.
9. **Čipy z vgmrips** (sekce 3a, 2026-12-21): MSM5232, X1-010 (vlny), ES5503 a RF5C68 do Chips;
   YMF271 do FM Chips (*hotovo 2026-12-23, jen FM*); arkádový ADPCM sampler (OKIM6295, uPD7759, MSM5205…) jako nový engine.

Každé stažení zdrojů i ROM jen se svolením uživatele.

## Zdroje

- MAME: https://github.com/mamedev/mame/tree/master/src/mame
- Furnace: https://github.com/tildearrow/furnace (`extern/vgsound_emu-modified`, `src/engine/platform/sound/`)
- https://github.com/Michi71/PicoVintageSynthCollection, https://github.com/mwedmark/fm1-d50
- https://github.com/giulioz/rdpiano, https://github.com/Geonkick-Synthesizer/geonkick, https://github.com/sfztools/sfizz
- https://github.com/logicomacorp/WaveSabre, https://github.com/paynebc/tunefish
