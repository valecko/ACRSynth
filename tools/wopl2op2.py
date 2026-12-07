#!/usr/bin/env python3
"""Convert an OPL3 bank in WOPL format (libADLMIDI / OPL3BankEditor) to a DMX
GENMIDI bank (.op2, 11908 bytes) for the ACRSynth OPL3 engine.

Usage: wopl2op2.py input.wopl output.op2 [--melodic N] [--percussion N]

Takes melodic bank N (default 0, GM) and percussion bank N (default 0; notes
35-81 become DMX instruments 128-174). DMX has no true 4-operator voices: a 4-op
instrument keeps only its first operator pair; a pseudo 4-op (double voice)
instrument (4-op + pseudo flags) maps to the DMX double-voice flag. Velocity offsets and note delays
are dropped.
"""
import argparse
import struct
import sys

WOPL_MAGIC = b"WOPL3-BANK\0"
OP2_MAGIC = b"#OPL_II#"
FIRST_PERCUSSION_NOTE = 35
PERCUSSION_COUNT = 47

FLAG_4OP = 0x01
FLAG_PSEUDO_4OP = 0x02
FLAG_BLANK = 0x04

OP2_FIXED_PITCH = 0x0001
OP2_DOUBLE_VOICE = 0x0004
# DMX plays notes an octave higher than libADLMIDI (which adds 12 when it loads .op2)
DMX_NOTE_OFFSET = -12


def read_wopl(data):
    if not data.startswith(WOPL_MAGIC):
        sys.exit("not a WOPL bank")
    version = struct.unpack_from("<H", data, 11)[0]
    n_melodic, n_percussion = struct.unpack_from(">HH", data, 13)
    pos = 19
    if version >= 2:
        pos += 34 * (n_melodic + n_percussion)  # bank names + MIDI bank numbers
    inst_size = 66 if version >= 3 else 62

    def bank(index):
        out = []
        for i in range(128):
            o = pos + (index * 128 + i) * inst_size
            out.append(data[o:o + inst_size])
        return out

    melodic = [bank(b) for b in range(n_melodic)]
    percussion = [bank(n_melodic + b) for b in range(n_percussion)]
    return version, melodic, percussion


def voice(raw, pair, fb_conn, note_offset):
    # WOPL operators: 0 carrier 1, 1 modulator 1, 2 carrier 2, 3 modulator 2;
    # each is 0x20, 0x40 (KSL | level), 0x60, 0x80, 0xE0
    car = raw[42 + pair * 10:47 + pair * 10]
    mod = raw[47 + pair * 10:52 + pair * 10]
    return struct.pack("<6BB6BBh",
                       mod[0], mod[2], mod[3], mod[4], mod[1] & 0xC0, mod[1] & 0x3F,
                       fb_conn,
                       car[0], car[2], car[3], car[4], car[1] & 0xC0, car[1] & 0x3F,
                       0, note_offset)


def convert(raw, percussion):
    name = raw[0:32].split(b"\0")[0]
    off1, off2 = struct.unpack_from(">hh", raw, 32)
    detune = struct.unpack_from("b", raw, 37)[0]
    perc_key = raw[38]
    flags = raw[39]
    fb1, fb2 = raw[40], raw[41]

    op2_flags = 0
    if flags & (FLAG_4OP | FLAG_PSEUDO_4OP) == FLAG_4OP | FLAG_PSEUDO_4OP:
        op2_flags |= OP2_DOUBLE_VOICE
    fixed_note = 0
    if percussion and perc_key:
        op2_flags |= OP2_FIXED_PITCH
        fixed_note = perc_key
    finetune = max(0, min(255, 128 + detune))

    if flags & FLAG_BLANK:
        # Silent instrument: carrier fully attenuated
        v = struct.pack("<6BB6BBh", 0, 0, 0, 0, 0, 0x3F, 0, 0, 0, 0, 0, 0, 0x3F, 0, 0)
        return struct.pack("<HBB", 0, 128, 0) + v + v, name

    return (struct.pack("<HBB", op2_flags, finetune, fixed_note) + voice(raw, 0, fb1, off1 + DMX_NOTE_OFFSET) +
            voice(raw, 1, fb2, off2 + DMX_NOTE_OFFSET)), name


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("input")
    ap.add_argument("output")
    ap.add_argument("--melodic", type=int, default=0)
    ap.add_argument("--percussion", type=int, default=0)
    args = ap.parse_args()

    _, melodic, percussion = read_wopl(open(args.input, "rb").read())
    if args.melodic >= len(melodic) or args.percussion >= len(percussion):
        sys.exit(f"bank has {len(melodic)} melodic and {len(percussion)} percussion banks")

    instruments, names = [], []
    for raw in melodic[args.melodic]:
        i, n = convert(raw, False)
        instruments.append(i)
        names.append(n)
    for note in range(FIRST_PERCUSSION_NOTE, FIRST_PERCUSSION_NOTE + PERCUSSION_COUNT):
        i, n = convert(percussion[args.percussion][note], True)
        instruments.append(i)
        names.append(n)

    out = OP2_MAGIC + b"".join(instruments) + b"".join(n[:31].ljust(32, b"\0") for n in names)
    assert len(out) == 11908
    open(args.output, "wb").write(out)


if __name__ == "__main__":
    main()
