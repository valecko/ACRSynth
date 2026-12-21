#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""ACRSynth: convert a Korg M1 ROM set into m1rom.bin for the SD card (engine M1).

    python tools/m1_extract/m1_make_sd.py <romdir> <outdir>
    python tools/m1_extract/m1_make_sd.py --synthetic <outdir>

<romdir> holds the user's ROM files as PicoFaceM1 expects them (IC36..IC43.bin,
IC30.bin, the two halves of the Rev 19 OS, M1preld.syx; see sdcard/m1/README.txt).
Writes <outdir>/m1rom.bin (about 4.3 MB). The file contains ROM data and must
never be distributed or committed.

--synthetic writes a test image without any ROM data (a sine multisound, a
noise drum, tables from formulas, effect tables filled with markers) plus
m1rom_markers.txt for the host test in tests/m1.
"""
# Převod dělá původní konvertor PicoFaceM1 (m1_rom.py, m1_fx_tables.py,
# m1_make_blob.py, beze změn) – tady se jen místo hlavičky C++ zapíše binární
# obraz, který engine načte ze SD karty (src/synth/m1/m1rom.cpp, stejné pořadí
# polí). Formát: viz docs/README_PICO.md, „Soubor m1rom.bin“.
import math
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

MAGIC = b"ACRM1ROM"
TRAILER = b"M1ROMEND"
VERSION = 1
PCM_WORDS = 0x200000


class Writer:
    def __init__(self):
        self.parts = []
        self.count = 0          # počet skalárů efektových tabulek (značky v --synthetic)

    def raw(self, b):
        self.parts.append(bytes(b))

    def u8(self, vals):
        self.raw(struct.pack("<%dB" % len(vals), *[int(v) for v in vals]))

    def i8(self, vals):
        self.raw(struct.pack("<%db" % len(vals), *[int(v) for v in vals]))

    def u16(self, vals):
        self.raw(struct.pack("<%dH" % len(vals), *[int(v) for v in vals]))

    def i16(self, vals):
        self.raw(struct.pack("<%dh" % len(vals), *[int(v) for v in vals]))

    def u32(self, vals):
        self.raw(struct.pack("<%dI" % len(vals), *[int(v) for v in vals]))

    def i32(self, vals):
        self.raw(struct.pack("<%di" % len(vals), *[int(v) for v in vals]))

    def f32(self, vals):
        self.raw(struct.pack("<%df" % len(vals), *[float(v) for v in vals]))

    def data(self):
        return b"".join(self.parts)


def write_fx(w, fx, eqk, eqg):
    """m1::FxTables (m1_fx.h) pole po poli, ve stejném pořadí a s výchozími
    hodnotami jako fx_init() v m1_make_blob.py."""
    z = lambda n: [0.0] * n

    def g(d, k, n=None, default=None):
        v = d.get(k) if d else None
        if v is None:
            return default if default is not None else (z(n) if n else 0)
        return v

    def f(v):
        w.f32(v)

    def i(v):
        w.i16(v)

    def f2(v, a, b):
        if v is None:
            v = [[0.0] * b for _ in range(a)]
        for r in v:
            assert len(r) == b
            w.f32(r)

    for t in range(6):
        d = (fx.get("rev") or [None] * 6)[t] or {}
        f(g(d, "g", 4)); f(g(d, "comb_out", 8))
        i(g(d, "ap_d", 4)); i(g(d, "comb_d", 4)); i(g(d, "tap_l", 4)); i(g(d, "tap_r", 4))
        f([g(d, "g_in")])
        f2(d.get("fb"), 4, 98); f2(d.get("damp"), 4, 100)
        i([g(d, "base_ap"), g(d, "base_erl"), g(d, "base_err"), g(d, "base_erc")])
        f(g(d, "er_scale", 3))
    f(g(fx, "dly_damp_a", 100)); f(g(fx, "dly_damp_b", 100))
    f(g(fx, "wt", 0x102 + 130)); f(g(fx, "wt2", 130))
    w.i32(g(fx, "lfo_inc", 217))
    for t in range(6, 9):
        d = (fx.get("er") or {}).get(t) if isinstance(fx.get("er"), dict) else None
        if d is None and isinstance(fx.get("er"), list):
            d = fx["er"][t - 6]
        d = d or {}
        f(g(d, "g", 4)); f(g(d, "tg", 25))
    f(g(fx, "er_T", 25)); f(g(fx, "er_A", 4))
    f([g(fx, "trem_shape_k")]); f([g(fx, "exc_k")])
    ro = fx.get("rotary") or {}
    f([g(ro, k) for k in ("c20", "c24", "c28", "c2c", "c30", "c38", "c40", "c44")])
    i([g(ro, k) for k in ("h_fb_tap", "h_w", "h_fix", "h_base", "d_w", "d_base")])
    i(g(ro, "micL", 5)); i(g(ro, "micR", 5))
    f([g(ro, "g120"), g(ro, "g124"), g(ro, "g130"), g(ro, "g134")])
    i(g(ro, "accel", 2)); i(g(ro, "slow", 21)); i(g(ro, "fast", 21)); f(g(ro, "depth_k", 4))
    sy = fx.get("sym") or {}
    f(g(sy, "mix2", 3)); i(g(sy, "baseL", 3)); i(g(sy, "baseR", 3)); i(g(sy, "inc", 2)); i(g(sy, "off", 3))
    for t in (25, 26):
        src = fx.get("crev")
        d = (src.get(t) if isinstance(src, dict) else (src[t - 25] if src else None)) or {}
        f(g(d, "g", 3)); f(g(d, "ger", 2)); f(g(d, "cout", 4))
        i(g(d, "ap_d", 3)); i(g(d, "comb_d", 4)); i(g(d, "comb_tap", 4))
        f(g(d, "eq", 6)); f([g(d, "g_in")])
        f2(d.get("fb"), 4, 98); f2(d.get("damp"), 4, 100)
        i([g(d, "base_ap"), g(d, "base_b", default=353), g(d, "base_c")])
    ce = fx.get("cer") or {}
    f(g(ce, "g", 4)); f(g(ce, "tg", 25)); f(g(ce, "T", 25)); f(g(ce, "A", 4)); f([g(ce, "g_in")])
    i(eqk); i(eqg)


def write_image(path, pcm, mss, drums, kernel, vdf, u16tabs, scale, fx_writer, pre):
    w = Writer()
    w.raw(MAGIC)
    nsplits = sum(len(m["splits"]) for m in mss)
    w.u32([VERSION, nsplits, len(drums)])
    assert len(pcm) == PCM_WORDS * 2
    w.raw(pcm)
    first = 0
    for m in mss:
        name = m["name"].encode("latin1")[:10]
        w.u16([first]); w.u8([len(m["splits"]), 1 if m["dwgs"] else 0])
        w.raw(name + b"\0" * (11 - len(name)))
        first += len(m["splits"])
    for m in mss:
        for s in m["splits"]:
            w.u32([s["start"], s["loop"], s["end"]]); w.i16([s["tune128"]])
            w.u8([s["top"], s["pan"], s["root"], (1 if s["loop_on"] else 0) | (2 if s["nt"] else 0)])
            w.i8([s["tune"], s["level"], s["cutoff"], s["decay"]])
    for d in [None] + list(drums):          # položka 0 = prázdná (kity číslují od 1)
        if d is None:
            w.u32([0, 0, 0]); w.i16([0]); w.u8([0])
        else:
            w.u32([d["start"], d["loop"], d["end"]]); w.i16([d["tune128"]]); w.u8([1 if d["loop_on"] else 0])
    assert len(kernel) == 0x8000
    w.raw(kernel)
    k1, k2, t1, t2 = vdf
    w.u16(k1); w.u16(k2); w.i16(t1); w.i16(t2)
    for name, n in U16_TABLES:
        assert len(u16tabs[name]) == n, name
        w.u16(u16tabs[name])
    w.i8(scale)
    fx_writer(w)
    w.u8(pre["global_raw"])
    for k in pre["kits"]:
        w.u8(k)
    for c in pre["combis"]:
        w.u8(c)
    for p in pre["programs"]:
        w.u8(p)
    w.raw(TRAILER)
    data = w.data()
    with open(path, "wb") as fo:
        fo.write(data)
    return len(data)


# Pořadí 16bitových tabulek v souboru (= pořadí čtení v m1rom.cpp)
U16_TABLES = [("eg_rise", 256), ("eg_fall", 256), ("vel_curve", 256), ("mg_freq", 100),
              ("mg_delay", 100), ("mg_int_p", 100), ("mg_int_f", 100), ("pitch_s", 153),
              ("pitch_f", 128), ("pan_reg", 14), ("pan101", 101), ("delay_start", 100)]


def convert(romdir, outdir):
    import m1_make_blob as B
    from m1_rom import M1RomSet, RomError, load_preload
    from m1_fx_tables import fx_tables, UNRESOLVED
    try:
        rom = M1RomSet(romdir)
    except RomError as e:
        print("ERROR:", e, file=sys.stderr)
        return 1
    if not rom.preload_path:
        print("ERROR: no M1 ALL DATA dump (*.syx) in", romdir, file=sys.stderr)
        return 1
    pre = load_preload(rom.preload_path)
    img = rom.os
    # Stejné kontroly polohy tabulek jako m1_make_blob.main()
    eqk = B.s16s(img, *B.REV19["eq_k"])
    if eqk[:3] != [-7790, -7407, -6690]:
        print("ERROR: shelf table not where Rev 19 has it -- is this the Rev 19 OS?", file=sys.stderr)
        return 1
    pan101 = B.u16s(img, *B.REV19["pan101"])
    if pan101[0] != 0 or pan101[100] != 511 or pan101[50] != 360:
        print("ERROR: balance table not where Rev 19 has it", file=sys.stderr)
        return 1
    checks = [(B.u16s(img, *B.REV19["vel_curve"])[252], 15629, "velocity curve"),
              (B.u16s(img, *B.REV19["pitch_s"])[128], 4096, "pitch table"),
              (B.u16s(img, *B.REV19["mg_int_p"])[99], 8191, "pitch MG depth table"),
              (list(struct.unpack_from("<12b", img, B.REV19["scale"][0]))[:3], [0, -38, 5], "scale table"),
              (B.u16s(img, B.REV19["eg_rise"][0], 1)[0] > 0, True, "EG rise table")]
    for got, want, what in checks:
        if got != want:
            print("ERROR: %s not where Rev 19 has it (%r != %r)" % (what, got, want), file=sys.stderr)
            return 1
    fx = fx_tables(img)
    assumed = B.fill_assumed(fx, rom)
    left = [k for k in sorted(UNRESOLVED) if k not in assumed and not k.startswith("combo_")]
    if left:
        print("ERROR: effect tables neither in the OS nor assumed: " + ", ".join(left), file=sys.stderr)
        return 1
    mss = rom.multisounds()
    drums = rom.drum_sounds()
    u16tabs = {name: B.u16s(img, *B.REV19[name]) for name, _ in U16_TABLES}
    scale = list(struct.unpack_from("<12b", img, B.REV19["scale"][0]))
    eqg = B.s16s(img, *B.REV19["eq_gain"])
    os.makedirs(outdir, exist_ok=True)
    path = os.path.join(outdir, "m1rom.bin")
    size = write_image(path, rom.pcm, mss, drums, bytes(rom.kernel_bytes()),
                       rom.vdf_k() + rom.vdf_t0(), u16tabs, scale,
                       lambda w: write_fx(w, fx, eqk, eqg), pre)
    print("%s: %d bytes, %d multisounds, %d splits, %d drum sounds, OS %s+%s, preload %s; "
          "assumed effect values: %s" % (path, size, len(mss), sum(len(m["splits"]) for m in mss),
                                         len(drums), rom.os_files[0], rom.os_files[1],
                                         os.path.basename(rom.preload_path), ", ".join(assumed)))
    return 0


# ---------------------------------------------------------------------------
# --synthetic: testovací obraz bez dat ROM (tests/m1)
# ---------------------------------------------------------------------------
SINE_LEN = 3125          # 44 period 440 Hz při 31 250 Hz = přesně 3125 slov
DRUM_START, DRUM_LEN = 8192, 6000


def synthetic(outdir):
    import random
    pcm = [0] * PCM_WORDS
    for n in range(SINE_LEN + 16):
        pcm[n] = int(round(16000 * math.sin(2 * math.pi * 440 * n / 31250.0)))
    rnd = random.Random(1)
    for n in range(DRUM_LEN):
        pcm[DRUM_START + n] = int(round(20000 * math.exp(-n / 800.0) * (rnd.random() * 2 - 1)))
    pcmb = struct.pack("<%dh" % PCM_WORDS, *pcm)
    sine = dict(start=0, loop=0, end=SINE_LEN, tune128=0, top=127, pan=5, root=69, loop_on=True, nt=False,
                tune=0, level=0, cutoff=0, decay=0)
    mss = [dict(name="Sine %d" % i if i else "Sine", dwgs=False, splits=[dict(sine)]) for i in range(100)]
    drums = [dict(start=DRUM_START, loop=DRUM_START, end=DRUM_START + DRUM_LEN, tune128=0, loop_on=False)]
    # Jádro interpolace: lineární mezi x[0] a x[1] (pruhy 3/4, váha 8), součet ~1226
    kern = bytearray()
    for ph in range(4096):
        b = int(round(153.25 * ph / 4096.0))
        kern += bytes([0, 0, 0, b, 153 - b, 0, 0, 0])
    # VDF: mezní kmitočet 30 Hz .. 20 kHz exponenciálně, filtr běží na 62,5 kHz
    k1, t1 = [], []
    for i in range(4096):
        fc = 30.0 * 2 ** (i / 4096.0 * 9.4)
        k = 1.0 - math.exp(-2 * math.pi * fc / 62500.0)
        k1.append(min(8191, int(round(k * 8192))))
        t1.append(max(-8192, min(8191, int(round((2 * k - 1) * 8192)))))
    u16 = {
        # obálky: čas 20 (index 51) ~ 0,3 s náběh / ~2 s dozvuk do -60 dB
        "eg_rise": [65535] + [max(1, int(65535 / (1 + i / 4.0))) for i in range(1, 256)],
        "eg_fall": [65535] + [max(1, int(65535 / (1 + i / 4.0))) for i in range(1, 256)],
        "vel_curve": [min(65535, int(round(15629 * (i / 252.0) ** 2))) for i in range(256)],
        "mg_freq": [int(round(1.64 * v * v)) for v in range(100)],
        "mg_delay": [65535] + [max(1, 65535 // (v * 4)) for v in range(1, 100)],
        "mg_int_p": [8191 * v // 99 for v in range(100)],
        "mg_int_f": [8068 * v // 99 for v in range(100)],
        "pitch_s": [min(65535, int(round(4096 * 2 ** ((k - 128) / 12.0)))) for k in range(153)],
        "pitch_f": [int(round(65536 * (2 ** (j / 1536.0) - 1))) for j in range(128)],
        # kódy 0..10: A -> B se stejným výkonem, 5 = střed; 11 = C, 12 = D, 13 = C + D
        "pan_reg": [int(round(63 * math.cos(math.pi / 2 * c / 10))) |
                    int(round(63 * math.sin(math.pi / 2 * c / 10))) << 6 for c in range(11)]
                   + [1 << 12, 1 << 13, 3 << 12],
        "pan101": [int(round(511 * math.sqrt(i / 100.0))) for i in range(101)],
        "delay_start": [v * 10 for v in range(100)],
    }
    # Efektové tabulky: každý skalár = jeho pořadové číslo (kontrola rozložení v C++)
    def fx_markers(w):
        counter = [0]

        def nxt(n):
            vals = list(range(counter[0], counter[0] + n))
            counter[0] += n
            return vals

        real_f32, real_i16, real_i32 = w.f32, w.i16, w.i32
        w.f32 = lambda v: real_f32([float(x) for x in nxt(len(v))])
        w.i16 = lambda v: real_i16([x % 30000 for x in nxt(len(v))])
        w.i32 = lambda v: real_i32(nxt(len(v)))
        write_fx(w, {"rev": None}, [0] * 5, [0] * 13)
        w.f32, w.i16, w.i32 = real_f32, real_i16, real_i32
        w.count = counter[0]

    pre = synthetic_memory()
    os.makedirs(outdir, exist_ok=True)
    path = os.path.join(outdir, "m1rom.bin")
    holder = {}

    def fxw(w):
        fx_markers(w)
        holder["count"] = w.count
    size = write_image(path, pcmb, mss, drums, bytes(kern), (k1, list(k1), t1, list(t1)), u16, [0] * 12, fxw, pre)
    with open(os.path.join(outdir, "m1rom_markers.txt"), "w") as fo:
        fo.write("%d\n" % holder["count"])
    print("%s: %d bytes (synthetic, %d effect table values)" % (path, size, holder["count"]))
    return 0


def synthetic_memory():
    """Paměť M1 pro test: program 0 Sine (single), 1 Double (OSC 2 o oktávu výš),
    2 Drums (kit 0), 3 SlowFilter (náběh 40, cutoff 30); kombinace 0 = dva
    timbry (Sine dole, Double nahoře)."""
    def program(name, mode, cutoff=99, attack=0, egi=0):
        p = bytearray(143)
        nm = name.encode()[:10]
        p[0:len(nm)] = nm
        p[10] = mode
        p[12] = 0                      # multisound 1 / kit 0
        p[14] = 0                      # multisound 2
        p[15] = 1                      # OSC 2 o oktávu výš
        p[38] = 33; p[39] = 33         # efekty: No Effect
        for base in (63, 103):
            o = base
            p[o + 8] = cutoff          # VDF cutoff
            p[o + 9] = 60; p[o + 24] = 60   # key centre VDF / VDA
            p[o + 11] = egi            # VDF EG intensity
            p[o + 16] = 99; p[o + 18] = 99; p[o + 20] = 99   # VDF EG úrovně
            p[o + 23] = 99             # level
            p[o + 29] = attack         # VDA attack time
            p[o + 30] = 99; p[o + 32] = 99; p[o + 34] = 99   # VDA AL, BP, SL
            p[o + 35] = 20             # VDA release
        return bytes(p)
    progs = [program("Sine", 0), program("Double", 1), program("Drums", 2),
             program("SlowFilter", 0, cutoff=30, attack=40)]
    progs += [program("Sine %02d" % i, 0) for i in range(4, 100)]
    combis = []
    for c in range(100):
        b = bytearray(124)
        nm = ("Combi %02d" % c).encode()
        b[0:len(nm)] = nm
        b[11] = 33; b[12] = 33
        for t in range(8):
            r = 36 + 11 * t
            b[r + 10] = 0x10           # timbre vypnutý
        # timbr 1: Sine pod C4, timbr 2: Double od C4
        for t, (prog, lo, hi) in enumerate(((0, 0, 59), (1, 60, 127))):
            r = 36 + 11 * t
            b[r + 0] = prog; b[r + 1] = 99; b[r + 4] = 5
            b[r + 5] = hi; b[r + 6] = lo; b[r + 7] = 127; b[r + 8] = 1
            b[r + 10] = 0
        combis.append(bytes(b))
    kits = []
    for k in range(4):
        kit = bytearray(210)
        kit[0:7] = bytes([1, 36, 5, 0, 0, 0, 0])      # Kick: zvuk 1 na klávese 36
        kits.append(bytes(kit))
    return dict(global_raw=bytes(21), kits=kits, combis=combis, programs=progs)


def main():
    if len(sys.argv) == 3 and sys.argv[1] == "--synthetic":
        return synthetic(sys.argv[2])
    if len(sys.argv) != 3:
        print(__doc__)
        return 2
    return convert(sys.argv[1], sys.argv[2])


if __name__ == "__main__":
    sys.exit(main())
