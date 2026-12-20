# TR707 – Roland TR-707 (1985) v ACRSynth

Engine 52 (`tr707`, SysEx `F0 7D 03 34 F7`; ve větvi `engine-tr707-rz1` před
sloučením s enginy 47–51 má číslo 47). Uživatelský popis (soubory na SD,
tlačítka, MIDI, nastavení) je v `README_ACRSynth.md`, kapitola 52; tady je
vnitřní popis pro další vývoj.

## Soubory

| Soubor | Co dělá |
|---|---|
| `src/synth/tr707/tr707audio.cpp`, `include/synth/tr707/tr707audio.h` | `CTR707Audio`: port zvukové části MAME `tr707_audio_device` (mux hlasy, činely, obálky, VCA, mix) |
| `src/synth/tr707/tr707core.cpp`, `include/synth/tr707/tr707core.h` | `CTR707Core`: vlastní MIDI vrstva (noty → zápisy akcentu, výběru variant a spouštění, kity, CC), tabulka ROM s CRC |
| `src/synth/tr707synth.cpp`, `include/synth/tr707synth.h` | `CTR707Synth : CSynthBase`: načtení ROM ze SD, preset = kit, LCD, zátěž, limiter |
| `tests/tr707/` | host test (`run_tr707_test.ps1`), kontrola překladu pro Pi (`check_aarch64.sh`, `check_aarch64_integration.sh`), deník `TESTS_TR707.md` |
| `sdcard/tr707/README.txt` | seznam ROM (názvy a CRC z MAME `ROM_START`); ROM se do gitu nedávají |
| `archive/src/mame/mame-148ff819…/` | originály z MAME (`roland_tr707.cpp`, `mb63h114`, `va_vca`, `flt_biquad`) |

## Původ kódu

MAME `src/mame/roland/roland_tr707.cpp` (BSD-3-Clause, copyright-holders AJR,
m1macrophage; v MAME `MACHINE_IMPERFECT_SOUND`), commit
`148ff819fe7d13dde7a208f65566f4e747b5f3c5`. Převzatá je jen zvuková část
(`tr707_audio_device`) přepsaná do jedné třídy bez rámce MAME (`sound_stream`,
zařízení `va_rc_eg`, `dac08`, `va_vca`, `filter_biquad`, `mixer`). Hodnoty
součástek a vzorce jsou z MAME včetně označení ze schématu. Firmware (HD6303,
sekvencer, tlačítka) se neemuluje: firmware jen zapisuje `accent_level_w`
(0x5000), `voice_select_w` (0x7000) a `voice_trigger_w` (0x6000–0x6FFF), MIDI
vrstva volá stejné funkce přímo – proto engine nepotřebuje firmware ROM.

## Zvuková část (CTR707Audio)

- **Mux hlasy (8):** bas, virbl, low / mid / hi tom, hi-hat, rimshot (varianta
  zvon), tleskání (varianta tamburína). ROM IC34 + IC35 (64 KB), adresa
  `(hlas << 13) | čítač`. Takt MB63H114 1,6 MHz → 200 kHz, výstupy B/C/D =
  50 / 25 / 12,5 kHz. Bas, virbl, rim/zvon a tleskání/tamburína čtou každý
  druhý bajt (čítač 50 kHz, DAC 25 kHz), bit 0 adresy = varianta
  (`voice_select` bity 0, 1, 6, 7) → 4096 vzorků; tomy 12,5 kHz × 8192,
  hi-hat 25 kHz × 8192. Na konci čítače (0x1FFF) se hlas zastaví a DAC drží
  poslední hodnotu.
- **DAC08 + EG = VCA:** DAC dostane referenci z RC obálky hlasu; normalizace
  `mux_dac_scale` z `mux_dac_v()` (MAME). Obálka: spouštěcí impuls nabíjí
  kondenzátor přes R79 = 100 Ω (paralelně k vybíjecímu odporu) k napětí
  akcentu `5 V × (D0–D5)/63 − 0,6 V`, pak se vybíjí přes odpor hlasu
  (`MuxEgR`, `MuxEgC`).
- **Hi-hat:** horní propust R125 + R121 / C69, vlastní obálka (nabíjení R128
  100 Ω na 5 V, vybíjení (220k ‖ 1M) [‖ 10k zavřený] + 4,7k, C70 1 µF) a VCA.
  Zavřený / otevřený = `voice_select` bit 5.
- **Činely:** crash IC19, ride IC22 (32 KB), 6bitový DAC (bity D2–D7, 0–5 V),
  25 kHz × 32768; čítač startuje až po konci spouštěcího impulsu. Horní
  propust, obálka (C 1 µF, R58 470k / R61 ‖ R73) a VCA.
- **Mix:** pásmová propust hlasu (`rc_cc_bandpass` z MAME, biquad), táhlo
  (invertující zesilovač −50k/R2 × úroveň), dolní propust 1k / 0,01 µF,
  pevná panorama −50k/Rmix do L/P, oddělovací horní propust 0,05 Hz, MASTER
  VOLUME (výchozí 50 % jako MAME), výstupní propust (zisk ≈ 0,978) a
  `VOLTAGE_TO_AUDIO_SCALE` 0,2.

**Zjednodušení proti MAME** (popsaná i v hlavičce `tr707audio.h`):
- lineární interpolace mezi hodnotami DAC (MAME drží hodnotu a převzorkuje);
- spouštěcí impuls `TriggerSeconds` = 1 ms (odhad, firmware se neemuluje);
  každý hlas se nabíjí sám (MAME počítá společné nabíjení přes R79);
- výstupní pásmová propust 0,35 Hz – 12,4 kHz = oddělovací horní propust +
  jednopólová dolní propust 12,4 kHz se ziskem z MAME;
- úroveň akcentu se pamatuje u hlasu (latch je v originále společný).
- **Virbl:** střed pásmové propusti vychází ~28,6 kHz (nad Nyquistem při
  48 kHz). MAME s předzkreslením (`tan`) by koeficient b0 vynuloval a virbl
  ztichl; tady se pro fc ≥ fs/4 používá bilineární transformace bez
  předzkreslení (K = π·fc/fs) – virbl je pak prakticky horní propust se ziskem
  0,94. Ověřit s originálními ROM (TODO).

## MIDI vrstva (CTR707Core)

- **Nota → zvuk:** kit 0/1 = GM mapa (`GMMap`), kit 2 = 16 padů od noty 36
  (pady 12 a 13 = zavřený hi-hat jako na panelu).
- **Úder:** `AccentLevelWrite(VelocityToAccent(velocity))` (24–63), pak
  `VoiceSelectWrite` (jen bity varianty zvuku), pak `Trigger(hlas)`.
- **CC (všechny kanály):** 102–109 ladění (takt hlasu ±12 půltónů, 64 =
  originál – originál ladění nemá), 110–117 táhla mixu (VR202–VR211; tomy
  jedním táhlem), 118 master. CC 7 / 120 a program change jen na kanálu bicích.
- **Kit 1** = `SetOriginalPan(false)`: zisky L a P se zprůměrují.

## Načtení ROM (CTR707Synth)

Jeden blok 128 KB (oblast hlasů 64 KB + crash 32 KB + ride 32 KB), 4 soubory
po 32 KB podle jmen v MAME. Chybí-li některý → `Missing TR-707 ROMs` (log
vypíše který). Jiné CRC32 = varování, soubor se použije. Firmware
`os_rom_firmware.ic13` se nenačítá.

## Úroveň a zátěž

Úroveň je jako v MAME: plný sinus basu při plném akcentu a MASTER 50 % dá
špičku ~1,1, ostatní hlasy 0,45–0,9. Součet 10 plných sinusů ve fázi (nejhorší
případ) 4,3 – zachytí soft limiter v `CTR707Synth`; s originálními ROM
zkontrolovat a případně snížit výchozí `[tr707] gain`.

Host test: všech 10 hlasů naplno, 10 s výstupu = 1,6–2,0 % jednoho jádra PC
(48 kHz) → **odhad Pi 3 12–30 % jádra** (Pi 3 je proti PC 7–15× pomalejší),
typicky (2–4 hlasy) méně. Ověřit z logu „Render load …“.

## Co by šlo sjednotit s ostatními bicími enginy

`CTR707Synth`, `CRZ1Synth` a `CLinnDrumSynth` (a DMX) jsou skoro stejné:
soft limiter, detekce ticha, měření zátěže, načtení ROM přes FatFs s CRC,
LCD se dvěma řádky, GM / GS reset, CRC32. Po sloučení všech bicích enginů lze
vytáhnout společnou základní třídu (např. `CDrumMachineSynth`) a sdílené
`CRC32` – zatím záměrně zkopírováno (zadání podsession).
