"""Převodník sad vzorků PicoFaceCP (Rd II, Wr, Clv, Pno, CP) na soubory nástroje reface CP enginu Pico.

  C:\\ProgramData\\anaconda3\\python.exe -I tests\\pico\\make_refacecp_sets.py <ZIP snapshotu> <výstup> [<výstup> ...]

<ZIP snapshotu> = archive\\src\\picovintage\\PicoVintageSynthCollection-523cf0d3807b00a039381f55cfd3e8a229b8ca28.zip
(čte se přímo ze ZIPu, nic se nerozbaluje). <výstup> = složka refacecp (např. out\\sdcard\\refacecp,
out\\win\\refacecp); zapíše do ní Rd_II.bin, Wr.bin, Clv.bin, Pno.bin a CP.bin (popis a původ
je v sdcard\\refacecp\\README.txt, ten kopíruje build).

Zdroj: instruments/PicoFaceCP/include/<sada>Data.h (pole int16, mono, 32 000 Hz) a <sada>Keygroups.h
(tabulka KGRP {root, high, pos, end, loop}, 3 vrstvy velocity na oblast). Rd I (vzorky mda-EPiano)
se nepřevádí, engine ho má z mda-lv2.

Formát souboru (little endian, čte CRefaceCPSynth):
  "RCPS", u32 verze 1, u32 počet keygroup, u32 počet vzorků, u32 vzorkovací kmitočet,
  keygroupy (5 × i32: root, high, pos, end, loop), vzorky (i16).
Data jsou beze změny (vzorek po vzorku jako v hlavičkách).

Licence: hlavičky nesou SPDX GPL-3.0-or-later (Michi71), ale nahrávky, z nichž vznikly, jsou podle
tools/cp_sampleprep/README.md neznámého původu (volně dostupné zdroje z internetu, část nahraná z
emulátoru) a autor je nešíří. Proto se sady nedávají do gitu ani do releasu, jen na vlastní SD kartu.
"""
import os
import re
import struct
import sys
import zipfile

INCLUDE = 'instruments/PicoFaceCP/include/'
# (soubor na kartě, hlavička dat, pole dat, hlavička keygroup, pole keygroup)
SETS = [
    ('Rd_II', 'Rd_IIData.h', 'Rd_IIData', 'Rd_IIKeygroups.h', 'Rd_IIKgrp'),
    ('Wr', 'WrData.h', 'WrData', 'WrKeygroups.h', 'WrKgrp'),
    ('Clv', 'ClvData.h', 'ClvData', 'ClvKeygroups.h', 'ClvKgrp'),
    ('Pno', 'PnoData.h', 'PnoData', 'PnoKeygroups.h', 'PnoKgrp'),
    ('CP', 'CPData.h', 'CPData', 'CPKeygroups.h', 'CPKgrp'),
]
RATE = 32000
MAX_KEYGROUPS = 64  # mdaEPiano::kgrp[64]


def parse_array(text, name):
    m = re.search(r'\b' + re.escape(name) + r'\s*\[[^\]]*\]\s*=\s*\{(.*?)\};', text, re.S)
    if not m:
        raise ValueError('array %s not found' % name)
    body = re.sub(r'/\*.*?\*/', '', m.group(1), flags=re.S)
    return [int(x) for x in re.findall(r'-?\d+', body)]


def convert(zf, prefix, entry):
    out_name, data_h, data_name, kg_h, kg_name = entry
    samples = parse_array(zf.read(prefix + INCLUDE + data_h).decode('latin-1'), data_name)
    flat = parse_array(zf.read(prefix + INCLUDE + kg_h).decode('latin-1'), kg_name)
    if len(flat) % 5:
        raise ValueError('%s: keygroup table is not 5 x n' % kg_name)
    kgrp = [flat[i:i + 5] for i in range(0, len(flat), 5)]
    if not 0 < len(kgrp) <= MAX_KEYGROUPS or len(kgrp) % 3:
        raise ValueError('%s: %d keygroups' % (kg_name, len(kgrp)))
    for root, high, pos, end, loop in kgrp:
        if not (0 <= pos <= end < len(samples) - 1 and 0 < loop <= end - pos + 1):
            raise ValueError('%s: keygroup out of range' % kg_name)
    blob = b'RCPS' + struct.pack('<4I', 1, len(kgrp), len(samples), RATE)
    blob += b''.join(struct.pack('<5i', *k) for k in kgrp)
    blob += struct.pack('<%dh' % len(samples), *samples)
    return out_name + '.bin', blob, len(kgrp), len(samples)


def main():
    if len(sys.argv) < 3:
        print(__doc__)
        return 1
    zpath, targets = sys.argv[1], sys.argv[2:]
    with zipfile.ZipFile(zpath) as zf:
        prefix = zf.namelist()[0].split('/')[0] + '/'
        files = [convert(zf, prefix, e) for e in SETS]

    for t in targets:
        os.makedirs(t, exist_ok=True)
        for name, blob, nk, ns in files:
            with open(os.path.join(t, name), 'wb') as f:
                f.write(blob)
        total = sum(len(b) for _, b, _, _ in files)
        print('%s: %s (%d bytes)' % (t, ', '.join('%s %d kg %d samples' % (n, nk, ns) for n, _, nk, ns in files), total))
    return 0


if __name__ == '__main__':
    sys.exit(main())
