# Dekóduje ROM kláves Casio GT913 do pořadí bajtů CPU (stejně jako
# src/synth/homekeys/homekeyscore.cpp DecodeRom) a vypíše ASCII řetězce –
# hledání názvů hlasů pro homekeysnames.cpp.
#   python -I rom_strings.py <model> <rom> [min_len] [> out.txt]
#   model: ctk551, ctk601, ctk630, ctk530, ap10
import sys

AP10 = [15, 14, 13, 10, 11, 12, 9, 8, 7, 6, 2, 3, 4, 5, 1, 0]
A530 = [8, 9, 0, 2, 4, 6, 17, 16, 14, 12, 10, 11, 13, 15, 18, 7, 5, 3, 1]
D530 = [0, 2, 15, 13, 4, 6, 11, 9, 1, 3, 14, 12, 5, 7, 10, 8]

def bitswap(v, bits):
    r = 0
    n = len(bits)
    for k, b in enumerate(bits):
        r |= ((v >> b) & 1) << (n - 1 - k)
    return r

def decode(model, f):
    out = bytearray(len(f))
    for i in range(len(f) // 2):
        w = f[2 * i] | (f[2 * i + 1] << 8)
        a = i
        if model in ('ap10', 'ctk630'):
            w = bitswap(w, AP10)
        elif model == 'ctk530':
            a = bitswap(i, A530)
            w = bitswap(w, D530)
        out[2 * a] = w >> 8
        out[2 * a + 1] = w & 0xFF
    return out

def main():
    model, path = sys.argv[1], sys.argv[2]
    minlen = int(sys.argv[3]) if len(sys.argv) > 3 else 6
    rom = decode(model, open(path, 'rb').read())
    if len(sys.argv) > 4:
        open(sys.argv[4], 'wb').write(rom)
    start = None
    for i, c in enumerate(rom + b'\0'):
        if 0x20 <= c < 0x7F:
            if start is None:
                start = i
        else:
            if start is not None and i - start >= minlen:
                print('%06x %s' % (start, rom[start:i].decode('ascii')))
            start = None

if __name__ == "__main__":
    main()
