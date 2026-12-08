# Rešerše: enginy Korg Kronos, Korg MOSS a Zynthian → co z toho do ACRSynth

Stav k 2026-12-07. ACRSynth běží **bez operačního systému** (Circle) na Raspberry Pi 3,
vždy hraje jeden engine. Přidat se tedy dá jen engine, jehož DSP je čisté C/C++
bez Linuxu, bez JACK/LV2 hostitele, bez GUI knihoven a s rozumnou pamětí. Licence
musí být slučitelná s GPL-3 (MIT, BSD, GPL-2+/3).

Současné enginy: MT-32, SoundFont, Hammond (setBfree), DX7 (Dexed), OPL3, MiniSynth
(VA), Open303, Plaits, AMY, JV-880 (jen lokálně).

## 1 · Korg Kronos – 9 enginů

| Kronos | Co to je | Co máme | Otevřená náhrada vhodná pro ACRSynth |
|---|---|---|---|
| **SGX-2** | vzorkované koncertní křídlo s rezonancí strun | SoundFont (piano v `.sf2`) | nic lepšího: modelované piano (Pianoteq) je proprietární a jen pro Linux; vzorky = SoundFont |
| **EP-1** | 6 modelů elektrického piana (Rhodes, Wurlitzer…) | DX7 E.Piano, AMY | **mda ePiano** (MIT/GPL, malé vzorky Rhodes v kódu), **STK Rhodey/Wurley** (FM) |
| **HD-1** | PCM přehrávač vzorků s filtry | SoundFont, JV-880 | (SFZ přes sfizz – těžké závislosti, nedoporučuji) |
| **AL-1** | analogový model (VA) | MiniSynth, Plaits | **mda JX10** (VA, MIT/GPL, velmi malé) |
| **CX-3** | tónové varhany | Hammond (setBfree) | hotovo |
| **STR-1** | fyzikální model drnkaných/úderových strun | Plaits (model String) | **Mutable Rings** (MIT), **Mutable Elements** (MIT), STK Plucked/Mandolin/Sitar |
| **MOD-7** | VPM/FM, import DX7 | DX7 (Dexed) | hotovo |
| **PolysixEX** | model Korg Polysix | MiniSynth | jen obecně VA (mda JX10, MiniSynth); věrný model Polysix volně neexistuje |
| **MS-20EX** | model Korg MS-20 (CMT) | – | Raffo/Minimoog (LV2, GPL) je jiný nástroj; věrný MS-20 volně neexistuje |

**Závěr:** z Kronosu máme pokryté CX-3, MOD-7, částečně AL-1 a HD-1. **Chybí EP-1
(elektrická piana) a STR-1 (fyzikální struny).** Obojí má dobré otevřené náhrady.

## 2 · Korg MOSS (Prophecy, Z1, Trinity MOSS, EXB-MOSS)

MOSS = Multi Oscillator Synthesis System. Z1 / EXB-MOSS: **13 typů oscilátorů**, dva
naráz + sub-oscilátor a šum. Prophecy (monofonní) měl 9 z nich.

| Oscilátor MOSS | Co máme / co by to pokrylo |
|---|---|
| Standard (analog) | MiniSynth, Plaits (VA) |
| Ring / Cross / Sync Modulation | Plaits (modely VA, waveshaping), Braids |
| VPM (Korg FM) | DX7, Plaits (FM, phase distortion) |
| Comb Filter | Plaits (Particle/String), Elements (rezonátor) |
| Resonance | Plaits (Modal), Rings |
| Organ | Hammond, Plaits (Harmonic) |
| Electric Piano | DX7, **mda ePiano** |
| **Brass** | – → **Elements** (dech + trubice), STK Brass |
| **Reed** | – → **Elements** (dech), STK Clarinet/Saxofony |
| **Plucked String** | Plaits (String) → **Rings**, Elements |
| **Bowed String** | – → **Elements** (smyčec), STK Bowed |

**Závěr:** MOSS je v jádru „modulární fyzikální modelování + VA/FM“. VA a FM část
pokrývají Plaits a DX7, **fyzikální modely (smyčec, dech, žestě, struny) chybí** –
nejbližší otevřený ekvivalent je **Mutable Instruments Elements**: budiče *bow*
(smyčec), *blow* (dech, trubice) a *strike* (úder) do modálního rezonátoru / struny.

## 3 · Zynthian

Zynthian je otevřená platforma na Raspberry Pi s **Linuxem, JACKem a hostitelem LV2**
(přes 30 až „50“ enginů, stovky efektů). Hlavní enginy: ZynAddSubFX, FluidSynth,
LinuxSampler/sfizz, setBfree, Aeolus, Pianoteq (proprietární), Pure Data, MOD-UI a
LV2 pluginy (Dexed, Surge XT, OB-Xd, mda ePiano/Piano/JX10/DX10, Raffo, synthv1,
padthv1, Helm, Odin2…).

| Engine Zynthianu | V ACRSynth | Přenositelnost na bare-metal Pi 3 |
|---|---|---|
| FluidSynth | ✔ SoundFont | hotovo |
| setBfree | ✔ Hammond | hotovo |
| Dexed | ✔ DX7 | hotovo |
| **mda ePiano / Piano / JX10 / DX10** | – | **snadná** – čisté C++ bez závislostí, licence MIT nebo GPL-2+ |
| **Aeolus** (píšťalové varhany) | – | **střední** – GPL-3, aditivní syntéza; převzít jen moduly *addsynth* a *rankwave* (jako VST port Archie3d), bez vláken a ALSA |
| OB-Xd (Oberheim OB-X) | – | střední – GPL-3, jádro DSP čisté C++, obal JUCE se zahodí |
| Raffo (Minimoog) | – | snadná až střední – LV2, GPL, malé |
| Helm, synthv1, padthv1 | – | střední – jádro přenositelné, ale Qt/JUCE/FFT závislosti |
| ZynAddSubFX | – | **těžká** – FFTW, vlákna, OSC (liblo), mxml; PADsynth počítá tabulky FFT |
| Surge XT | – | **nereálná** – obrovská, C++17 + mnoho knihoven, desítky MB dat, souborový systém |
| Pianoteq | – | **nelze** – proprietární binárka pro Linux |
| LinuxSampler, Pure Data, MOD-UI | – | nelze – potřebují OS / hostitele |

Alternativa „udělat z ACRSynth Zynthian“ = přejít na Linux s JACKem a LV2. Získali
bychom stovky pluginů, ale ztratili okamžitý start, nízkou latenci bez ladění a celé
dosavadní řešení (Circle, hat, UI). Nedoporučuji – to už existuje (Zynthian).

## 4 · Doporučení – co přidat (podle poměru přínos / práce)

| Pořadí | Engine | Kronos/MOSS ekvivalent | Licence | Zdroj | Práce | Výkon Pi 3 |
|---|---|---|---|---|---|---|
| **1** | **Elements** (Mutable Instruments) | MOSS Brass/Reed/Bowed/Plucked, STR-1 | MIT | už naklonované (`eurorack`, stejný stmlib jako Plaits) | malá–střední: obal jako Plaits, vzorkovací kmitočet 32 kHz → převzorkovat na 48 kHz, `resources.cc` 1,6 MB | modul Elements je monofonní a vytíží STM32F4 168 MHz; na A53 odhad 4–6 hlasů (neměřeno) |
| **2** | **Rings** | STR-1, MOSS Resonance/Plucked | MIT | už naklonované | malá: 48 kHz nativně, vlastní polyfonie 1–4 „strun“, `resources.cc` 110 kB | nízká |
| **3** | **mda ePiano** (+ mda Piano) | EP-1 (Rhodes), částečně SGX-2 | MIT / GPL-2+ | SourceForge `mda-vst` | malá: jedna třída, vzorky v poli | velmi nízká |
| 4 | **STK** (Synthesis ToolKit) | MOSS Brass/Reed/Bowed/Plucked, EP-1 (Rhodey/Wurley) | volná licence (Cook & Scavone, permisivní) | GitHub `thestk/stk` | střední: vybrat třídy nástrojů, vložit soubory `rawwaves` do kódu, mapovat na program change | nízká (**hotovo 2026-12-08** jako engine STK: 20 nástrojů, bez Brass – při 48 kHz pod A4 nezní) |
| 5 | **Aeolus** | (Kronos nemá) – píšťalové varhany | GPL-3 | `kokkinizita` / fork Archie3d | střední: jen generátor tabulek + přehrávač, rejstříky z tlačítka/CC | střední (tabulky v RAM) (**hotovo 2026-12-08** jako engine Aeolus: originál 0.10.4 + stops 0.4.0, manuál + pedál, 18 rejstříků, 11 registrací, tabulky 18 MB, zrychlené generování) |
| 6 | **mda JX10** | AL-1 / PolysixEX (VA) | MIT / GPL-2+ | `mda-vst` | malá | nízká (**hotovo 2026-12-08** jako engine JX10: port z mda-lv2, 52 programů, polyfonie 8 až 16, na PC ~5 ms CPU / 1 s při 8 hlasech) |
| 7 | **OB-Xd** | AL-1 / Oberheim | GPL-3 | GitHub `reales/OB-Xd` | střední (vyjmout DSP z JUCE) | střední (**hotovo 2026-12-08** jako engine OB-Xd: DSP OB-Xd 2.10 beze změny – `reales` je dnes freeware, GPL vydání ze zrcadla; 64 programů z továrních patchů OB-Xf (CC0), polyfonie 6 max 8, na PC ~50 ms CPU / 1 s při 6 hlasech) |

### Návrh prvního kroku

**Engine „Physical“ = Elements + Rings** (případně dva enginy). Důvody:
- pokryje přesně to, co z Kronosu (STR-1) a MOSS (Brass, Reed, Bowed, Plucked) chybí,
- zdroj už v projektu je (repozitář `eurorack`, `stmlib` přeložený pro Plaits),
  licence MIT, stejný postup obalu jako u Plaits (polyfonie z více instancí),
- tlačítko 2 = přepínání modelu (smyčec / dech / úder / struna / modální…),
  CC = parametry budiče a rezonátoru (geometrie, jas, tlumení, poloha).

Potom **mda ePiano** jako rychlá náhrada EP-1 (malá práce, velký přínos pro hraní).

## 5 · Rizika a poznámky

- **Výkon Elements:** modul je monofonní a jeden hlas je výpočetně náročný; na Pi 3 je
  potřeba změřit (host test jako u Plaits, `tests/plaits`) a podle toho určit
  polyfonii. Elements interně pracuje na 32 kHz – převzorkování jako u JV-880.
- **Velikost kernelu:** `resources.cc` Elements 1,6 MB (tabulky, vzorky pro budič
  úderu) – kernel už má `KERNEL_MAX_SIZE` 8 MB, vejde se.
- **Ochranná známka:** název „Mutable Instruments“ se v odvozených dílech nemá
  používat → engine pojmenovat neutrálně (např. „Physical“, „Strings“).
- **STK:** některé fyzikální modely byly kryté patenty Stanford/Yamaha
  (waveguide) – ty už vypršely, ale před šířením ověřit.
- **Věrné modely Korgu** (MS-20, Polysix, EP-1, SGX-2, CX-3 „Korg“) volně
  neexistují; otevřené enginy jsou náhrady stejného typu syntézy, ne kopie.

## Zdroje

- Korg Kronos – nine engines: https://www.korg.com/us/products/synthesizers/kronos3/nine_engines.php
- Korg EXB-MOSS: https://www.zzounds.com/item--KOREXBMOSS, manuál https://www.manualslib.com/manual/523484/Korg-Exb-Moss.html?page=5
- Korg Z1 (MOSS, 13 oscilátorů): https://www.wikiwand.com/en/articles/Korg_Z1, Sound On Sound https://www.soundonsound.com/reviews/korg-trinity-v3-drs
- Zynthian engines: https://wiki.zynthian.org/index.php/Engines, LV2 pluginy https://wiki.zynthian.org/index.php/LV2_plugins,
  mda ePiano https://zynthian.org/engines/_engine-list/engine-epiano, JX10 https://www.zynthian.org/engines/_engine-list/engine-jx10
- mda (MIT/GPL): https://sourceforge.net/p/mda-vst/code, https://www.kvraudio.com/forum/viewtopic.php?p=3109032, https://elephly.net/lv2/mdaepiano
- Mutable Instruments Rings (MIT): https://pichenette.readthedocs.io/en/latest/modules/rings/open_source/; Elements/Rings/Braids –
  hlavičky MIT ověřené v `/work/hammond/external/eurorack` (commit `f4cfa76`)
- Aeolus: https://github.com/Organnery/aeolus, https://metadata.ftp-master.debian.org/changelogs/main/a/aeolus/stable_copyright
- STK: https://ccrma.stanford.edu/software/stk, https://en.wikipedia.org/wiki/Synthesis_Toolkit
