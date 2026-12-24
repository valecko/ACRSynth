# ACRSynth – změny vůči mt32-pi (uživatelský pohled)

Klíče `mt32-pi.cfg`, SysEx, tlačítka a MIDI CC, které se liší od upstreamu
(dwhinham/mt32-pi `075b528`). Podrobnosti v komentářích `sdcard/mt32-pi.cfg`.

## Složky na SD kartě

| Složka | Změna | Od |
|---|---|---|
| `soundfonts/<skupina>/` | Podsložky `soundfonts/` jsou skupiny SoundFontů; každá je v menu samostatný engine `SF <skupina>`, soubory přímo v `soundfonts/` zůstávají engine `SoundFont` (upstream prohledává jen `soundfonts/`) | 2026-12-11 |
| `mt32/` | ROM MT-32 / CM-32L (control + PCM) jsou ve složce `mt32/` místo upstreamové `roms/` (stejně jako data ostatních enginů: `jv880/`, `sc55/` …); `roms/` se už neprohledává | 2026-12-11 |
| `awe32/` | Engine AWE32: SoundFont 2 banky `*.sf2` (varianty) a volitelná 1 MB GM ROM karty `AWE32.RAW` (pro banky se vzorky v ROM, např. `SYNTHGM.SF2`); nic z toho se nedistribuuje | 2026-12-18 |
| `fmchips/` | Volitelná ROM rytmu YM2608 `fmchips/ym2608_adpcm_rom.bin` (8192 B, jako 86Box / MAME, uživatel ji nahraje sám): FM Chips YM2608 pak hraje kanál 10 rytmem čipu (6 bicích ADPCM-A); bez ní FM + šum SSG. Pevná cesta, klíč v cfg není | 2026-12-18 |
| `fmchips/` | Volitelná sada bicích ADPCM-A YM2610 `fmchips/ym2610_adpcma.bin` (vlastní formát, z WAV nástrojem `tests/fmchips/wav2adpcma.py`, max. 1 MB): FM Chips YM2610 hraje kanál 10 na ADPCM-A; bez ní z ROM rytmu YM2608 (převedené), bez obou FM + šum SSG | 2026-12-20 |

## mt32-pi.cfg

| Sekce / klíč | Změna | Od |
|---|---|---|
| `[system] default_synth` | nové hodnoty `hammond`, `dexed`, `opl3`, `minisynth`, `open303`, `plaits`, `amy`, `physical`, `epiano`, `stk`, `aeolus`, `jx10`, `obxd`, `piano`, `imfc`, `sc55`, `soundscape`, `opl4`, `sid`, `chips`, `theremin`, `sampler`, `audiopci`, `fmchips`, `granular`, `vector`, `faust`, `tape`, `bristol`, `tx81z`, `cz101`, `gz70sp`, `xg`, `tg100`, `pd`, `jv880` (jen build `JV880=1`) | 2026-12-05 / 2026-12-06 |
| `[hammond]` | nová sekce: `gain`, `upper_channel`, `lower_channel`, `pedal_channel`, `split_pedals`, `split_lower`, `config_file`, `program_file` | 2026-12-05 |
| `[dexed]` | nová sekce: `gain` (0,5), `channel` (0 = omni), `polyphony` (16), `engine` (0 MSFA, 1 MkI, 2 OPL), `pitch_bend_range` (2) | 2026-12-06 |
| `[opl3]` | nová sekce: `gain` (1,0), `bank_file` (`opl3/GENMIDI.op2`, jinak vestavěná DMXOPL3), `pitch_bend_range` (2) | 2026-12-06 |
| `[minisynth]` | nová sekce: `gain` (0,5), `channel` (0 = omni), `polyphony` (8); vyžaduje `sample_rate = 48000` | 2026-12-06 |
| `[open303]` | nová sekce: `gain` (1,0), `channel` (0 = omni), `pitch_bend_range` (2) | 2026-12-06 |
| `[midi] controller_map`, `controller_knobs`, `controller_faders` | nové: převod knobů (CC 20–27) a táhel (CC 70–78) klávesnice na parametry enginu, `on` / 20 / 70 | 2026-12-08 |
| `[lcd] info_screen` | nový: informační displej 320×240 na video výstupu (`off`) | 2026-12-08 |
| `[jx10]` | nová sekce: `gain` (1,0), `channel` (0 = omni), `polyphony` (8, max 16), `program` (1–52), `pitch_bend_range` (2) | 2026-12-08 |
| `[obxd]` | nová sekce: `gain` (1,0), `channel` (0 = omni), `polyphony` (6, max 8), `program` (1–64), `pitch_bend_range` (2) | 2026-12-08 |
| `[piano]` | nová sekce: `gain` (1,0), `channel` (0 = omni), `polyphony` (32, max 64), `program` (1–10), `pitch_bend_range` (2) | 2026-12-08 |
| `[sc55]` | nová sekce: `gain` (1,0), `model` (`auto`, `mk2`, `st`, `mk1`, `cm300`, `jv880`, `scb55`, `rlp3237`, `sc155`, `sc155mk2`), `rom_path` (`sc55`) | 2026-12-08 |
| `[soundscape]` | nová sekce: `gain` (1,0), `rom_path` (`soundscape`: `ensoniq.2m`, `scope.cod`, `sndscape.co0`–`co4` / `sndscape.cod`) | 2026-12-09 |
| `[opl4]` | nová sekce: `gain` (1,0), `rom_path` (`opl4`: `yrw801.rom`, 2 MB) | 2026-12-09 |
| `[sid]` | nová sekce: `gain` (1,0), `channel` (0 = omni), `model` (`6581` / `8580`), `program` (1–9), `pitch_bend_range` (2) | 2026-12-09 |
| `[chips]` | nová sekce: `gain` (1,0), `chip` (`ay8910`, `ym2149`, `sn76489`, `saa1099`, `pokey`, `nes`, `gameboy`, `scc`, `huc6280`, `vrc6`, `n163`, `fds`, `mmc5`, `wonderswan`, `virtualboy`, `lynx`, `msm5232`, `x1010`, `es5503`, `rf5c164`, `k005289`) | 2026-12-09 / 2026-12-20 / 2026-12-23 |
| `[theremin]` | nová sekce: `gain` (1,0), `channel` (0 = omni), `program` (1–12), `pitch_bend_range` (2, max 48) | 2026-12-09 |
| `[sampler]` | nová sekce: `gain` (1,0), `path` (`sampler`: obrazy Akai / E-mu `.iso`, `.img`, `.hda`, `.bin`, `.e4b`, `.e3b`, `.e3x`, `.esi`), `max_memory` (192 MB na program), `midi_channel` (0 = všechny) | 2026-12-09 |
| `[audiopci]` | nová sekce: `gain` (1,0), `path` (`audiopci`: banky ECW `eapci2m/4m/8m.ecw` ovladače AudioPCI) | 2026-12-09 |
| `[imfc]` | nová sekce: `gain` (1,0), `configuration` (1–20, výchozí 17 = single), `bank` (0 = podle konfigurace, 1–7), `program` (0 = podle konfigurace, 1–48) | 2026-12-08 |
| `[aeolus]` | nová sekce: `gain` (1,0), `channel` (manuál, 0 = omni), `pedal_channel` (0 = žádný), `split_pedals` (0 = vypnuto), `program` (1–11), `temperament` (0–10, výchozí 5 = rovnoměrná) | 2026-12-08 |
| `[stk]` | nová sekce: `gain` (1,0), `channel` (0 = omni), `polyphony` (8, max 16), `program` (1–20), `pitch_bend_range` (2) | 2026-12-08 |
| `[epiano]` | nová sekce: `gain` (1,0), `channel` (0 = omni), `polyphony` (16, max 32), `program` (1–8), `pitch_bend_range` (2) | 2026-12-08 |
| `[physical]` | nová sekce: `gain` (1,0), `channel` (0 = omni), `polyphony` (hlasy Elements, 4), `rings_polyphony` (1–4, 4), `model` (1–12, výchozí 1), `pitch_bend_range` (2); vyžaduje `sample_rate = 48000`. Od 2026-12-23 navíc `warps_polyphony` (1–8, 4), `tides_polyphony` (1–12, 6), `model` 1–36 (13–24 Warps, 25–36 Tides) | 2026-12-07 / 2026-12-23 |
| `[plaits]` | nová sekce: `gain` (1,0), `channel` (0 = omni), `polyphony` (4), `model` (1–24, výchozí 9), `pitch_bend_range` (2); vyžaduje `sample_rate = 48000` | 2026-12-06 |
| `[amy]` | nová sekce: `gain` (1,0), `juno_voices` (6), `dx7_voices` (6) | 2026-12-06 |
| `[fmchips]` | nová sekce: `gain` (1,0), `chip` (`ym2612`, `ym3438`, `ym2151`, `ym2413`, `ym2203`, `ym2608`, `y8950`; od 2026-12-20 i `ym2610`, `ym3526`) | 2026-12-09 |
| `[granular]` | nová sekce: `gain` (1,0), `voices` (1–4, 4), `channel` (0), `pitch_bend_range` (2), `path` (`granular`), `source` (prázdné = Saw chord), `preset` (1–9, 1) | 2026-12-10 |
| `[vector]` | nová sekce: `gain` (1,0), `voices` (1–8, 8), `channel` (0), `pitch_bend_range` (2), `mode` (`vs` / `wavesequence`), `preset` (1–14 resp. 1–8, 1) | 2026-12-10 |
| `[faust]` | nová sekce: `gain` (1,0), `voices` (1–8, 8), `channel` (0), `pitch_bend_range` (2), `instrument` (`strings`, `flute`, `clarinet`, `brass`, `bells`, `mallets`, `guitar`), `preset` (1, počet podle nástroje) | 2026-12-10 |
| `[tape]` | nová sekce: `gain` (1,0), `voices` (1–35, 35), `channel` (0), `pitch_bend_range` (2), `path` (`tape`), `set` (prázdné = první sada; od 2026-12-23 výchozí `MKII Flute` = přibalený pásek CC BY, chybí-li, první sada), `preset` (1–12, 1), `middle_c_octave` (3 / 4, 4) | 2026-12-10 |
| `[bristol]` | nová sekce: `gain` (1,0), `voices` (1–16, 8; polyfonní nástroje), `channel` (0), `pitch_bend_range` (2), `detune` (0–1000, 25), `variant` (`minimoog`, `voyager`, `prophet5`, `obx`, `juno60`, `odyssey`), `preset` (0 = výchozí varianty) | 2026-12-10 |
| `[tx81z]` | nová sekce: `gain` (1,0), `channel` (0), `bank` (`tx81z`, `fb01` nebo název souboru banky ve `tx81z/` bez `.syx`), `preset` (1–48, 1) | 2026-12-11 |
| `[cz101]` | nová sekce: `gain` (1,0), `channel` (0), `bank` (`builtin` nebo název souboru banky ve `cz101/` bez `.syx`), `preset` (1–64, 1), `pitch_bend_range` (0–24, 2) | 2026-12-11 |
| `[gz70sp]` | nová sekce: `gain` (2,0), `rom_path` (`gz70sp`, složka s `romsxgm.bin`) | 2026-12-11 |
| `[xg]` | nová sekce: `gain` (4,0), `model` (`auto`, `db50xg`, `mu10`, `mu50`), `rom_path` (`xg`, složka s firmwarem a vlnovou ROM) | 2026-12-11 |
| `[tg100]` | nová sekce: `gain` (2,0), `rom_path` (`tg100`, složka s `xk731c0.ic4` a `xk992a0.ic6`) | 2026-12-11 |
| `[awe32]` | nová sekce: `gain` (1,0), `path` (`awe32`: banky `*.sf2` a volitelná GM ROM `AWE32.RAW`), `reverb` (typ 0–7, 4 = Hall 2), `chorus` (typ 0–7, 2 = Chorus 3) | 2026-12-18 |
| `[pd]` | nová sekce: `gain` (1,0), `path` (`pd`, složka s bankami patchů), `bank`, `patch` (výchozí banka / patch, prázdné = první) | 2026-12-11 |
| `[combo]` | nová sekce: `gain` (1,0), `channel` (0), `model` (1–4: Vox, Farfisa, Ace Tone, Yamaha), `preset` (registrace, 1), `pitch_bend_range` (0–24, 2), `reverb` (0–127, 20), `leslie` (0–127, mix Leslie, 0) | 2026-12-14 |
| `[ensoniq]` | nová sekce: `gain` (2,0), `channel` (0), `model` (`auto`, `vfx`, `vfxsd`, `sd1`, `sd132`), `effects` (`off`, ESP efekty), `rom_path` (`ensoniq`, podsložky modelů) | 2026-12-15 |
| `[guitar]` | nová sekce: `gain` (1,0), `channel` (0), `variant` (1–4: Acoustic, Archtop, Electric, Bass), `preset` (kytara typu, 1), `pitch_bend_range` (0–24, 2), `strum` (0–100 ms, 0 = vypnuto), `amp` (`on`, zesilovač presetu), `reverb` (0–127, 20); `default_synth = guitar` | 2026-12-15 |
| `[jv880]` | nová sekce: `gain` (1,0); ROM ve složce `jv880/` | 2026-12-07 |
| `[pico]` | nová sekce místo `[d50]`, `[m1]` a `[solina]` (ty se už nečtou): `instrument` (`solina`, `d50`, `m1`; nástroj po startu, bez ROM hraje Solina), `d50_gain`, `d50_path`, `d50_channel`, `d50_voices`, `m1_gain`, `m1_path`, `m1_voices`, `solina_gain`, `solina_channel`, `solina_variant`, `solina_preset` (dřívější klíče s prefixem nástroje); složky `d50/` a `m1/` na SD beze změny | 2026-12-21 |
| `[pico]` | nástroj Prophet VS: `instrument` navíc `prophetvs`, nové klíče `prophetvs_gain` (1,0) a `prophetvs_path` (`prophetvs`, složka bank `*.syx` VS na SD) | 2026-12-22 |
| `[pico]` | nástroj JV-880 (PicoFaceJV): `instrument` navíc `jv880`, nové klíče `jv880_gain` (1,0), `jv880_path` (`jv880`, složka ROM JV-880 na SD, sdílená s enginem JV-880) a `jv880_voices` (1–28, 28) | 2026-12-22 |
| `[pico]` | nástroj Juno-60 (PicoFaceJ6): `instrument` navíc `juno60`, nový klíč `juno60_gain` (1,0) | 2026-12-23 |
| `[pico]` | nástroj reface DX (PicoFaceDX): `instrument` navíc `refacedx`, nové klíče `refacedx_gain` (1,0) a `refacedx_path` (`refacedx`, složka hlasů `*.syx` reface DX na SD) | 2026-12-23 |
| `[pico]` | nástroj reface CP (PicoFaceCP): `instrument` navíc `refacecp`, nové klíče `refacecp_gain` (1,0), `refacecp_path` (`refacecp`, sady vzorků Rd II–CP), `refacecp_voices` (1–96, 64) | 2026-12-23 |
| `[pico]` | nástroj OB-X (PicoFaceOB): `instrument` navíc `obx`, nový klíč `obx_gain` (1,0) | 2026-12-23 |
| `[pico]` | nástroj reface YC (PicoFaceYC): `instrument` navíc `refaceyc`, nový klíč `refaceyc_gain` (1,0) | 2026-12-23 |
| `[pico]` | nástroj Mellotron (PicoFaceMT): `instrument` navíc `mellotron`, nové klíče `mellotron_gain` (1,0), `mellotron_path` (`tape`, sady WAV enginu Tape) | 2026-12-23 |
| `[pico]` | nástroj RD (PicoFaceRD): `instrument` navíc `rd`, nové klíče `rd_gain` (1,0), `rd_path` (`mks20`, ROM enginu MKS-20) | 2026-12-23 |
| `[pico]` | nástroj Minimoog (PicoFaceMD): `instrument` navíc `minimoog`, nový klíč `minimoog_gain` (1,0) | 2026-12-23 |
| `[system] default_synth` | nová hodnota `pico`; hodnoty `d50`, `m1` a `solina` dál fungují: vyberou `pico` a nastaví `[pico] instrument` (pozdější `[pico] instrument` má přednost) | 2026-12-21 |
| `[prophet5]` | nová sekce: `gain` (1,0), `model` (`prophet5` / `sixtrak`), `preset` (1–11), `oversample` (1 / 2, výchozí 1); `default_synth = prophet5` | 2026-12-22 |
| `[geonkick]` | nová sekce: `gain` (1,0), `kit` (1–9, výchozí 1), `channel` (0–16, výchozí 10); `default_synth = geonkick` | 2026-12-23 |
| `[adpcm]` | nová sekce: `gain` (1,0), `path` (`adpcm`, složka sad ROM na SD), `set` (podsložka po startu), `preset` (1–4, mapa not), `voices` (1–32, 8), `channel` (0), `interpolate` (0 / 1), `filter` (Hz, 0 = vypnutý), `release` (0–127, 0 = one-shot); `default_synth = adpcm`; složka `adpcm/<sada>/` se `set.txt` a `samples.txt` (viz `sdcard/adpcm/README.txt`) | 2026-12-23 |
| `[demoscene]` | nová sekce: `gain` (1,0), `synth` (1–3: Falcon, Slaughter, Tunefish 4), `preset` (1–123), `voices` (0 = výchozí 8, 1–64), `channel` (0 = všechny); `default_synth = demoscene` | 2026-12-23 |

## SysEx

| Zpráva | Význam | Od |
|---|---|---|
| `F0 7D 03 xx F7` | přepnutí enginu: `00` = MT-32, `01` = SoundFont, `02` = AudioPCI, `03` = GZ-70SP, `04` = OPL4, `05` = SC-55, `06` = SC-88, `07` = SoundScape, `08` = TG100, `09` = XG, `0A` = Ensoniq, `0B` = Home Keys, `0C` = JV-880, `0D` = ePiano, `0E` = Piano, `0F` = Aeolus, `10` = Combo, `11` = Hammond, `12` = Bristol, `13` = CZ-101, `14` = JX10, `15` = MiniSynth, `16` = OB-Xd, `17` = Open303, `18` = Vector, `19` = DX7, `1A` = FM Chips, `1B` = IMFC, `1C` = OPL3, `1D` = TX81Z, `1E` = Chips, `1F` = SID, `20` = Faust, `21` = Guitar, `22` = Physical, `23` = STK, `24` = AMY, `25` = Plaits, `26` = Granular, `27` = Sampler, `28` = Tape, `29` = Theremin, `2A` = Csound, `2B` = Pd. Přečíslováno 2026-12-17 podle druhu enginu (00 MT-32 a 01 SoundFont jako v mt32-pi) | 2026-12-05 / 2026-12-17 |
| Yamaha DX7 (`F0 43 …`) | v enginu DX7: změna parametru (7 B), hlas (163 B), banka 32 hlasů (4104 B) | 2026-12-06 |
| GM / GS reset | v enginu OPL3 vynuluje všechny kanály | 2026-12-06 |
| AMY wire protocol (SysEx) | v enginu AMY se předává knihovně AMY | 2026-12-06 |
| Roland SysEx | v enginu JV-880 jde nezměněně do emulovaného firmwaru | 2026-12-07 |
| Roland GS / JV-880, GM reset | v enginu SC-55 jde nezměněně do emulovaného firmwaru (Nuked-SC55) | 2026-12-08 |
| GM / ostatní SysEx | v enginu SoundScape jde nezměněně do firmwaru karty (port MPU-401) | 2026-12-09 |
| GM reset, XG system on, GM master volume, XG master tune | v enginu OPL4 zpracuje přehrávač GM (jako 86Box), ostatní SysEx se ignoruje | 2026-12-09 |
| Yamaha IMFC / FB-01 (`F0 43 75 …`) | v enginu IMFC jde do firmwaru karty (parametry uzlu a nástrojů, hlasy, konfigurace; např. `F0 43 75 00 10 22 nn F7` = konfigurace `nn`) | 2026-12-08 |
| GM reset, GS reset, GM master volume | v enginu AWE32 zpracuje přehrávač GM, ostatní SysEx se ignoruje | 2026-12-18 |
| obecně | SysEx buffer zvětšen z 1000 na 4104 B (kvůli bance DX7) | 2026-12-06 |
| `F0 7D 03 33 F7` | engine **Pico** (D-50, M1, Solina; nástroj = varianta) místo D-50; `F0 7D 03 38 F7` (M1) a `F0 7D 03 39 F7` (Solina) už nic nevyberou, poslední engine je MIDIverb `37` | 2026-12-21 |
| `F0 7D 03 38 F7` | nový engine **Prophet-5** (56, Prophet-5 a Six-Trak z MAME) | 2026-12-22 |
| `F0 7D 03 39 F7` | nový engine **Geonkick** (57, perkusní syntéza) | 2026-12-23 |
| `F0 7D 03 3A F7` | nový engine **ADPCM** (58, arkádové ADPCM / PCM čipy z MAME; 57 = Geonkick). MIDI: noty = fráze podle presetu, CC 72–74, 76, 77, 102–104 (viz `README_ADPCM.md`) | 2026-12-23 |
| `F0 7D 03 3B F7` | nový engine **Demoscene** (59, WaveSabre Falcon / Slaughter a Tunefish 4); poslední engine. MIDI: CC 0 = syntezátor, program change = patch, CC 1, 5, 64, 76, 102–109 (viz `README_DEMOSCENE.md`) | 2026-12-23 |

## Tlačítka

| Tlačítko | Změna | Od |
|---|---|---|
| 1 | cyklus MT-32 → SoundFont → Hammond → DX7 → OPL3 → MiniSynth → Open303 → Plaits → AMY → Physical → ePiano → STK → Aeolus → JX10 → OB-Xd → Piano → IMFC → SC-55 → SoundScape → OPL4 → SID (→ JV-880) | 2026-12-05 / 2026-12-06 |
| 1 | cyklus MT-32 → SoundFont → Hammond → DX7 → OPL3 → MiniSynth → Open303 → Plaits → AMY → Physical → ePiano → STK → Aeolus → JX10 → OB-Xd → Piano → IMFC → SC-55 → SoundScape → OPL4 → Chips (→ JV-880) | 2026-12-05 / 2026-12-06 |
| 1 | cyklus MT-32 → SoundFont → Hammond → DX7 → OPL3 → MiniSynth → Open303 → Plaits → AMY → Physical → ePiano → STK → Aeolus → JX10 → OB-Xd → Piano → IMFC → SC-55 → SoundScape → OPL4 → Theremin (→ JV-880) | 2026-12-05 / 2026-12-06 |
| 1 | cyklus MT-32 → SoundFont → Hammond → DX7 → OPL3 → MiniSynth → Open303 → Plaits → AMY → Physical → ePiano → STK → Aeolus → JX10 → OB-Xd → Piano → IMFC → SC-55 → SoundScape → OPL4 → Sampler → AudioPCI (→ JV-880) | 2026-12-05 / 2026-12-06 |
| 1 | cyklus MT-32 → SoundFont → Hammond → DX7 → OPL3 → MiniSynth → Open303 → Plaits → AMY → Physical → ePiano → STK → Aeolus → JX10 → OB-Xd → Piano → IMFC → SC-55 → SoundScape → OPL4 → Sampler → FM Chips → Granular → Vector → Faust → Tape → Bristol → TX81Z → CZ-101 → GZ-70SP → XG → TG100 → Pd → Combo → Home Keys → Ensoniq → SC-88 → Guitar (→ JV-880) | 2026-12-05 / 2026-12-06 |
| 1, 3/4 | každá skupina SoundFontů (`soundfonts/<skupina>/`) je v menu samostatný engine `SF <skupina>` hned za `SoundFont`; varianta = SoundFont ze skupiny. Číslo SoundFontu (`soundfont =`, SysEx `F0 7D 02 xx`) se počítá přes všechny skupiny: kořen, pak složky A–Z | 2026-12-11 |
| 1, 3/4 | JV-880 (engine 9) je v menu mezi AMY a Physical podle čísla, ne na konci za GZ-70SP | 2026-12-11 |
| 1, 3/4 | enginy přečíslované a seřazené podle druhu: MT-32, SoundFont (a skupiny `SF …` bez čísla), GM a jiné moduly, klávesy, piana, varhany, klasické syntezátory, FM, čipy, fyzikální modely, makrooscilátory, vzorky, ostatní, programovatelné; ve skupině podle abecedy. Pořadí v menu = číslo enginu (SysEx); klíče `default_synth` beze změny | 2026-12-17 |
| 1 | OPL3: varianty navíc čipy Creative CQM a ESS ESFM – za variantami OPL3 (bankami) následují tytéž banky na CQM (`CQM <banka>`) a na ESFM (`ESFM <banka>`); pořadí dosavadních variant beze změny | 2026-12-18 |
| 3/4 | MT-32: preset = patch části 1 (program change na její kanál); dřív MT-32 presety neměl a 3/4 přepínaly engine | 2026-12-11 |
| 1, 3/4 | engine **Pico** (51) místo D-50 (51), M1 (56) a Solina (57): varianta = nástroj, vybraný nástroj rozvinutý do svých variant (banky D-50 / M1, charakter Soliny), preset = program nástroje; nástroj bez ROM je ve variantách jako „D-50 N/A“ / „M1 N/A“ s textem, co nahrát; v paměti jen vybraný nástroj. Knoby a táhla podle nástroje (profily jako dřív) | 2026-12-21 |
| 1, 3/4 | Pico: nástroj **Prophet VS** (varianty „Prophet VS ACRSynth“ a „Prophet VS <soubor .syx>“, preset = program VS); knoby K1/K2 joystick X / Y (CC 16 / 17), K3–K8 CC 74, 71, 79, 73, 72, 18; táhla F1–F5 CC 7, 1, 93, 76, 5 | 2026-12-22 |
| 1, 3/4 | Pico: nástroj **JV-880** (varianty „JV-880 Preset A / Preset B / Internal“, preset = patch „A11 …“); knoby K1–K8 CC 74, 71, 73, 75, 72, 91, 93, 5; táhla F1–F3 CC 7, 11, 1 | 2026-12-22 |
| 1, 3/4 | Pico: nástroj **Juno-60** (bez podvariant, preset = tovární patch „11 Strings 1“ … „78 Synth Drum“); knoby K1–K8 CC 74, 71, 31, 73, 75, 76, 72, 93; táhla F1–F9 CC 3, 9, 22, 23, 28, 29, 85, 30, 7 | 2026-12-23 |
| 1, 3/4 | Pico: nástroj **reface DX** (varianty „reface DX Factory“ a „reface DX <soubor .syx>“, preset = hlas „1-1 DigiChord“); knoby K1–K4 CC 85, 102, 108, 114 (úroveň OP1–4), K5–K8 CC 12–15 (zpětná vazba OP1–4 ±, CC ACRSynth); táhla F1–F5 CC 7, 11, 1, 80 (algoritmus), 5, F6–F9 CC 16–19 (hrubé ladění OP1–4, CC ACRSynth); CC reface DX 80, 85–90, 102–119 platí vždy | 2026-12-23 |
| 1, 3/4 | Pico: nástroj **reface CP** (bez podvariant, 16 presetů: 6 typů piana „Rd I“ … „CP“ a kombinace efektů); knoby K1–K8 CC 80, 81, 18, 19, 86, 87, 89, 91; táhla F1–F9 CC 17, 85, 88, 90, 74, 71, 75, 72, 7 | 2026-12-23 |
| 1, 3/4 | Pico: nástroj **OB-X** (varianty = 18 kategorií patchů OB-Xf, preset = patch, 351); knoby K1–K8 CC 74, 71, 115, 77, 73, 72, 104, 92; táhla F1–F9 CC 102, 103, 111, 70, 117, 94, 119, 5, 7 | 2026-12-23 |
| 1, 3/4 | Pico: nástroj **reface YC** (bez variant, preset = registrace, 14); knoby K1–K8 CC 80, 79, 77, 111, 112, 19, 18, 91; táhla F1–F9 = stopy 16' … 1' CC 102–110 | 2026-12-23 |
| 1, 3/4 | Pico: nástroj **Mellotron** (bez variant, preset = pásek na stopě A, 10); knoby K1–K8 CC 3, 74, 71, 12, 13, 73, 72, 75; táhla F1–F7 CC 14, 15, 16, 76, 77, 79, 78, F9 CC 7 | 2026-12-23 |
| 1, 3/4 | Pico: nástroj **RD** (bez variant, preset = patch MKS-20 / MK-80, 8 nebo 16); knoby K1–K8 CC 106, 107, 93, 102, 103, 92, 104, 105; táhla F1–F5 CC 95, 110, 111, 109, 94, F9 CC 7 | 2026-12-23 |
| 1, 3/4 | Pico: nástroj **Minimoog** (bez variant, preset = panel, 25); knoby K1–K8 CC 74, 71, 87, 88, 89, 90, 5, 70; táhla F1–F9 CC 29, 30, 31, 85, 73, 75, 76, 9, 7 | 2026-12-23 |
| 1, 3/4 | Physical: varianty = moduly Elements, Rings, Warps, Tides, preset = model modulu (dřív 12 presetů bez variant); program change a `[physical] model` dál číslují modely napříč moduly (1–36) | 2026-12-23 |
| Windows | šipky: → = tlačítko 1, ← = tlačítko 1 opačně, ↓ / ↑ = tlačítka 3 / 4 (na hatu není) | 2026-12-11 |
| Windows | engine SoundFont (FluidSynth) i ve Windows: skupiny `SF …`, varianty a presety jako na Pi, SysEx `F0 7D 02 xx F7` přepne SoundFont (dřív hláška `No SoundFont on Windows`) | 2026-12-15 |
| MIDI | program change ve všech enginech jen mění preset (bez přechodné hlášky na OLED, číslo nad počtem presetů dokola) | 2026-12-11 |
| 1, 3/4 | nedostupný engine se nepřeskakuje: jde vybrat (ticho), OLED ukáže `N/A`, důvod a co je potřeba; totéž po SysEx přepnutí. Na konci seznamu plánované enginy (`Not implemented yet`) | 2026-12-09 |
| 2 | Hammond: zobrazí stav; DX7: další banka; OPL3: zobrazí program kanálu 1; MiniSynth: další patch; Open303: další preset; Plaits: další model; AMY: zobrazí patche kanálů 1 a 2; JV-880: PATCH/PERFORM; Physical: další model; ePiano: další program; STK: další nástroj; Aeolus: další registrace; JX10: další program; OB-Xd: další program; Piano: další program | 2026-12-05 / 2026-12-06 |
| 2 | **přehrávač MIDI souborů** ze složek `midi/<složka>/` (SD, USB): 2 dokola složka → soubor → přehrávání, 3/4 výběr, u přehrávání 3 = spustit, 4 = pauza (podruhé na začátek); po 5 s hraní sloupce 16 kanálů; 1 = zpět k enginům. Ruční přepínání stránky „MIDI kanály“ tlačítkem 2 zaniklo | 2026-12-24 |

## MIDI CC v enginu DX7

0/32 bank select, 1 mod wheel, 2 breath, 4 foot, 5 portamento time, 7 volume,
11 expression, 64 sustain, 65 portamento, 66 sostenuto, 71 resonance filtru,
74 cutoff filtru, 120/121/123. Program change 0–31 = hlas v bance, 32–127 =
další tři banky. Pitch bend, channel aftertouch.

## MIDI v enginu OPL3

General MIDI na 16 kanálech, kanál 10 bicí (noty 35–81). CC 6 + RPN 0 (rozsah
pitch bendu), 7 volume, 10 pan (OPL3 umí jen vlevo / oba / vpravo), 11
expression, 64 sustain, 100/101 RPN, 120/121/123. Program change, pitch bend.

## MIDI v enginu MiniSynth

Program change 0–47 = patch (`SD:minisynth/patchN.txt`). CC 7 hlasitost patche,
71 rezonance, 74 cutoff, 91 dozvuk, 94 rozladění (mění aktivní patch v RAM),
64 sustain, 120/123. Pitch bend a mod wheel nejsou.

## MIDI v enginu Open303

Jednohlasý. Legato (překrývající se noty) = slide, velocity ≥ 100 = accent.
Program change 0–5 = vestavěný preset. CC 1 a 12 envelope mod, 5 délka slide,
7 volume, 11 expression, 16 accent, 64 sustain, 70 tvar vlny (pila → čtverec),
71 rezonance, 74 cutoff, 75 decay, 120/121/123. Pitch bend.

## MIDI v enginu Plaits

Program change 0–23 = model. CC 70 harmonics, 74 timbre, 71 a 1 morph, 72 decay,
73 barva low-pass gate, 7 volume, 11 expression, 64 sustain, 120/121/123. Gate =
vstup TRIG, velocity = vstup LEVEL (u bicích accent). Pitch bend.

## MIDI v enginu AMY

Kanál 1 Juno-6 (program change 0–127 = patch Juno), kanál 2 DX7 (0–127 = patch
DX7), kanál 10 GM bicí. MIDI zpracovává přímo AMY (`amy_midi.c`), včetně jeho
mapování CC pro Juno-6 (`midi_mappings.c`).

## MIDI v enginu STK

Program change 0–19 = nástroj. STK má vlastní čísla ovladačů, převod: CC 1 → STK 1
(vibrato / LFO), CC 2 a channel pressure → STK 128 (tlak dechu / smyčce, hlasitost;
jen znějícím notám), CC 70 → STK 2, CC 71 → STK 4, CC 72 → STK 11, CC 73 → STK 26
(Saxophone) / 8 (Marimba, Vibraphone). CC 7 volume, 11 expression, 64 sustain,
120/121/123. Pitch bend (ne Shakers). Význam pro jednotlivé nástroje:
`README_ACRSynth.md`, kapitola 12.

## MIDI v enginu Aeolus

Program change 0–10 = registrace. CC 102–119 = rejstříky 1–18 (≥ 64 zapnuto),
CC 1 tremulant (≥ 64), CC 7 hlasitost, CC 11 žaluzie (swell), CC 64 sustain,
CC 90 spojka manuál → pedál (≥ 64), CC 91 dozvuk, CC 120/121/123. Pedál na
`pedal_channel` nebo pod `split_pedals`. Bez velocity a pitch bendu.
`README_ACRSynth.md`, kapitola 13.

## MIDI v enginu JX10

Program change 0–51 = program. CC 1 vibrato / PWM, CC 74 (a 2) otevření filtru,
CC 3 zavření, CC 71 (a 16) rezonance (0 = podle programu, jako mda JX10),
CC 79 obálka filtru, CC 5 glide, CC 73 / 75 / 72 náběh / pokles / uvolnění,
CC 76 rychlost LFO, CC 77 vibrato (< 64 PWM), CC 7 volume (i znějící noty),
11 expression, 64 sustain, 120/121/123 (a další > 122 = all notes off),
channel aftertouch → filtr LFO, pitch bend (i filtr). `README_ACRSynth.md`,
kapitola 14.

## MIDI v enginu OB-Xd

Program change 0–63 = program. CC 1 hloubka vibrata (mod wheel), CC 74 cutoff,
CC 71 rezonance, CC 79 obálka filtru, CC 5 glide, CC 73 / 75 / 72 náběh / pokles /
uvolnění, CC 76 / 78 rychlost / hloubka LFO, CC 94 rozladění oscilátoru 2,
CC 7 volume a 11 expression (i znějící noty), 64 sustain, 120/121/123, pitch bend
(± `pitch_bend_range`). `README_ACRSynth.md`, kapitola 15.

## MIDI v enginu Piano

Program change 0–9 = program. CC 64 damper (sustain) pedál – opakovaný úhoz pod
pedálem ztlumí předchozí úhoz stejné klávesy, CC 66 sostenuto (drží jen klávesy
stisknuté při sešlápnutí), CC 67 soft pedál, CC 74 jas (filtr muffle), CC 71
tvrdost, CC 73 / 72 doznívání / uvolnění, CC 76 stereo šířka, CC 77 ladění
±50 centů (i znějící noty), CC 78 / 94 natažené / náhodné ladění, CC 7 volume a
11 expression (i znějící noty), 120/121/123, pitch bend (± `pitch_bend_range`).
CC 1 (u mda Piano soft pedál) se nepoužívá. `README_ACRSynth.md`, kapitola 16.

## MIDI v enginu IMFC

Kanály a počet not nástrojů určuje konfigurace karty (17 single = 8 not na
kanálu 1, 18 mono 8 = kanály 1–8 po 1 notě, 19 dual, 20 split). Program change
0–47 = hlas z banky nástroje. CC 1 / 2 / 4 modulační kolo / breath / foot,
5 čas portamenta, 7 volume, 10 pan, 64 sustain, 65 portamento (jen 0 / 127),
66 sostenuto, 123 all notes off, 126 / 127 mono / poly. Pitch bend (rozsah podle
hlasu nebo konfigurace), aftertouch. Tlačítka: varianta = banka (rom1–rom5,
user 1–2), preset = hlas nástroje 1. `README_ACRSynth.md`, kapitola 17.

## MIDI v enginu SC-55

Vše jde nezměněně do emulované jednotky (Nuked-SC55): 16 kanálů GS, bicí na
kanálu 10, program change, bank select, CC, NRPN / RPN, GM / GS reset a Roland
SysEx; u JV-880 jeho MIDI implementace. Tlačítka: varianta = model s kompletními
ROM (restart emulátoru), preset = program na kanálu 1 (128 GS), u JV-880 vnitřní
patch (64, režim Patch). Knoby: CC 1, 10, 91, 93, 11, 5, 65; táhla hlasitost
kanálů 1–8 a 10. `README_ACRSynth.md`, kapitola 18.

## MIDI v enginu SoundScape

Vše jde nezměněně do firmwaru karty Ensoniq SoundScape S-2000 (port MPU-401):
16 kanálů GM, bicí na kanálu 10, program change, CC, pitch bend, SysEx. Varianty
nejsou, preset = program na kanálu 1 (128 GM). Knoby: CC 1, 10, 11, 64; táhla
hlasitost kanálů 1–8 a 10. `README_ACRSynth.md`, kapitola 19.

## MIDI v enginu OPL4

GM přehrávač z 86Boxu (YMF278B + YRW801): 16 kanálů, bicí na kanálu 10, 24 hlasů.
Zpracuje note on/off, program change, pitch bend, CC 1 (vibrato), 6/38/100/101
(RPN 0–2), 7, 10, 11, 64, 91 (≥ 64 = pseudo-reverb), 120, 121, 123–127. Varianty
nejsou, preset = program na kanálu 1 (128 GM). Knoby: CC 1, 10, 11, 64, 91; táhla
hlasitost kanálů 1–8 a 10. `README_ACRSynth.md`, kapitola 20.

## MIDI v enginu SID

Commodore 64 SID (reSIDfp), 3 hlasy. Varianta = model čipu (MOS 6581 / CSG 8580),
preset = program (9, program change 0–8). Velocity = výdrž obálky a hloubka
otevření filtru. CC 1 vibrato nebo PWM (podle programu), 74 cutoff, 71 rezonance,
70 šířka pulzu, 80 typ filtru (vyp. / LP / BP / HP / notch), 73 / 75 / 79 / 72
ADSR, 76 rychlost LFO, 77 hloubka PWM, 78 rychlost arpeggia, 7 volume,
11 expression, 64 sustain, 120/121/123, pitch bend. Program Drum Kit: bicí podle
noty (GM rozložení). Knoby: CC 74, 71, 70, 80, 73, 75, 79, 72; táhla CC 7, 11, 1,
76, 77, 78. `README_ACRSynth.md`, kapitola 21.
## MIDI v enginu Chips

8bitové zvukové čipy (AY-3-8910, YM2149, SN76489, SAA1099, POKEY, NES APU, Game
Boy, Konami SCC, HuC6280; od 2026-12-20 i NES+VRC6, NES+N163, NES+FDS, NES+MMC5,
WonderSwan, Virtual Boy, Atari Lynx; od 2026-12-23 MSM5232, X1-010, ES5503 DOC, RF5C164,
K005289) s MIDI vrstvou: každý kanál vlastní nástroj (program
change v rozsahu presetů čipu), kanál 10 bicí na šumu (NES i vzorek DMC). Zpracuje
note on/off, pitch bend (±2), CC 1 (vibrato), 7, 10 (SAA1099, HuC6280, WonderSwan, Virtual Boy, Lynx, X1-010, RF5C164), 11, 64,
120, 121, 123, system reset; SysEx se ignoruje (MSM5232: bez dynamiky, CC 120 resetuje
čip). Varianta = čip, preset = nástroj na kanálu 1. Knoby: CC 1, 10, 11, 64; táhla hlasitost kanálů 1–8 a 10.
`README_ACRSynth.md`, kapitola 22.
## MIDI v enginu Theremin

Monofonní, poslední stisknutá nota vede (legato s glissandem), sustain drží notu.
CC 1 vibrato navíc, 2 anténa hlasitosti (výchozí 127), 5 čas glissanda,
7 volume, 11 expression, 17 šum a nestabilita (výška jen z MIDI not), 18 / 19 / 91 čas / zpětná vazba / mix echa, 64 sustain, 70 tvar
vlny, 71 / 74 síla / kmitočet formantu, 76 / 77 / 78 rychlost / hloubka / náběh
vibrata, RPN 0 rozsah pitch bendu (výchozí 2), 120, 121, 123. Pitch bend,
aftertouch (hlasitost a vibrato), program change 0–11. Tlačítka: varianta = model
(RCA, Etherwave, Sci-Fi), preset = program (12, vybere i model). Knoby: CC 5 (délka
klouzání), 76, 77, 70, 74, 17, 91; táhla: CC 2 (anténa hlasitosti), 7, 11, 18, 19, 71, 78.
`README_ACRSynth.md`, kapitola 23.
## MIDI v enginu Sampler

Přehrávač obrazů Akai S1000/S3000 a E-mu EIII / EOS, 32 hlasů, kanál
`[sampler] midi_channel` (0 = všechny). Varianta = svazek Akai / banka E-mu, preset
= program / preset (program change ho vybere a načte vzorky). Note on/off, pitch
bend, CC 1 (mod wheel → hloubka LFO), 7, 10, 11, 64, 120, 121, 123; relativně
k programu (64 = beze změny): CC 74 cutoff, 71 rezonance, 79 obálka filtru,
73 / 75 / 72 náběh / pokles / uvolnění, 76 rychlost LFO, 77 hloubka LFO. Knoby:
CC 74, 71, 79, 73, 75, 72, 76, 77; táhla CC 7, 11, 1, 10. SysEx se ignoruje.
`README_ACRSynth.md`, kapitola 24.

## MIDI v enginu AudioPCI

GM přehrávač bank ECW ovladače Ensoniq AudioPCI, 32 hlasů, 16 kanálů, bicí na
kanálu 10 (program = bicí sada banky). Varianta = banka ECW, preset = program na
kanálu 1. Note on/off, program change, CC 0 (bank select → GS variace banky),
pitch bend, RPN 0 / 1 / 2, CC 1 (vibrato podle citlivosti patche), 6, 7, 10, 11,
64, 100 / 101, 120, 121, 123; SysEx GM reset, GS reset, GM master volume. CC 91 / 93
zatím bez účinku. Knoby: CC 1, 10, 11, 64; táhla = hlasitost kanálů 1–8 a 10.
`README_ACRSynth.md`, kapitola 25.
## MIDI v enginu FM Chips

FM čipy Yamaha (YM2612 / YM3438, YM2151, YM2413, YM2203, YM2608, Y8950, YM2610,
YM3526; ymfm; YMF271 OPX port z MAME, od 2026-12-23 varianta 10, `[fmchips] chip = ymf271`,
16 algoritmů na CC 70, pan CC 10 plynule) s MIDI vrstvou: každý kanál vlastní nástroj (program change modulo
počet presetů čipu), kanál 10 bicí (rytmus YM2413 / Y8950 / YM3526, YM2608 s ROM
`fmchips/ym2608_adpcm_rom.bin` rytmus ADPCM-A čipu, YM2610 ADPCM-A ze sady
`fmchips/ym2610_adpcma.bin` nebo ROM YM2608, jinak FM, u YM2203 / YM2608 / YM2610
i šum SSG). Note on/off (velocity → úroveň nosičů), pitch bend (±2), CC 1 (vibrato),
7, 10 (vlevo / oba / vpravo), 11, 64, 120, 121, 123, system reset; relativně
k nástroji (64 = beze změny): CC 74 modulační index, 71 feedback, 70 algoritmus,
73 / 75 / 72 náběh / pokles / uvolnění, 76 rychlost vibrata (YM2413 jen ROM
nástroje, knoby nepůsobí). SysEx se ignoruje. Varianta = čip, preset = nástroj
na kanálu 1. Knoby: CC 74, 71, 70, 73, 75, 72, 1, 76; táhla hlasitost kanálů
1–8 a 10. `README_ACRSynth.md`, kapitola 26.
## MIDI v enginu Granular

Granulární syntéza z bloků Mutable Instruments Beads; nota = granulátor (max. 4),
výška zrn proti kořenové notě zdroje. Note on/off (velocity → hlasitost a hustota
zrn), program change = preset, pitch bend (±2), CC 7, 11, 64, 120, 121, 123, system
reset; absolutně: CC 70 pozice, 71 velikost, 72 hustota, 73 textura, 74 výška zrn
(64 = 0, ±24), 75 rozptyl, 76 zpětná vazba (vlny Beads: banka), 91 reverb, 77
dry/wet, 78 náběh, 79 uvolnění, 69 freeze (≥ 64). SysEx se ignoruje. Varianta =
zdroj (Saw chord, Vowels, Noise wind, Beads waves, soubory `granular/*.wav`),
preset = sada nastavení. Knoby: CC 70–76, 91; táhla: 7, 77, 69, 78, 79, 11.
`README_ACRSynth.md`, kapitola 27.

## MIDI v enginu Vector

Vektorová syntéza (Prophet VS / Wavestation, vlastní kód), 8 hlasů. Note on/off
(velocity → hlasitost a obálka filtru), program change = preset režimu, pitch bend
(±2), channel aftertouch = osa Y, CC 1 (mod wheel) = osa X, CC 7, 11, 64, 120, 121,
123, system reset; absolutně: CC 16 / 17 joystick X / Y (64 = střed), 18 rychlost
obálky vektoru a řad vln (64 = preset), 74 cutoff, 71 rezonance, 73 náběh, 75
pokles, 72 uvolnění, 76 rychlost LFO, 79 obálka filtru, 19 LFO na vektor, 77
vibrato, 93 chorus. SysEx se ignoruje. Varianta = režim (Vector VS, Wave sequence),
preset = zvuk. Knoby: CC 16, 17, 74, 71, 18, 73, 72, 76; táhla: 7, 11, 79, 75, 93,
19, 77. `README_ACRSynth.md`, kapitola 28.

## MIDI v enginu Faust

Fyzikální modely ve Faustu (předgenerované C++). Smyčce, flétna, klarinet a žestě
mono / legato (String ensemble 6 hlasů), ostatní až `voices` hlasů. Note on/off
(velocity → rychlost smyčce / síla úderu; flétna hlasitost), program change = preset
nástroje, pitch bend (±2), channel a poly aftertouch = přídavek tlaku smyčce /
dechu, CC 7, 11, 64, 91 (dozvuk), 120, 121, 123; absolutně: CC 2 tlak, 16 místo
(smyčec, úder, drnknutí; žestě dusítko), 74 jas, 17 charakter, 73 náběh, 72
uvolnění / dusítko, 75 doznění, 1 hloubka vibrata (vibrafon tremolo), 76 rychlost
vibrata. SysEx se ignoruje. Varianta = nástroj (Strings, Flute, Clarinet, Brass,
Bells, Music box & mallets, Guitar & harp), preset = sada parametrů. Knoby: CC 2,
16, 74, 17, 73, 72, 75, 76; táhla: 7, 11, 91, 1. `README_ACRSynth.md`, kapitola 29.
## MIDI v enginu Tape

Mellotron / Chamberlin (vlastní kód) nad sadami vzorků uživatele, 35 hlasů. Note
on/off (velocity jen mírně), program change = charakter pásku (preset), pitch bend
(±2), CC 7, 11, 64, 120, 121, 123, system reset; absolutně: CC 16 wow, 17 flutter,
18 délka pásku (1–12 s), 73 náběh hlavy, 74 tón, 19 saturace, 80 šum, 81 rychlost
motoru (64 = jmenovitá), 72 uvolnění, 82 nestejné ladění kláves. SysEx se ignoruje.
Varianta = sada pásků (`tape/<sada>/`), preset = charakter pásku. Knoby: CC 16, 17,
18, 73, 74, 19, 80, 81; táhla: 7, 11, 72, 82. `README_ACRSynth.md`, kapitola 30.
## MIDI v enginu Bristol

Emulace analogových syntezátorů z projektu Bristol (Minimoog, Moog Voyager,
Prophet-5, OB-X, Juno-60, ARP Odyssey), polyfonní nástroje `voices` (8), mono 1.
Note on/off (velocity), program change = preset (paměť Bristolu) aktuální varianty,
pitch bend (±2), channel aftertouch, CC 1 (mod wheel), 7, 11, 64, 120, 121, 123,
system reset; absolutně jako ovladače panelu emulace: CC 74 cutoff, 71 rezonance,
79 obálka filtru, 73 / 75 / 72 náběh / pokles / uvolnění VCA, 76 rychlost LFO,
5 glide, 94 ladění oscilátoru 2. SysEx se ignoruje. Varianta = nástroj, preset =
paměť. Knoby: CC 74, 71, 79, 73, 75, 72, 76, 5; táhla: 7, 11, 1, 94.
`README_ACRSynth.md`, kapitola 31.

## MIDI v enginu TX81Z

4-operátorová FM Yamaha (YM2414 TX81Z / DX11, YM2164 FB-01), 8 not, jeden hlas pro
všechny noty (`channel` 0 = všechny kanály). Note on/off (velocity), program change
= hlas banky, pitch bend (rozsah podle hlasu), CC 1 (mod wheel = hloubka LFO podle
hlasu), 7, 11, 64, 120, 121, 123, system reset; relativně k hlasu (64 = hodnota
hlasu): CC 70 algoritmus, 71 feedback, 74 úroveň modulátorů, 73 / 75 / 72 náběh /
pokles / uvolnění, 76 rychlost LFO, 77 hloubka LFO. SysEx Yamaha: banka VMEM
(`F0 43 0n 04 20 00`, 4104 B), hlas VCED (`F0 43 0n 03 00 5D`) s předchozím ACED
(`F0 43 0n 7E 00 21 "LM  8976AE"`), banka FB-01 (`F0 43 75 0n 00 00 0m`, 6363 B, nebo
`F0 43 0n 0C`, 6360 B) a hlas FB-01 (`F0 43 75 0n 08 00 00`, 139 B) → varianta
„SysEx bank“ / „SysEx voice“. Varianta = banka (`TX81Z built-in`, `FB-01 built-in`,
`tx81z/*.syx`), preset = hlas. Knoby: CC 70, 71, 74, 73, 75, 72, 76, 77; táhla: 7,
11, 1. `README_ACRSynth.md`, kapitola 32.

## MIDI v enginu CZ-101

Fázové zkreslení Casio (port čipu uPD933 z MAME), 8 hlasů čipu = 8 not (tón 1+2'
4 noty), jeden tón pro všechny noty (`channel` 0 = všechny kanály). Note on/off,
program change = tón banky, pitch bend (`pitch_bend_range`), CC 1 (mod wheel =
hloubka vibrata), 7, 11, 64, 120, 121, 123, system reset; relativně k tónu (64 =
hodnota tónu): CC 74 hloubka DCW, 71 rychlost obálky DCW, 73 / 72 náběh / uvolnění
DCA, 94 rozladění linky 2, 76 / 77 rychlost / hloubka vibrata; absolutně CC 70
citlivost na velocity (0 = bez). SysEx Casio: tón `F0 44 00 00 7n 20 pp` (264 B),
odpověď `… 7n 30` (263 B), tón CZ-1 (295 / 296 B s názvem) → varianta „SysEx tones“.
Varianta = banka (`CZ built-in`, `cz101/*.syx`), preset = tón. Knoby: CC 74, 71,
73, 72, 94, 76, 77, 70; táhla: 7, 11, 1. `README_ACRSynth.md`, kapitola 33.

## MIDI v enginu GZ-70SP

GM modul Casio (emulace GT913 s firmwarem z MAME): MIDI jde beze změny do
sériového vstupu emulovaného firmwaru (GM úroveň 1, 16 kanálů, bicí na kanálu 10,
GM reset SysExem), bez efektů. Preset = program change na kanálu 1. Knoby: CC 1,
10, 11, 64; táhla: hlasitost kanálů 1–8 a 10. ROM `gz70sp/romsxgm.bin`.
`README_ACRSynth.md`, kapitola 34.

## MIDI v enginu XG

XG moduly Yamaha DB50XG / MU10 / MU50 (emulace H8/300H a SWP00 s firmwarem z
MAME): MIDI jde beze změny do sériového vstupu emulovaného firmwaru (XG a GM, 16
kanálů, bicí na kanálu 10, SysEx XG / GM včetně XG System On, dozvuk, chorus a
variační efekt). Varianta = model (podle ROM na SD), preset = program change na
kanálu 1. Knoby: CC 1, 10, 91, 93, 74, 71, 73, 72; táhla: hlasitost kanálů 1–8 a
10. ROM ve složce `xg/` (`xg/README.txt`). `README_ACRSynth.md`, kapitola 35.

## MIDI v enginu TG100

GM modul Yamaha TG100 (emulace H8/520, GEW8 a YM3413 s firmwarem z MAME): MIDI jde
beze změny do sériového vstupu emulovaného firmwaru (GM, 16 kanálů, bicí na kanálu
10, dozvuk). Firmware zpracuje CC 1, 7, 10, 11, 64 a 91, CC 71–74 a 93 ignoruje.
Preset = program change na kanálu 1. Knoby: CC 1, 10, 11, 64, 91; táhla: hlasitost
kanálů 1–8 a 10. ROM ve složce `tg100/` (`tg100/README.txt`). `README_ACRSynth.md`,
kapitola 36.

## MIDI v enginu Pd

Pure Data přes libpd: všechny MIDI zprávy jdou do patche (`[notein]`, `[ctlin]`,
`[bendin]`, `[touchin]`, `[polytouchin]`, `[midiin]`, `[sysexin]`) kromě
**program change**, který přepne patch v bance (dokola). CC 7 nastaví hlasitost
enginu a jde i do patche. CC 120 / 123 pošlou note off všem drženým notám. Knoby
CC 20–27 a táhla CC 70–77 projdou beze změny, F9 = CC 7. Patche ve složce `pd/`
(`README_PD.md`). `README_ACRSynth.md`, kapitola 37.

## MIDI v enginu Combo

Tranzistorové combo varhany (vlastní kód), všechny klávesy najednou. CC 102–109 =
rejstříky F1–F8 modelu, CC 76 / 77 rychlost / hloubka vibrata, CC 74 jas, CC 19
saturace, CC 1 Leslie (< 64 pomalu, ≥ 64 rychle), CC 92 mix Leslie, CC 91 dozvuk,
CC 94 ladění ±50 centů, CC 80 perkuse, CC 81 basový manuál (Farfisa), CC 7 / 11
hlasitost / expression, CC 120 / 121 / 123. Program change = registrace modelu
(dokola). Knoby K1–K8 → CC 76, 77, 74, 19, 1, 92, 91, 94; táhla F1–F8 → CC 102–109,
F9 → CC 11. `README_ACRSynth.md`, kapitola 38.

## MIDI v enginu Home Keys

Klávesy Casio GT913 (CTK-551, CTK-601, CTK-630, CTK-530, AP-10) s původním
firmwarem: MIDI jde beze změny do emulovaného sériového vstupu, zprávy zpracuje
firmware (všechny kanály). `[homekeys] channel` 1–16 propustí jen jeden kanál a
přemapuje ho na kanál 1. Program change mimo počet hlasů modelu se zabalí (modulo).
Knoby K1–K6 → CC 1, 10, 11, 64, 91, 93; táhla F1–F8 → CC 7 kanálů 1–8, F9 → CC 7.
Nová sekce `[homekeys]` (`gain`, `channel`, `model`, `rom_path`), `default_synth =
homekeys`, SysEx `F0 7D 03 27 F7`. `README_ACRSynth.md`, kapitola 39 (2026-12-15).
Klávesy Yamaha PSR-11, PSS-170 a rodina GEW7 (bez MIDI): note on / off = stisk klávesy
v emulované matici (bez dynamiky, všechny kanály, nejnižší klávesa MIDI 36),
program change = tlačítka panelu (PSR-11, PSS-12, PSS-6 tlačítko hlasu, ostatní
dvě číslice, PSR-180 / 76 / 190 / 78 s tlačítkem Voice), CC / pitch bend / SysEx
se zahazují. `[homekeys] model` nově i `psr11`, `pss170`, `psr150`, `psr110`,
`psr75`, `psr180`, `psr76`, `pss12`, `pss6`, `psr190`, `psr78` (2026-12-15).

## MIDI v enginu Ensoniq

Ensoniq VFX / VFX-SD / SD-1 / SD-1 32 s původním firmwarem. Všechny kanály se
přemapují na kanál 1 firmwaru (`[ensoniq] channel` = jen jeden kanál). Program
change = program INT0–INT9 (60, dokola). Note, pitch bend, aftertouch, CC a SysEx
zpracuje firmware. Knoby K1–K4 → CC 1, 2, 4, 64; F9 → CC 7, ostatní nic.
Varianta (tlačítko 1) = model s ROM na SD. `README_ACRSynth.md`, kapitola 40.

## MIDI v enginu SC-88

GS moduly Roland SC-88 / SC-88Pro (emulace H8/510, XP a LSP s firmwarem z MAME, jen
Windows; na Pi 3 hlásí `Too slow for Pi 3`): MIDI jde přes HLE sub-CPU do firmwaru,
GS / GM zprávy a SysEx zpracuje firmware. **CC 74, 71, 73, 72** (cutoff, rezonance,
náběh, uvolnění) SC-88 nezná – engine je převede na GS NRPN 01 20 / 01 21 / 01 63 /
01 66 (CC 99, 98, 6) a pak NRPN null (7F 7F). Program change na kanálu 1 = preset
(tabulka GM, dokola). Knoby K1–K8 → CC 1, 10, 91, 93, 74, 71, 73, 72; táhla F1–F8 →
CC 7 kanálů 1–8, F9 → CC 7. Nová sekce `[sc88]` (`gain` 2,0, `model` auto / sc88 /
sc88pro, `rom_path` sc88), varianta = model, SysEx `F0 7D 03 29 F7`;
`default_synth = sc88`. Z plánovaných
enginů v menu odebrán SC-88Pro. `README_ACRSynth.md`, kapitola 41 (2026-12-15).

## MIDI v enginu Guitar

Fyzikální model kytary (vlastní kód), 6 strun (12strunná 12 smyček, basa 4).
Nota jde na nejnižší volnou strunu, síla úderu = hlasitost a jas, note off
ztlumí strunu, CC 64 ji nechá znít, pitch bend = ohyb, CC 1 = vibrato.
Program change = kytara aktuálního typu (dokola). Nové CC: 102 tělo, 103
přepínač snímačů, 104 místo úderu, 105 tlumení dlaní, 106 typ snímače, 107 strum,
108 drive, 109 tón, 110 zisk zesilovače, 111 mix těla, 112 mix zesilovače,
113 sustain; dále 72 doznění, 74 jas, 91 dozvuk, 7 / 11. Knoby K1–K8 → CC 102,
103, 104, 74, 105, 106, 107, 108; táhla F1–F9 → CC 7, 109, 110, 111, 91, 112,
113, 72, 11. Varianta (tlačítko 1) = typ, preset = kytara. SysEx `F0 7D 03 2A F7`.
`README_ACRSynth.md`, kapitola 42 (2026-12-15).

## MIDI v enginu Csound

Csound 7 (LGPL 2.1+), nástroje v souborech `.csd` ze SD (`csound/<banka>/`).
Kanálové zprávy jdou do Csoundu beze změny (význam určí `.csd`: `massign`,
`ctrl7`, `pchbend`…). **Program change** vybere preset v bance (dokola) a do
Csoundu nejde. SysEx se zahazuje. Knoby K1–K8 (CC 20–27) a táhla F1–F8
(CC 70–77) projdou beze změny a navíc nastaví řídicí kanály `k1`–`k8` a
`f1`–`f8` (`chnget`, 0–1). F9 → CC 7 = hlasitost enginu (kanál `f9`). Nová
sekce `[csound]` (`gain` 1,0, `path` csound, `bank`, `preset`), varianta =
banka, preset = `.csd`, SysEx `F0 7D 03 2B F7`; `default_synth = csound`.
`README_ACRSynth.md`, kapitola 43 (2026-12-15).
Blok `<CsOptions>` v `.csd` engine ignoruje a MIDI výstup z `.csd` zahazuje.
Banky na SD: `drone`, `drums`, `keys`, `physical`, `synth` (2026-12-15).

## MIDI v enginu AWE32

Sound Blaster AWE32 / AWE64 (čip EMU8000 z 86Boxu) jako GM modul se SoundFont 2
bankami. Note on/off, program change, CC 0 (banka, chybějící → 0), pitch bend
(RPN 0), CC 1 vibrato, 7, 10, 11, 64, 91 dozvuk, 93 chorus, 120, 121, 123; bicí
na kanálu 10 (banka 128). Knoby K1–K8 → CC 1, 10, 91, 93, 11, 64; táhla F1–F8
hlasitost kanálů 1–8, F9 bicí (kanál 10). Varianta = banka `.sf2`, preset =
program kanálu 1. Nová sekce `[awe32]`, SysEx `F0 7D 03 2C F7`;
`default_synth = awe32`. `README_ACRSynth.md`, kapitola 44 (2026-12-18).

## MIDI v enginu GUS

Gravis UltraSound (čip GF1 z 86Boxu) jako GM modul s patchi Gravis (`.pat`).
Note on/off, program change, pitch bend (RPN 0, RPN 1/2 ladění), CC 1 vibrato,
7, 10, 11, 64, 120, 121, 123; bicí na kanálu 10; GM / GS reset, GM master
volume. Knoby K1–K5 → CC 1, 10, 11, 7, 64; táhla F1–F8 hlasitost kanálů 1–8,
F9 bicí (kanál 10). Varianta = sada patchů (`*.cfg` TiMidity nebo
`ultrasnd.ini`), preset = program kanálu 1. Nová sekce `[gus]` (`gain`,
`path`, `voices`), SysEx `F0 7D 03 2D F7`; `default_synth = gus`.
`README_ACRSynth.md`, kapitola 45 (2026-12-18).

InterWave (2026-12-21): za variantami GF1 jsou tytéž sady jako `IW <sada>` –
čip InterWave (GUS PnP) v rozšířeném režimu: 32 hlasů při 44,1 kHz, RAM 8 MB,
plynulé panorama, vibrato (patch, CC 1) a tremolo z LFO čipu. Nový klíč
`[gus] interwave` (`off`*/`on`: InterWave při startu). Sady `.FFF`/`.DAT` a ROM
`IWROM.BIN` zatím ne.

## MIDI v enginu Paula

Amiga Paula (vlastní emulace z ACRComp) hraje vzorky z modulů MOD. Note on/off
(note off vypne kanál hned, Paula nemá obálku), program change + bank select
(CC 0): vzorek = banka × 128 + program; pitch bend (RPN 0, výchozí ±2), CC 7,
10 (pod 43 levé kanály 0+3, nad 85 pravé 1+2), 11, 64, **80 filtr LED (≥ 64
zapnuto)**, 120, 121, 123; kanál 10 = bicí sada (nota 36 = vzorek
banky/programu kanálu 10, další klávesy další vzorky, nativní výška); GM / GS
reset. Knoby K1–K5 → CC 80, 10, 11, 7, 64; táhla F1–F8 hlasitost kanálů 1–8,
F9 bicí (kanál 10). Varianta = podsložka `paula/<složka>/` s moduly, preset =
vzorek kanálu 1. Nová sekce `[paula]` (`gain`, `path`, `voices` 4/8/12/16,
`base_note` 60), SysEx `F0 7D 03 2E F7`; `default_synth = paula`.
`README_ACRSynth.md`, kapitola 46 (2026-12-20).

## MIDI v enginu LinnDrum

Linn LM-2 LinnDrum (zvukové obvody z MAME, bez firmwaru). Note on na kanálu
`[linndrum] channel` (10, 0 = všechny): velocity ≥ 64 hlasitější varianta,
virbl 3 úrovně; program change = kit (0 GM, 1 GM stereo, 2 zvuky panelu od
noty 36); CC 7 master, CC 120. Na všech kanálech CC 102–109 trimry (snare,
hi / mid / lo tom, hi / lo konga, délka hi-hatu, takt mux), CC 110–117
hlasitosti skupin mixpultu, CC 118 master; GM / GS reset. Knoby K1–K8 →
CC 102–109, táhla F1–F8 → CC 110–117, F9 → CC 118. Varianta = sada EPROM
(jedna), preset = kit. Nová sekce `[linndrum]` (`gain`, `path`, `channel`,
`preset`), SysEx `F0 7D 03 2F F7`; `default_synth = linndrum`.
`README_ACRSynth.md`, kapitola 47 (2026-12-20).

## MIDI v enginu DMX

Oberheim DMX (zvukové obvody z MAME, bez firmwaru). Note on na kanálu
`[dmx] channel` (10, 0 = všechny) spustí hlasovou kartu v režimu 1–3 (bas a
virbl podle velocity ≥ 96 / ≥ 48 / méně, zavřený hi-hat ≥ 96 Accent, ride,
tamburína a shaker ≥ 64 varianta 2); program change = kit (0 GM mono, 1 GM
stereo, 2 zvuky panelu od noty 36); CC 7 master, CC 120. Na všech kanálech
CC 102–109 trimry PITCH ADJ. (bas, snare, hi-hat, tom 1, tom 2, činel,
perkuse 1, perkuse 2), CC 110–117 táhla hlasitosti, CC 118 master; GM / GS
reset. Knoby K1–K8 → CC 102–109, táhla F1–F8 → CC 110–117, F9 → CC 118.
Varianta = sada EPROM (jedna), preset = kit. Nová sekce `[dmx]` (`gain`,
`path`, `channel`, `preset`), SysEx `F0 7D 03 30 F7`; `default_synth = dmx`.
`README_ACRSynth.md`, kapitola 48 (2026-12-20).

## MIDI v enginu Physical: Warps a Tides

| Zpráva | Funkce | Od |
|---|---|---|
| program change 12–23 / 24–35 | modely Warps / Tides (12 + 12) | 2026-12-23 |
| CC 102–110, 72 / 73 / 75 (Warps) | algoritmus, timbre, level 1, level 2, ladění modulátoru, vlna modulátoru, nosná, rozladění, sustain; release / attack / decay | 2026-12-23 |
| CC 102–112 (Tides) | shape, slope, smoothness, shift, režim výstupů, režim obálky, čas / sklon / tvar obálky, oktáva, stereo šíře | 2026-12-23 |
| knoby / táhla | vlastní profil modulů Warps a Tides (`GetControllerProfile()` = modul) | 2026-12-23 |

## Engine Pico (D-50, M1, Solina, Prophet VS, JV-880, Juno-60, reface DX, reface CP, OB-X, reface YC, Mellotron, RD, Minimoog)

Od 2026-12-21 jsou D-50, M1 a Solina **nástroje enginu Pico** (51, SysEx
`F0 7D 03 33 F7`, `default_synth = pico`): varianta = nástroj, MIDI, SysEx
a knoby nástrojů beze změny (oddíly níž). Klíče cfg jsou v sekci `[pico]`
s prefixem nástroje (`d50_…`, `m1_…`, `solina_…`), `[pico] instrument` vybírá
nástroj po startu. `README_PICO.md`, `README_ACRSynth.md`, kapitola 51.

Od 2026-12-22 čtvrtý nástroj **Prophet VS** (PicoFaceVS, bez ROM): omni,
pitch bend, channel pressure, CC 1 / 4 mod wheel, **CC 16 / 17 joystick X / Y**,
CC 74 / 71 / 79 / 73 / 72 / 18 posun cutoffu, rezonance, obálky filtru, náběhu,
doznění a času obálky mixu (64 = program), 93 chorus, 76 rychlost LFO, 5 glide,
7 hlasitost, 64 / 66 hold, 69 alternativní doznění VS, 120 / 121 / 123;
SysEx VS `F0 01 0A nn` (program do aktuální banky). Varianta = banka
(„ACRSynth“ + `*.syx` v `[pico] prophetvs_path`), preset = program.

Od 2026-12-22 pátý nástroj **JV-880** (PicoFaceJV, ROM JV-880 v `jv880/`): omni,
note on/off, pitch bend (rozsah z patche, RPN 0), RPN 1 / 2 ladění, aftertouch,
program change 0–63 Preset A / 64–127 Preset B, po CC 0 = 80 Internal; CC 1,
5 / 65 portamento, 7, 10, 11, 64 sustain, **CC 74 / 71 / 73 / 75 / 72 posun
cutoffu, rezonance, náběhu, poklesu a doznění TVA všech tónů** (64 = patch, od
další noty), 91 / 93 podíl dozvuku / chorusu patche, 120 / 121 / 123–127.
SysEx JV-880 ne. Varianta = banka (Preset A, Preset B, Internal), preset = patch.

Od 2026-12-23 šestý nástroj **Juno-60** (PicoFaceJ6, bez ROM, 6 hlasů): omni,
note on/off bez velocity, pitch bend (CC 20 rozsah), program change 0–55 (56
továrních patchů), CC 7 hlasitost, 11 expression, 64 sustain, 69 HOLD, 120 / 121 /
123 a **ovladače panelu Juna na CC tabulky PicoFaceJ6** (3, 9, 21–31, 71–76, 85–87,
93, 102–110; přehled v `README_PICO.md`). SysEx ne, bez variant.

Od 2026-12-23 sedmý nástroj **reface CP** (PicoFaceCP, mda-EPiano, 64 hlasů): omni,
note on/off s velocity, pitch bend ±2, program change 0–15 (16 presetů), CC 1
hloubka tremola / wah, 7, 11, 64 / 66 sustain, 67 soft pedál, 120 / 121 / 123,
**CC panelu reface CP** (80 typ, 81 drive, 17 / 85 / 88 přepínače efektů, 18 / 19,
86 / 87, 89 / 90 hloubky a rychlosti, 91 dozvuk) a navíc **74 treble, 71 hardness,
75 decay, 72 release** (parametry mda). SysEx reface CP ne, bez variant.

Od 2026-12-23 osmý nástroj **OB-X** (PicoFaceOB, port OB-Xf, 8 hlasů): omni, note
on/off s velocity, pitch bend (±2, CC 85 = ±12), **program change = banka (CC 32)
× 128 + program** přes 351 patchů, CC 1 vibrato, 7, 11, 64, 120 / 121 / 123 a **CC
parametrů z tabulky PicoFaceOB** (`ob_params.h`: 5, 20–29, 70–81, 84, 86, 87, 92–95,
102–119). Varianta = kategorie patchů. SysEx ne.

Od 2026-12-23 devátý nástroj **reface YC** (PicoFaceYC, 16 hlasů): omni, note on/off,
pitch bend ±2, **CC podle Data List reface YC** (80 vlna, 102–110 stopy, 111 / 112 /
113 perkuse, 79 / 77 vibrato / chorus, 18 zkreslení, 19 rotary, 91 dozvuk), CC 1
rotary pomalu / rychle, 7, 11, 64, 120 / 121 / 123 / 126 / 127. **Program change 0–13
= registrace ACRSynth** (reface YC program change nemá). Bez variant, SysEx ne.

Od 2026-12-23 jedenáctý nástroj **Mellotron** (PicoFaceMT, 16 hlasů): omni, note on/off
(klávesy G2–F5), pitch bend ±2, **CC podle PicoFaceMT** (3 volič stop, 7, 12 / 13 wow /
flutter, 64, 71 saturace, 72 / 73 doznění / náběh, 74 tón, 120 / 123) a navíc ACRSynth
14 / 15 / 16 pásek na stopě A / B / C, 75 cvaknutí, 76 tah pásku, 77 velocity, 78 délka
pásku (≥ 64 = 8 s), 79 návrat pásku, 121. **Program change 0–9 = pásek na stopě A.**
Bez variant, SysEx ne.

Od 2026-12-23 dvanáctý nástroj **RD** (PicoFaceRD, 16 hlasů na 20 kHz / 10 na 32 kHz): omni,
note on/off (mimo 21–108 o oktávy dovnitř), pitch bend ±2, CC 64, **CC podle PicoFaceRD**
(92 / 93 / 95 tremolo / chorus / phaser zap., 94 ladění, 102–111 efekty, 108 hlasitost, 121,
123) a navíc ACRSynth 7 hlasitost a 120. **Program change 0–15 = patch** (MKS-20 0–7, MK-80
8–15). Bez variant, SysEx ne.

Od 2026-12-23 třináctý nástroj **Minimoog** (PicoFaceMD, mono): omni, note on/off (celý
rozsah, priorita nejnižší noty, velocity se ignoruje), pitch bend podle ovladače Bend (±2),
**CC podle tabulky panelu PicoFaceMD** (každý ovladač vlastní CC: 1, 3, 5, 7, 9, 12–31, 65,
70, 71, 73–82, 85–91, 93, 102–117), 64, 120 / 121 / 123. **Program change 0–24 = preset.**
Bez variant, SysEx ne.

## MIDI v enginu D-50

Roland D-50 (PicoFaceD5, LA syntéza), monotimbrální na `[d50] channel`
(0 = omni). Note on/off, pitch bend (RPN 0, výchozí ±2, max 12), channel
aftertouch, program change = patch 1–64, bank select (CC 0) = banka `.syx`;
CC 1 modulace, 5 doba portamenta, 7, 8 balance horní / dolní tón, 11, 12 typ
reverbu (32), 64, 65 portamento, 71 rezonance a 74 cutoff (64 = patch), 76
rychlost chorusu, 91 reverb, 93 chorus, 120, 121, 123. SysEx Roland D-50 DT1
(`F0 41 dev 14 12 aa bb cc … sum F7`): dočasná oblast 00-00-00 a paměť patchů
02-00-00 (v RAM). Knoby K1–K8 → CC 74, 71, 8, 93, 91, 12, 5, 76; táhla F1–F3
→ CC 7, 11, 1. Varianta = banka `*.syx` ze složky `d50/` (bez bank 8 presetů),
preset = patch. Nová sekce `[d50]` (`gain`, `path`, `channel` 0, `voices` 16),
SysEx `F0 7D 03 33 F7`; `default_synth = d50`. `README_ACRSynth.md`, kapitola
51 (2026-12-20). Od 2026-12-21 nástroj Pico (`[pico] d50_…`).

## MIDI v enginech TR-707 a RZ-1

Bicí automaty ze zvukových obvodů MAME (bez firmwaru), oba na kanálu
`channel` (výchozí 10, 0 = všechny). Note on spustí zvuk (note off se
ignoruje), program change = kit (0 GM, 1 GM mono / GM stereo, 2 pady od noty
36), CC 7 a 120 na kanálu bicích; **CC 102–109 ladění** skupin (64 =
originál, ±12 půltónů), **CC 110–117 táhla / hlasitosti** skupin, **CC 118
master** (na všech kanálech); GM / GS reset vrátí táhla. Knoby K1–K8 → CC
102–109, táhla F1–F8 → CC 110–117, F9 → CC 118.
- **TR-707:** velocity = úroveň akcentu (6bitový DAC 24–63). Nová sekce
  `[tr707]` (`gain` 1,0, `path` `tr707`, `channel` 10, `preset` 0), SysEx
  `F0 7D 03 34 F7`, `default_synth = tr707`. `README_ACRSynth.md`, kapitola 52.
- **RZ-1:** velocity ≥ 100 = akcent, jinak normál; noty 60–63 = vzorky 1–4
  (`sample1.wav`–`sample4.wav` ve složce ROM). Nová sekce `[rz1]` (`gain`,
  `path` `rz1`, `channel`, `preset`), SysEx `F0 7D 03 35 F7`,
  `default_synth = rz1`. `README_ACRSynth.md`, kapitola 53.
- Menu: engine „TR-707“ / „RZ-1“, varianta = sada ROM, preset = kit; bez ROM
  „Missing TR-707 ROMs“ / „Missing RZ-1 ROMs“, hint „ROMs -> tr707/“ /
  „ROMs -> rz1/“ (2026-12-20).

## MIDI v enginu MKS-20

Roland MKS-20 / RD-1000 (a Rhodes MK-80) z originálních ROM (librdpiano).
Noty na všech kanálech, sustain (CC 64) zpracuje firmware; program change
0–7 nebo **CC 102** = zvuk; **CC 93 / 76** hloubka (0 = vypnuto) / rychlost
chorusu, **CC 92 / 77** hloubka (0 = vypnuto) / rychlost tremola, **CC 74**
jas, CC 7, 11, 120, 121, 123. Knoby K1–K7 → CC 102, 93, 76, 92, 77, 74, 64;
táhla F1 hlasitost (CC 7), F2 expression (CC 11). Varianta = model podle ROM
v `mks20/`, preset = zvuk. Nová sekce `[mks20]` (`gain`, `path`, `tone`,
`chorus`, `chorus_rate`, `chorus_depth`, `tremolo`, `tremolo_rate`,
`tremolo_depth`), SysEx `F0 7D 03 36 F7`; `default_synth = mks20`. `README_ACRSynth.md`, kapitola 54 (2026-12-20).

## MIDI v enginu Geonkick

Perkusní syntéza (DSP Geonkicku). Note on na kanálu bicích (`[geonkick]
channel`, výchozí 10, 0 = všechny) podle GM mapy kitu, velocity = úroveň,
note off se ignoruje; program change na kanálu bicích = kit; CC 7, 11, 120,
121, 123 na kanálu bicích; CC 102–118 na kterémkoli kanálu: 102 ladění,
103 délka, 104 tón, 105 drive, 106 úroveň, 107 panorama vybrané perkuse,
108 ladění kitu, 109 výběr perkuse, 110–117 hlasitost skupin (kopák, virbl,
tleskání / rim, hi-hat, tomy, činely, perkuse, ostatní), 118 master; GM / GS
reset. Knoby K1–K8 → CC 102–109, táhla F1–F9 → CC 110–118. Varianta = kit,
preset = perkuse. SysEx `F0 7D 03 39 F7` (číslo 57).
`README_ACRSynth.md`, kapitola 57 (2026-12-23).

## MIDI v enginu Demoscene

Syntezátory z demoscény (WaveSabre Falcon / Slaughter, Tunefish 4). Note
on/off (WaveSabre bez velocity), program change = patch zvoleného
syntezátoru, CC 0 (bank select 0–2) = syntezátor pro další program change,
CC 1 mod wheel (WaveSabre vibrato, Tunefish mod matrix), CC 5 glide, CC 7,
11, CC 64 sustain, CC 76 rychlost vibrata / LFO 1, CC 102–109 osm parametrů
syntezátoru, CC 120, 121, 123, pitch bend ±2 půltóny, GM / GS reset; kanál
`[demoscene] channel` (0 = všechny). Knoby K1–K8 → CC 102–109 (profil podle
syntezátoru), táhla F1–F5 → CC 7, 11, 1, 76, 5. Varianta = syntezátor,
preset = patch. SysEx `F0 7D 03 3B F7` (číslo 59).
`README_ACRSynth.md`, kapitola 59 (2026-12-23).

## MIDI v enginu Prophet-5

Analogové hlasy Prophet-5 rev 3 a Six-Trak z MAME bez firmwaru. Note on/off na
všech kanálech (monotimbrální, 5 / 6 hlasů, bez velocity), program change =
patch modelu, pitch bend ±2 půltóny, CC 1 mod wheel, 5 glide, 7, 11, 64,
71 rezonance, 72 / 73 / 75 uvolnění / náběh / pokles (obě obálky), 74 cutoff,
76 rychlost LFO, 77 poly-mod osc B (Six-Trak: modulace filtru VCO), 78 šum,
79 obálka filtru, 94 rozladění osc B (Six-Trak: unisonu), 102 unison (≥ 64),
120, 121, 123. Knoby K1–K8 → CC 74, 71, 79, 73, 75, 72, 77, 5; táhla F1–F6
→ CC 7, 11, 1, 78, 76, 94. Varianta = model, preset = patch. SysEx
`F0 7D 03 38 F7` (číslo 56). `README_ACRSynth.md`, kapitola 56 (2026-12-22).

## MIDI v enginu MIDIverb

Efekt Alesis MIDIverb (DSP z MAME) s vestavěným zdrojem. Note on/off na všech
kanálech hraje zdroj (8 hlasů), program change 0–62 (kterýkoli kanál) =
program efektu 1–63, CC 91 mix dry/wet, CC 102 zdroj (pluck / pad / bell /
perc), CC 103 délka tónu, CC 104 barva, CC 105 vstupní úroveň (64 = 1×),
CC 106 program knobem, CC 7, 11 (před efektem), 64, 120, 121, 123; GM / GS
reset. Knoby K1–K6 → CC 91, 106, 102, 103, 104, 105; táhla F1 CC 7, F2 CC 11.
Varianta = sada ROM (MIDIverb `mvobj_2-6-86.u51`, MIDIFEX
`midifex_7-17-86.u51` ve `midiverb/`), preset = program. Nová sekce
`[midiverb]` (`gain`, `path`, `variant`, `program`, `source`, `mix`), SysEx
`F0 7D 03 37 F7` (číslo 55); `default_synth = midiverb`.
`README_ACRSynth.md`, kapitola 55 (2026-12-20).

## MIDI v enginu Speech

Zpívající řečové čipy (SP0256-AL2, Votrax SC-01-A, TMS5220, TMS5100, MEA 8000;
porty z MAME). Mono, každý note on zazpívá další slabiku fráze ve výšce noty,
legato bez nové slabiky. Program change = fráze (11 presetů), pitch bend
(výchozí ±2), CC 1 vibrato, 5 glide, 7, 11, 64, 71 jas, 74 posun formantů,
76 / 77 / 78 rychlost / hloubka / zpoždění vibrata, **102 režim věta (≥ 64)**,
**103 restart fráze (≥ 64)**, 120, 121, 123. **Nový SysEx `F0 7D 20 <fonémy
SAM v ASCII> F7`** = vlastní text (preset „SysEx text“). Knoby K1–K8 → CC 5,
74, 76, 77, 78, 102, 103, 71; táhla F1 CC 7, F2 CC 11. Varianta = čip,
preset = fráze. Nová sekce `[speech]` (`gain`, `channel`, `variant`, `preset`,
`pitch_bend_range`, `path` = `speech`), ROM `speech/sp0256-al2.bin` a
`speech/sc01a.bin` (nedistribuují se). SysEx `F0 7D 03 31 F7`;
`default_synth = speech`. `README_ACRSynth.md`, kapitola 49 (2026-12-20).

## MIDI v enginu SNES

Super Nintendo S-DSP (blargg snes_spc 0.9.0) jako GM modul s 8 hlasy. Note
on/off, program change (128 programů GM, vzorek na rodinu), pitch bend
(RPN 0, výchozí ±2), RPN 1/2 ladění, CC 1 vibrato, 7, 10, 11, 64, **91 poslání
do echa čipu, 80 zpoždění echa (EDL), 81 zpětná vazba (EFB), 82 filtr FIR
(0–31 flat, 32–63 low-pass, 64–95 high-pass, 96–127 band-pass)**, 120, 121,
123–127; kanál 10 bicí; GM / GS reset, GM master volume. Knoby K1–K8 → CC 91,
80, 81, 82, 1, 10, 7, 64; táhla F1–F8 hlasitost kanálů 1–8, F9 bicí (kanál 10).
Varianta = zdroj vzorků („Built-in“ nebo SoundFont ze `snes/` a `soundfonts/`
převedený do BRR), preset = program kanálu 1. Nová sekce `[snes]` (`gain`,
`path`, `echo_delay` 0–15, `echo_feedback`, `echo_filter` 0–3), SysEx
`F0 7D 03 32 F7`; `default_synth = snes`. `README_ACRSynth.md`,
kapitola 50 (2026-12-20).

## MIDI v enginu M1

Korg M1 (engine PicoFaceM1). Všechny kanály = globální kanál M1 (omni). Program
change = program 0–99, po **CC 0 = 1** kombinace (CC 0 = 0 programy); pitch
bend (joystick X), CC 1 / CC 2 joystick +Y / −Y, channel aftertouch, CC 7,
64 damper, **65 rotary speaker pomalu / rychle**, **74 / 71 / 73 / 72 posun
cutoff, VDF EG intensity, náběhu a uvolnění programu** (64 = beze změny, jen
režim programu), 120, 121, 123–127, System Reset. SysEx Korg M1 `F0 42 3n 19`:
40h dump programu a 49h kombinace (hraje se hned, název „P** / C**“), 4Ch /
4Dh / 50h / 51h do paměti (do 6 400 B). Knoby K1–K7 → CC 74, 71, 73, 72, 1,
2, 65; táhlo F1 → CC 7. Varianta = banka (`Factory` nebo `m1/*.syx`), preset
= P00–P99 / C00–C99. Nová sekce `[m1]` (`gain`, `path` `m1`, `voices` 1–16),
SysEx `F0 7D 03 38 F7` (56; ve větvi před sloučením 47 = `2F`);
`default_synth = m1`. ROM se převádí nástrojem
`tools/m1_extract/m1_make_sd.py` do `m1/m1rom.bin`. `README_ACRSynth.md`,
kapitola 56 (2026-12-20). Od 2026-12-21 nástroj Pico (`[pico] m1_…`).

## MIDI v enginu Solina

ARP / Eminent Solina String Ensemble (DSP PicoFaceSM). Kanál `[solina] channel`
(0 = omni), bez dynamiky. Program change = preset 1–10 (modulo), pitch bend
±2 půltóny (hlavní oscilátor), CC 64 sustain pedál, **CC 73 crescendo, 72
sustain, 93 hloubka ensemble (0 = ensemble vypnutý), 76 rychlost ensemble,
92 / 77 hloubka / rychlost tremola, 74 tón (64 = originál), 94 šíře sterea,
95 phaser (0 = vypnutý, jinak barva)**, **CC 102–107 úrovně registrů**
Contrabass, Cello, Viola, Violin, Trumpet, Horn, **108 Bass Volume**, 11
expression, 7 hlasitost, 120 / 121 / 123, System Reset. Knoby K1–K8 → CC 73,
72, 93, 76, 92, 74, 94, 95; táhla F1–F9 → CC 102–108, 11, 7. Varianta =
charakter ensemble (Solina, String Machine, Solina Phaser, Mono 1974), preset
= registrace. Nová sekce `[solina]` (`gain`, `channel`, `variant` 1–4,
`preset` 1–10), SysEx `F0 7D 03 39 F7` (57); `default_synth = solina`.
`README_ACRSynth.md`, kapitola 57 (2026-12-20). Od 2026-12-21 nástroj Pico (`[pico] solina_…`).
