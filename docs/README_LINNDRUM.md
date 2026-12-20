# LinnDrum – Linn LM-2 LinnDrum (1982) v ACRSynth

Engine 47 (`linndrum`, SysEx `F0 7D 03 2F F7`). Uživatelský popis (soubory na
SD, tlačítka, MIDI, nastavení) je v `README_ACRSynth.md`, kapitola 47; tady je
vnitřní popis pro další vývoj.

## Soubory

| Soubor | Co dělá |
|---|---|
| `src/synth/linndrum/linndrumaudio.cpp`, `include/synth/linndrum/linndrumaudio.h` | `CLinnDrumAudio`: port zvukové části MAME `linndrum_audio_device` (jádra hlasů, DAC, VCF, VCA, mixpult) |
| `src/synth/linndrum/linndrumcore.cpp`, `include/synth/linndrum/linndrumcore.h` | `CLinnDrumCore`: vlastní MIDI vrstva (noty → zápisy latchů, kity, CC), tabulka EPROM s CRC |
| `src/synth/linndrumsynth.cpp`, `include/synth/linndrumsynth.h` | `CLinnDrumSynth : CSynthBase`: načtení EPROM ze SD, preset = kit, LCD, zátěž, limiter |
| `tests/linndrum/` | host test (`run_linndrum_test.ps1`), deník `TESTS_LINNDRUM.md` |
| `sdcard/linndrum/README.txt` | seznam EPROM (názvy a CRC z MAME `ROM_START`); EPROM se do gitu nedávají |
| `archive/src/mame/mame-148ff819…/` | originály z MAME (linndrum.cpp, dac76, cem3320, cem3360, va_eg, flt_rc, rescap.h) |

## Původ kódu

MAME `src/mame/linn/linndrum.cpp` (BSD-3-Clause, autor m1macrophage, v MAME
označený „imperfect sound“), commit `148ff819fe7d13dde7a208f65566f4e747b5f3c5`.
Převzatá je jen zvuková část (`linndrum_audio_device`) přepsaná do jedné třídy
bez rámce MAME (`sound_stream`, netlist zařízení `dac76`, `cem3320`, `cem3360`,
`va_rc_eg`, `filter_rc`); hodnoty součástek a vzorce jsou z MAME, viz
komentáře (anglicky, převzatý kód). Firmware (Z80, sekvencer, tlačítka panelu)
se neemuluje: firmware jen zapisuje latche na 0x1F85–0x1F8F, MIDI vrstva je
zapisuje přímo – proto engine nepotřebuje firmware EPROM.

## Zvuková část (CLinnDrumAudio)

- **Mux hlasy (8):** tamburína, cabasa, tleskání, kravský zvon, basový buben,
  hi-hat, ride, crash sdílejí jeden takt 74LS627: f/(8×4), výchozí trimr 25 →
  ~24 836 Hz. Latch: bit 0 = hraje, bit 1 = plná hlasitost (jinak dělič R60/R62
  ×0,2551, kromě tleskání a zvonu), bit 2 = otevřený hi-hat.
- **Snare / sidestick:** vlastní takt 8–80 kHz (knob SNARE, výchozí ~23 286 Hz);
  Iref DAC z datových bitů 2/3 (3 úrovně hlasitosti), za DAC RC dolní propust
  23,7 kHz.
- **Tomy / kongy:** 5 výšek (variace 0 = LowConga, 1 = HiConga, 4/5/6 =
  Low/Mid/HiToms, `bitswap<3>(d,1,3,2)`), filtr CEM3320 řízený obálkou.
- **DAC-76 (companding):** znaménko bit 7, akord bity 6–4, krok bity 3–0,
  `level[]={0,33,99,231,495,1023,2079,4191}`, `out=level+krok*(2<<akord)`,
  /8031; napětí ×3,8×2490 Ω×Iref.
- **VCF (bass, tomy):** obálka nabíjení přes 10k‖1M na 4,95 V, držení po dobu
  555 (1,1×510k×0,01 µF = 5,61 ms), vybíjení přes 1M s 0,1 µF; CV a mezní
  kmitočet podle MAME (bass: Rout 18k, 150 pF, trimr 29; tomy: 10k, 330 pF,
  trimr 13).
- **Hi-hat:** VCA CEM3360 `gain=clamp(v*0,549,0,1,93)/1,93`, obálka 1 µF,
  držení 5,61 ms; otevřený doznívá přes 1M, zavřený přes 1M‖(10k+125+decay·100k).
  Zavřený hi-hat dusí otevřený (stejné jádro).
- **Mixpult:** 15 kanálů podle MAME `update_volume_and_pan` (audio potenciometr
  A2, předřadné odpory), DC blok 10 µF na kanál, výstupní dolní propust
  15,9 kHz, master audio pot ×0,2. Pan v MAME 0 = vpravo, naše API 0 = vlevo.

**Zjednodušení proti MAME:** mezi hodnotami DAC lineární interpolace (MAME
drží hodnotu – zero-order hold – a převzorkuje); CEM3320 jako 4pólový TPT
filtr s tanh na vstupu (drive 1/5) místo `va_vcf`; klik metronomu a pípání
vynechané. Kmitočty taktů (rate) jsou přesně podle MAME.

## MIDI vrstva (CLinnDrumCore)

- **Nota → zvuk:** kit 0/1 = GM mapa 35–70 (`GMMap`), kit 2 = tlačítka panelu
  od noty 36 (23 zvuků). Velocity < 64 → tišší varianta (`Bass 2`, `Ride 2`…
  = latch bez bitu 1); virbl má 3 úrovně (≥ 96 / ≥ 48 / méně = Iref).
  Spojité škálování velocity záměrně není – originál ho nemá.
- **Úder:** latch nejdřív 0 (zastaví hlas, vynuluje čítač), pak data se
  strobe – opakovaný úder začne vzorek od začátku.
- **Kanál:** `channel` (výchozí 10, 0 = všechny) pro noty, program change
  (kit) a CC 7 / CC 120. CC 102–109 (trimry), 110–117 (skupiny mixpultu) a
  118 (master) platí na všech kanálech.
- **Předpoklad:** „1“ na panelu (Bass 1, Ride 1…) je hlasitější varianta
  (bit 1 = plná hlasitost); firmware jsme neověřovali.

## Načtení EPROM (CLinnDrumSynth)

Jeden blok 124 KB (12 oblastí za sebou), 31 souborů po 4 KB podle jmen v MAME.
Chybí-li některý z 28 dumpnutých → `Missing LinnDrum ROMs` (log vypíše které).
Jiné CRC32 = varování, soubor se použije. `cbsa.u26`, `clps.u27`, `bass.u29`
nemají v MAME dump (NO_DUMP) – bez nich zvuk mlčí, s nimi se použijí.

## Zátěž

Host test: všech 10 jader hlasů naplno, 10 s výstupu = 2,1 % jednoho jádra PC
(48 kHz). Pi 3 je proti PC (gcc -O2, x86-64) asi 7–15× pomalejší (jako u dalších enginů) →
**odhad Pi 3 ~15–30 % jádra** při všech hlasech najednou, typicky (2–4 hlasy)
pod 15 %. Většinu času berou dva VCF (4pólový filtr s tanh) a 15 kanálů mixu
s DC blokem; nečinné VCF se přeskočí. Ověřit z logu „Render load …“.
