# Výpis struktur banky ECW (Ensoniq Concert Wavetable) podle specifikace
# J. N. Engelmanna (archive/src/ecw2sfz/trunk/ecw.txt, public domain).
# Použití: python ecw_dump.py <bank.ecw> [header|banks|inst N|patch N|samples|stats]
import struct
import sys


def u16(b, o):
    return struct.unpack_from('<H', b, o)[0]


def u32(b, o):
    return struct.unpack_from('<I', b, o)[0]


class Ecw:
    def __init__(self, path):
        self.b = open(path, 'rb').read()
        b = self.b
        assert b[0:4] == b'ECLW'
        self.copyright = b[0x10:0x60].split(b'\0')[0].decode('latin1')
        self.name = b[0x60:0xb0].split(b'\0')[0].decode('latin1')
        self.desc = b[0x1b0:0x200].split(b'\0')[0].decode('latin1')
        t = struct.unpack_from('<18I', b, 0x704)
        (self.o_bank, _, _, self.o_kit, _, _, self.o_pmap, _, self.n_pmap,
         self.o_dmap, _, self.n_dmap, self.o_inst, _, self.n_inst,
         self.o_patch, _, self.n_patch) = t
        t = struct.unpack_from('<12I', b, 0x750)
        (self.o_a1, _, self.n_a1, self.o_a2, _, self.n_a2, self.o_a3, _, self.n_a3,
         self.o_smp, _, self.n_smp) = t
        self.o_wave, self.n_wave = struct.unpack_from('<2I', b, 0x784)
        self.bank = [u16(b, self.o_bank + 2 * i) for i in range(128)]
        self.kit = [u16(b, self.o_kit + 2 * i) for i in range(128)]
        self.pmap = [[u16(b, self.o_pmap + 256 * m + 2 * i) for i in range(128)] for m in range(self.n_pmap)]
        self.dmap = [[u16(b, self.o_dmap + 256 * m + 2 * i) for i in range(128)] for m in range(self.n_dmap)]
        self.a1 = [u16(b, self.o_a1 + 2 * i) for i in range(self.n_a1)]
        self.a2 = [u16(b, self.o_a2 + 2 * i) for i in range(self.n_a2)]
        self.a3 = [u16(b, self.o_a3 + 2 * i) for i in range(self.n_a3)]

    def inst(self, i):
        return self.b[self.o_inst + 23 * i:self.o_inst + 23 * i + 23]

    def patch(self, i):
        return self.b[self.o_patch + 76 * i:self.o_patch + 76 * i + 76]

    def smp(self, i):
        o = self.o_smp + 16 * i
        nmax, flag, fine, coarse, s, ls, le = struct.unpack_from('<BBBB3I', self.b, o)
        return dict(nmax=nmax, flag=flag, fine=fine, coarse=coarse, start=s, loop=ls, end=le)

    def zone_first_sample(self, patch):
        cub = u16(self.patch(patch), 0x0b)
        return self.a3[self.a1[cub]]

    def sample_set_names(self):
        # Sample Set Info Area na začátku waveform oblasti (jen pro informaci)
        w = self.o_wave
        b = self.b
        if b[w + 8:w + 12] != b'RDNS':
            return []
        first = u16(b, w + 0x10)
        n = u16(b, w + 0x16)
        res = []
        for k in range(n):
            o = w + first + 22 * k
            off, c1, c2 = struct.unpack_from('<IHH', b, o)
            nm = b[o + 8:o + 22].split(b'\0')[0].decode('latin1')
            res.append((off, c1, c2, nm))
        return res


def main():
    e = Ecw(sys.argv[1])
    cmd = sys.argv[2] if len(sys.argv) > 2 else 'header'
    if cmd == 'header':
        print(e.name, '|', e.copyright, '|', e.desc)
        for k in ('o_bank', 'o_kit', 'o_pmap', 'n_pmap', 'o_dmap', 'n_dmap', 'o_inst', 'n_inst', 'o_patch', 'n_patch',
                  'o_a1', 'n_a1', 'o_a2', 'n_a2', 'o_a3', 'n_a3', 'o_smp', 'n_smp', 'o_wave', 'n_wave'):
            print(k, getattr(e, k))
        print('file size', len(e.b))
    elif cmd == 'banks':
        print('bank map', e.bank)
        print('kit map', e.kit)
        for m, pm in enumerate(e.pmap):
            print('pmap', m, pm)
        for m, dm in enumerate(e.dmap):
            print('dmap', m, dm)
    elif cmd == 'inst':
        lo, hi = int(sys.argv[3]), int(sys.argv[4]) if len(sys.argv) > 4 else int(sys.argv[3]) + 1
        for i in range(lo, hi):
            print(i, e.inst(i).hex(' '))
    elif cmd == 'patch':
        lo, hi = int(sys.argv[3]), int(sys.argv[4]) if len(sys.argv) > 4 else int(sys.argv[3]) + 1
        for i in range(lo, hi):
            p = e.patch(i)
            print(i, 'smp0', e.zone_first_sample(i), p.hex(' '))
    elif cmd == 'samples':
        for i in range(e.n_smp):
            print(i, e.smp(i))
    elif cmd == 'sets':
        for s in e.sample_set_names():
            print(s)
    elif cmd == 'stats':
        import collections
        c = collections.Counter(e.inst(i)[0] for i in range(e.n_inst))
        print('inst types', c)
        c = collections.Counter(e.inst(i)[1] for i in range(e.n_inst) if e.inst(i)[0] == 2)
        print('inst subtypes', c)
        c = collections.Counter(e.smp(i)['flag'] for i in range(e.n_smp))
        print('sample flags', sorted(c.items()))
        st = [e.smp(i)['start'] for i in range(e.n_smp)]
        print('start%16', collections.Counter(s % 16 for s in st))
        print('min start/8', min(st) / 8, 'max end/8', max(e.smp(i)['end'] for i in range(e.n_smp)) / 8, 'wave', e.n_wave)
        for off in range(76):
            vals = collections.Counter(e.patch(i)[off] for i in range(e.n_patch))
            print('patch byte %02x' % off, sorted(vals.items())[:24], '...' if len(vals) > 24 else '')


if __name__ == "__main__":
    main()
