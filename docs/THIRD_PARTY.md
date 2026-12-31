# Third-party code and licences

ACRSynth is a fork of [mt32-pi](https://github.com/dwhinham/mt32-pi) (GPL-3.0-or-later) and is distributed under
the **GNU GPL v3** (see `LICENSE`). Every component below is GPL-compatible with that. Licences are as recorded
when the code was imported; the authoritative text is in each project's own repository and file headers.
Original copyright headers are kept in the sources.

## Git submodules (`external/`)

| Component | Used by | Licence |
|---|---|---|
| [circle-stdlib](https://github.com/smuehlst/circle-stdlib) (Circle, newlib, lwIP, FatFs) | bare-metal framework | GPL-3.0 / mixed permissive (see project) |
| [Munt](https://github.com/munt/munt) | MT-32 | LGPL-2.1-or-later (mt32emu) |
| [FluidSynth](https://github.com/FluidSynth/fluidsynth) | SoundFont | LGPL-2.1 |
| [inih](https://github.com/benhoyt/inih) | config parser | BSD-3-Clause |
| [setBfree](https://github.com/pantherb/setBfree) | Hammond | GPL-2.0-or-later |
| [Synth_Dexed](https://codeberg.org/dcoredump/Synth_Dexed) | DX7 | GPL-3.0 (MSFA part Apache-2.0) |
| [ymfm](https://github.com/aaronsgiles/ymfm) | OPL / FM chips | BSD-3-Clause |
| [MiniSynth Pi](https://github.com/rsta2/minisynth) | MiniSynth | GPL-3.0 |
| [Open303](https://github.com/RobinSchmidt/Open303) | Open303 | MIT |
| [eurorack](https://github.com/pichenettes/eurorack) + [stmlib](https://github.com/pichenettes/stmlib) (Mutable Instruments) | Plaits, Physical (Elements, Rings, Warps, Tides 2), Granular | MIT |
| [AMY](https://github.com/shorepine/amy) | AMY | MIT |
| [Mini-JV880](https://github.com/giulioz/mini-jv880) | JV-880 | **Nuked-SC55 licence: no commercial use, not GPL-compatible.** Local builds only, see below. |

## Code copied into `src/` and `include/` (see the file headers)

| Component | Used by | Licence |
|---|---|---|
| [Nuked-SC55](https://github.com/nukeykt/Nuked-SC55) | SC-55 | GPL-2.0-or-later |
| [86Box](https://github.com/86Box/86Box) (SoundScape, OPL4 player; Musashi MIT, ES5506 from MAME BSD-3) | SoundScape, OPL4 | GPL-2.0-or-later |
| [MAME](https://github.com/mamedev/mame) (uPD933 and others) | CZ-101, GZ-70SP, XG, TG100, Home Keys, Ensoniq, SC-88, LinnDrum, DMX | BSD-3-Clause / GPL-2.0-or-later (per file) |
| [MAME](https://github.com/mamedev/mame) `roland_tr707.cpp` (AJR, m1macrophage), `rz1.cpp` + `upd934g.cpp` (Dirk Best), commit 148ff819 – sound circuits only, ported | TR-707, RZ-1 | BSD-3-Clause |
| [MAME](https://github.com/mamedev/mame) `alesis/midiverb.cpp` (m1macrophage): MIDIverb DSP and analog path | MIDIverb | BSD-3-Clause |
| [MAME](https://github.com/mamedev/mame) `sequential/prophet5.cpp`, `sixtrak.cpp` and sound devices `cem3340`, `cem3320`, `cem3310`, `cem3394`, `va_vcf`, `va_vco`, `va_ops` (m1macrophage, Aaron Giles), commit 148ff819 – voice circuits only, ported | Prophet-5 | BSD-3-Clause |
| [MAME](https://github.com/mamedev/mame) sound chips `msm5232.cpp` (Jarek Burczynski, Hiromitsu Shioya; **GPL-2.0+**, ported), `x1_010.cpp` (Luca Elia), `es5503.cpp` (R. Belmont), `rf5c68.cpp` (Olivier Galibert, Aaron Giles), `k005289.cpp` (Bryan McPhail), commit 148ff819 – rewritten without the MAME framework (`ChipMsm5232`, `ChipArcade`), no ROM | Chips | GPL-2.0-or-later (MSM5232) / BSD-3-Clause |
| [MAME](https://github.com/mamedev/mame) sound devices `okiadpcm`, `okim6295`, `upd7759`, `msm5205`, `okim6258`, `ymz280b`, `k053260`, `segapcm` (Mirko Buffoni, Aaron Giles, Andrew Gardner, Juergen Buchmueller, Mike Balfour, Howie Cohen, Olivier Galibert, Barry Rodewald, Ernesto Corvi, Alex W. Jackson, Hiromitsu Shioya), commit 148ff819 – ADPCM decoders and chip logic, ported without the MAME framework (`src/synth/adpcm/adpcmchips.cpp`) | ADPCM | BSD-3-Clause |
| [MAME](https://github.com/mamedev/mame) `ymf271.cpp` / `ymf271.h` (superctr), commit 148ff819 – Yamaha YMF271 (OPX) FM part only, ported without the MAME framework (`src/synth/fmchips/ymf271.cpp`); PCM part, timers and external memory removed, no ROM | FM Chips | BSD-3-Clause |
| [MAME](https://github.com/mamedev/mame) speech chips: `sp0256.cpp` (Joseph Zbiciak, Tim Lindner), `votrax.cpp` (Olivier Galibert), `tms5220.cpp` / `tms5110.cpp` (Frank Palazzolo, Aaron Giles, Jonathan Gevaryahu, Raphael Nabet, Couriersud, Michael Zapf), `mea8000.cpp` (Antoine Miné); ported via ACRComp, ACRSynth singing patches | Speech | BSD-3-Clause |
| [Geonkick](https://github.com/quamplex/geonkick) 3.9.3 (Iurie Nistor), DSP only: `envelope`, `oscillator`, `filter`, `distortion`, `gkick_buffer`, `qx_math.h` (quamplex_dsp_tools); presets converted to tables: TimeKit (Iurie Nistor, CC-BY 4.0), UnfaTutorial (Unfa, CC-BY 4.0), DigitalSamba (Bart Brouns, CC-BY-SA 4.0), DSoS (Dark Side of Synth, CC-BY 4.0), ToniLinkTechnoKicks (Toni Link, CC-BY 4.0), GeonkickBells, HaraldReveryKicks (Harald Revery), SPKickPresetsVol1 (Oleh Bardiuk) (CC0 1.0) | Geonkick | GPL-3.0-or-later (presets as listed) |
| [WaveSabre](https://github.com/logicomacorp/WaveSabre) (logicoma / WaveSabre Team), commit 9245fb8: `WaveSabreCore` – Falcon, Slaughter, effects Scissor, Leveller, Crusher, Echo, Smasher, Chamber, Twister, Cathedral (`src/synth/demoscene/wavesabre`, ACRSynth patches: voice stealing, pitch bend, newlib); patches from the test projects `Tests/WaveSabreConvertTests/Tests/*.als` | Demoscene | MIT |
| [Tunefish 4](https://github.com/paynebc/tunefish) (Brain Control), commit 7e48ce8: `runtime` and `synth` (tf4, tf4fx) (`src/synth/demoscene/tunefish`, ACRSynth patches: scalar SIMD, no MXCSR / clock); factory patches `factorypatches.hpp` | Demoscene | GPL-3.0-or-later |
| [DOSBox Staging](https://github.com/dosbox-staging/dosbox-staging) IMFC | IMFC | GPL-2.0-or-later |
| [Aeolus](https://kokkinizita.linuxaudio.org/linuxaudio/) | Aeolus | GPL-3.0-or-later (stops GPL-2.0-or-later) |
| [Bristol](https://sourceforge.net/projects/bristol/) | Bristol | GPL-3.0-or-later |
| [Synthesis ToolKit](https://github.com/thestk/stk) | STK | MIT-style |
| [mda plugins](https://gitlab.com/drobilla/mda-lv2) (ePiano, JX10, Piano) | ePiano, JX10, Piano | MIT or GPL-2.0-or-later (original); GPL-3.0-or-later (LV2 port) |
| [reSIDfp](https://github.com/libsidplayfp/libresidfp) | SID | GPL-2.0-or-later |
| [libpd](https://github.com/libpd/libpd) / Pure Data | Pd | BSD-3-Clause |
| [Faust](https://github.com/grame-cncm/faust) libraries | Faust | LGPL-2.1-or-later (exception for generated code) |
| [ConvertWithMoss](https://github.com/git-moss/ConvertWithMoss) (format parsing) | Sampler | LGPL-3.0 |
| [Csound](https://csound.com) | Csound | LGPL-2.1-or-later |
| DMXOPL3 bank | OPL3 | MIT |
| [Nuked CQM](https://github.com/86Box/86Box/blob/master/src/sound/snd_cqm_nuked.c) (Alexey Khokholov, Miran Grca; copy from 86Box, chip core only) | OPL3 (variant CQM) | LGPL-2.1-or-later |
| [ESFMu](https://github.com/Kagamiin/ESFMu) (Kagamiin; contains Nuked OPL3 code by Nuke.YKT; copy from 86Box) | OPL3 (variant ESFM) | LGPL-2.1-or-later |
| [86Box](https://github.com/86Box/86Box/blob/master/src/sound/snd_emu8k.c) EMU8000 (`snd_emu8k.c/.h`, originally PCem / AWE32Emu; copy from 86Box `397e850f`, one ACRSynth performance patch) | AWE32 | GPL-2.0-or-later |
| [PicoVintageSynthCollection](https://github.com/Michi71/PicoVintageSynthCollection) PicoFaceSM DSP (`solina/*`; Michi71, commit `523cf0d`, ACRSynth patches: register levels, output level) | Pico (Solina) | GPL-3.0-or-later |
| [string-machine](https://github.com/jpcima/string-machine) (Jean Pierre Cimalando) filter, waveshaper and ensemble models as adapted in PicoFaceSM (licence text in `src/synth/solina/picofacesm/LICENSE_BSL-1.0.txt`) | Pico (Solina) | BSL-1.0 |
| [PicoVintageSynthCollection](https://github.com/Michi71/PicoVintageSynthCollection) PicoFaceM1 engine (`m1_engine.*`, `m1_fx.*`; Michi71, commit `523cf0d`, unchanged) | Pico (M1) | GPL-3.0-or-later |
| [PicoVintageSynthCollection](https://github.com/Michi71/PicoVintageSynthCollection) M1 ROM converter (`tools/m1_extract/m1_rom.py`, `m1_fx_tables.py`, `m1_make_blob.py`; Michi71, unchanged) | Pico (M1; PC tool, not in the kernel) | MIT |
| [86Box](https://github.com/86Box/86Box/blob/master/src/sound/snd_gus.c) GF1 (`gf1.c/.h`: voice synthesis extracted from `snd_gus.c` (Sarah Walker, Miran Grca and others); 86Box `397e850f`, with the InterWave synthesizer; ACRSynth patches for 16-bit samples and InterWave LFO fixes) | GUS | GPL-2.0-or-later |
| [PicoFaceD5](https://github.com/Michi71/PicoVintageSynthCollection) (Michael Fischer, PicoVintageSynthCollection `523cf0d`: DSP headers `d5_engine/*.h`, presets, sample table; unchanged in `src/synth/d50/picofaced5/`) | Pico (D-50) | GPL-3.0-or-later |
| [PicoVintageSynthCollection](https://github.com/Michi71/PicoVintageSynthCollection) PicoFaceVS engine (`provs_engine.cpp`, `provs/*.h`; Michi71, commit `523cf0d`, newlib patches marked `ACRSynth:`), data headers `provs/gen/*.h` generated without ROM by its `tools/vs_data/gen_data.py` from the harmonic table `vs_wave_harmonics.txt` (both in `tools/vs_data/`) | Pico (Prophet VS) | GPL-3.0-or-later |
| [PicoVintageSynthCollection](https://github.com/Michi71/PicoVintageSynthCollection) PicoFaceJV engine (`jv_engine/jv_engine.*`, `jv_calibration.h`, `jv_tone_map.h`; Michi71, commit `523cf0d`; ACRSynth patch: 28 voices instead of 24) – own JV-880 voice chain over the user's ROM data, no emulator code | Pico (JV-880) | GPL-3.0-or-later |
| [PicoVintageSynthCollection](https://github.com/Michi71/PicoVintageSynthCollection) PicoFaceJ6 engine (`juno/*.h`, `juno/juno*.cpp`; Michi71, commit `523cf0d`; ACRSynth patches: host build, chorus lines sized for 96 kHz); factory patch table and parts of the parameter scaling adapted from [junox](https://github.com/dzannotti/junox) (GPL-3.0), envelope / chorus / HPF values from the measurements of [Juno60](https://github.com/pendragon-andyh/Juno60) (MIT) | Pico (Juno-60) | GPL-3.0-or-later |
| [PicoVintageSynthCollection](https://github.com/Michi71/PicoVintageSynthCollection) PicoFaceDX engine (`dx_engine/*.h`, `ram_hot.h`, factory voice table `presets.{h,cpp}`; Michi71, commit `523cf0d`; ACRSynth patches: no RP2350 section attributes, IPC functions removed). **Licence unclear:** PicoFaceDX is a port of [copych/RDX-Reface-DX-emu](https://github.com/copych/RDX-Reface-DX-emu) (commit `c37c7f7`), which carries no licence; PicoFaceDX states GPL-3.0-or-later with copyright shared with its authors. The 32 factory voices are Yamaha reface DX factory data. Taken over on the user's decision (2026-12-23) | Pico (reface DX) | GPL-3.0-or-later (as stated by PicoFaceDX; upstream unlicensed) |
| [PicoVintageSynthCollection](https://github.com/Michi71/PicoVintageSynthCollection) PicoFaceCP (`src/synth/refacecp/picofacecp/`: port of mda-EPiano `mdaEPiano.cpp/.h` © Paul Kellett / David Robillard, effect chain `effects/*.h`, `presets.h`; Michi71, commit `523cf0d`; ACRSynth patches: host build, loop crossfade at runtime, buffers sized for 96 kHz, effects in `namespace picofacecp`); Rd I samples from [mda-lv2](https://gitlab.com/drobilla/mda-lv2) `mdaEPianoData.h` (already used by ePiano). The other sample sets (Rd II, Wr, Clv, Piano, CP) are **not distributed**: their source recordings are of unknown origin, `tools/install_banks.py` copies them from the downloaded collection to the user's own SD card | Pico (reface CP) | GPL-3.0-or-later |
| [PicoVintageSynthCollection](https://github.com/Michi71/PicoVintageSynthCollection) PicoFaceOB (`src/synth/obx/picofaceob/`: port of the [OB-Xf](https://github.com/surge-synthesizer/OB-Xf) voice – `include/obxf/*.h` with their original OB-Xf / OB-Xd copyright headers (Surge Synth Team, 2Dat), `OB_Engine`, `ob_params.h`; Michi71, commit `523cf0d`; ACRSynth patches: everything in `namespace picofaceob`, voice count macro). `ob_presets.h` = 351 OB-Xf factory patches converted from the `.fxp` files (header: "patch data largely CC0; per-patch author and licence sit in the .fxp files") | Pico (OB-X) | GPL-3.0-or-later |
| [PicoVintageSynthCollection](https://github.com/Michi71/PicoVintageSynthCollection) PicoFaceYC (`src/synth/refaceyc/picofaceyc/`: header-only reface YC organ engine `include/yc_engine/*.h` and `effects/ram_hot.h`, all files SPDX GPL-3.0-or-later, © 2026 Michi71; written after setBfree / OpenB3 concepts, no code copied; commit `523cf0d`; ACRSynth patch: voice count macro) | Pico (reface YC) | GPL-3.0-or-later |
| [PicoVintageSynthCollection](https://github.com/Michi71/PicoVintageSynthCollection) PicoFaceMT (`src/synth/mellotron/picofacemt/`: tape replay engine `include/mello/engine.h`, `bank.h`, `src/engine.cpp`, SPDX GPL-3.0-or-later, © 2026 Michi71, commit `523cf0d`; ACRSynth patch: bank set at run time from the WAV sets in `tape/`; generated tape data `mello_*.cpp` not taken over) | Pico (Mellotron) | GPL-3.0-or-later |
| [PicoVintageSynthCollection](https://github.com/Michi71/PicoVintageSynthCollection) PicoFaceRD (`src/synth/rd/picofacerd/`: SA descriptor-replay engine `include/rd_engine/*.h`, `src/rd_new_engine.cpp`, vintage effects `rd_effects.{h,cpp}`, `rd_params.h`, `rd_cc_map.h`, `ram_hot.h`; derived from rdpiano (Giulio Zausa) and MAME as reference; SPDX GPL-3.0-or-later, © 2026 Michi71, commit `523cf0d`; ACRSynth patch: ROM tables as run-time pointers) and the ROM conversion scripts `tools/rd_extract/` (unchanged, reference; ported to C++ in `src/synth/rdpicodata.cpp`, which uses the SA chip decoder of the MKS-20 engine) | Pico (RD) | GPL-3.0-or-later |
| [PicoVintageSynthCollection](https://github.com/Michi71/PicoVintageSynthCollection) PicoFaceMD (`src/synth/minimoog/picofacemd/`: Minimoog Model D engine `include/moog/*.h`, `src/moog*.cpp`, 25 factory presets; SPDX GPL-3.0-or-later, © 2026 Michi71, commit `523cf0d`; unchanged). The ladder filter `moog_ladder.h` is Aaron Krajeski's variant of the Huovilainen model from [BelaMiniMoogEmulation](https://github.com/lbros96/BelaMiniMoogEmulation), stated by its author to be under no copyright | Pico (Minimoog) | GPL-3.0-or-later (ladder: no copyright) |
| [rdpiano](https://github.com/giulioz/rdpiano) librdpiano (Giulio Zausa: HD63701 core derived from MAME m6800, SA sound chip; `mame_utils.h` BSD-3-Clause) and the SpaceD chorus from `rdpiano_juce`; commit `9f32e02`, ACRSynth patches for C++14 and robustness | MKS-20 | GPL-3.0 |
| [snes_spc](https://github.com/blarggs-audio-libraries/snes_spc) 0.9.0 by Shay Green (blargg): S-DSP (`SPC_DSP.cpp/.h` and `blargg_*.h`, unchanged copy in `src/synth/snes/spc_dsp`) | SNES | LGPL-2.1-or-later |

## Code copied into `player/acrcomp/` (ACRMidiPlayer only)

| Component | Used by | Licence |
|---|---|---|
| **ACRComp** (the owner's own project, private repository, commit `b0f7cd692bc392395eb59630e8e00a92d9e789a0`, 2026-12-31): the user interface of its VGM player, unchanged copies of `src/core/Video.h`, `VideoMode.h`, `Font8x12.h`, `TextFonts.h`, `TextModeConfig.h`, `Keyboard.h`, `Display.h`, `FileSys.h/.cpp`, `src/core/osd/UiCanvas`, `FileBrowser`, `OsdMenu`, `TextViewer` (`.h/.cpp`) and `src/platform/win32/Win32Display.h/.cpp`. `player/midiapp.cpp` and `player/main_win.cpp` are written after `src/vgm/VgmApp.cpp` and `src/platform/win32/main_vgm.cpp`. Not copied: QR view, help texts, remote link, sound chips, `Win32Audio` | ACRMidiPlayer (`player/`) | No licence file in ACRComp; copied with the owner's approval for use under the GPL-3.0 of ACRSynth (see `docs/TODO_MIDIPLAYER.md`) |

## Distributable sample data (SD card, not in the repository)

| Data | Used by | Licence |
|---|---|---|
| Mellotron M400S tape recordings by **Taijiguy** (1973 M400S, serial #500), as edited by Michi71 for [PicoFaceMT](https://github.com/Michi71/PicoVintageSynthCollection) (commit `523cf0d`: attack plus crossfaded loop, one recording per three keys); 10 tapes converted by `tests/tape/make_ccby_sets.py` (loop repeated to 12 s, WAV per root note) into `tape/<set>/` with a `CREDITS.txt` in every set; the same files are read by the Pico Mellotron instrument (loops from the `smpl` chunk; the key click `mello_click.cpp` of PicoFaceMT, same recordings and licence, is compiled in) | Tape, Pico (Mellotron) | [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/) |

## ROMs and other non-distributable data

ACRSynth **does not contain and never distributes** any ROM, firmware dump, ROM-derived bank or commercial sample set
(Roland, Yamaha, Casio, Ensoniq, Akai, E-mu, Creative, Linn, Korg and others). Engines that need them show what is missing and where to put
the files. You must own the hardware or otherwise have the right to use them.

## Binary releases

The JV-880 engine (Mini-JV880) is built only with `JV880=1` and **must not be included in any distributed binary**.
Release builds (Windows zip, Raspberry Pi kernel) are built with `JV880=0`.
