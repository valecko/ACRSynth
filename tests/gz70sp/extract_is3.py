# Rozbalení archivu InstallShield 3 (.Z, signatura 13 5D 65 8C) – ROM GZ-70SP
# ze softsyntu Casio SW-10 (LanaSw10.exe -> LANAINST\LANA*.Z).
#
# Použití:
#   python -I extract_is3.py <archiv.Z> [cílová složka]   (bez složky jen výpis)
#
# Komprese souborů je PKWARE DCL "implode" – dekompresor je přepis
# zlib contrib/blast.c (Mark Adler) do Pythonu.
import os
import struct
import sys
import zlib
import hashlib

# --- blast (PKWARE DCL) ---------------------------------------------------
LITLEN = bytes([
    11, 124, 8, 7, 28, 7, 188, 13, 76, 4, 10, 8, 12, 10, 12, 10, 8, 23, 8,
    9, 7, 6, 7, 8, 7, 6, 55, 8, 23, 24, 12, 11, 7, 9, 11, 12, 6, 7, 22, 5,
    7, 24, 6, 11, 9, 6, 7, 22, 7, 11, 38, 7, 9, 8, 25, 11, 8, 11, 9, 12,
    8, 12, 5, 38, 5, 38, 5, 11, 7, 5, 6, 21, 6, 10, 53, 8, 7, 24, 10, 27,
    44, 253, 253, 253, 252, 252, 252, 13, 12, 45, 12, 45, 12, 61, 12, 45,
    44, 173])
LENLEN = bytes([2, 35, 36, 53, 38, 23])
DISTLEN = bytes([2, 20, 53, 230, 247, 151, 248])
BASE = [3, 2, 4, 5, 6, 7, 8, 9, 10, 12, 16, 24, 40, 72, 136, 264]
EXTRA = [0, 0, 0, 0, 0, 0, 0, 0, 1, 2, 3, 4, 5, 6, 7, 8]
MAXBITS = 13


def construct(rep):
    length = []
    for b in rep:
        length += [b & 15] * ((b >> 4) + 1)
    count = [0] * (MAXBITS + 1)
    for l in length:
        count[l] += 1
    offs = [0] * (MAXBITS + 1)
    for l in range(1, MAXBITS):
        offs[l + 1] = offs[l] + count[l]
    symbol = [0] * len(length)
    for s, l in enumerate(length):
        if l:
            symbol[offs[l]] = s
            offs[l] += 1
    # tabulka (délka, kód) -> symbol pro rychlé dekódování
    table = {}
    code = first = index = 0
    for l in range(1, MAXBITS + 1):
        for i in range(count[l]):
            table[(l, first + i)] = symbol[index + i]
        index += count[l]
        first = (first + count[l]) << 1
    return table


LITCODE = construct(LITLEN)
LENCODE = construct(LENLEN)
DISTCODE = construct(DISTLEN)


class BitReader:
    def __init__(self, data):
        self.data = data
        self.pos = 0
        self.buf = 0
        self.cnt = 0

    def bits(self, n):
        while self.cnt < n:
            self.buf |= self.data[self.pos] << self.cnt
            self.pos += 1
            self.cnt += 8
        v = self.buf & ((1 << n) - 1)
        self.buf >>= n
        self.cnt -= n
        return v

    def decode(self, table):
        code = 0
        for l in range(1, MAXBITS + 1):
            code |= self.bits(1) ^ 1
            s = table.get((l, code))
            if s is not None:
                return s
            code <<= 1
        raise ValueError('bad code')


def blast(data):
    r = BitReader(data)
    lit = r.bits(8)
    dictbits = r.bits(8)
    if lit > 1 or not 4 <= dictbits <= 6:
        raise ValueError('bad DCL header')
    out = bytearray()
    while True:
        if r.bits(1):
            sym = r.decode(LENCODE)
            ln = BASE[sym] + r.bits(EXTRA[sym])
            if ln == 519:
                break
            sb = 2 if ln == 2 else dictbits
            dist = (r.decode(DISTCODE) << sb) + r.bits(sb) + 1
            start = len(out) - dist
            for i in range(ln):
                out.append(out[start + i])
        else:
            out.append(r.decode(LITCODE) if lit else r.bits(8))
    return bytes(out)


# --- InstallShield 3 ------------------------------------------------------
def parse(path):
    data = open(path, 'rb').read()
    if data[:4] != b'\x13\x5d\x65\x8c':
        raise ValueError('not an InstallShield 3 archive')
    nfiles = struct.unpack_from('<H', data, 0x0C)[0]
    diroff = struct.unpack_from('<I', data, 0x29)[0]
    # adresáře: u16 počet souborů, u16 délka záznamu, u16 délka názvu, název
    dirs = []
    p = diroff
    total = 0
    while total < nfiles:
        cnt, size, nlen = struct.unpack_from('<HHH', data, p)
        dirs.append((cnt, data[p + 6:p + 6 + nlen].decode('cp932')))
        total += cnt
        p += size
    # soubory: 0x03 velikost, 0x07 komprimovaná velikost, 0x0B offset,
    # 0x17 délka záznamu, 0x1D délka názvu, 0x1E název
    files = []
    for cnt, dname in dirs:
        for _ in range(cnt):
            usize, csize, off = struct.unpack_from('<III', data, p + 3)
            esize = struct.unpack_from('<H', data, p + 0x17)[0]
            nlen = data[p + 0x1D]
            name = data[p + 0x1E:p + 0x1E + nlen].decode('cp932')
            files.append((os.path.join(dname, name) if dname else name,
                          usize, csize, off))
            p += esize
    return data, files


def main():
    data, files = parse(sys.argv[1])
    dest = sys.argv[2] if len(sys.argv) > 2 else None
    for name, usize, csize, off in files:
        print('%-40s %9d %9d @%08x' % (name, usize, csize, off))
        if dest is None:
            continue
        raw = blast(data[off:off + csize])
        if len(raw) != usize:
            print('  WARNING: size %d != %d' % (len(raw), usize))
        target = os.path.join(dest, name.replace('\\', os.sep))
        os.makedirs(os.path.dirname(target) or '.', exist_ok=True)
        open(target, 'wb').write(raw)
        print('  CRC32 %08x SHA1 %s' % (zlib.crc32(raw) & 0xffffffff,
                                        hashlib.sha1(raw).hexdigest()))


if __name__ == '__main__':
    main()
