# Přehled zvukových čipů (podle vgmrips.net)

Sepsáno 2026-12-21. Výchozí seznam je ze stránky https://vgmrips.net/packs/chips (počet packů
v závorce = kolik her / alb tam čip má, ukazuje oblíbenost). Desky a varianty (Sound Blaster, AdLib,
MoonSound, PC-9801-26K…) jsou sloučené k čipu, který obsahují.

**Pozor:** roky uvedení a příklady použití jsou z paměti, **neověřeno** – před prací na enginu
ověřit (datasheet, MAME, Wikipedia). Rok je přibližný rok prvního nasazení.

Sloupec **ACRSynth**: číslo a název enginu, kde čip už je; „návrh“ odkazuje na
`docs/RESERSE_DALSI_ENGINY.md`, oddíl 3a.

## Jak čipy dělí zvuk

| Typ | Princip | Co z toho plyne | Potřebuje data? |
|---|---|---|---|
| **PSG** (programmable sound generator) | děliče kmitočtu → obdélník, šum, někdy trojúhelník; hlasitost po krocích | typický „čtvercový“ 8bit zvuk, obálky dělá program | ne |
| **Vlnová tabulka** | krátká smyčka vzorků (16–128 kroků) v RAM čipu | libovolná barva tónu, ale statická; obálky dělá program | ne (vlny se dají napsat) |
| **FM** (frekvenční modulace) | 2 nebo 4 operátory (sinus) se navzájem modulují, vlastní obálky | kovové, zvonivé, basy, „syntezátorový“ zvuk 80. a 90. let | ne (nástroje = sada registrů) |
| **PCM / ADPCM** | přehrávání nahraných vzorků z ROM nebo RAM | realistické bicí, hlasy, nástroje | **ano** – bez vzorků nehraje |
| **Kombinované** | FM + PSG + ADPCM v jednom čipu | – | jen ADPCM část |

## 1 · PSG – obdélník a šum

| Čip | Výrobce, rok | Kanály a schopnosti | Kde | ACRSynth |
|---|---|---|---|---|
| **SN76489** (738) | Texas Instruments, ~1980 | 3 obdélníky + šum, 16 úrovní hlasitosti, žádná obálka | TI-99/4A, ColecoVision, BBC Micro, Sega SG-1000 / Master System / Game Gear / Mega Drive | 30 Chips |
| T6W28 (20) | Toshiba, 1998 | SN76489 se stereem (zvlášť levá / pravá hlasitost) | Neo Geo Pocket | nic nového |
| NCR8496 (3) | NCR, 80. léta | klon SN76489 (jiný šum) | Tandy 1000, IBM PCjr | nic nového |
| **AY-3-8910** (321) | General Instrument, 1978 | 3 obdélníky + šum, 1 hardwarová obálka (pila, trojúhelník), 2 I/O porty | ZX Spectrum 128, Amstrad CPC, MSX, Vectrex, Intellivision (AY-3-8914), arkády | 30 Chips |
| **YM2149** (83) | Yamaha, ~1983 | kompatibilní s AY, jemnější obálka (32 kroků) | Atari ST, MSX | 30 Chips |
| YMZ284 (1) | Yamaha, 90. léta | AY bez I/O portů | – | nic nového |
| **SAA1099** (4) | Philips, ~1984 | 6 obdélníků, 2 šumy, 2 obálky, stereo | SAM Coupé, Creative Music System / Game Blaster | 30 Chips |
| **Pokey** (5) | Atari, 1979 | 4 kanály, polynomické čítače (bzučivé, „rozladěné“ tóny), filtry | Atari 400/800/XL, 5200, arkády Atari | 30 Chips |
| **NES APU** (550) | Ricoh (2A03 / 2A07), 1983 | 2 obdélníky se střídou, trojúhelník, šum, DPCM (1bit vzorky) | Famicom / NES | 30 Chips |
| MMC5 (rozšíření NES) | Nintendo, ~1989 | 2 obdélníky + 8bit PCM | cartridge Famicom (Just Breed) | 30 Chips (NES+MMC5) |
| VRC6 (rozšíření NES) | Konami, ~1989 | 2 obdélníky (8 střid) + pila | Akumajō Densetsu (Castlevania III JP) | 30 Chips (NES+VRC6) |
| **Game Boy DMG** (259) | Nintendo, 1989 | 2 obdélníky (jeden se sweepem), 1 vlnový kanál 32×4 bit, šum | Game Boy, GB Color | 30 Chips |
| Mikey (5) | Epyx / Atari, 1989 | 4 kanály z posuvných registrů (LFSR) – obdélníky i „kovové“ zvuky | Atari Lynx | 30 Chips |
| PC Speaker (6) | IBM, 1981 | 1 obdélník z časovače 8253, 1 bit | IBM PC a kompatibilní | plán v Chips |
| **MSM5232** (1) | OKI, ~1983 | 8 hlasů tónového generátoru se stopami 2′/4′/8′/16′ a obálkami – zvuk elektronických varhan | arkády Taito | 30 Chips (MSM5232) |

## 2 · Vlnová tabulka

| Čip | Výrobce, rok | Kanály a schopnosti | Kde | ACRSynth |
|---|---|---|---|---|
| **HuC6280** (247) | Hudson / NEC, 1987 | 6 kanálů, vlna 32×5 bit, DDA (přímé vzorky), LFO, šum na 2 kanálech | PC Engine / TurboGrafx-16 | 30 Chips |
| **K051649 SCC** (26) | Konami, 1987 | 5 kanálů, vlna 32×8 bit (kanál 4 a 5 sdílejí vlnu) | cartridge MSX (Nemesis 2, Space Manbow) | 30 Chips |
| SCC-I K052539 (12 + 9) | Konami, 1988 | SCC se samostatnou vlnou pro všech 5 kanálů | Snatcher, SD Snatcher (Sound Cartridge) | 30 Chips (port SCC+) |
| FDS (28) | Nintendo, 1986 | 1 kanál, vlna 64×6 bit + modulační jednotka | Famicom Disk System | 30 Chips (NES+FDS) |
| N163 (rozšíření NES) | Namco, ~1990 | 1–8 kanálů vlnových tabulek ze 128 B RAM | cartridge Namco (Megami Tensei II, Rolling Thunder) | 30 Chips (NES+N163) |
| **K005289** (2) | Konami, 1985 | 2 kanály, 32krokové vlny ze 4bit PROM | Bubble System (Gradius, TwinBee arkády) | 30 Chips (K005289) |
| WonderSwan (15 + 1) | Bandai, 1999 | 4 kanály vln 32×4 bit, sweep, šum, PCM hlas | WonderSwan / Color | 30 Chips |
| VSU-VUE (18) | Nintendo, 1995 | 5 vlnových kanálů 32×6 bit + šum, sweep a modulace | Virtual Boy | 30 Chips |
| **X1-010** (20) | Seta, ~1987 | 16 kanálů: vlna 128 B + obálka, nebo 8bit PCM z ROM | arkády Seta / Allumer | 30 Chips (X1-010, vlnový režim) |
| **ES5503 DOC** (11) | Ensoniq, 1986 | 32 oscilátorů, vlny libovolné délky ze 64–128 KB RAM | Apple IIGS, Ensoniq Mirage, ESQ-1 | 30 Chips (ES5503 DOC) |

## 3 · FM

### OPL – 2 operátory (Yamaha)

| Čip | Rok | Kanály a schopnosti | Kde | ACRSynth |
|---|---|---|---|---|
| **YM3526 OPL** (24) | ~1984 | 9 kanálů 2op (nebo 6 + 5 bicích), jen sinus | arkády, C64 Sound Expander | 26 FM Chips |
| **Y8950 MSX-AUDIO** (19 + 1) | ~1985 | OPL + ADPCM vzorkování (4 bit) | Philips Music Module, Panasonic MSX-AUDIO | 26 FM Chips (bez ADPCM) |
| **YM3812 OPL2** (248, AdLib, Sound Blaster) | ~1985 | OPL + 4 vlny (půlsinus, abs-sinus, pulz) | AdLib (1987), Sound Blaster (1989), arkády | 28 OPL3 (OPL2 je podmnožina OPL3) |
| **YMF262 OPL3** (47, SB Pro 2 / SB16) | ~1990 | 18 kanálů 2op nebo 6 × 4op + 6 × 2op, 8 vln, stereo | Sound Blaster Pro 2, SB16, PC karty 90. let | 28 OPL3 |
| **YMF278B OPL4** (21, MoonSound) | ~1994 | OPL3 + 24 kanálů PCM vlnové tabulky (ROM YRW801 2 MB, RAM) | MoonSound (MSX), karty PC, arkády | FM část = 28 OPL3; PCM potřebuje ROM |
| **YM2413 OPLL** (66) | 1986 | 9 kanálů 2op, 15 pevných nástrojů + 1 vlastní, bicí | MSX-MUSIC, Master System FM (JP) | 26 FM Chips |
| VRC7 (1) | Konami, 1991 | odvozený z OPLL: 6 kanálů, jiné pevné nástroje | Lagrange Point (Famicom) | ne (jen 1 hra) |

### OPN / OPM – 4 operátory (Yamaha)

| Čip | Rok | Kanály a schopnosti | Kde | ACRSynth |
|---|---|---|---|---|
| **YM2151 OPM** (602) | ~1983 | 8 kanálů 4op, LFO, šum, stereo | Sharp X1 / X68000, arkády (Capcom CPS1, Sega System 16, Konami), Yamaha DX21 | 26 FM Chips |
| **YM2203 OPN** (425, PC-9801-26K) | ~1985 | 3 kanály 4op + SSG (AY uvnitř) | NEC PC-88 / PC-98, arkády | 26 FM Chips |
| **YM2608 OPNA** (118) | ~1987 | 6 kanálů 4op + SSG + 6 bicích z ROM + ADPCM-B, stereo | NEC PC-98 (PC-9801-86), PC-88VA | 26 FM Chips (ROM bicích) |
| **YM2610 / YM2610B OPNB** (171 / 31) | ~1988 | 4 (B: 6) kanály 4op + SSG + 6 × ADPCM-A + ADPCM-B ze vzorkové ROM | SNK Neo Geo (1990), arkády Taito (B) | 26 FM Chips (ADPCM-A sada bicích) |
| **YM2612 OPN2** (825) | 1988 | 6 kanálů 4op, stereo, kanál 6 jako 8bit DAC | Sega Mega Drive / Genesis, FM Towns | 26 FM Chips |
| YM3438 OPN2C (70) | ~1990 | CMOS verze YM2612 (čistší, bez „ladder“ zkreslení) | Mega Drive 2, System C-2 | 26 FM Chips |
| **YMF271 OPX** (20) | ~1994 | 48 slotů FM (12 skupin 4op) + PCM z ROM | arkády Jaleco, Seta, Seibu SPI | 26 FM Chips (jen FM, bez PCM z ROM; hotovo 2026-12-23) |

## 4 · PCM / ADPCM – přehrávače vzorků

Bez vzorků nehrají. Vzorky z ROM her nejsou volně šiřitelné. Návrh pro ACRSynth: engine
„arkádový lo-fi sampler“, který zakóduje vlastní vzorky uživatele formátem čipu (viz rešerše 3a).
Hotovo 2026-12-23: engine **58 ADPCM** hraje vzorkové ROM her uživatele na čipech OKIM6295,
uPD7759, MSM5205, MSM6258, YMZ280B, K053260 a SegaPCM (`docs/README_ADPCM.md`).
RAM čipy (RF5C68, SNES S-DSP) jdou krmit vlastními vzorky přímo.

| Čip | Výrobce, rok | Kanály a formát | Kde | ACRSynth |
|---|---|---|---|---|
| **OKIM6295 / MSM6295** (191 + 4) | OKI, ~1988 | 4 kanály 4bit ADPCM, 256 KB ROM s tabulkou frází, ~7–16 kHz | Capcom CPS1, stovky arkád 90. let | **hotovo 2026-12-23** (58 ADPCM) |
| **MSM5205** (11) | OKI, ~1983 | 1 kanál 4bit ADPCM, data posílá CPU | arkády 80. let (Double Dragon) | **hotovo 2026-12-23** (58 ADPCM) |
| **OKIM6258 / MSM6258** (152 + 15) | OKI, ~1987 | 1 kanál 4bit ADPCM | Sharp X68000, arkády | **hotovo 2026-12-23** (58 ADPCM) |
| **uPD7759** (19) | NEC, ~1987 | 1 kanál ADPCM, vlastní řazení vzorků z ROM nebo proud dat | Sega System 16 (hlasy), Sega Pico | **hotovo 2026-12-23** (58 ADPCM) |
| **RF5C68 / RF5C164** (43 / 17) | Ricoh, ~1989 / 1991 | 8 kanálů 8bit PCM z 64 KB RAM, smyčky, stereo | FM Towns, Sega System 18, Mega-CD (RF5C164) | 30 Chips (RF5C164, vygenerované vlny) |
| **SegaPCM** (21) | Sega, ~1985 | 16 kanálů 8bit PCM z ROM | Out Run, Space Harrier, After Burner | **hotovo 2026-12-23** (58 ADPCM) |
| YMW258 MultiPCM (10) | Yamaha / Sega, ~1992 | 28 kanálů PCM z ROM | Sega Model 1 (Virtua Racing) | ne (velká ROM nástrojů) |
| **C140 / C219** (29 / 11) | Namco, 1987 / ~1992 | 24 / 16 kanálů 8bit PCM (C219 s kompandingem) | Namco System 2, NA-1/NA-2 | **návrh** (sampler) |
| C352 (56) | Namco, ~1993 | 32 kanálů PCM / μ-law, 4 výstupy | Namco System 11/12/22 | později |
| K007232 (12) | Konami, ~1987 | 2 kanály 7bit PCM | arkády Konami 80. let | **návrh** (sampler) |
| **K053260** (14) | Konami, ~1989 | 4 kanály 8bit PCM / 4bit ADPCM, stereo | TMNT, The Simpsons, Sunset Riders | **hotovo 2026-12-23** (58 ADPCM) |
| K054539 (32) | Konami, ~1993 | 8 kanálů PCM / ADPCM, dozvuk v RAM | Xexex, Lethal Enforcers | později |
| **QSound** (47) | Capcom, ~1991 | DSP16A: 16 kanálů PCM + 3D prostorový efekt | Capcom CPS1.5, CPS2 (Street Fighter Alpha) | později (velká práce) |
| **YMZ280B** (23) | Yamaha, ~1993 | 8 kanálů 4bit ADPCM / 8/16bit PCM, až 16 MB ROM | arkády Cave, Psikyo | **hotovo 2026-12-23** (58 ADPCM) |
| GA20 (11) | Irem, ~1991 | 4 kanály 8bit PCM | Irem M92 / M107 | **návrh** (sampler) |
| PWM (11) | Sega, 1994 | 2 kanály PWM DAC (vzorky z CPU) | Sega 32X | ne (triviální DAC) |
| DAC (13) | – | přímý zápis vzorků procesorem | různé | ne |

## 5 · Další čipy v ACRSynth (na vgmrips nejsou nebo jsou jinde)

| Čip | Typ | ACRSynth |
|---|---|---|
| SID 6581 / 8580 (MOS, 1982) | PSG s analogovým filtrem | 31 SID |
| Paula (Amiga, 1985) | 4 kanály 8bit PCM z RAM | 46 Paula |
| S-DSP (Sony, 1990) | 8 kanálů BRR vzorků z 64 KB RAM + echo | 50 SNES |
| SP0256, Votrax SC-01, TMS5220/5100, MEA 8000 | řečové syntezátory | 49 Speech |
| EMU8000 (AWE32), GF1 (GUS) | PCM wavetable karty PC | 44 AWE32, 45 GUS |
