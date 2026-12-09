# Odhad kořenové noty vzorků ECW: změří periodu smyčky (autokorelace) a
# porovná ji s coarse/fine v hlavičce vzorku. Pro R = 44100 vypíše
# notu, která by zazněla při přehrávání rychlostí 1:1, a konstantu
# K = nota + (coarse - 128) + fine/256 (má vyjít stejná pro všechny vzorky).
# Použití: python ecw_pitch.py <bank.ecw> [max_vzorku]
import math
import os
import struct
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ecw_dump import Ecw  # noqa: E402

R = 44100.0


def period(x):
    x = x - x.mean()
    n = len(x)
    f = np.fft.rfft(x, 2 * n)
    ac = np.fft.irfft(f * np.conj(f))[:n]
    ac /= ac[0] + 1e-9
    # první výrazné maximum za prvním poklesem pod nulu
    i = 1
    while i < n // 2 and ac[i] > 0:
        i += 1
    if i >= n // 2:
        return None
    j = i + np.argmax(ac[i:n // 2])
    if ac[j] < 0.5:
        return None
    # parabolická interpolace
    if 0 < j < n - 1:
        a, b, c = ac[j - 1], ac[j], ac[j + 1]
        d = 0.5 * (a - c) / (a - 2 * b + c + 1e-12)
        return j + d
    return float(j)


def main():
    e = Ecw(sys.argv[1])
    limit = int(sys.argv[2]) if len(sys.argv) > 2 else e.n_smp
    ks = []
    for i in range(min(limit, e.n_smp)):
        s = e.smp(i)
        if s['flag'] < 2:
            continue
        st = s['start'] // 16
        ls = s['loop'] // 16
        le = s['end'] // 16
        a = e.o_wave + 2 * st
        n = le - st
        if n < 512:
            continue
        x = np.frombuffer(e.b, dtype='<i2', count=n, offset=a).astype(float)
        # analyzovat úsek před koncem smyčky (ustálený tón)
        seg = x[max(0, ls - st - 4096):] if (le - ls) < 2048 else x[ls - st:]
        seg = seg[-8192:]
        p = period(seg)
        if p is None:
            continue
        f = R / p
        note = 69 + 12 * math.log2(f / 440.0)
        k = note + (s['coarse'] - 128) + s['fine'] / 256.0
        ks.append(k)
        print('%3d nmax=%3d coarse=%3d fine=%4d period=%8.2f note@44k=%6.2f K=%6.2f looplen=%.3f'
              % (i, s['nmax'], s['coarse'], s['fine'], p, note, k, (s['end'] - s['loop']) / 16.0))
    ks = np.array(ks)
    if len(ks):
        r = np.round(ks)
        print('K median %.3f, |K-round|<0.3: %d/%d' % (np.median(ks), np.sum(np.abs(ks - np.median(ks)) < 0.3), len(ks)))
        for m in (np.median(ks) - 12, np.median(ks), np.median(ks) + 12):
            print('  within 0.3 of %.2f: %d' % (m, np.sum(np.abs(ks - m) < 0.3)))


if __name__ == "__main__":
    main()
