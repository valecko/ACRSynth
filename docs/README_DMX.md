# DMX – Oberheim DMX (1981) v ACRSynth

Engine 48 (`dmx`, SysEx `F0 7D 03 30 F7`). Uživatelský popis (soubory na SD,
tlačítka, MIDI, nastavení) je v `README_ACRSynth.md`, kapitola 48; tady je
vnitřní popis pro další vývoj.

## Soubory

| Soubor | Co dělá |
|---|---|
| `src/synth/dmx/dmxaudio.cpp`, `include/synth/dmx/dmxaudio.h` | `CDmxAudio`: port zvukové části MAME `dmx_voice_card_device` (8 hlasových karet: 555, čítač 4040, DAC-76, obálka, 3× Sallen-Key) a mixu procesorové desky (`update_mix_level`) |
| `src/synth/dmx/dmxcore.cpp`, `include/synth/dmx/dmxcore.h` | `CDmxCore`: vlastní MIDI vrstva (nota → karta + režim spuštění, kity, CC), tabulka EPROM s CRC |
| `src/synth/dmxsynth.cpp`, `include/synth/dmxsynth.h` | `CDmxSynth : CSynthBase`: načtení EPROM ze SD, preset = kit, LCD, zátěž, limiter (kopie `CLinnDrumSynth`) |
| `tests/dmx/` | host test (`run_dmx_test.ps1`), kontrola aarch64, deník `TESTS_DMX.md` |
| `sdcard/dmx/README.txt` | seznam EPROM (názvy a CRC z MAME `ROM_START(obdmx)`); EPROM se do gitu nedávají |
| `archive/src/mame/mame-148ff819…/` | originály z MAME (`oberheim/dmx.cpp`, `flt_biquad.cpp/.h`; dac76, va_eg, flt_rc už od LinnDrumu) |

**Sdílené s LinnDrumem** (stejný autor v MAME, stejná stavba): tabulka DAC-76
(`CLinnDrumAudio::DecodeDac`), `CLinnDrumCore::CRC32`, kostra `CSynthBase`
(kopie), rozložení CC 102–118, schéma kitů 0/1/2 a stavba testu. Soubory
LinnDrumu se nezměnily; DMX se proto vždy linkuje s
`linndrumaudio.o` a `linndrumcore.o` (jsou v kernelu i ve Windows buildu).

## Původ kódu

MAME `src/mame/oberheim/dmx.cpp` (BSD-3-Clause, autor m1macrophage), commit
`148ff819fe7d13dde7a208f65566f4e747b5f3c5`. Převzatá je jen zvuková část
přepsaná do jedné třídy bez rámce MAME (`sound_stream`, `timer_device`,
`dac76`, `va_rc_eg`, `filter_biquad`, `filter_rc`, `mixer`); hodnoty součástek
a vzorce jsou z MAME, viz komentáře (anglicky, převzatý kód). Firmware (Z80,
sekvencer, tlačítka) se neemuluje – engine nepotřebuje firmware EPROM.

## Zvuková část (CDmxAudio)

- **8 hlasových karet:** bas, virbl, hi-hat, malé tomy, velké tomy, perkuse 1,
  perkuse 2, činel. Každá má vlastní EPROM (2732, 4 KB; činel 8× 4 KB) a je
  jednohlasá (nový úder kartu restartuje).
- **Takt 555** v neobvyklém zapojení (`compute_pitch_variations`): C2 = 3,3 nF
  → 27 179 Hz při trimru PITCH ADJ. 50 %, virbl 2,2 nF → 40 769 Hz, perkuse 2
  4,7 nF → 19 083 Hz. Trimr 0–100 % mění R1 (`t1_percent = 100 − hodnota`).
- **Spuštění TR0/TR1 → režim 1/2/3** (oba = 3). Režim volí:
  - výšku (jen tomy, CV na pinu 5 555): 1 = 36 846, 2 = 31 332, 3 = 27 179 Hz,
  - Iref DAC (hlasitost) u basu, virblu, perkusí a činelu: režim 3 = maximum
    5 V / 8,3 kΩ = 602 µA, režim 1 nejtišší; hi-hat 1 = 2 (R17 neosazený),
  - doznění (va_rc_eg na Iref, C3): bas 9,1 / 11,1 / 27,4 ms, hi-hat 12,7 ms
    v režimech 1 a 2, v režimu 3 otevřený bez doznění; tomy 56,4 ms. Časné
    doznění od 64. kroku čítače, pozdní od 1024.,
  - polovinu EPROM (`split_rom`, perkuse a činel): režim 3 první polovina,
    1 a 2 druhá (crash = prvních 16 KB činelu, ride druhých 16 KB).
- **DAC-76:** tabulka z LinnDrumu, napětí ×2,4 kΩ×3,8×Iref.
- **3× Sallen-Key dolní propust** (`opamp_sk_lphp_calc`, bilineární biquad
  s předzkreslením na fc jako `filter_biquad` v MAME): sada „low“ (~10 kHz,
  Q 0,73 / 2,1 / 7,6) pro bas, tomy a perkuse 2, „high“ (~16 kHz) pro virbl,
  hi-hat, perkuse 1 a činel. Při 48 kHz je přenos bilineárních biquadů nad
  8 kHz znatelně nižší než u analogového obvodu (viz TODO).
- **Mix:** audio potenciometr 10k (táhlo), R21 47 Ω a C10 33 µF (RC horní
  propust, R se mění s táhlem), pevné panorama `MIX_RESISTORS` (virbl a malé
  tomy / perkuse 1 vlevo, hi-hat, velké tomy a perkuse 2 vpravo, bas
  uprostřed), invertující sčítačky 27k, master audio pot ×0,04. Mono = (L+P)/2
  (pasivní mix R33/R34 v originále).

**Zjednodušení proti MAME:** mezi hodnotami DAC lineární interpolace (MAME
drží hodnotu a převzorkuje), filtry běží na výstupním kmitočtu (48 kHz, MAME
také na kmitočtu proudu), metronom a klik vynechané. Nečinná karta po
ustálení filtrů nepočítá biquady (jen RC horní propust, dokud nedoběhne) –
bez toho biquady s nulovým vstupem padaly do denormálních čísel (zátěž ×2,5).

## MIDI vrstva (CDmxCore)

- **24 zvuků** = tlačítka panelu: Bass 1–3, Snare 1–3, Hihat Closed / Accent /
  Open, Tom 1–6, Ride 1, Ride 2, Crash, Tamb 1/2, Rimshot, Shake 1/2, Claps.
  **Předpoklad:** číslo tlačítka = režim spuštění karty (Bass 1 = TR0 =
  nejtišší, Bass 3 = oba = plný). Tom 1–3 malé tomy, 4–6 velké, vždy 1 =
  nejvyšší. Firmware jsme neověřovali (viz TODO).
- **Kity:** 0 „GM kit“ (mono), 1 „GM stereo kit“, 2 „DMX keys“ (tlačítka
  panelu od noty 36, stereo). GM: 35/36 bas a 38/40 virbl podle velocity
  (≥ 96 → 3, ≥ 48 → 2, jinak 1), 37 Rimshot, 39 Claps, tomy 41/43/45/47/48/50
  = Tom 6…1, 42 zavřený hi-hat (≥ 96 Accent), 44 zavřený, 46 otevřený,
  49/52/55/57 Crash, 51/59 ride (≥ 64 Ride 2), 53 Ride 2, 54 tamburína (≥ 64
  Tamb 2), 69/70/82 Shake (≥ 64 Shake 2).
- **CC** (všechny kanály): 102–109 PITCH ADJ. v pořadí táhel (bas, virbl,
  hi-hat, tom 1, tom 2, činel, perkuse 1, perkuse 2), 110–117 táhla, 118
  master; CC 7 na kanálu bicích = master; program change = kit; CC 120 a
  reset zastaví hlasy. Note off se ignoruje.
- Táhla „tom 1“ a „tom 2“ jsou karty malých a velkých tomů
  (`VOICE_TO_FADER_MAP`), trimr činelu je táhlo 6.

## Načtení EPROM (CDmxSynth)

Jeden blok 60 KB (7× 4 KB + činel 32 KB), 15 souborů po 4 KB podle jmen
v MAME. Chybí-li některý → `Missing DMX ROMs` (log vypíše které), jiné CRC32
= varování, soubor se použije. Firmware EPROM (`dmx_2.21.u17`) se nenačítá.

## Zátěž

Host test: všech 8 karet naplno (každých 125 ms nový úder), 10 s výstupu =
**2,0 % jednoho jádra PC** (i5-3570, 48 kHz; LinnDrum 10 jader ve stejném
testu 4,3–5 %). Pi 3 je proti PC asi 7–15× pomalejší → **odhad Pi 3 ~15–30 %
jádra** při všech kartách, typicky (2–4 karty) pod 10 %. Většinu času berou
3 biquady na kartu. Ověřit z logu „Render load …“.
