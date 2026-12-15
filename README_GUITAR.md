# ACRSynth – engine 42 · Guitar (fyzikální model kytary)

Vlastní fyzikální model akustických a elektrických kytar: struny, úder trsátkem
nebo prsty, rezonance těla, snímače na své poloze, volitelně zesilovač
s reprobednou a dozvuk. Bez ROM a bez souborů na SD kartě. Kód je **vlastní**
(žádný kód ze STK, Mutable Instruments Rings ani Guitarix); principy jsou
z literatury, viz „Zdroje“.

- Kód: `src/synth/guitar/guitarcore.cpp` (DSP), `src/synth/guitar/guitarmodels.cpp`
  (data), `include/synth/guitar/guitarcore.h`, obal `src/synth/guitarsynth.cpp`.
- Číslo enginu `42`, `default_synth = guitar`, SysEx `F0 7D 03 2A F7`.
- Testy: `tests/guitar/` (deník `TESTS_GUITAR.md`), úkoly `TODO_GUITAR.md`.

## Model

```
 note on ─► přidělení struny ─► (strum: zpoždění podle struny)
                                   │
        budič: půlsinus (trsátko 0,35 ms / prst 2,2 ms) + šum trsátka
        → dolní propust 2. řádu (jas = síla úderu × K4)
        → hřeben místa úderu x[n] − x[n−M], M = místo × perioda
                                   │
   ┌──────────── struna = smyčka se zpožděním (6×, 12strunná 12×) ───────────┐
   │ zpožďovací linka → ztrátová dolní propust 1. řádu → allpass (doladění)  │
   │ zisk smyčky g = 10^(−3/(T60·f)) / |H_lp(f)|  (T60 podle výšky tónu)     │
   └───┬──────────────────────────────────────────────────────┬─────────────┘
       │ kobylka (síla na kobylku)                            │ odbočky snímačů
       ▼                                                      ▼
  tělo: přímá složka (HP/LP) + banka         magnetický snímač: v − v[n − p·perioda]
  pásmových propustí (módy těla)             (humbucker = dvě cívky ± rozteč/2)
  piezo: horní propust 80 Hz                 → rezonance cívky a kabelu (LP 2. řádu)
       │ tón (LP 1,5–20 kHz)                          │ tón posouvá rezonanci a Q
       └───────────────┬──────────────────────────────┘
                       ▼
  zesilovač: vazba HP 80 Hz → předzesílení → LP 6,5 kHz → tanh(x+bias)−tanh(bias)
  → tónový korektor (basy 120 Hz, středy, výšky 3 kHz) → reprobedna (HP, rezonance,
  prezence, 2× LP) → odstranění ss složky; mix s čistým signálem (F6)
                       ▼
  úroveň presetu × hlasitost × expression → dozvuk (4 hřebeny + 2 allpassy na kanál)
```

- **Struna**: jedna smyčka se zpožděním (rozšířený Karplus-Strong). Zpoždění
  smyčky se navrhuje přesně: celé vzorky + allpass 1. řádu, jehož fázové
  zpoždění na f0 se dorovnává iteračně (3 kroky) včetně zpoždění ztrátového
  filtru. Výsledek: ladění všech strun do 0,1 centu (host test).
- **Doznění**: T60 se interpoluje mezi hlubokou a vysokou strunou sady
  (`nT60Low`, `nT60High`), F7 (sustain) ho násobí, F8 (release) určuje tlumení
  po note off. Tlumení dlaní (K5) zkracuje T60 a ztmavuje smyčku.
- **Úder**: síla (velocity) řídí amplitudu i jas budiče. Místo úderu (K3)
  vytvoří hřeben: harmonické s uzlem v místě úderu chybí. Hřeben se počítá
  dvěma stejnými generátory (druhý posunutý o M vzorků, stejné semínko šumu),
  takže nepotřebuje buffer.
- **Snímač** je odbočka na zpožďovací lince ve vzdálenosti `p × perioda` od
  kobylky: dává správný hřeben polohy snímače (nuly na harmonických k = 1/p).
  Humbucker = dvě cívky s roztečí (`nCoilSpan`), proto tlumí vyšší harmonické
  víc než single coil.
- **Tělo**: paralelní pásmové propusti (RBJ, 0 dB ve špičce) × zisk módu plus
  přímá složka. K1 přepíná tělo, F4 násobí podíl módů.
- **12strunná**: každá struna má druhou smyčku (oktáva výš u E A D G, unisono
  u H E, rozladěné o 4 centy).
- Výpočet po blocích 32 vzorků (řízení), denormály vypnuté (FZ na AArch64,
  DAZ/FTZ na x86).

## Přidělení strun a hra

- Ladění E A D G H E (basa E A D G). Nota jde na **nejnižší volnou strunu**, kde
  leží do 12. pražce, jinak na libovolnou volnou.
- Stejná nota znovu = znovu udeřená stejná struna. Nová nota na znějící struně
  ji nejdřív na 2 ms ztlumí (bez lupnutí).
- Akord zahraný v libovolném pořadí: když už struna není volná, zkusí se nota
  akordu zahraná před < 50 ms přesunout na jinou strunu (rozšiřující cesta
  párování). Nakonec se krade struna (nejdřív doznívající, pak nejstarší).
- Noty pod rozsahem nejhlubší struny se posunou o oktávu výš.
- **Strum** (`strum` v cfg, K7): noty v okně 20 ms se rozehrají od nejhlubší
  struny s roztečí 3–60 ms. Akord zopakovaný do 350 ms jde **nahoru**.
- Pitch bend = ohyb všech znějících strun (rozsah `pitch_bend_range`), mod
  wheel (CC 1) = vibrato 5,5 Hz ±25 centů, CC 64 nechá struny znít po note off.

## Typy a kytary (varianty a presety)

Varianta (tlačítko 1) = typ, preset = kytara typu. Program change vybírá kytaru
aktuálního typu (dokola, bez hlášky).

| Typ | # | Kytara | Tělo | Struny | Snímače | Zesilovač |
|---|---|---|---|---|---|---|
| 1 Acoustic | 1 | Dreadnought steel | Dreadnought | ocel | mikrofon | – |
| | 2 | Classical nylon | Classical | nylon, prsty | mikrofon | – |
| | 3 | Jumbo steel | Jumbo | ocel | mikrofon | – |
| | 4 | 12-string | Dreadnought | 12strunná | mikrofon | – |
| | 5 | Folk fingerstyle | Dreadnought | ocel, prsty | mikrofon | – |
| 2 Archtop | 1 | Jazz archtop | Archtop | flatwound, prsty | plovoucí humbucker | Jazz |
| | 2 | Archtop acoustic | Archtop | ocel | mikrofon | – |
| | 3 | Semi-hollow clean | Semi-hollow | elektrické | 2× humbucker | Clean |
| | 4 | Semi-hollow blues | Semi-hollow | elektrické | 2× humbucker (bridge) | Crunch |
| 3 Electric | 1 | Strat neck | Solid | elektrické | 3× single coil (neck) | Clean |
| | 2 | Strat quack | Solid | elektrické | neck+mid | Clean |
| | 3 | Strat bridge | Solid | elektrické | bridge | Clean |
| | 4 | Tele bridge | Solid | elektrické | 2× single coil (bridge) | Clean |
| | 5 | LP humbucker clean | Solid | elektrické | 2× humbucker (neck) | Clean |
| | 6 | LP humbucker crunch | Solid | elektrické | bridge | Crunch |
| | 7 | Lead humbucker | Solid | elektrické | bridge | Lead |
| | 8 | Piezo stage | Dreadnought | ocel | piezo (+ mikrofon) | – |
| 4 Bass | 1 | P-bass finger | Solid | basové, prsty | dělený snímač | Bass amp |
| | 2 | J-bass | Solid | basové, prsty | 2× single coil | Bass amp |
| | 3 | Bass pick | Solid | basové, trsátko | dělený snímač | Bass amp |

## Ovládání

| Ovladač | CC | Funkce |
|---|---|---|
| K1 | 102 | tělo: Solid, Semi-hollow, Archtop, Classical, Dreadnought, Jumbo |
| K2 | 103 | přepínač snímačů (polohy podle kytary, např. Strat 5 poloh, akustická Mic / Mic+Piezo / Piezo) |
| K3 | 104 | místo úderu 0,03–0,50 menzury od kobylky |
| K4 | 74 | jas úderu ×0,4–×2,5 |
| K5 | 105 | tlumení dlaní |
| K6 | 106 | typ snímače: preset / single coil / P90 / humbucker / piezo; u akustické s magnetickým typem „Hole“ snímač v ozvučném otvoru |
| K7 | 107 | strum: 0 vypnuto, jinak 3–60 ms mezi strunami |
| K8 | 108 | zkreslení (drive) zesilovače |
| F1 | 7 | hlasitost |
| F2 | 109 | tón (posouvá rezonanci snímače, u mikrofonu / pieza dolní propust) |
| F3 | 110 | zisk zesilovače 0–2× |
| F4 | 111 | podíl rezonancí těla 0–2× |
| F5 | 91 | dozvuk |
| F6 | 112 | mix zesilovače (u kytary bez zesilovače zapne Clean) |
| F7 | 113 | sustain (T60 ×0,25–×4) |
| F8 | 72 | doznění po note off |
| F9 | 11 | expression |
| – | 1 | vibrato |
| – | 64 | sustain pedál |
| – | 120 / 121 / 123 | all sound off / reset ovladačů / all notes off |

Hodnoty z presetu (tělo, poloha přepínače, typ snímače, místo úderu, tón,
drive, mix těla a zesilovače) se při změně kytary nastaví znovu.

**Displej:** řádek 1 = číslo a název kytary, řádek 2 = snímač (např. `Neck SC`,
`Bridge HB`, `Mic`, `Piezo`) a počet znějících strun, vpravo úroveň.
Informační displej ukazuje typ (variantu), kytaru, OLED se snímačem a zátěž.

**Nastavení `[guitar]`:** `gain` (1,0), `channel` (0 = všechny), `variant`
(1–4), `preset`, `pitch_bend_range` (2), `strum` (0–100 ms, 0), `amp`
(on / off), `reverb` (20).

## Jak přidat kytaru

Vše je v `src/synth/guitar/guitarmodels.cpp`, kód se nemění:

1. **Kytara z existujících dílů**: přidej řádek do `Guitars[]`:
   `{"Název", typ, tělo, struny, snímače, poloha přepínače, zesilovač, úder,
   místo úderu, jas Hz, mix těla, tón, drive, úroveň}`.
   - typ `A` / `T` / `E` / `B`, úder `P` (trsátko) / `F` (prsty);
   - indexy tělo / struny / snímače / zesilovač podle komentáře nad tabulkou,
     `NoAmp` = bez zesilovače;
   - místo úderu = zlomek menzury od kobylky (0,08 u kobylky, 0,25 nad
     hmatníkem);
   - název max. 16 znaků (OLED). Pořadí v tabulce = pořadí presetů typu.
2. **Nové tělo**: pole `TBodyMode` `{f Hz, Q, zisk dB}` (max. 16 módů) a řádek
   v `Bodies[]` (přímá složka, HP, LP). Pořadí `Bodies[]` = knob K1.
3. **Nový snímač**: `PickupModels[]` `{název, zkratka, rezonance Hz, Q,
   rozteč cívek, úroveň}`; sada snímačů `PickupSets[]` = montáže
   `{model, poloha}` (zlomek menzury od kobylky) a přepínač
   `{název, maska montáží, mikrofon, piezo}`.
4. **Nové struny**: `StringSets[]` – ladění (MIDI noty), počet strun a
   pražců, chór (`CourseNone` nebo půltóny), rozladění, T60 a ztráty.
5. **Nový zesilovač**: `Amps[]` – předzesílení dB pro drive 0 a 1, asymetrie,
   korektor, reprobedna.
6. Spusť `tests/guitar/build_guitar_test.sh` (ladění, úroveň, ticho, WAV) a
   `tests/guitar/analyze_response.py` (odezvy těl a snímačů).
   Test hlídá: ladění < 1 cent, výstupní špička 0,05–1,0 při síle 120, ticho
   po note off, tlumení dlaní, demo do 1,2.

## Zátěž

Host test (PC, g++ -O2, 48 kHz): nejhorší případ 12strunná se zesilovačem a
dozvukem, akordy každých 250 ms: **~12 ms CPU na 1 s zvuku** (1,2 % jádra PC),
dema 3–15 ms/s. Pi 3 je 7–10× pomalejší → odhad **8–15 % jádra**, cíl < 20 %.
**Na Pi 3 neověřeno.**

## Zdroje

- J. O. Smith III: *Physical Audio Signal Processing* (CCRMA, online) –
  smyčka se zpožděním, ztrátový filtr, allpass doladění, hřeben místa úderu a
  snímače.
- D. Jaffe, J. O. Smith: *Extensions of the Karplus-Strong Plucked-String
  Algorithm* (CMJ 1983).
- M. Karjalainen, V. Välimäki, T. Tolonen: *Plucked-String Models: From the
  Karplus-Strong Algorithm to Digital Waveguides and Beyond* (CMJ 1998) –
  komutace těla a budiče.
- D. A. Russell (Penn State): měřené módy těla akustické kytary
  (dreadnought 103…749 Hz).
- J. Wolfe a kol. (UNSW Music Acoustics): akustika klasické kytary.
- R. Bristow-Johnson: *Audio EQ Cookbook* (bikvady).
- Rezonance snímačů (single coil ~4–5 kHz, humbucker ~2–3 kHz s kapacitou
  kabelu) a polohy snímačů jsou typické hodnoty, zesilovač a reprobedna jsou
  vlastní zjednodušený model (ne Guitarix).

Licence: vlastní kód ACRSynth, GPLv3+.
