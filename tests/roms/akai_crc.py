import sys, zipfile, os, zlib

# CRC32 z MAME akai/s3000.cpp a akai/s1000.cpp (master 2026-12-09)
MAME = {
    0xc65de1f8: 's2000 v1.5', 0x316bba63: 's2000 v1.0',
    0x12a657c9: 's3000 v2.0 low', 0x1763a18d: 's3000 v2.0 high',
    0x071b614c: 's3000 v1.50 lsb', 0xa951216b: 's3000 v1.50 msb',
    0x6e59a979: 'cd3000i v2.0 lo', 0xda737625: 'cd3000i v2.0 hi',
    0x378af711: 'cd3000i v1.60 ls', 0x5a4f5cf4: 'cd3000i v1.60 ms',
    0x26a00ddd: 's3000xl v2.0', 0x01a195ce: 's3000xl v1.50', 0xf251faf8: 's3000xl v1.06',
    0x6d4cc4ff: 'cd3000xl v2.0',
    0x82689608: 's1000 v4.40 lsb', 0xb30a0b80: 's1000 v4.40 msb',
    0x61995ec5: 's1000 v4.30 ls', 0x70ada357: 's1000 v4.30 ms',
    0xd7302aa9: 's1000 v2.21 lsb', 0xbc1097b1: 's1000 v2.21 msb',
    0x9b80e447: 's1000/s1100 L6009 ic11/12 (lo)', 0x2c076351: 's1000/s1100 L6009 ic12/13 (hi)',
    0x8fa1e673: 's1100 v4.30 lsb', 0x82d90460: 's1100 v4.30 msb',
    0xa97d1871: 's1100 v2.02 lsb', 0x677ba79e: 's1100 v2.02 msb',
    0x00c47d62: 's1100ex v1.36 lsb', 0x0a819d79: 's1100ex v1.36 msb',
}

d = sys.argv[1]
for name in sorted(os.listdir(d)):
    p = os.path.join(d, name)
    if not name.lower().endswith('.zip'):
        print('%-70s (not zip)' % name)
        continue
    hits, members = [], []
    with zipfile.ZipFile(p) as z:
        for i in z.infolist():
            if i.is_dir():
                continue
            members.append('%s:%d' % (i.filename, i.file_size))
            if i.CRC in MAME:
                hits.append(MAME[i.CRC])
            elif i.filename.lower().endswith('.zip'):
                # vnořený zip
                try:
                    import io
                    with zipfile.ZipFile(io.BytesIO(z.read(i))) as z2:
                        for j in z2.infolist():
                            if j.CRC in MAME:
                                hits.append(MAME[j.CRC] + ' (nested)')
                except Exception:
                    pass
    print('%-70s %s' % (name, '; '.join(hits) if hits else '-'))
    if '-v' in sys.argv:
        print('    ' + ', '.join(members[:8]))
