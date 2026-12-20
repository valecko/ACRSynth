# SNES – Super Nintendo S-DSP (vzorky BRR v 64 KB) v ACRSynth

Engine 50 (`snes`, SysEx `F0 7D 03 32 F7`). Uživatelský popis (soubory na SD,
tlačítka, MIDI, nastavení) je v `README_ACRSynth.md`, kapitola 50; tady je
vnitřní popis pro další vývoj.

## Soubory

| Soubor | Co dělá |
|---|---|
| `src/synth/snes/spc_dsp/` | **převzatý** S-DSP z blargg snes_spc 0.9.0 (`SPC_DSP.cpp/.h`, `blargg_*.h`, `license.txt`), beze změn |
| `src/synth/snes/snesdsp.cpp` | překlad `SPC_DSP.cpp` s `SPC_NO_COPY_STATE_FUNCS` (bez ukládání stavu, to potřebuje SPC700) |
| `src/synth/snes/brr.cpp`, `include/synth/snes/brr.h` | `SnesBrr`: kodér BRR (filtry 0–3, posuny 0–12, hledání nejmenší chyby) a bit-exaktní dekodér jako čip |
| `src/synth/snes/snesbank.cpp`, `include/synth/snes/snesbank.h` | `CSnesBank`: obsah 64 KB ARAM (adresář, vzorky BRR, místo pro echo), nástroje GM; vestavěná sada a převod SoundFontu |
| `src/synth/snes/snescore.cpp`, `include/synth/snes/snescore.h` | `CSnesCore`: MIDI přehrávač nad `SPC_DSP` (8 hlasů, obálky, výška, echo), převzorkování 32 kHz → výstup |
| `src/synth/snessynth.cpp`, `include/synth/snessynth.h` | `CSnesSynth : CSynthBase`: varianty (vestavěná sada, SoundFonty), presety (programy GM), LCD, zátěž, limiter |
| `tests/snes/` | host test (`run_snes_test.ps1`), deník `TESTS_SNES.md` |
| `sdcard/snes/README.txt` | co patří na SD kartu (SoundFonty se do gitu nedávají) |

Parser SoundFontu je sdílený s enginem AWE32 (`src/synth/awe32/sf2bank.cpp`,
`CSf2Bank`) – SNES ho jen používá, nemění.

## Původ kódu

S-DSP je **blargg snes_spc 0.9.0** (Shay Green, LGPL-2.1+), přesná varianta
`SPC_DSP` (ne „fast DSP“). Originál ze slack.net/~ant už není dostupný ani
ve Wayback Machine; archiv je ZIP commitu `ec8ee2b` („Initial import
v0.9.0“) z GitHubu `blarggs-audio-libraries/snes_spc`, uložený
v `archive/src/snes_spc/` (README tam). Kopie v `src/synth/snes/spc_dsp/` je
beze změny. Procesor SPC700 (`SNES_SPC`, `SPC_CPU`) se nepoužívá: registry DSP
zapisuje přímo `CSnesCore`, ARAM (64 KB) patří enginu.

## Jak to funguje

**Čip:** `SPC_DSP::init(ram)`, pak `load(regs)` s vlastními vynulovanými
registry (stav po resetu v `SPC_DSP` má KON = 0xD1 a FLG = 0xE0) – MVOL 127,
DIR = 0x01 (adresář na 0x0100), ESA podle banky, FLG = 0. Čip se pouští po
32 vzorcích (`run(32 × 32 taktů)`), výstup 16 bitů stereo 32 kHz, převzorkování
Hermite na kmitočet výstupu.

**Rozložení ARAM:** 0x0000–0x00FF nevyužito, 0x0100 adresář (64 položek po
4 B: start, smyčka), od 0x0200 vzorky BRR, na konci echo buffer
(`echo_delay` × 2 KB, EDL 0 → 0x100 B na 0xFF00). Echo se rezervuje podle
`[snes] echo_delay` (výchozí 4 = 64 ms / 8 KB, vzorky mají 56 832 B); CC 80
může echo jen zkrátit.

**Strategie 64 KB (převod SoundFontu):**
1. **Jeden vzorek na rodinu GM** (16 rodin po 8 programech, reprezentant
   např. program 1 piano na C4, 25 kytara, 41 housle na A4 …) a **11 skupin
   bicích** (kopák, snare, rimshot, tlesk, tomy, hi-hat zavřený / otevřený,
   crash, ride, tamburína, kravský zvonec). Všechny programy rodiny sdílejí
   vzorek, ale mají vlastní obálku (ADSR z generátorů SF2), hlasitost
   (attenuation) a název z SoundFontu. Tomy se ladí podle klávesy, ostatní
   bicí hrají svou notu. Chybějící skupiny bicích doplní syntetické.
2. **Hledání vzorku:** preset banky 0 (jinak jakékoli melodické banky), bicí
   banka 128; region nejbližší ke klávese a velocity reprezentanta; stejné
   vzorky (vzorek, start, konec) se sdílejí.
3. **Limity zmenšované, dokud se vše nevejde:** max. kmitočet 32 kHz
   (× 0,94 až na 4 kHz), část před smyčkou 1,0 s, smyčka 0,5 s, vzorek bez
   smyčky 1,0 s (× 0,9). Odhad velikosti bez kódování (`PlanSource`), pak
   jednou převzorkování (okénkovaný sinc, Hann) a kódování.
4. **Smyčka na hranici bloku BRR:** délka smyčky zaokrouhlená na násobek 16
   vzorků úpravou kmitočtu převzorkování (výška se dorovná přes
   `nBaseNote`), začátek zarovnaný nulami na začátku vzorku. Příliš dlouhá
   část před smyčkou → nová smyčka (celé periody základního tónu, asi 40 ms)
   s prolnutím; vzorek bez smyčky se zkrátí s doznívaním přes posledních
   20 %. Vzorek bez smyčky končí tichým blokem (čip jinak umlčí hlas už
   na bloku s příznakem konce).
5. **Kodér BRR:** blok 9 B / 16 vzorků; pro každý blok všechny filtry 0–3 a
   posuny 0–12 s výběrem nejbližšího nibblu (±1), první blok a blok smyčky
   mají filtr 0 (bez historie, smyčka tak navazuje bez cvaknutí).

Výsledky na testovacích SoundFontech (sada se vejde vždy, viz
`TESTS_SNES.md`): 25–27 vzorků, 53–54 KB z 56,8 KB, nejvyšší kmitočet podle
velikosti SoundFontu 8,8–33,6 kHz, převod 0,3–0,7 s na PC.

**Vestavěná sada:** 10 jednoperiodových vln (64 vzorků, 32 kHz, frekvenčně
omezené: pila, obdélník, puls 25 %, trojúhelník, sinus, varhany, žestě,
plátky, flétna, bas) s obálkou podle rodiny, rodina „zvukové efekty“ hraje
šumový generátor čipu, bicí jsou syntetické (šum + sinus, 16 kHz).

**Přehrávač (`CSnesCore`):**
- 8 hlasů pro 16 kanálů: stejná nota / exkluzivní skupina → volný hlas →
  uvolněný s nejnižší ENVX → nejstarší.
- **Výška:** PITCH = 0x1000 × 2^((nota − nBaseNote)/12), 14 bitů; nad 0x3FFF
  se nota posune o oktávy dolů. Pitch bend (RPN 0), jemné / hrubé ladění
  (RPN 1/2), vibrato CC 1 (5,5 Hz, ±0,5 půltónu, přepočet po 1 ms).
- **Obálky:** ADSR čipu (AR, DR, SL, SR z časů SF2: útok 64 lineárních
  kroků, pokles exponenciální ≈ 1087 / perioda dB/s). Uvolnění: krátké
  KOFF (8 ms), delší přepnutím na GAIN s exponenciálním poklesem (bit 7
  ADSR1 = 0, GAIN = 0xA0 | rychlost).
- **KON / KOFF:** KOFF je trvalý registr (bit se maže před KON); KON se
  zapisuje jednou za běh čipu. Note off ve stejném bloku jako note on se
  odloží až po běhu čipu (jinak by se nota vůbec nespustila).
- Hlas je volný, když po uvolnění nebo po konci vzorku (ENDX) je ENVX = 0.
- **Hlasitost:** VOL = 56 × nástroj × velocity² × CC 7² × CC 11² (čip
  ořezává součet hlasů na 16 bitů ještě před MVOL, proto rezerva), panorama
  lineární se středem naplno.
- **Echo:** CC 91 = poslání (EON pro hlasy kanálu, EVOL = nejvyšší poslání ×
  80/127), CC 80 = EDL (0 až rezervovaná délka), CC 81 = EFB (0–112), CC 82 =
  filtr FIR (předvolby N-SPC: Flat, Lowpass, Highpass, Bandpass).
- **Šum:** NON + FLG (rychlost šumu podle noty).

## Zátěž

8 hlasů s echem (EDL 15) a vibratem: 2,6 % reálného času na PC, SoundFont
ukázky 2–4 % → **odhad Pi 3 asi 25–50 % jádra** (neověřeno). Největší
díl je přesná emulace `SPC_DSP` (8 hlasů + echo s FIR na 32 kHz). Při
nouzi je v archivu i „fast DSP“ (`fast_dsp/` snes_spc), viz TODO.

## Číslování

`TSynth::SNES` = 50. Čísla 47–49 (LinnDrum, DMX, Speech) mají enginy z jiných
větví; tady je drží **zástupci** `TSynth::Reserved47`–`Reserved49`, protože
`src/config.cpp` hlídá (static_assert), že pořadí `ENUM_SYSTEMDEFAULTSYNTH`
v `config.h` odpovídá číslům `TSynth` (Windows převádí `default_synth` číslem).
Zástupci jsou v `synth.h`, `config.h` (`reserved47`–`reserved49`, v menu ani
v cfg se nenabízejí, engine pro ně není) a v `controllermap.cpp` (prázdné
profily); test `controllermap_test.cpp` je vypíše jako „(47)“–„(49)“.

**Při sloučení** s větvemi 47–49: v `synth.h`, `config.h` a
`controllermap.cpp` nahradit řádky `Reserved47`–`Reserved49` skutečnými
enginy (ve stejném pořadí), v `controllermap_test.cpp` nahradit „(47)“–„(49)“
jejich názvy. SNES zůstává 50 (`F0 7D 03 32 F7`).
