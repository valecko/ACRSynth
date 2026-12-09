# Výpis obálek (amplituda, výška, wavetable) a LFO pro programy GM banky ECW.
# Slouží k odvození jednotek časů a úrovní obálek (porovnání se známými
# charaktery nástrojů GM).
# Použití: python ecw_env.py <bank.ecw> [prog...]
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ecw_dump import Ecw  # noqa: E402
from ecw_tune import resolve_inst  # noqa: E402

NAMES = ['rdst', 'dly', 'init', 'tA', 'lA', 'tD', 'lD', 'tS', 'lS', 'tR', 'vel', 'x', 'key', 'hold']


def env(p, o):
    return ' '.join('%s=%d' % (n, p[o + i]) for i, n in enumerate(NAMES))


def main():
    e = Ecw(sys.argv[1])
    progs = [int(a) for a in sys.argv[2:]] or range(128)
    for prog in progs:
        ii, h = resolve_inst(e, e.pmap[0][prog], 60)
        sub = h[3:13] if h[1] != 3 else h[13:23]
        pidx, amp = struct.unpack_from('<Hb', sub, 0)
        p = e.patch(pidx)
        print('prog %3d inst %3d mode %d patch %3d amp %d pitchdepth %d mod %d' % (prog, ii, h[1], pidx, amp, struct.unpack_from('b', p, 0)[0], p[1]))
        print('   AMP ', env(p, 0x39), 'vib', p[0x48], p[0x49], p[0x4a])
        if p[0] or p[0x1d]:
            print('   PIT ', env(p, 0x1b))
        if any(p[0x2a:0x38]):
            print('   WAV ', env(p, 0x2a))


if __name__ == "__main__":
    main()
