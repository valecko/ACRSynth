# Ladění programů GM banky ECW: pro každý melodický program (patch map 0)
# vyhodnotí řetězec nástroj -> patch -> vzorek pro notu 69 (A4), změří
# periodu vzorku a vypíše zbytek K = nota@44k + (coarse-128) + fine/256
# spolu s ladicími poli nástroje (coarse/fine) a patche (bajt 0x0d, 0x0e).
# Slouží k určení vzorce pro výšku tónu v enginu AudioPCI.
# Použití: python ecw_tune.py <bank.ecw> [nota]
import math
import os
import struct
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ecw_dump import Ecw, u16  # noqa: E402
from ecw_pitch import period  # noqa: E402


def resolve_inst(e, idx, note):
    for _ in range(8):
        h = e.inst(idx)
        if h[0] != 255:
            return idx, h
        nxt = None
        for k in range(7):
            i2, sp = struct.unpack_from('<HB', h, 2 + 3 * k)
            if note <= sp:
                nxt = i2
                break
        idx = nxt
    return None, None


def sample_for(e, first, note):
    i = first
    while e.smp(i)['nmax'] < note and i + 1 < e.n_smp:
        i += 1
    return i


def main():
    e = Ecw(sys.argv[1])
    note = int(sys.argv[2]) if len(sys.argv) > 2 else 69
    for prog in range(128):
        ii, h = resolve_inst(e, e.pmap[0][prog], note)
        if h is None:
            continue
        mode = h[1]
        sub = h[3:13] if mode != 3 else h[13:23]
        pidx, amp, pan, ic, ifn = struct.unpack_from('<Hbbbb', sub, 0)
        p = e.patch(pidx)
        cub = u16(p, 0x0b)
        first = e.a3[e.a1[cub]]
        si = sample_for(e, first, note + struct.unpack_from('b', p, 0x10)[0])
        s = e.smp(si)
        st, ls, le = s['start'] // 16, s['loop'] // 16, s['end'] // 16
        if s['flag'] < 2 or le - st < 512:
            continue
        x = np.frombuffer(e.b, dtype='<i2', count=le - st, offset=e.o_wave + 2 * st).astype(float)
        seg = x[max(0, ls - st - 4096):] if (le - ls) < 2048 else x[ls - st:]
        per = period(seg[-8192:])
        if per is None:
            continue
        n44 = 69 + 12 * math.log2(44100.0 / per / 440.0)
        k = n44 + (s['coarse'] - 128) + s['fine'] / 256.0
        # výsledná nota, pokud K = 134 a připočte se ladění nástroje
        print('prog %3d inst %3d mode %d patch %3d smp %3d K=%7.2f icoarse=%3d ifine=%4d p0d=%4d p0e=%4d p02=%d'
              % (prog, ii, mode, pidx, si, k, ic, ifn, struct.unpack_from('b', p, 0x0d)[0],
                 struct.unpack_from('b', p, 0x0e)[0], p[2]))


if __name__ == "__main__":
    main()
