# ACR MultiSynth

> *ACR MultiSynth* is the presentation name; the internal project name (repository, code, files) stays **ACRSynth**.

> ## ⚠ Development version
>
> **ACR MultiSynth is under active development and is not finished.** At the moment it is **functional only in the
> Windows version**. The target platform is the **Raspberry Pi 3** (bare metal), and the code is written for it, but the
> Raspberry Pi builds have not been fully verified on real hardware yet - expect missing features, bugs and engines that
> do not run (or do not run well) on the board. Not everything is tested, even on Windows.
>
> **Testers are welcome**, and so are **ideas for improvements and further development** - please open an
> [issue](../../issues) and tell us what worked, what did not, on which hardware / system, and what you would like to see.

**One Raspberry Pi, 44 synthesizer engines** (the goal; see the status above). ACR MultiSynth (ACRSynth) turns a Raspberry Pi 3 with an MT32 hat (MIDI IN, I2S DAC,
128x32 OLED) into a bare-metal MIDI synthesizer. It is a fork of [mt32-pi](https://github.com/dwhinham/mt32-pi) that adds
43 more sound engines to its MT-32 and SoundFont engines: Hammond and pipe organs, DX7 / TX81Z / OPL / SID and other chips,
analog and virtual-analog synths, Roland / Yamaha / Casio / Ensoniq module emulations, samplers, physical models,
and programmable engines (Pure Data, Csound).

Only one engine runs at a time and it gets the whole CPU and all of the RAM. Engines are selected from the menu
(button or SysEx) and played and controlled from a MIDI keyboard (8 knobs on CC 20-27, 9 faders on CC 70-78).

- **Website, with a page for every engine:** https://synth.acrnet.eu/ (English and Czech)
- **Windows version (works today):** try every engine on a PC without any hardware - see [Releases](../../releases).
- **User manual (Czech):** [README_ACRSynth.md](docs/README_ACRSynth.md) - per-engine controls, files and settings.

## Engines

<!-- ENGINES:START -->
| # | Engine | What it is | Needs |
|---|---|---|---|
| 0 | [MT-32](https://synth.acrnet.eu/en/engines/mt32.html) | Roland MT-32 / CM-32L emulation (Munt) | ROM |
| 1 | [SoundFont](https://synth.acrnet.eu/en/engines/soundfont.html) | General MIDI from SoundFonts (FluidSynth), SoundFont groups appear as further engines | .sf2 |
| 2 | [AudioPCI](https://synth.acrnet.eu/en/engines/audiopci.html) | Ensoniq AudioPCI / SB PCI64 GM wavetable | ECW banks |
| 3 | [GZ-70SP](https://synth.acrnet.eu/en/engines/gz70sp.html) | Casio GZ-70SP GM module (MAME) | ROM |
| 4 | [OPL4](https://synth.acrnet.eu/en/engines/opl4.html) | General MIDI on the Yamaha OPL4 with the YRW801 ROM | ROM |
| 5 | [SC-55](https://synth.acrnet.eu/en/engines/sc55.html) | Roland Sound Canvas SC-55 / mk2 / CM-300 (Nuked-SC55) | ROM |
| 6 | [SC-88](https://synth.acrnet.eu/en/engines/sc88.html) | Roland SC-88 / SC-88Pro GS modules (H8/510 + XP + LSP, MAME); Windows only | ROM |
| 7 | [SoundScape](https://synth.acrnet.eu/en/engines/soundscape.html) | Ensoniq SoundScape S-2000 card (86Box) | ROM |
| 8 | [TG100](https://synth.acrnet.eu/en/engines/tg100.html) | Yamaha TG100 GM module (MAME) | ROM |
| 9 | [XG](https://synth.acrnet.eu/en/engines/xg.html) | Yamaha DB50XG / MU10 / MU50 (MAME) | ROM |
| 10 | [Ensoniq](https://synth.acrnet.eu/en/engines/ensoniq.html) | Ensoniq VFX, VFX-SD, SD-1 and SD-1 32 running the original firmware | ROM |
| 11 | [Home Keys](https://synth.acrnet.eu/en/engines/homekeys.html) | Home keyboards Casio CTK-551 / CTK-601 / CTK-630 / CTK-530 / AP-10 and Yamaha PSR-11 / PSS-170 / PSR-150 and the GEW7 family, via the key matrix (MAME) | ROM |
| 12 | [JV-880](https://synth.acrnet.eu/en/engines/jv880.html) | Roland JV-880 (Mini-JV880), local build only | ROM |
| 13 | [ePiano](https://synth.acrnet.eu/en/engines/epiano.html) | Fender Rhodes electric piano (after mda ePiano) | - |
| 14 | [Piano](https://synth.acrnet.eu/en/engines/piano.html) | Acoustic piano (after mda Piano) | - |
| 15 | [Aeolus](https://synth.acrnet.eu/en/engines/aeolus.html) | Pipe organ, 18 stops (Aeolus) | - |
| 16 | [Combo](https://synth.acrnet.eu/en/engines/combo.html) | Transistor combo organs: Vox Continental, Farfisa Compact, Ace Tone, Yamaha YC | - |
| 17 | [Hammond](https://synth.acrnet.eu/en/engines/hammond.html) | Tonewheel organ with Leslie (setBfree) | - |
| 18 | [Bristol](https://synth.acrnet.eu/en/engines/bristol.html) | Minimoog, Voyager, Prophet-5, OB-X, Juno-60, Odyssey (Bristol) | - |
| 19 | [CZ-101](https://synth.acrnet.eu/en/engines/cz101.html) | Casio CZ-101 / CZ-1000 (uPD933 chip from MAME) | - (optional .syx) |
| 20 | [JX10](https://synth.acrnet.eu/en/engines/jx10.html) | Polysynth after mda JX10, 52 programs | - |
| 21 | [MiniSynth](https://synth.acrnet.eu/en/engines/minisynth.html) | Polyphonic virtual analog (MiniSynth Pi) | - |
| 22 | [OB-Xd](https://synth.acrnet.eu/en/engines/obxd.html) | Oberheim OB-X / OB-Xa, 64 programs | - |
| 23 | [Open303](https://synth.acrnet.eu/en/engines/open303.html) | TB-303 style bass synthesizer | - |
| 24 | [Vector](https://synth.acrnet.eu/en/engines/vector.html) | Prophet VS / Wavestation style wave sequencing | - |
| 25 | [DX7](https://synth.acrnet.eu/en/engines/dexed.html) | Yamaha DX7, 6 operators (Synth_Dexed) | - (optional .syx) |
| 26 | [FM Chips](https://synth.acrnet.eu/en/engines/fmchips.html) | Yamaha FM chips: YM2612, YM2151, YM2413, YM2203, YM2608, Y8950, YM2610, YM3526, YMF271 | ROM optional (YM2608 rhythm) |
| 27 | [IMFC](https://synth.acrnet.eu/en/engines/imfc.html) | IBM Music Feature Card / Yamaha FB-01 (Sierra games) | - |
| 28 | [OPL3](https://synth.acrnet.eu/en/engines/opl3.html) | General MIDI on the Yamaha OPL3 - AdLib / Sound Blaster (ymfm) | - |
| 29 | [TX81Z](https://synth.acrnet.eu/en/engines/tx81z.html) | Yamaha TX81Z / DX11 (OPZ) and FB-01 (OPP) | - (optional .syx) |
| 30 | [Chips](https://synth.acrnet.eu/en/engines/chips.html) | 8-bit chips: AY, SN76489, POKEY, NES, Game Boy, SCC... | - |
| 31 | [SID](https://synth.acrnet.eu/en/engines/sid.html) | Commodore 64, MOS 6581 / 8580 (reSIDfp) | - |
| 32 | [Faust](https://synth.acrnet.eu/en/engines/faust.html) | Strings, winds, brass, bells and guitars (Faust physical models) | - |
| 33 | [Guitar](https://synth.acrnet.eu/en/engines/guitar.html) | Physical guitar model: acoustic, archtop, electric (single coil, humbucker, piezo) and bass; strings, pick, body, pickups, amp | - |
| 34 | [Physical](https://synth.acrnet.eu/en/engines/physical.html) | Bowed, blown, struck and plucked models (MI Elements + Rings) | - |
| 35 | [STK](https://synth.acrnet.eu/en/engines/stk.html) | 20 instruments of the Synthesis ToolKit | - |
| 36 | [AMY](https://synth.acrnet.eu/en/engines/amy.html) | Juno-6 + DX7 + GM drums | - |
| 37 | [Plaits](https://synth.acrnet.eu/en/engines/plaits.html) | Mutable Instruments Plaits, 24 models | - |
| 38 | [Granular](https://synth.acrnet.eu/en/engines/granular.html) | Grain cloud (MI Beads) from built-in sources or WAV files | - |
| 39 | [Sampler](https://synth.acrnet.eu/en/engines/sampler.html) | Akai S1000/S3000 and E-mu EIII/EIV CD and disk images | disk images |
| 40 | [Tape](https://synth.acrnet.eu/en/engines/tape.html) | Mellotron / Chamberlin tape keyboard | WAV sets |
| 41 | [Theremin](https://synth.acrnet.eu/en/engines/theremin.html) | Monophonic theremin with glissando and vibrato | - |
| 42 | [Csound](https://synth.acrnet.eu/en/engines/csound.html) | Instruments written in Csound 7 (.csd files from the SD card), 5 demos | - |
| 43 | [Pd](https://synth.acrnet.eu/en/engines/pd.html) | Pure Data patches loaded from the SD card (libpd), 4 demo patches | - |
| 44 | [AWE32](https://synth.acrnet.eu/en/engines/awe32.html) | General MIDI on the E-mu EMU8000 chip (Sound Blaster AWE32 / AWE64) with SoundFonts | .sf2; ROM optional (AWE32.RAW) |
| 45 | [GUS](https://synth.acrnet.eu/en/engines/gus.html) | General MIDI on the GF1 chip (Gravis UltraSound) with Gravis .pat patches | GUS patches (.pat) |
| 46 | [Paula](https://synth.acrnet.eu/en/engines/paula.html) | Amiga Paula chip playing samples from MOD (ProTracker) modules | MOD modules (.mod) |
| 47 | [LinnDrum](https://synth.acrnet.eu/en/engines/linndrum.html) | Linn LM-2 LinnDrum drum machine (MAME sound circuits) with the GM drum map | ROM |
| 48 | [DMX](https://synth.acrnet.eu/en/engines/dmx.html) | Oberheim DMX drum machine (MAME sound circuits) with the GM drum map | ROM |
| 49 | [Speech](https://synth.acrnet.eu/en/engines/speech.html) | Speech chips of the early 80s (SP0256, Votrax, TMS5220, TMS5100, MEA 8000) singing from MIDI: each note sings the next syllable of a phrase | ROM optional (SP0256-AL2, SC-01-A; TMS, MEA without ROM) |
| 50 | [SNES](https://synth.acrnet.eu/en/engines/snes.html) | The S-DSP sound chip of the Super Nintendo as a General MIDI module: 8 voices of BRR samples in 64 KB, ADSR envelopes, noise and the famous echo | - |
| 51 | [Pico](https://synth.acrnet.eu/en/engines/pico.html) | PicoVintageSynthCollection instruments in one engine: ARP Solina string machine, Roland D-50 LA synthesis, Korg M1, Sequential Prophet VS vector synthesis, a light Roland JV-880, the Roland Juno-60, Yamaha reface DX 4-operator FM, the Yamaha reface CP, the Oberheim OB-X, the Yamaha reface YC, the Mellotron M400S, the Roland MKS-20 / MK-80 SA piano and the Moog Minimoog Model D (PicoFaceSM, PicoFaceD5, PicoFaceM1, PicoFaceVS, PicoFaceJV, PicoFaceJ6, PicoFaceDX, PicoFaceCP, PicoFaceOB, PicoFaceYC, PicoFaceMT, PicoFaceRD, PicoFaceMD) | ROM optional (D-50, M1, JV-880, RD; reface CP: sample sets; Mellotron: Tape sets) |
| 52 | [TR-707](https://synth.acrnet.eu/en/engines/tr707.html) | The Roland TR-707 drum machine (1985): its sound circuits ported from MAME, played from MIDI | ROM |
| 53 | [RZ-1](https://synth.acrnet.eu/en/engines/rz1.html) | The Casio RZ-1 sampling drum machine (1986): two uPD934G PCM chips from MAME, played from MIDI, with own samples from WAV files | ROM |
| 54 | [MKS-20](https://synth.acrnet.eu/en/engines/mks20.html) | The Roland MKS-20 / RD-1000 SA piano (and the Rhodes MK-80) emulated from the original ROMs: original firmware on an emulated CPU driving the SA sound chip | ROM |
| 55 | [MIDIverb](https://synth.acrnet.eu/en/engines/midiverb.html) | Alesis MIDIverb reverb / delay (DSP from MAME) fed by a built-in synth | ROM |
| 56 | [Prophet-5](https://synth.acrnet.eu/en/engines/prophet5.html) | Sequential Circuits Prophet-5 and Six-Trak analog voices from MAME (CEM3340, CEM3320, CEM3310, CEM3394) played from MIDI without firmware | - |
| 57 | [Geonkick](https://synth.acrnet.eu/en/engines/geonkick.html) | Percussion synthesis with the Geonkick DSP: 9 kits of kicks, snares, hi-hats, toms and bells rendered from oscillators and envelopes, no samples | - |
| 58 | [ADPCM](https://synth.acrnet.eu/en/engines/adpcm.html) | Arcade lo-fi sampler: ADPCM / PCM sample chips of arcade boards from MAME (OKI MSM6295, NEC uPD7759, MSM5205, YMZ280B, K053260, Sega PCM) playing your own sample ROMs | ROM |
| 59 | [Demoscene](https://synth.acrnet.eu/en/engines/demoscene.html) | Synthesizers of the demoscene (64k intros): WaveSabre Falcon (FM) and Slaughter (subtractive) with the WaveSabre effects, and the additive Tunefish 4, 286 built-in patches | - |
<!-- ENGINES:END -->

Each engine has its own page on the [website](https://synth.acrnet.eu/) (controls, variants, ROMs, credits); Czech overview: [docs/PREHLED_ENGINU.html](docs/PREHLED_ENGINU.html).

## ROMs and non-free data

ACRSynth **contains and distributes no ROMs**, firmware dumps or commercial sample sets. Engines that need them stay in the
menu and show what is missing and where to put the files (SD card folder on the Pi, `rom`/data folders next to the exe on
Windows - each folder has a README). You need to own the original hardware or otherwise have the right to use those files.

## Install

**Windows:** download the zip from [Releases](../../releases), unpack it, put your ROMs into the folders described in the
READMEs, and run `ACRSynth.exe`. Keys 1-4 and arrows replace the hat's buttons.

**Raspberry Pi 3 (target platform, experimental - not fully verified on hardware):** copy the contents of the SD-card package to a FAT32 card (kernel, `mt32-pi.cfg`, engine folders), put the ROMs
into their folders, edit `mt32-pi.cfg` (`default_synth`, hardware options) and boot. The installation of the base mt32-pi
system is described in [README_MT32PI.md](docs/README_MT32PI.md).

## Build

Builds run in Docker (Ubuntu 22.04 + Arm GNU Toolchain `aarch64-none-elf`, the same as mt32-pi CI); scripts are in
[docker/](docker/) and [win/build_win.sh](win/build_win.sh) (Windows version). Clone with `git clone --recursive`.
Release builds must be made with `JV880=0` (see [THIRD_PARTY.md](docs/THIRD_PARTY.md)).

## Documentation

[README_ACRSynth.md](docs/README_ACRSynth.md) (manual, Czech) - [ACRSynth_changes.md](ACRSynth_changes.md) (config keys, SysEx, CC changes
against mt32-pi) - [ACRSynth_internals.md](ACRSynth_internals.md) (implementation notes) - [docs/](docs/) (design notes) -
[README_MT32PI.md](docs/README_MT32PI.md) (original mt32-pi README).

## How it is made

ACR MultiSynth is developed **purely with [Claude Code](https://claude.com/claude-code)** (AI-assisted programming), on the basis of
**many existing open-source projects** - mt32-pi and Circle as the platform, and the emulators, synthesis engines and libraries
listed in [THIRD_PARTY.md](docs/THIRD_PARTY.md), whose code is integrated and adapted here. Please treat it accordingly: the
code is reviewed and tested by running it, but it has not had the scrutiny of a long-established project, and bugs are likely.

## Testing, feedback and contributions

- **Testing:** try the Windows version, and if you have a Raspberry Pi 3 with an MT32-pi compatible hat, try the SD card
  build. Report sound problems, crashes, wrong controls, load / audio dropouts and anything that does not match the
  per-engine pages on the website.
- **Ideas:** new engines, controls, presets, documentation, anything that would make it more useful - open an
  [issue](../../issues) or a discussion.
- **Pull requests** are welcome too. For code that comes from other projects, please keep their licence headers.

## Licence and credits

ACRSynth is free software under the **GNU GPL v3** (see [LICENSE](LICENSE)), like mt32-pi. It builds on the work of many projects
- the complete list of components, authors and licences is in **[THIRD_PARTY.md](docs/THIRD_PARTY.md)**, and the per-engine credits are
on the website. Special thanks to Dale Whinham and the mt32-pi contributors, and to the authors of Munt, FluidSynth, setBfree,
Circle, MAME, 86Box, Nuked-SC55, Mutable Instruments, ymfm and every other project listed there.
Trademarks (Roland, Yamaha, Casio, Ensoniq, Hammond, ...) belong to their owners; ACRSynth is not affiliated with them.
