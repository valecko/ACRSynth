# Prophet VS (Sequential Prophet VS, PicoFaceVS) – nástroj enginu Pico

**Prophet VS** je nástroj (varianta) společného enginu **Pico** (51), který
sdružuje enginy z kolekce PicoVintageSynthCollection (D-50, M1, Solina, VS).
Hraje Sequential Prophet VS (1986) enginem **PicoFaceVS** (Michi71,
GPL-3.0-or-later, commit `523cf0d`). Vlastní engine **Vector** (24, „ve stylu
VS a Wavestation“) zůstává beze změny.

Tato větev dodává jen **jádro nástroje** `CProphetVSCore` bez Circle a
`CSynthBase`; obal (menu, OLED, `mt32-pi.cfg`, soubory z SD, profil knobů v
`controllermap.cpp`) dělá engine Pico. Samostatná integrace jako engine 58
(obal `CProphetVSSynth`, profil, cfg, README složky banky) je ve větvi
`backup/prophetvs-standalone` (commit `a4552b8`), odkud ji lze převzít.

## Rozhraní jádra (`include/synth/prophetvs/prophetvscore.h`)

```cpp
CProphetVSCore Core;                         // bez alokace; engine až v Initialize
const char* e = Core.Initialize(48000);      // nullptr = OK, jinak krátký důvod ("Out of memory")
Core.NoteOn(60, 100); Core.NoteOff(60);
Core.ControlChange(74, 90);                  // CC viz níže
Core.PitchBend(8192);                        // 0..16383, rozsah z programu
Core.ChannelPressure(64); Core.ProgramChange(5);
Core.ShortMessage(0x903C64);                 // celá zpráva (stav | d1 << 8 | d2 << 16), kanál se ignoruje
Core.SysEx(pData, nSize);                    // F0 01 0A nn / 64 / 7F (program, banka, vlny)
Core.AllSoundOff();
Core.Render(pLeft, pRight, nFrames);         // float, libovolná délka (uvnitř po 64 vzorcích)
```

| Metoda | Popis |
|---|---|
| `Initialize(nSampleRate)` | vytvoří `provs::Engine` (`new (std::nothrow)`, ~55 kB BSS je statických), nahraje vlastní banku |
| `LoadFactory()` | vlastních 16 programů (varianta „ACRSynth“), smaže uživatelské vlny |
| `LoadBank(pData, nSize)` | obsah souboru `.syx` (banka, programy, vlny); nullptr = OK, jinak „No Prophet VS programs“ a zpět vlastní banka |
| `GetPresetCount()`, `GetPreset()`, `SelectPreset(n)`, `GetPresetName(n, buf, size)` | presety aktuální banky, název „NN NAME“ |
| `GetActiveVoices()` | počet znějících hlasů (0–8) |
| `GetJoystickX/Y()` | poloha joysticku −1..+1 (pro informační displej) |
| `GetFactoryCount()` | statická, počet vlastních programů (16) |

Jádro je jednovláknové: volání MIDI a `Render` musí být ze stejného vlákna
(nebo pod zámkem obalu). `Render` zapíná flush-to-zero (aarch64 FPCR, x86
MXCSR). Výstup je bez gainu obalu: akord 4 not má špičku 0,21–0,61; obal má
přidat gain (navrženo 1,0) a soft limiter jako ostatní enginy.

## Navržený profil knobů a táhel

Pro řádek enginu Pico v `controllermap.cpp` (nástroj Prophet VS):

| Ovladač | CC | Parametr |
|---|---|---|
| K1 | 16 | vektor X (joystick, A ↔ C) |
| K2 | 17 | vektor Y (joystick, B ↔ D) |
| K3 | 74 | cutoff |
| K4 | 71 | rezonance |
| K5 | 79 | hloubka obálky filtru |
| K6 | 73 | náběh (rate 1 zesilovače) |
| K7 | 72 | doznění (rate 4 zesilovače i filtru) |
| K8 | 18 | rychlost obálky mixu (rates 1–3) |
| F1 | 7 | hlasitost |
| F2 | 1 | mod wheel (cíle podle programu) |
| F3 | 93 | chorus |
| F4 | 76 | rychlost LFO 1 a 2 |
| F5 | 5 | glide |
| F6–F9 | – | volné |

Další CC, která jádro přijímá: 2 pressure (jako channel pressure), 4 = mod
wheel (VS), 64 a 66 hold, 69 alternativní doznění VS, 120 / 123 all sound /
notes off, 121 reset ovladačů (pitch bend, wheel, pressure, hold, joystick na
střed; knoby zůstávají).

Banky `.syx` načítá obal ze své složky na SD (u samostatného enginu to byla
`prophetvs/`, seřazené, max. 64) a předá obsah do `LoadBank`. Dump přes MIDI
funguje pro jednotlivé programy (`F0 01 0A nn`, 172 B); banka (16 405 B) a vlny
(12 293 B) jsou větší než buffer SysExu mt32-pi (6 400 B), viz TODO.

## Architektura VS a co z ní engine dělá

| Část | PicoFaceVS | Původ |
|---|---|---|
| 4 oscilátory na hlas | vlny 0–127 VS, coarse 0–24 půltónů, fine 0–99 centů, výška v celých centech jako firmware (@0x5D12), A4 = 440 Hz | firmware |
| Vlny 32–126 | 128 vzorků, 12 bitů; v ACRSynth **přepočítané z harmonické tabulky** (`tools/vs_data/vs_wave_harmonics.txt`, velikosti po 0,5 dB, fáze po 90°) + 3 pásmově omezené mip úrovně (31 / 15 / 7 harmonických) | tabulka je odvozená z vln ROM; autor uvádí v A/B testu 138 zvuků max. 0,46 dB úrovně a 1,32 dB barvy |
| Vlny 0–31 | uživatelská RAM VS: prázdné, dokud je nenahraje dump `F0 01 0A 7F` | firmware (@0x73E4) |
| Vlna 127 | šum | firmware |
| Vektorový mix | kosočtverec A (X = −1), C (X = +1), B (Y = −1), D (Y = +1); 5bodová obálka mixu se smyčkami (loop 1–3 skok, 4–6 tam a zpět, repeat), joystick, LFO, velocity, klávesnice, pressure | firmware (ISR @0xABA) |
| Filtr | 4pólová dolní propust podle schématu a CEM3379 (CV → Hz exponenciálně, 37 Hz – 71 kHz), rezonance, obálka, klávesnice, LFO | schéma SD2400-4, datasheet |
| Obálky | 5bodové (L0 → L1 → L2 → L3 drží, doznění exponenciálně k L4), rates 1–4 a 4A, smyčky | tabulky z pravidel firmwaru |
| Modulace | 2 LFO (5 tvarů), velocity, klávesnice, obálka filtru, mod wheel, pressure přes bitové masky cílů | ISR @0x8DC |
| Hlasy | 8, Split / Double (2. program na hlasech 5–8), unison, glide | firmware |
| Arpeggiátor | Up / Down / Up-Down / Assign / Reverse / Random, oktávy, latch | firmware (ACRSynth ho zatím neovládá) |
| Chorus | model chorusu VS (BBD) zvlášť vlevo a vpravo | schéma |

Programy VS jsou 116 polí (bitově balených do 82 bajtů, v dumpu 164 nibblů);
rozpis polí je v `src/synth/prophetvs/picofacevs/provs/preset_map.h`.

## Soubory

| Soubor | Co dělá |
|---|---|
| `src/synth/prophetvs/picofacevs/provs_engine.cpp`, `provs/*.h` | engine PicoFaceVS (převzatý, patch `ACRSynth:` – `exp2f` / `lroundf` pro newlib) |
| `src/synth/prophetvs/picofacevs/provs/gen/*.h` | data vygenerovaná `gen_data.py --no-rom` (vlny, tabulky, init program) |
| `src/synth/prophetvs/picofacevs/LICENSE` | GPL-3.0 kolekce |
| `src/synth/prophetvs/prophetvscore.cpp`, `include/synth/prophetvs/prophetvscore.h` | `CProphetVSCore`: banky, MIDI, knoby, SysEx VS, vlastní programy (bez Circle, host test) |
| `tools/vs_data/gen_data.py`, `vs_wave_harmonics.txt`, `make_wave_harmonics.py` | generátor dat PicoFaceVS (Python 3 + numpy) a harmonická tabulka |
| `tests/prophetvs/` | host test, kontrola překladu aarch64, přehled vln |

Data se přegenerují (a mají dát stejné hlavičky) takto:

```powershell
C:\ProgramData\anaconda3\python.exe -I tools\vs_data\gen_data.py --no-rom --out src\synth\prophetvs\picofacevs\provs\gen --roms out\prophetvs\noroms
```

`gen_pvm.py` (části Behringer Pro VS Mini) se nepoužívá; `provs/gen/pvm_state.h`
je jeho výstup bez dat (`PROVS_HAS_PVM 0`).

## Banky a programy

- Vlastní banka **„ACRSynth“** (`LoadFactory`): 16 vlastních programů (`prophetvscore.cpp`,
  tabulka `Programs`), každý jako změny init programu enginu. Vlny vybrané
  podle přehledu `tests/prophetvs/vs_wave_survey.py` (těžiště spektra, liché
  harmonické): VS Brass, VectPad (obálka mixu krouží A → B → C → D tam a zpět),
  Glass, SynBass, Strings, Organ, E Piano, Sweeper (dvě LFO na osy mixu),
  Choir, Pluck, SoloLead (unison 4, glide), WaveSeq (rychlá smyčka obálky
  mixu se skokem), TubeBell, Wind (šum, rezonance, LFO na filtr), Harpsi, Init.
- Další banky = soubory `*.syx`, které obal předá do `LoadBank`.
  Banka se načte do statické banky enginu (`Engine::loadVsSysex`); jednotlivé
  programy `F0 01 0A nn` doplní sloty (prázdné sloty před nimi = init
  program). Dump vln `F0 01 0A 7F` ve stejném souboru nahraje vlny 0–31 a hned
  spočítá jejich mip úrovně. Soubor bez programů VS → chyba v logu a zpět
  vlastní banka.
- Linked program Split / Double (pole 61) se bere z aktuální banky.

## Knoby

Program se hraje z kopie polí; knob mění kopii relativně k uloženému programu
(`(hodnota − 64) · 99 / 63`, omezeno 0–99) a `Engine::setVsProgram` ji
přemapuje bez přerušení hlasů. Program change knoby vrátí na 64.

| CC | Pole programu |
|---|---|
| 74 / 71 / 79 | cutoff (12) / rezonance (13) / hloubka obálky filtru (14) |
| 73 | rate 1 obálky zesilovače (19) |
| 72 | rate 4 zesilovače (22) i filtru (33) |
| 18 | rates 1–3 obálky mixu (42–44) |
| 76 | rychlost LFO 1 a 2 (17, 18) |
| 93 | hloubka chorusu (68); nad středem zapne chorus (66 = 3), pokud byl vypnutý |
| 5 | glide (65) |

Joystick (CC 16 / 17) jde přímo do `Engine::setJoystick` a přičítá se k obálce
mixu (není součástí programu, jako panel VS).

## Úrovně a zátěž

- Výstup enginu (gain 0,7 jako PicoFaceVS při hlasitosti 80) je bez dalšího
  zesílení: akord 4 not ve vlastních programech má špičku −4 až −14 dBFS,
  `CC 7` = 100 (výchozí) dává × 100/127. Gain, master volume a soft limiter
  přidává obal.
- 8 hlasů: 2,5–4,5 % reálného času na PC (48 kHz, host test). PicoFaceVS na
  RP2350 (Cortex-M33, 150 MHz) uvádí 67 % při 44,1 kHz. **Odhad Pi 3: 25–40 %
  jednoho jádra** – neověřeno.
- Flush-to-zero v `Render` (doznívající filtry vyráběly denormály).

## Rozdíly proti PicoFaceVS / VS

- Ovládání: místo panelu Pico (enkodéry, OLED, menu) MIDI a knoby. Editace programů, zápis do paměti, cartridge, Edit Waveform, MIDI režimy
  3/4, overflow, NRPN parametrů a odesílání dumpů ACRSynth nemá.
- **CC 64 = hold** (sustain pedál klávesnice); alternativní doznění VS (CC 64
  na VS) je jen na CC 69.
- Arpeggiátor engine umí, ale ACRSynth ho nezapíná (`Engine::setArp`) – TODO.
- Patche Behringer Pro VS Mini (`F0 00 20 32`) a vlny 0–31 Mini nejsou
  (potřebují firmware Mini).
- Vlny z ROM VS (přesné místo harmonické tabulky) – TODO, volitelně.
