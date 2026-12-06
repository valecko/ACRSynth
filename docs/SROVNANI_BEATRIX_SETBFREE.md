# Beatrix vs. setBfree – srovnání pro port do mt32-pi (Raspberry Pi 3)

Staženo 2026-12-05:

| | Zdroj | Umístění |
|---|---|---|
| Beatrix v0.4.1 (2004-11-28) | https://people.dsv.su.se/~fk/beatrix-v041-2004-11-28.tgz (670 KB) | `archive/src/beatrix/` (tgz + rozbaleno v `src/`) |
| setBfree 0.8.13+ (git `39a2106`, 2026-11-19) | https://github.com/pantherb/setBfree | `archive/src/setbfree/setBfree/` |

## Vztah obou projektů

setBfree **je** Beatrix. ChangeLog setBfree v0.5.0 (2012-07-11) začíná řádkem
„imported upstream v0.4.1“. Fredrik Kilander je v `AUTHORS` a v hlavičkách souborů
(Copyright 2003–2004). Robin Gareus a Will Panther kód od té doby modernizují.
Jádro (tónová kola, přeslechy, perkuse, scanner vibrato, Leslie, overdrive, reverb,
programy `.pgm`, konfigurace `.cfg`) je stejného původu a má stejné názvy funkcí.

## Licence – zásadní rozdíl

| | Beatrix 0.4.1 | setBfree |
|---|---|---|
| Licence | vlastní: jen osobní použití, **zákaz úprav a dalšího šíření** bez písemného souhlasu autora | **GPL v2 „or (at your option) any later version“** |
| Kompatibilita s mt32-pi (GPLv3) | ne | ano (díky „or later“) |

Port Beatrix na bare-metal je úprava, kterou licence zakazuje. setBfree takové omezení
nemá a výsledek lze šířit spolu s mt32-pi.

## Technické rozdíly

| Oblast | Beatrix 0.4.1 | setBfree |
|---|---|---|
| Řetězec vzorků | `short` 16 bit mezi moduly, uvnitř částečně `float` | `float` všude |
| Vzorkovací frekvence | napevno 22 050 Hz (`SampleRateD/I` globálně) | libovolná (typicky 48 kHz); wavetable i odrazy Leslie se přepočítají |
| Stav | statické globální proměnné ve všech modulech | instanční struktury `b_tonegen`, `b_whirl`, `b_reverb`, preamp, midicfg, progs (`b_instance`) |
| Real-time bezpečnost | ne (alokace a I/O v cestě) | ano, výslovně upraveno |
| Audio výstup | OSS `/dev/dsp` přes `ioctl` | JACK nebo LV2 host; OSS odstraněno |
| MIDI vstup | OSS `/dev/midi00` ve vlastním vlákně (`pthread`) | JACK-MIDI / ALSA-seq / LV2; parser `parse_raw_midi_data()` je na OS nezávislý |
| Blok zpracování | 128 vzorků | 128 vzorků (`BUFFER_SIZE_SAMPLES`), LV2 obal ho dělí na libovolné délky |
| Overdrive | `overdrive.c` se generuje při buildu programem `overmaker` | `overdrive.c` je hotový v repozitáři |
| Leslie (`whirl`) | mono → stereo, pevné parametry | přepracovaný: oprava aliasingu při rozjezdu/brzdění, dynamika podle AES článku, nastavitelné zrychlení, brzdné polohy, mikrofony, filtry rohu/bubnu, oddělené výstupy roh/buben (`whirlProc3`), 3polohový CC režim |
| Reverb | Schroeder, napevno pro 22 kHz | stejný algoritmus, ukazatele podle SR, mix ovladatelný přes MIDI |
| Vibrato/chorus | `scannerf.c` | `vibrato.c` (stejný princip, opravený na ARM) |
| Kabinet | – | volitelná konvoluce (`b_conv`, C++ zita-convolver) |
| Manuály | horní, dolní, pedál; split 2–3 zóny | totéž + oprava splitu, transpozice, MIDI learn, druhý expression pedál, zapnutí perkuse z MIDI |
| Presety | `default.pgm`, `popular.pgm` | totéž + vestavěný `defaultpgm.h`, presety pro Kurzweil K2500, Korg CX3, Oxygen 61, BCF2000 |
| GUI | žádné (jen MIDI) | OpenGL GUI a LV2 – pro Pi nepotřebné |
| Velikost jádra | ~13,8 tis. řádků C | ~11 tis. řádků C jádra (bez GUI a textur) |

## Co to znamená pro port na mt32-pi

**Doporučení: použít setBfree.** Rozhoduje licence, ale i technicky je setBfree
pro bare-metal lepší výchozí bod:

1. **Hotový vzor pro vložení enginu.** `b_synth/lv2.c` má funkce `initSynth()` a
   `synthSound()`. Ty dělají přesně to, co bude dělat engine v mt32-pi: tonegen →
   preamp → reverb → whirl do `float` stereo bufferu. MIDI jde přes
   `parse_raw_midi_data()`.
2. **Bez globálního stavu a v reálném čase.** Hodí se k rozhraní syntezátoru
   v mt32-pi a k přepínání enginů za běhu.
3. **Float a 48 kHz.** Odpovídá audio výstupu mt32-pi (I2S/PWM, float mixování).
4. **Závislosti na OS jsou jen na okraji.**
   - `fopen` je v `cfgParser.c` a `pgmParser.c`. Lze použít FatFs z Circle nebo
     vestavěné výchozí hodnoty (`defaultpgm.h`).
   - `fopen` v `tonegen.c` a `vibrato.c` jsou jen ladicí výpisy, ty se vypnou.
   - `pthread.h` se v `midi.c` a `program.c` jen includuje. Vlákna má
     `main.c`/`midi_aseq.c` a ty do portu nepatří.
   - `setlocale` (LOCALEGUARD) se nahradí prázdným makrem.
   - Nepřenášet: `main.c`, `midi_aseq.c`, `midnam.c`, `b_conv`, GUI, `robtk`, `pugl`.

Beatrix by naopak vyžadovala přepis z `short` na float a z 22 kHz na 48 kHz,
odstranění globálů a OSS, tedy znovu udělat práci, kterou setBfree už udělal.

## Odhad pro Raspberry Pi 3 (Cortex-A53, 4 jádra, 1,2 GHz)

- setBfree běží na ARM zařízeních (ChangeLog: „ARM-CPU tweaks“, MOD UIs pro MOD
  Duo s Cortex-A7). Na A53 při 48 kHz by měl stačit jeden core. Ověřit měřením.
- Nejdražší části: tonegen při mnoha klávesách s přeslechy, Leslie (interpolace
  zpožďovacích linek, filtry) a overdrive (převzorkování 4×).
- Konvoluční kabinet vynechat (C++ závislost, výkon).
- Rezerva pro odlehčení: `osc.*` bez přeslechů (`osc-noxtalk.cfg`), vypnutý
  overdrive (výchozí stav), reverb bypass.
- Paměť: wavetable a buffery jsou řádově jednotky MB, na Pi 3 (1 GB) bez problému.

## Další krok

Stáhnout mt32-pi, projít jeho rozhraní syntezátoru (MT-32 / SoundFont), audio
smyčku a konfiguraci, a navrhnout třídu `CSetBfreeSynth` (nebo podobně) nad
jádrem setBfree.
