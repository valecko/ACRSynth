# Speech – zpívající řečové čipy v ACRSynth

Engine 49 (`speech`, SysEx `F0 7D 03 31 F7`; ve větvi `claude/engine-speech-8a18d2`
před sloučením 47 / `2F`, viz „Číslování“). Uživatelský popis (soubory na SD,
tlačítka, MIDI, nastavení) je v `README_ACRSynth.md`, kapitola 49; tady je
vnitřní popis pro další vývoj.

## Soubory

| Soubor | Co dělá |
|---|---|
| `src/synth/speech/chipsp0256.cpp`, `include/synth/speech/chipsp0256.h` | GI SP0256 (Narrator, LPC 12 pólů, 10 kHz), port MAME |
| `src/synth/speech/chipvotrax.cpp`, `…/chipvotrax.h` | Votrax SC-01-A (analogový formantový model, 40 kHz), port MAME |
| `src/synth/speech/chiptms5220.cpp`, `…/chiptms5220.h` | TMS5220 a TMS5100 (LPC 10 pólů, 8 kHz), port MAME |
| `src/synth/speech/chipmea8000.cpp`, `…/chipmea8000.h` | Philips MEA 8000 (4 formanty, 8 kHz), port MAME |
| `include/synth/speech/speechchip.h` | společné rozhraní čipů (`render`, `setPitch` vrací skutečný kmitočet) |
| `src/synth/speech/speechphonemes.cpp`, `…/speechphonemes.h` | fonémy SAM (`samTokenize`), převod na alofony SP0256, fonémy Votraxu a tabulka formantů (TMS, MEA) |
| `src/synth/speech/speechcore.cpp`, `include/synth/speech/speechcore.h` | `CSpeechCore`: slabiky, MIDI (mono, legato), převzorkování, filtry, presety; bez Circle |
| `src/synth/speechsynth.cpp`, `include/synth/speechsynth.h` | `CSpeechSynth : CSynthBase`: ROM ze SD, varianty (čipy), presety, SysEx textu, LCD, zátěž, limiter |
| `tests/speech/` | host test (`run_speech_test.ps1`), deník `TESTS_SPEECH.md` |
| `sdcard/speech/README.txt` | jaké ROM patří na SD kartu (ROM se do gitu nedávají) |

## Původ kódu

Čipy jsou porty z ACRComp (`src/sound/ChipSp0256`, `ChipVotrax`, `ChipTms5220`,
`ChipMea8000`, `PhonemeSam` – tabulky SAM jsou jen vlastní notace fonémů, ne kód
SAM), které jsou samy porty z MAME (BSD-3-Clause, autoři v hlavičkách, viz
`THIRD_PARTY.md`). Úpravy ACRSynth v čipech jsou označené „ACRSynth:“:
- **výška zpěvu** `setPitch(Hz)`: SP0256 přepíše periodu buzení LPC
  (`perOverride`, pulz se počítá až po kontrole `rpt`, jinak ladění +7 centů),
  Votrax přepíše periodu hlasivek (tick 20 kHz), TMS přepíše index výšky
  (výchozí tabulka nestačí, perioda se nastaví přímo), MEA nastaví výšku rámce;
- **zápis dat za běhu**: TMS `speakExternal` / `appendExternal` (FIFO 16 B),
  MEA `appendData` – rámce se doplňují podle toho, jak dlouho je klávesa dole;
- SP0256 `(-1 << len)` → `-(1 << len)` (varování UB s `-Werror`).

Kód SAM (Software Automatic Mouth) se **nepoužívá** – nemá licenci (viz TODO).

## Model slabiky

Text = fonémy SAM v ASCII (`/HEH-LOW WERLD`, mezera = slovo, `-` = hranice
slabiky, číslice 1–8 = přízvuk). Každá slabika má:
- **onset** (souhlásky + začátek samohlásky), **hold** (samohláska, opakuje se,
  dokud je klávesa dole), **tail** (konec samohlásky / dvojhlásky), **coda**
  (koncové souhlásky) a v režimu věty **pauzu** za interpunkcí;
- SP0256: hold = jeden alofon (dvojhlásky OH/OW → AO apod., `holdSp0256`),
  nová slabika zastaví předchozí řeč (`stopSpeech`), při uvolnění se
  zablokovaný hold vymění za tail (`replaceLatched`);
- Votrax: první kód nové slabiky se zapíše hned, na konci `VTX_STOP`;
- TMS: rámce 25 ms se **počítají za běhu** z formantů: 5 rezonancí (F1–F3 +
  3300/250, 3750/300 Hz, neznělé jen F2/F3 se širšími pásmy) → A(z) →
  step-down → koeficienty K kvantované na tabulku čipu (`coeffs().k`); energie
  = referenční energie × amp/100 × √(g/gRef), g = Π(1−k²), aby hlasitost
  nezávisela na samohlásce. Bity: energie 4, repeat 0, výška 1 (znělé), K
  (4 neznělé, 10 znělé), pole od MSB, bajty od LSB, STOP = 0xF;
- MEA: rámce 4 B (pásma BW1–BW4, F1–F3, amplituda, délka 16 ms, výška 0 = znělé,
  16 = šum), amplituda kalibrovaná simulací kaskády rezonátorů (RMS 3000).

## Signálová cesta

Čip na svém kmitočtu (SP0256 10 kHz, Votrax 40 kHz, TMS 8 kHz, MEA 8 kHz) →
lineární převzorkování na 48 kHz s poměrem `f / skutečný kmitočet` (když čip
neumí přesnou výšku, dorovná ji převzorkování; zároveň posouvá formanty – to
řídí CC 74) → DC blokátor → dolní propust RBJ (min. z 0,45 × nativní × poměr,
jasu CC 71 a 0,45 × fs) → zisk.

Zisk = (0,25 + 0,75 v²) × CC 7² × CC 11² × kompenzace; kompenzace výšky
(220/f)^e (e = 0,5 / 0 / 0,5 / 0,5 / 0,4 pro SP0256 / Votrax / TMS5220 /
TMS5100 / MEA, omezeno 0,35–2) vyrovná hlasitost, která u LPC čipů roste
s výškou (víc pulzů za sekundu). MEA je navíc zeslabená 0,4×.

## Ladění A4

Všechny čipy hrají A4 = 440 Hz: výška se počítá z noty, ne z tabulky čipu
(host test: A2–A5 a pitch bend +2 na všech čipech do ±0,2 centu).

## Číslování

Ve větvi je `TSynth::Speech` hned za Paula (47, SysEx `2F`). Při sloučení do
`main` se před něj vloží 47 LinnDrum a 48 Oberheim DMX → Speech = 49 (`31`).
Dokumentace už používá 49. Pořadí v `controllermap_test.cpp` (seznam
`Engines`), v `win/hat.cpp` (`All[]`) a v `docs/PREHLED_ENGINU.html` /
webu se při sloučení srovná podle čísel.
