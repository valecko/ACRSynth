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

| # | Engine | What it is | Needs |
|---|---|---|---|
| 0 | MT-32 | Roland MT-32 / CM-32L (Munt) | ROM |
| 1 | SoundFont | General MIDI from SoundFonts (FluidSynth) | `.sf2` |
| 2 | Hammond | Tonewheel organ with Leslie (setBfree) | - |
| 3 | DX7 | Yamaha DX7, 6-operator FM (Synth_Dexed) | - |
| 4 | OPL3 | AdLib / Sound Blaster General MIDI (ymfm) | - |
| 5-8 | MiniSynth, Open303, Plaits, AMY | virtual analog, TB-303, Mutable Instruments Plaits, Juno-6 + DX7 | - |
| 9 | JV-880 | Roland JV-880 (local build only, see licences) | ROM |
| 10-17 | Physical, ePiano, STK, Aeolus, JX10, OB-Xd, Piano, IMFC | physical models, Rhodes, STK, pipe organ, mda JX10, OB-X(a), piano, IBM Music Feature Card | - |
| 18-20 | SC-55, SoundScape, OPL4 | Roland Sound Canvas, Ensoniq SoundScape, Yamaha OPL4 | ROM |
| 21-23 | SID, Chips, Theremin | C64 SID, 8-bit chips (AY, SN76489, POKEY, NES, GB, SCC...), theremin | - |
| 24-25 | Sampler, AudioPCI | Akai / E-mu disk images, Ensoniq AudioPCI banks | your data |
| 26-33 | FM Chips, Granular, Vector, Faust, Tape, Bristol, TX81Z, CZ-101 | Yamaha FM chips, grains, Prophet VS-style vector synthesis, Faust models, Mellotron, Bristol analogs, TX81Z / FB-01, Casio CZ | - / your data |
| 34-36 | GZ-70SP, XG, TG100 | Casio / Yamaha GM and XG modules (MAME) | ROM |
| 37-38 | Pd, Combo | Pure Data patches, transistor combo organs | - |
| 39-41 | Home Keys, Ensoniq, SC-88 | home keyboards, Ensoniq VFX / SD-1, Roland SC-88 (Windows only) | ROM |
| 42-43 | Guitar, Csound | physical guitar model, Csound 7 instruments | - |

Full list with descriptions: [website](https://synth.acrnet.eu/) or [docs/PREHLED_ENGINU.html](docs/PREHLED_ENGINU.html).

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
