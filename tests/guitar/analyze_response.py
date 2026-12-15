#!/usr/bin/env python3
# Analytická kontrola frekvenčních odezev enginu Guitar (engine 42).
#
# 1) Načte tabulky těl a snímačů přímo z src/synth/guitar/guitarmodels.cpp.
# 2) Spočítá RBJ biquady v double přesnosti (paralelní pásmové propusti těla,
#    rezonanční dolní propust snímače) a porovná je s CSV, které vypsal host test
#    (out/guitar/guitar_response.csv, float koeficienty z guitarcore.cpp).
# 3) Ověří, že každý výrazný mód těla dělá v odezvě lokální maximum, že rezonance
#    snímače leží na zadané frekvenci s převýšením ~Q a že poloha snímače
#    (odbočka na zpožďovací lince, hřebenový filtr |2 sin(pi k p)|) dává nuly
#    na harmonických k = 1/p.
# 4) Uloží graf guitar_response.png vedle CSV.
#
# Spuštění (Windows):
#   C:\ProgramData\anaconda3\python.exe -I tests\guitar\analyze_response.py [out\guitar]

import math
import os
import re
import sys

import numpy as np

RATE = 48000.0
HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, "..", ".."))
MODELS = os.path.join(ROOT, "src", "synth", "guitar", "guitarmodels.cpp")

errors = 0


def check(cond, msg):
    global errors
    if not cond:
        errors += 1
        print("  FAIL: " + msg)


def num(s):
    return float(s.strip().rstrip("f"))


def parse_models(text):
    # Pole módů: const TBodyMode XxxModes[] = { {f, q, g}, ... };
    modes = {}
    for m in re.finditer(r"const TBodyMode (\w+)\[\] = \{(.*?)\};", text, re.S):
        trip = re.findall(r"\{([-\d.f]+),\s*([-\d.f]+),\s*([-\d.f]+)\}", m.group(2))
        modes[m.group(1)] = [(num(a), num(b), num(c)) for a, b, c in trip]
    # Těla: {"Name", XxxModes, Count(XxxModes), direct, lowcut, highcut}
    bodies = []
    for m in re.finditer(r'\{"([^"]+)", (\w+Modes), Count\(\w+\), ([-\d.f]+), ([-\d.f]+), ([-\d.f]+)\}', text):
        bodies.append((m.group(1), modes[m.group(2)]))
    # Modely snímačů: {"Name", "Short", res, q, span, level}
    pickups = []
    blk = re.search(r"const TPickupModel PickupModels\[\] = \{(.*?)\};", text, re.S).group(1)
    for m in re.finditer(r'\{"([^"]+)", "[^"]*", ([-\d.f]+), ([-\d.f]+), ([-\d.f]+), ([-\d.f]+)\}', blk):
        pickups.append((m.group(1), num(m.group(2)), num(m.group(3)), num(m.group(4))))
    # Polohy snímačů v sadách: {model, poloha}
    sets = []
    blk = re.search(r"const TPickupSet PickupSets\[\] = \{(.*?)\n\t\};", text, re.S).group(1)
    for m in re.finditer(r'\{"([^"]+)", \{(.*?)\}, \d+,', blk, re.S):
        mounts = [(int(a), num(b)) for a, b in re.findall(r"\{(\d+), ([-\d.f]+)\}", m.group(2))]
        sets.append((m.group(1), mounts))
    return bodies, pickups, sets


def rbj(kind, f0, q):
    w = 2.0 * math.pi * min(max(f0, 10.0), 0.45 * RATE) / RATE
    c, a = math.cos(w), math.sin(w) / (2.0 * q)
    if kind == "bp":
        b = (a, 0.0, -a)
    else:  # lp
        b = ((1.0 - c) * 0.5, 1.0 - c, (1.0 - c) * 0.5)
    a0 = 1.0 + a
    return [x / a0 for x in b], [-2.0 * c / a0, (1.0 - a) / a0]


def resp(coef, f):
    (b0, b1, b2), (a1, a2) = coef
    z1 = np.exp(-2j * np.pi * f / RATE)
    z2 = z1 * z1
    return (b0 + b1 * z1 + b2 * z2) / (1.0 + a1 * z1 + a2 * z2)


def load_csv(path):
    data = {}
    with open(path, encoding="ascii") as f:
        next(f)
        for line in f:
            kind, name, fr, db = line.rstrip("\n").split(",")
            data.setdefault((kind, name), ([], []))
            data[(kind, name)][0].append(float(fr))
            data[(kind, name)][1].append(float(db))
    return {k: (np.array(v[0]), np.array(v[1])) for k, v in data.items()}


def main():
    outdir = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, "out", "guitar")
    with open(MODELS, encoding="utf-8") as f:
        bodies, pickups, sets = parse_models(f.read())
    csv = load_csv(os.path.join(outdir, "guitar_response.csv"))
    print("bodies %d, pickup models %d, pickup sets %d" % (len(bodies), len(pickups), len(sets)))

    curves = []
    # --- těla ---
    for name, modes in bodies:
        fr, db_c = csv[("body", name)]
        h = np.zeros_like(fr, dtype=complex)
        for f0, q, g in modes:
            h += 10 ** (g / 20.0) * resp(rbj("bp", f0, q), fr)
        db = 20 * np.log10(np.abs(h) + 1e-12)
        diff = np.max(np.abs(db - db_c))
        check(diff < 0.05, "body %s: C++ vs Python %.3f dB" % (name, diff))
        # Mód bez silnějšího souseda v ±15 % musí dělat lokální maximum v ±4 %
        peaks = 0
        for i, (f0, q, g) in enumerate(modes):
            if any(j != i and abs(f1 / f0 - 1) < 0.15 and g1 >= g for j, (f1, q1, g1) in enumerate(modes)):
                continue
            fine = np.linspace(f0 * 0.96, f0 * 1.04, 801)
            hf = np.zeros_like(fine, dtype=complex)
            for f1, q1, g1 in modes:
                hf += 10 ** (g1 / 20.0) * resp(rbj("bp", f1, q1), fine)
            k = int(np.argmax(np.abs(hf)))
            check(0 < k < len(fine) - 1, "body %s: mode %.0f Hz is not a local peak" % (name, f0))
            peaks += 1
        top = fr[int(np.argmax(db))]
        print("  body %-12s max diff %.4f dB, strongest %.0f Hz (%+.1f dB), %d isolated modes are peaks"
              % (name, diff, top, db.max(), peaks))
        curves.append(("body", name, fr, db))

    # --- snímače: rezonance ---
    for name, f0, q, span in pickups:
        fr, db_c = csv[("pickup", name)]
        db = 20 * np.log10(np.abs(resp(rbj("lp", f0, q), fr)))
        diff = np.max(np.abs(db - db_c))
        check(diff < 0.05, "pickup %s: C++ vs Python %.3f dB" % (name, diff))
        fine = np.linspace(f0 * 0.7, f0 * 1.1, 4001)
        m = np.abs(resp(rbj("lp", f0, q), fine))
        fpk, pk = fine[int(np.argmax(m))], 20 * np.log10(m.max())
        # Analogový prototyp: vrchol při f0*sqrt(1-1/(2Q^2)), výška Q/sqrt(1-1/(4Q^2))
        f_exp = f0 * math.sqrt(1 - 1 / (2 * q * q))
        g_exp = 20 * math.log10(q / math.sqrt(1 - 1 / (4 * q * q)))
        check(abs(fpk / f_exp - 1) < 0.03, "pickup %s: peak %.0f Hz, expected %.0f Hz" % (name, fpk, f_exp))
        check(abs(pk - g_exp) < 0.5, "pickup %s: peak %.2f dB, expected %.2f dB" % (name, pk, g_exp))
        print("  pickup %-12s max diff %.4f dB, peak %.0f Hz %+.2f dB (analog %.0f Hz %+.2f dB)"
              % (name, diff, fpk, pk, f_exp, g_exp))
        curves.append(("pickup", name, fr, db))

    # --- poloha snímače: hřebenový filtr na harmonických ---
    for sname, mounts in sets:
        for model, p in mounts:
            span = pickups[model][3]
            taps = [p] if span <= 0 else [p - span / 2, p + span / 2]
            k = np.arange(1, 41)
            h = sum(2 * np.abs(np.sin(np.pi * k * t)) for t in taps) / len(taps)
            # První nula: k = 1/p (zaokrouhleno) musí být o >= 12 dB pod maximem
            k0 = int(round(1.0 / p))
            if k0 <= 40 and span <= 0:
                rel = 20 * np.log10(h[k0 - 1] / h.max() + 1e-9)
                check(rel < -12.0, "pickup set %s at %.3f: harmonic %d only %.1f dB" % (sname, p, k0, rel))
            else:
                rel = float("nan")
            print("  set %-8s %-11s at %.3f: notch harmonic %2d (%.1f dB), H1 %.1f dB"
                  % (sname, pickups[model][0], p, k0, rel, 20 * np.log10(h[0] / h.max())))

    try:
        import matplotlib
        matplotlib.use("Agg")
        import matplotlib.pyplot as plt
        fig, ax = plt.subplots(2, 1, figsize=(10, 8))
        for kind, name, fr, db in curves:
            a = ax[0] if kind == "body" else ax[1]
            a.semilogx(fr, db, label=name)
        ax[0].set_title("Guitar bodies (parallel mode bank)")
        ax[1].set_title("Pickup coil resonance (tone 10)")
        for a in ax:
            a.set_xlabel("Hz")
            a.set_ylabel("dB")
            a.grid(True, which="both", alpha=0.3)
            a.legend(fontsize=8)
        ax[0].set_ylim(-40, 15)
        ax[1].set_ylim(-40, 15)
        fig.tight_layout()
        png = os.path.join(outdir, "guitar_response.png")
        fig.savefig(png, dpi=100)
        print("plot: " + png)
    except ImportError:
        print("matplotlib missing, no plot")

    print("RESPONSE CHECK: ALL OK" if errors == 0 else "RESPONSE CHECK: %d error(s)" % errors)
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main())
