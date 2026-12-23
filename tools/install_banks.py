#!/usr/bin/env python3
"""Copy the downloaded DX7 and OPL banks (archive/banks, kept local, see the
READMEs there) to the SD card folders of the build outputs:
out/sdcard/<engine> (Raspberry Pi) and out/win/<engine> (Windows version).

WOPL banks are converted to DMX .op2 with wopl2op2.py on the way.

The CC BY 4.0 Mellotron tapes of PicoFaceMT (archive/src/picovintage) become
the default sets of the Tape engine (tape/<set>/) via tests/tape/make_ccby_sets.py.
The five sample sets of PicoFaceCP (same snapshot) go to refacecp/ for the reface CP
instrument of the Pico engine via tests/pico/make_refacecp_sets.py (own use only,
see sdcard/refacecp/README.txt).

Usage: python tools/install_banks.py [target ...]   (default: out/sdcard out/win)
"""
import pathlib
import shutil
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
BANKS = ROOT / "archive" / "banks"

# DX7 32-voice banks: (source folder, file name prefix)
DEXED = [
    (BANKS / "dexed" / "yamaha_rom", "DX7_"),
    (BANKS / "dexed" / "dexed_builtin", ""),
]

# OPL banks: target name -> (source, melodic bank, percussion bank)
LIBADL = BANKS / "opl3" / "libADLMIDI" / "fm_banks"
OPL = {
    "Doom": (LIBADL / "dmx" / "doom2.op2", None, None),
    "Doom1": (LIBADL / "dmx" / "doom1.op2", None, None),
    "Heretic": (LIBADL / "dmx" / "heretic.op2", None, None),
    "Raptor": (LIBADL / "dmx" / "raptor.op2", None, None),
    "Strife": (LIBADL / "dmx" / "strife.op2", None, None),
    "Apogee": (LIBADL / "wopl_files" / "Apogee-IMF-90.wopl", 0, 0),
    "FatMan": (LIBADL / "wopl_files" / "fatman-2op.wopl", 0, 0),
    "FatManMod": (LIBADL / "wopl_files" / "Wohlstand's-modded-FatMan.wopl", 0, 0),
    "NguyenWohlstand": (LIBADL / "wopl_files" / "GM-By-J.A.Nguyen-and-Wohlstand.wopl", 0, 0),
    "MSAdLib": (LIBADL / "wopl_files" / "msadlib.wopl", 0, 0),
    "DMXOPL3-GS": (LIBADL / "wopl_files" / "DMXOPL3-by-sneakernets-GS.wopl", 0, 0),
    "MasterOfMagic": (LIBADL / "ail" / "master_of_magic.wopl", 0, 0),
    "Monopoly": (LIBADL / "ail" / "MonopolyDeluxe.wopl", 0, 0),
}

# Tape engine: CC BY 4.0 Mellotron tapes from the PicoVintageSynthCollection snapshot
PICOVINTAGE = ROOT / "archive" / "src" / "picovintage" / \
    "PicoVintageSynthCollection-523cf0d3807b00a039381f55cfd3e8a229b8ca28.zip"


def install(target):
    dexed = target / "dexed"
    opl3 = target / "opl3"
    dexed.mkdir(parents=True, exist_ok=True)
    opl3.mkdir(parents=True, exist_ok=True)

    n = 0
    for folder, prefix in DEXED:
        for f in sorted(folder.glob("*.syx")):
            if f.stat().st_size == 4104:
                shutil.copyfile(f, dexed / (prefix + f.name))
                n += 1
    print(f"{target}: {n} DX7 banks")

    n = 0
    for name, (src, melodic, percussion) in OPL.items():
        out = opl3 / (name + ".op2")
        if not src.exists():
            print(f"  missing {src}")
            continue
        if melodic is None:
            shutil.copyfile(src, out)
        else:
            subprocess.run([sys.executable, "-I", str(ROOT / "tools" / "wopl2op2.py"), str(src), str(out),
                            "--melodic", str(melodic), "--percussion", str(percussion)], check=True)
        n += 1
    print(f"{target}: {n} OPL banks")

    if PICOVINTAGE.exists():
        subprocess.run([sys.executable, "-I", str(ROOT / "tests" / "tape" / "make_ccby_sets.py"), str(PICOVINTAGE),
                        str(target / "tape")], check=True)
        subprocess.run([sys.executable, "-I", str(ROOT / "tests" / "pico" / "make_refacecp_sets.py"), str(PICOVINTAGE),
                        str(target / "refacecp")], check=True)
    else:
        print(f"  missing {PICOVINTAGE}")


def main():
    targets = sys.argv[1:] or ["out/sdcard", "out/win"]
    for t in targets:
        install(ROOT / t)


if __name__ == "__main__":
    main()
