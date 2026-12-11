# gen_tables.py – vypíše tabulky převodů CZ (hodnota panelu 0–99 -> hodnota čipu /
# firmwaru) z Edisyn CasioCZ.java jako pole C++ pro src/synth/cz101/cz101voice.cpp.
#
#   C:\ProgramData\anaconda3\python.exe -I tests\cz101\gen_tables.py archive\src\edisyn\CasioCZ.java
#
# Tabulky rychlostí a úrovní obálek (DCA/DCW/DCO_RATE/LEVEL_ENCODING) jsou v Edisyn
# v komentáři, čtou se i tak. Vibrato: 16bitová hodnota = (2. prvek << 8) | 3. prvek
# (1. prvek = hodnota panelu, v SysEx se posílá jako první bajt).
import re
import sys

src = open(sys.argv[1], encoding='utf-8').read()


def table(name):
    m = re.search(r'int\[\]\s+' + name + r'\s*=\s*new int\[\]\s*\{([^}]*)\}', src)
    return [int(x, 16) for x in re.findall(r'0x[0-9A-Fa-f]+', m.group(1))]


def table3(name):
    m = re.search(r'int\[\]\[\]\s+' + name + r'\s*=\s*new int\[\]\[\]\s*\{(.*?)\};', src, re.S)
    rows = re.findall(r'\{\s*(0x[0-9A-Fa-f]+)\s*,\s*(0x[0-9A-Fa-f]+)\s*,\s*(0x[0-9A-Fa-f]+)\s*\}', m.group(1))
    return [(int(b, 16) << 8) | int(c, 16) for a, b, c in rows]


def emit(ctype, name, values):
    print('\tconst %s %s[100] = {' % (ctype, name))
    for i in range(0, len(values), 16):
        fmt = '0x%02X' if ctype == 'uint8_t' else '0x%04X'
        print('\t\t' + ', '.join(fmt % v for v in values[i:i + 16]) + ',')
    print('\t};')


for name, cname in (('DCA_RATE_ENCODING', 'DCARates'), ('DCA_LEVEL_ENCODING', 'DCALevels'),
                    ('DCW_RATE_ENCODING', 'DCWRates'), ('DCW_LEVEL_ENCODING', 'DCWLevels'),
                    ('DCO_RATE_ENCODING', 'DCORates'), ('DCO_LEVEL_ENCODING', 'DCOLevels')):
    v = table(name)
    assert len(v) == 100, name
    emit('uint8_t', cname, v)

for name, cname in (('VIBRATO_DELAY_TIME_ENCODING', 'VibDelays'), ('VIBRATO_RATE_ENCODING', 'VibRates'),
                    ('VIBRATO_DEPTH_ENCODING', 'VibDepths')):
    v = table3(name)
    assert len(v) == 100, name
    emit('uint16_t', cname, v)
