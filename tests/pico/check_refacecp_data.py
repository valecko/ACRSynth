"""Kontroly dat nástroje reface CP (PicoFaceCP) – podklad pro rozhodnutí v kódu a v TODO.

  C:\\ProgramData\\anaconda3\\python.exe -I tests\\pico\\check_refacecp_data.py <mda-lv2 src> <PicoFaceCP include> [<složka sad>]

<mda-lv2 src>        = archive\\src\\mdaepiano\\mda-lv2\\src (mdaEPianoData.h, commit fb85abe)
<PicoFaceCP include> = rozbalený snapshot PicoVintageSynthCollection, instruments\\PicoFaceCP\\include
<složka sad>         = výstup tests\\pico\\make_refacecp_sets.py (Rd_II.bin … CP.bin), nepovinné

1) Rd I: předpečená data PicoFaceCP (mdaEPianoData.h s „pre-baked“ crossfade smyček) = originál
   mda-lv2 + crossfade z konstruktoru mda (28 keygroup, krok 0,02; tabulka z epianocore.cpp).
   Výsledek 2026-12-23: liší se 2 vzorky o 1 LSB (zaokrouhlení) a PicoFaceCP má o vzorek delší
   pole – proto engine bere data z mda-lv2 a crossfade dělá v konstruktoru (patch mdaEPiano.cpp).
2) Sady z karty: kořeny keygroup a kmitočet surových vzorků u vybraných not (FFT, nejsilnější
   složka a špička u f0). Výsledek 2026-12-23: clavinet má u A3, A4, D5 aj. silnou složku na
   1,5 × f0 (tj. základ o oktávu níž, data PicoFaceCP), ladění ostatních do ±10 centů.
"""
import os
import re
import struct
import sys

import numpy as np

# Keygroupy Rd I (pos, end, loop) jako v mdaEPiano.cpp / src/synth/epiano/epianocore.cpp
RDI_LAYOUT = [
    (0, 8476, 4400), (8477, 16248, 4903), (16249, 34565, 6398), (34566, 41384, 3938), (41385, 45760, 1633),
    (45761, 65211, 5245), (65212, 72897, 2937), (72898, 78626, 2203), (78627, 100387, 6368),
    (100388, 116297, 10452), (116298, 127661, 5217), (127662, 144113, 3099), (144114, 152863, 4284),
    (152864, 173107, 3916), (173108, 192734, 2937), (192735, 204598, 4732), (204599, 218995, 4733),
    (218996, 233801, 2285), (233802, 248011, 4098), (248012, 265287, 4099), (265288, 282255, 3609),
    (282256, 293776, 2446), (293777, 312566, 6278), (312567, 330200, 2283), (330201, 348889, 2689),
    (348890, 365675, 4370), (365676, 383661, 5225), (383662, 393372, 2811),
]


def load_array(path, name):
    text = open(path, encoding='latin-1').read()
    i = text.index('{', text.index(name + '[]'))
    j = text.index('}', i)
    body = re.sub(r'/\*.*?\*/', '', text[i + 1:j], flags=re.S)
    return np.array([int(x) for x in re.findall(r'-?\d+', body)], dtype=np.int32)


def check_rdi(mda_src, cp_include):
    a = load_array(os.path.join(mda_src, 'mdaEPianoData.h'), 'epianoData')
    b = load_array(os.path.join(cp_include, 'mdaEPianoData.h'), 'epianoData')
    n = min(len(a), len(b))
    print('Rd I: mda-lv2 %d samples, PicoFaceCP %d samples, raw differences %d' % (len(a), len(b), (a[:n] != b[:n]).sum()))
    d = a.astype(np.float32)
    for pos, end, loop in RDI_LAYOUT[:28]:
        p0, p1, xf = end, end - loop, np.float32(1.0)
        while xf > 0:
            d[p0] = np.float32(np.int16(np.trunc((np.float32(1) - xf) * d[p0] + xf * d[p1])))
            p0 -= 1
            p1 -= 1
            xf = np.float32(xf - np.float32(0.02))
    e = d.astype(np.int32)[:n]
    print('Rd I: after the mda xfade %d differences, max %d LSB' % ((e != b[:n]).sum(), np.abs(e - b[:n]).max()))


def check_sets(folder):
    for name, notes in (('Rd_II', [69]), ('Wr', [69]), ('Clv', [57, 62, 69, 74, 79]), ('Pno', [69]), ('CP', [69])):
        blob = open(os.path.join(folder, name + '.bin'), 'rb').read()
        _, _, nk, ns, rate = struct.unpack('<4s4I', blob[:20])
        kg = [struct.unpack('<5i', blob[20 + i * 20:40 + i * 20]) for i in range(nk)]
        x = np.frombuffer(blob[20 + nk * 20:], dtype=np.int16).astype(float)
        print('%s: %d keygroups, %d samples, roots %s' % (name, nk, ns, [k[0] for k in kg[::3]]))
        for note in notes:
            k = 0
            while k + 3 < nk and note > kg[k][1]:
                k += 3
            root = kg[k][0]
            f0 = 440 * 2 ** ((root - 69) / 12)
            for layer in range(3):
                pos, end, _ = kg[k + layer][2:]
                seg = x[pos + 800:pos + 800 + 8192] if end - pos > 9000 else x[pos:end]
                seg = seg * np.hanning(len(seg))
                spec = np.abs(np.fft.rfft(seg, 1 << 17))
                fr = np.fft.rfftfreq(1 << 17, 1 / rate)
                i = np.argmax(spec * ((fr > f0 * 0.4) & (fr < f0 * 4.5)))
                j = np.argmin(abs(fr - f0))
                jj = j - 200 + np.argmax(spec[j - 200:j + 200])
                print('  note %d layer %d root %d: strongest %.1f Hz (x%.3f f0), near f0 %.1f Hz (%+.0f cents)'
                      % (note, layer, root, fr[i], fr[i] / f0, fr[jj], 1200 * np.log2(fr[jj] / f0)))


def main():
    if len(sys.argv) < 3:
        print(__doc__)
        return 1
    check_rdi(sys.argv[1], sys.argv[2])
    if len(sys.argv) > 3:
        check_sets(sys.argv[3])
    return 0


if __name__ == '__main__':
    sys.exit(main())
