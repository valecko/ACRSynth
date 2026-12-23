"""Kontrola sad pásků z make_ccby_sets.py: švy rozvinutých smyček a spektrum (oktáva nahrávek).

  C:\\ProgramData\\anaconda3\\python.exe -I tests\\tape\\check_ccby_sets.py <složka tape> [<sada> ...]

Šev: ze smpl bloku vezme smyčku a na prvních třech opakováních porovná skok |x[n] - x[n-1]| s 99,9%
percentilem rozdílů uvnitř smyčky (poměr > 1 = možné cvaknutí). Vypíše 5 nejhorších a návratový kód 1,
když některý poměr přesáhne 1.
Spektrum: pro zadané sady vypíše u každého souboru vrcholy spektra (0,3 s od začátku, 16 384 vzorků,
do 2,5 kHz, ≥ 8 % maxima) – nejsilnější nízký vrchol vůči notě v názvu odhalí nahrávky o oktávu jinde.
"""
import os
import struct
import sys

import numpy as np


def read(path):
    b = open(path, 'rb').read()
    i = b.index(b'smpl')
    loop_start, loop_end = struct.unpack('<II', b[i + 8 + 36 + 8:i + 8 + 36 + 16])
    rate = struct.unpack('<I', b[b.index(b'fmt ') + 12:b.index(b'fmt ') + 16])[0]
    j = b.index(b'data')
    return np.frombuffer(b[j + 8:], '<i2').astype(float), rate, loop_start, loop_end + 1


def main():
    if len(sys.argv) < 2:
        print(__doc__)
        return 2
    root = sys.argv[1]
    results = []
    for tape in sorted(os.listdir(root)):
        folder = os.path.join(root, tape)
        if not os.path.isdir(folder):
            continue
        for f in sorted(os.listdir(folder)):
            if not f.endswith('.wav'):
                continue
            x, rate, ls, le = read(os.path.join(folder, f))
            d = np.abs(np.diff(x))
            n = le - ls
            seams = [le + k * n for k in range(3) if le + k * n < len(x)]
            ratio = max(d[s - 1] for s in seams) / np.percentile(d[ls:le], 99.9)
            results.append((ratio, tape, f, len(x) / rate, le / rate, n / rate))
            if tape in sys.argv[2:]:
                s = x[int(0.3 * rate):int(0.3 * rate) + 16384] * np.hanning(16384)
                spectrum = np.abs(np.fft.rfft(s))
                freq = np.fft.rfftfreq(16384, 1.0 / rate)
                spectrum /= spectrum.max()
                peaks = [k for k in range(2, len(spectrum) - 1) if spectrum[k] > spectrum[k - 1] and
                         spectrum[k] > spectrum[k + 1] and spectrum[k] > 0.08 and freq[k] < 2500]
                print('%-20s %-8s %s' % (tape, f, ' '.join('%.0f(%.2f)' % (freq[k], spectrum[k]) for k in peaks[:10])))
    results.sort(reverse=True)
    print('%d files, worst seams (jump / 99.9 %% of loop):' % len(results))
    for r in results[:5]:
        print('  %.2f %s %s, %.1f s, loop end %.2f s, loop %.2f s' % r)
    return 1 if results and results[0][0] > 1.0 else 0


if __name__ == '__main__':
    sys.exit(main())
