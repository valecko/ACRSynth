# GUS – Gravis UltraSound (GF1 a InterWave) v ACRSynth

Engine 45 (`gus`, SysEx `F0 7D 03 2D F7`). Uživatelský popis (soubory na SD,
tlačítka, MIDI, nastavení) je v `README_ACRSynth.md`, kapitola 45; tady je
vnitřní popis pro další vývoj.

## Soubory

| Soubor | Co dělá |
|---|---|
| `src/synth/gus/gf1/gf1.c/.h` | převzatý kód (86Box `397e850f`, GPL-2.0+): syntéza hlasů GF1 a InterWave ze `snd_gus.c` |
| `src/synth/gus/guspatch.cpp`, `include/synth/gus/guspatch.h` | `CGusPatchSet`: parser patchů GF1PATCH110 a sad (`ultrasnd.ini`, TiMidity `.cfg`) |
| `src/synth/gus/guscore.cpp`, `include/synth/gus/guscore.h` | `CGusCore`: GM přehrávač nad čipem (GF1 / InterWave), správa RAM 1 / 8 MB, LFO, převzorkování |
| `src/synth/gussynth.cpp`, `include/synth/gussynth.h` | `CGusSynth : CSynthBase`: varianty (sady × čip), presety, LCD, zátěž, limiter |
| `tests/gus/` | host test se syntetickými patchi (`run_gus_test.ps1`), kontrola překladu pro Pi (`check_aarch64.sh`) |
| `sdcard/gus/README.txt` | co patří na SD kartu (patche se do gitu nedávají) |

## Čip GF1 (z 86Boxu)

Z `snd_gus.c` je jen syntéza hlasů: zápis a čtení registrů přes porty 0x302
(hlas), 0x303 (registr), 0x304/0x305 (data), `gus_poll_wave` jako
`gf1_poll_wave` (jeden vzorek čipu → `out_l/out_r`). Vypuštěno: ISA, DMA, IRQ
(včetně IRQ konce vlny), časovače AdLib, MIDI UART, kodek GUS MAX / InterWave,
PnP, LMC (přístup do paměti přes porty – přehrávač zapisuje do RAM přímo).

Úpravy (komentáře `ACRSynth:`):
- 16bitové vzorky se čtou celé (86Box bere jen horní bajt), 8bitové se posunou
  `<< 8` – úroveň zůstává stejná, šum o 48 dB nižší.
- Hlasitost (`vol16bit`) a panorama v `double`, bez ořezu na hlas.
- Smyčka přes hlasy jen do aktivního počtu `voices` (registr 0x0E).
- InterWave: opravy chyb 86Boxu v LFO (priorita `&` / `>>` u bitů řízení,
  měřítko výstupu, záporné LFO hlasitosti, rampa hloubky končící přesně na
  cíli), u-law vrací 16bitovou hodnotu, ROM jen v rozšířeném režimu – viz
  hlavička `gf1.c`.

Registry, které přehrávač používá: 0x00 řízení hlasu (stop, 16 bitů, smyčka,
obousměrná), 0x01 FC (krok = FC/1024 vzorku na vzorek čipu, max. 32767), 0x02–
0x05 začátek / konec smyčky, 0x0A/0x0B aktuální adresa, 0x06–0x09 a 0x0D rampa
hlasitosti, 0x0C panorama (0–15), 0x0E počet hlasů, 0x4C reset. Kmitočet čipu je
`gusfreqs[voices-14]` (14 → 44 100 Hz, 24 → 25 725 Hz, 32 → 19 293 Hz).

## InterWave (AMD AM78C201, GUS PnP)

Varianta `IW <sada>` (za variantami GF1, nebo `[gus] interwave = on` při startu).
Stejný `gf1_t` s `interwave = 1` (v 86Boxu `type == GUS_INTERWAVE`); po resetu
je čip v režimu GF1, přehrávač zapne rozšířený režim registrem 0x19 = 0x03
(rozšířený režim + LFO).

| Registr | InterWave |
|---|---|
| 0x02–0x05, 0x0A/0x0B | adresy o 2 bity delší (24bitová adresa, 16bitová data lineárně: adresa ve vzorcích × 2, bez bank 256 kB) |
| 0x10 | horní bity adresy (bity 31–32 pro začátek, konec i aktuální najednou) |
| 0x0C / 0x13 | v režimu hlasu 0x20: útlum pravého / levého kanálu (12 bitů v bitech 15–4, 0,0235 dB na krok) |
| 0x1B / 0x1C | cílový útlum P / L – čip k němu jde o 1 krok za vzorek (plynulé panorama) |
| 0x15 | režim hlasu: 0x80 ROM, 0x40 u-law, 0x20 panorama útlumem, 0x02 vypnutý hlas |
| 0x17 / 0x18 | výstup LFO kmitočtu / hlasitosti (±127, přičte se k FC / k hlasitosti po 4 krocích) |
| 0x19 | globální režim: bit 0 rozšířený režim, bit 1 LFO |
| 0x1A | adresa tabulky LFO / 1 kB (32 hlasů × 2 LFO × 16 B) |
| 0x11/0x12, 0x14, 0x16, 0x1D | efektové adresy, akumulátory a hlasitost – jen se ukládají (86Box efektové hlasy nepočítá) |

V rozšířeném režimu čip běží vždy na **44,1 kHz** bez ohledu na počet hlasů.

**LFO** (tabulka v RAM, pro každý hlas 16 B hlasitost + 16 B kmitočet): +0 řízení
(bit 15 zapnuto, 14 výběr sady, 13 posun, 12 inverze, bity 10–0 krok fáze), +2
cílová hloubka / 32, +3 krok hloubky, +8/+12 fáze, +10/+14 hloubka (13 bitů).
Čip počítá jedno LFO za vzorek (každé 1× za 64 vzorků → kmitočet = krok ·
0,0105 Hz) a rampu hloubky jednoho LFO každých 8 vzorků (každá 1× za 512
vzorků). Výstup = trojúhelník (14 bitů) · hloubka >> 20.

Přehrávač v režimu InterWave:
- vždy 32 hlasů (`voices` platí jen pro GF1), RAM **8 MB** (poslední 1 kB =
  LFO); 8bitový vzorek nesmí přes hranici 4 MB (registr 0x10 je společný),
  16bitový nemá omezení banky;
- panorama se stálým výkonem z hodnoty 0–127 (balance patche 0–15): útlum L/P
  = −20·log10(cos / sin), střed −3 dB na kanál, výstup proto ×√2 (úroveň jako
  GF1, test −0,6 dB); CC 10 během noty jen cílové registry → plynule;
- vibrato (patch, CC 1) a tremolo z LFO čipu: krok fáze = rate/38 Hz, sweep =
  rampa hloubky od nuly; hloubka vibrata = 64 · ΔFC (přepočítá se se změnou
  FC – pitch bend), tremolo souměrně kolem úrovně obálky (rozkmit jako
  TiMidity, ale nahoru i dolů) a i během obálky;
- obálky jako u GF1 (rampy registru 0x06), ale při 44,1 kHz, tedy stejně
  rychle jako GF1 se 14 hlasy.

**Hotovo:** rozšířený režim čipu podle 86Boxu (registry, adresy, 44,1 kHz,
LFO, panorama útlumem, ROM a u-law hlasy), varianta `IW` s patchi `.pat`.
**Nehotovo:** ovladačové sady InterWave `.FFF`/`.DAT` a GM sada z ROM
`IWROM.BIN` – formát FFFF (chunky programů, vrstev, obálek a vln) ani
rozložení ROM nejsou v archivu (86Box je nemá, je potřeba dokumentace
InterWave SDK nebo zdroj např. ALSA `iwffff`). Čip ROM hlasy umí (test se
syntetickou ROM), přehrávač ROM nenačítá. Efektové hlasy (dozvuk / chorus
InterWave) 86Box nemá. Viz `TODO_GUS.md`.

## Patche a sady

- **GF1PATCH110:** hlavička 129 B, nástroj 63 B, vrstva 47 B, vzorek 96 B + data.
  Vzorek: délka a smyčka v bajtech (zlomky v bajtu 7), kmitočet vzorku, rozsah
  a kořen v mHz, balance, 6 rychlostí a 6 offsetů obálky, tremolo a vibrato
  (sweep / rate / depth), režimy (16 bitů, bez znaménka, smyčka, obousměrná,
  obrácená, sustain, obálka, clamped), scale freq / factor.
- **Pravidla TiMidity 0.2i:** smyčka → sustain; bicí bez smyčky a obálky
  (kromě `keep=`); bez smyčky → bez obálky; samé rychlosti 0x3F („??????“) nebo
  offset 5 ≥ 100 → bez obálky; obrácený vzorek se otočí; bez `amp=` se
  normalizuje na špičku (jen sady `.cfg`, `ultrasnd.ini` ne).
- **Sady:** `ultrasnd.ini` (`[Melodic Patches]` / `[Drum Patches]`, `N=jméno`,
  patche ve složce sady nebo v `midi/`) a TiMidity `.cfg` (`dir`, `source`,
  `bank 0`, `drumset 0`, volby `amp`, `pan`, `note`, `keep`, `strip`). Formát
  se pozná podle `[` na začátku řádku.

## GM přehrávač

- Obálka: body 0–2 náběh / pokles / sustain (bod 2 se drží, pokud má vzorek
  sustain), uvolnění = body 3–5; každý bod je rampa čipu (rychlost = bajt z
  patche do registru 0x06, cíl = offset × 16 + dB / 0,0235). Bez obálky
  note-off ukončí smyčku a vzorek dohraje.
- Úroveň: dB = gain sady − 6 dB rezerva + 40·log10 (velocity, CC 7, CC 11) +
  20·log10 master; výstup ×7/32768 (+17 dB, demo s freepats má RMS jako AWE32),
  pak `[gus] gain` a měkký limiter.
- Řízení každých 32 vzorků čipu (jako přerušení časovače ovladače): konec
  vzorku, další bod obálky, vibrato (patch + CC 1 do 50 centů, 5,5 Hz) a
  tremolo (při stojící rampě).
- Hlasy: volný hlas, jinak se krade uvolněný, pak nejtišší / nejstarší. Stejná
  nota na kanálu uvolní předchozí (TiMidity).
- **RAM 1 MB:** do RAM se nahrávají **jednotlivé vzorky** (zarovnané na 32 B),
  ne celé patche jako ovladač Gravis – patche freepats mají až 2,3 MB (9 z 72
  je větších než 1 MB), jedna nota ale potřebuje jen svůj vzorek. 16bitový
  vzorek nesmí přes hranici banky 256 kB (delší se při načtení převede na 8
  bitů). Vzorek se nahraje při note-on, při program change celý patch, pokud se
  vejde; když není místo, uvolní se nejdéle nepoužitý vzorek, který nehraje.

## Testy

`tests/gus/run_gus_test.ps1` (Docker `mt32pi-build`; části 1–4 GF1, 5 InterWave,
6 čip InterWave přímo), `tests/gus/check_aarch64.sh` (překlad pro Pi), deník
`TESTS_GUS.md`.
