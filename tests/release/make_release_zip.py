#!/usr/bin/env python3
"""Builds the Windows release zip from a JV880=0 build.
Everything except the exe comes from `git archive HEAD` (never from the working tree), so local ROMs, soundfonts or
other non-distributable files can not get in. Usage:
  python -I tests/release/make_release_zip.py <exe> <version 'YYYY-MM-dd HH-mm'> <out dir>"""
import subprocess, sys, shutil, tarfile, io, pathlib, zipfile

ROOT = pathlib.Path(__file__).resolve().parents[2]
exe, version, outdir = pathlib.Path(sys.argv[1]), sys.argv[2], pathlib.Path(sys.argv[3])
name = f"ACRSynth-{version.replace(' ', '_')}-windows"
SKIP_DIRS = {"jv880"}                      # JV-880 engine (Mini-JV880) must never be distributed
SKIP_FILES = {"wpa_supplicant.conf", "cmdline.txt", "config.txt"}   # Raspberry Pi only
FORBIDDEN = (".rom", ".bin", ".sf2", ".sf3", ".syx", ".wav", ".ecw", ".img", ".iso", ".zip", ".7z")

tar = subprocess.check_output(["git", "-C", str(ROOT), "archive", "HEAD", "sdcard", "LICENSE", "docs/THIRD_PARTY.md"])
stage = outdir / name
if stage.exists(): shutil.rmtree(stage)
stage.mkdir(parents=True)
with tarfile.open(fileobj=io.BytesIO(tar)) as t: t.extractall(stage / "_src")
src = stage / "_src"
for p in (src / "sdcard").iterdir():
    if p.name in SKIP_DIRS or p.name in SKIP_FILES: continue
    shutil.move(str(p), str(stage / p.name))
shutil.move(str(src / "LICENSE"), str(stage / "LICENSE.txt"))
shutil.move(str(src / "docs" / "THIRD_PARTY.md"), str(stage / "THIRD_PARTY.md"))
shutil.rmtree(src)
shutil.copy2(exe, stage / "ACRSynth.exe")
(stage / "README-WINDOWS.txt").write_text(f"""ACR MultiSynth (ACRSynth) - Windows version {version}
=================================================

DEVELOPMENT VERSION. Developed with Claude Code from many existing open-source projects. Not everything is tested.
Testers and ideas are welcome: https://github.com/valecko/ACRSynth/issues   Website: https://synth.acrnet.eu/

Run ACRSynth.exe. It shows the 128x32 OLED of the Raspberry Pi hat in a window and plays through the default
Windows audio output. All Windows MIDI inputs are listened to at once.

Controls
  Keys 1-4 (or click the buttons): button 1 = engine / variant / preset, 3 / 4 = down / up, 2 = OLED page.
  Arrow keys: right = button 1, left = button 1 backwards, down / up = buttons 3 / 4.
  Without a MIDI keyboard: A W S E D F T G Y H U J K = one octave from C4, Z / X = octave down / up, Esc = all notes off.
  A MIDI keyboard sends knobs on CC 20-27 and faders on CC 70-78; program change changes the preset.

ROMs and other data (NOT included, never distributed with ACRSynth)
  This folder is the "SD card". Every engine folder has a README.txt that says what to put there and in which file name:
    mt32\\ sc55\\ sc88\\ xg\\ tg100\\ gz70sp\\ homekeys\\ ensoniq\\ soundscape\\ opl4\\   ROMs of the original devices
    soundfonts\\      your SoundFonts (.sf2)          sampler\\ audiopci\\ tape\\ granular\\   your disk images / banks / samples
    dexed\\ cz101\\ tx81z\\   optional SysEx banks (.syx)
  You need the right to use those files (e.g. own the original hardware). Engines without their data stay in the menu with a short note.
  Engines that need nothing (Hammond, OPL3, SID, Plaits, ...) work immediately.

Not in this build: the Roland JV-880 engine (its emulator licence forbids distribution).
Settings: mt32-pi.cfg (e.g. default_synth = engine at start). Log: ACRSynth.log (created next to the exe).
Licence: GNU GPL v3, see LICENSE.txt. Components and their licences: THIRD_PARTY.md.
""", encoding="utf-8")
bad = [p for p in stage.rglob("*") if p.is_file() and p.suffix.lower() in FORBIDDEN]
if bad: sys.exit("forbidden files in release: " + ", ".join(str(b.relative_to(stage)) for b in bad))
zp = outdir / (name + ".zip")
with zipfile.ZipFile(zp, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
    for p in sorted(stage.rglob("*")):
        if p.is_file(): z.write(p, name + "/" + p.relative_to(stage).as_posix())
print(zp, round(zp.stat().st_size / 1e6, 1), "MB,", sum(1 for _ in stage.rglob("*") if _.is_file()), "files")
