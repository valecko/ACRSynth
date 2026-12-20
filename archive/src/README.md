# archive/src – stažené zdrojové kódy

Originály beze změn. Vlastní úpravy patří do kořene repozitáře (fork mt32-pi), ne sem.

| Složka | Původ | Verze | Staženo | Licence |
|---|---|---|---|---|
| `beatrix/` | https://people.dsv.su.se/~fk/beatrix-v041-2004-11-28.tgz (tgz + rozbaleno v `src/`) | 0.4.1 (2004-11-28) | 2026-12-05 | vlastní, zakazuje úpravy a šíření – jen pro srovnání |
| `mt32-pi/mt32-pi/` | git https://github.com/dwhinham/mt32-pi.git | `075b528` (2025-02-04) | 2026-12-05 | GPLv3+ |
| `dexed/Synth_Dexed/` | git https://codeberg.org/dcoredump/Synth_Dexed.git | `e3f524c` (2025-09-10) | 2026-12-06 | GPLv3 (MSFA část Apache 2.0) |
| `ymfm/ymfm/` | git https://github.com/aaronsgiles/ymfm.git | `81aec25` (2026-07-27) | 2026-12-06 | BSD-3-Clause |
| `minijv880/mini-jv880/` | git https://github.com/giulioz/mini-jv880.git | `126bf6e` (2024-09-13) | 2026-12-07 | emulátor: licence Nuked-SC55 (nekomerční, s GPL neslučitelná); zbytek bez licence |
| `minisynth/minisynth/` | git https://github.com/rsta2/minisynth.git | `b8bfff3` (2026-09-25) | 2026-12-06 | GPLv3 |
| `open303/Open303/` | git https://github.com/RobinSchmidt/Open303.git | `313bf0d` (2024-03-29) | 2026-12-06 | MIT |
| `plaits/eurorack/` | git https://github.com/pichenettes/eurorack.git (Plaits) | `f4cfa76` (2026-10-12) | 2026-12-06 | MIT (kód) |
| `plaits/stmlib/` | git https://github.com/pichenettes/stmlib.git | `e3bd7c9` (2023-05-30) | 2026-12-06 | MIT |
| `amy/amy/` | git https://github.com/shorepine/amy.git | `1f65265` (2026-12-06) | 2026-12-06 | MIT |
| `mdaepiano/mda-lv2/` | git https://gitlab.com/drobilla/mda-lv2.git (LV2 port pluginů mda; použit jen `src/mdaEPianoData.h`, DSP podle `src/mdaEPiano.cpp`; engine JX10 = port `src/mdaJX10.cpp` vč. 52 programů, nic se z něj nepřekládá; engine Piano = vzorky `src/mdaPianoData.h` beze změny, DSP a 8 programů podle `src/mdaPiano.cpp`) | `fb85abe` (2026-06-11) | 2026-12-08 | GPLv3+ (původní mda Paul Kellett: MIT nebo GPLv2+) |
| `stk/stk/` | git https://github.com/thestk/stk.git (Synthesis ToolKit in C++, `git describe` 5.0.1-8) | `6aacd35` (2025-03-29) | 2026-12-08 | MIT-like (žádost o zaslání úprav je výslovně nezávazná), slučitelná s GPLv3 |
| `aeolus/` | https://kokkinizita.linuxaudio.org/linuxaudio/downloads/ – `aeolus-0.10.4.tar.bz2` (SHA-256 `27dc6b77…4219`) a `stops-0.4.0.tar.bz2` (`0e79a0b8…b0`), tarbally + rozbaleno | 0.10.4 (2022-05-04), stops 0.4.0 | 2026-12-08 | Aeolus GPLv3+, stops GPLv2+ (Debian `copyright`) |
| `imfc/` | git https://github.com/dosbox-staging/dosbox-staging.git (`src/hardware/audio/imfc*`: port firmwaru IBM Music Feature Card, `imfc_rom.c` = presety a banky hlasů) a https://github.com/86Box/86Box.git (`src/sound/snd_imfc*`, jen srovnání) – mělké řídké klony, viz `imfc/README.md` | DOSBox Staging `ff10a11` (2026-12-08), 86Box `277d98a` (2026-12-08) | 2026-12-08 | GPL-2.0-or-later |
| `nukedsc55/Nuked-SC55/` | git https://github.com/nukeykt/Nuked-SC55.git (emulátor Roland SC-55 / SC-55mk2 / CM-300 / JV-880: H8/532, sub-MCU, PCM čip); engine SC-55, viz `nukedsc55/README.md` | `0410d61` (2026-12-06) | 2026-12-08 | GPL-2.0-or-later (od `f6e5022`, 2026-09-04; ověřeno v `LICENSE` a hlavičkách souborů) |
| `86box/86Box/` | git https://github.com/86Box/86Box.git – řídký klon `src/sound/snd_sscape.c`, `snd_es5506.c`, `musashi/` (Musashi `313ebf1`, MIT), `src/include/86box/snd_es5506.h`; engine SoundScape; `midi_opl4.c`, `midi_opl4_yrw801.c`, `yrw801.h`, `opl4_defines.h`, `snd_opl_ymfm.cpp`; engine OPL4, viz `86box/README.md` | `397e850` (2026-12-09) | 2026-12-09 | GPL-2.0-or-later (es5506 z MAME BSD-3, Musashi MIT, SoftFloat 2b, RoboPlay Simplified BSD) |
| `linux-sscape/` | https://raw.githubusercontent.com/torvalds/linux/master/sound/isa/sscape.c – ovladač ALSA karty SoundScape (vzor nahrání firmwaru a hostitelských příkazů), viz `linux-sscape/README.md` | master k 2026-12-09 | 2026-12-09 | GPL-2.0-or-later |
| `resid/libresidfp-1.3.0/` | git https://github.com/libsidplayfp/libresidfp.git, tag `v1.3.0` – reSIDfp (emulace SID 6581 / 8580), od libsidplayfp 3.0 samostatná knihovna; engine SID, viz `resid/README.md` | `5393471` (2026-11-13) | 2026-12-09 | GPL-2.0-or-later |
| `sampler/` | git https://github.com/git-moss/ConvertWithMoss.git (LGPL-3.0, formáty Akai S1000/S3000 a E-mu EIII / EOS) a řídký klon MAME (čip Akai L7A1045, `s3000.cpp`, `s1000.cpp`, BSD-3); engine Sampler, viz `sampler/README.md` | ConvertWithMoss `3a90d76`, MAME `1e890da` | 2026-12-09 | LGPL-3.0 / BSD-3-Clause |
| `ecw2sfz/` | SVN https://svn.code.sf.net/p/ecw2sfz/code/trunk (SourceForge ecw2sfz: specifikace formátu ECW `ecw.txt` J. N. Engelmanna, parser Perl); engine AudioPCI, viz `ecw2sfz/README.md`, datasheety ES1370 / ES1371 v `archive/doc/ecw2sfz/` | r3 | 2026-12-09 | Public Domain |
| `faust/` | https://github.com/grame-cncm/faust/releases/download/2.95.5/faust-2.95.5.tar.gz (kompilátor + `libraries/`, tarball + výběr rozbalený v `extracted/`); engine Faust, viz `faust/README.md` | 2.95.5 (SHA-256 `0ae56172…b98e`) | 2026-12-10 | kompilátor LGPL-2.1+; knihovny LGPL-2.1+ s výjimkou pro generovaný kód, `filters.lib` / `instruments.lib` STK-4.3 (MIT styl) |
| `bristol/` | https://sourceforge.net/projects/bristol/files/bristol/0.60/ – `bristol-0.60.11.tar.gz` (SHA-256 `7d1f0bbd…22ba`), tarball + rozbaleno; engine Bristol (kopie jádra a GUI 6 emulací v `src/synth/bristol/upstream`), viz `bristol/README.md` | 0.60.11 (2013-01-24) | 2026-12-10 | GPLv3+ |
| `mame/` | https://github.com/mamedev/mame – jednotlivé soubory `src/devices/sound/upd933.cpp/.h`, `src/mame/casio/cz101.cpp`, `cz230s.cpp`, `COPYING`; engine CZ-101 (port čipu uPD933); `src/devices/cpu/h8/` (H8/300, GT913), `sound/gt913`, `casio/ctk551.cpp` – engine GZ-70SP; `src/mame/ensoniq/esq5505.cpp`, `esqpanel`, `esqvfd`, `src/devices/sound/es5506`, `cpu/es5510`, `machine/mc68681` – engine Ensoniq, viz `mame/README.md` | `148ff81` | 2026-12-11 | BSD-3-Clause |
| `rdpiano/` | https://github.com/giulioz/rdpiano/archive/9f32e02780b4aef78574356ccc73f54be3e11416.zip – ZIP snapshotu (166 423 638 B, SHA-256 `d30b87d9…a06e0`), výběr rozbalený v `extracted/` (librdpiano, rdpiano_juce/Source, LICENSE, README); engine MKS-20, viz `rdpiano/README.md` | `9f32e02` (2026-10-06) | 2026-12-20 | GPL-3.0 (`mame_utils.h` BSD-3-Clause) |
| `edisyn/` | https://github.com/eclab/edisyn – `CasioCZ.java` (formát tónových SysEx Casio CZ); engine CZ-101, viz `edisyn/README.md` | `d17e899` | 2026-12-11 | Apache-2.0 |
| `libpd/` | git https://github.com/libpd/libpd.git (tag 0.16.1) se submodulem https://github.com/pure-data/pure-data.git, snapshoty `git archive` (tar.gz + rozbaleno v `extracted/`); engine Pd, viz `libpd/README.md` | libpd `ba0dc63`, pure-data `f009fd8` (0.56-5) | 2026-12-11 | BSD-3-Clause |
| `setbfree/setBfree/` | git https://github.com/pantherb/setBfree.git | `39a2106` (2026-11-19) | 2026-12-05 | GPLv2+ |

Podrobnosti ke srovnání Beatrix × setBfree: `SROVNANI_BEATRIX_SETBFREE.md`.
