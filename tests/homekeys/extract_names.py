# Vytáhne názvy hlasů (8 znaků, tabulka pro LCD) z ROM kláves Casio a vypíše
# pole C++ pro src/synth/homekeys/homekeysnames.cpp.
#   python -I extract_names.py <ROM dir>
# CTK-551: tabulka za znakem '#' začíná "Piano 1 ", 100 hlasů (PC 0–99).
# CTK-601: tabulka začíná "GrandPno", prvních 128 = GM (PC 0–127).
# CTK-530 a AP-10 názvy v ROM nemají (LED displej / bez displeje).
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from rom_strings import decode  # noqa: E402

def table(rom, start, count, skip=0):
    i = rom.index(start) + skip
    names = []
    for k in range(count):
        names.append(rom[i + 8 * k:i + 8 * k + 8].decode('ascii').rstrip())
    return names

def emit(var, names):
    print('\tconst char* const %s[] = {' % var)
    for k in range(0, len(names), 8):
        print('\t\t' + ' '.join('"%s",' % n.replace('\\', '\\\\').replace('"', '\\"') for n in names[k:k + 8]))
    print('\t};')

def main():
    d = sys.argv[1]
    emit('CTK551Names', table(decode('ctk551', open(os.path.join(d, 'ctk551.lsi2'), 'rb').read()), b'#Piano 1 ', 100, 1))
    emit('CTK601Names', table(decode('ctk601', open(os.path.join(d, 'ctk601.lsi3'), 'rb').read()), b'GrandPno', 128))

main()
