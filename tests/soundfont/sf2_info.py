# Vypíše metadata souborů SoundFont (.sf2): blok INFO (název, autor, datum,
# copyright, komentář, software), počet presetů a velikost vzorků.
# Použití: python -I sf2_info.py <složka> [výstup.json]
import io, json, os, struct, sys

INFO_TAGS = {b'INAM': 'name', b'IENG': 'engineer', b'ICRD': 'date', b'ICOP': 'copyright',
             b'ICMT': 'comment', b'ISFT': 'software', b'IPRD': 'product', b'isng': 'engine',
             b'ifil': 'version'}


def text(b):
    b = b.split(b'\0', 1)[0]
    for enc in ('utf-8', 'cp1252'):
        try:
            return b.decode(enc).strip()
        except UnicodeDecodeError:
            pass
    return b.decode('latin-1').strip()


def read_sf2(path):
    out = {'file': os.path.basename(path), 'size_mb': round(os.path.getsize(path) / 1048576, 1)}
    with open(path, 'rb') as f:
        riff, size, form = struct.unpack('<4sI4s', f.read(12))
        if riff != b'RIFF' or form.lower() != b'sfbk':
            out['error'] = 'not a SoundFont'
            return out
        end = 8 + size
        while f.tell() + 8 <= end:
            cid, csize = struct.unpack('<4sI', f.read(8))
            start = f.tell()
            if cid == b'LIST':
                ltype = f.read(4)
                lend = start + csize
                while f.tell() + 8 <= lend:
                    sid, ssize = struct.unpack('<4sI', f.read(8))
                    sstart = f.tell()
                    if ltype == b'INFO' and sid in INFO_TAGS:
                        data = f.read(ssize)
                        if sid == b'ifil':
                            out['version'] = '%d.%02d' % struct.unpack('<HH', data[:4])
                        else:
                            out[INFO_TAGS[sid]] = text(data)
                    elif ltype == b'sdta' and sid == b'smpl':
                        out['samples_mb'] = round(ssize / 1048576, 1)
                    elif ltype == b'pdta' and sid == b'phdr':
                        # 38 B na preset, poslední záznam je EOP
                        n = ssize // 38 - 1
                        out['presets'] = n
                        data = f.read(ssize)
                        banks = set()
                        for i in range(n):
                            preset, bank = struct.unpack('<HH', data[i * 38 + 20:i * 38 + 24])
                            banks.add(bank)
                        out['banks'] = sorted(banks)
                        out['drum_kits'] = sum(1 for i in range(n)
                                               if struct.unpack('<H', data[i * 38 + 22:i * 38 + 24])[0] == 128)
                    f.seek(sstart + ssize + (ssize & 1))
            f.seek(start + csize + (csize & 1))
    return out


def main():
    folder = sys.argv[1]
    rows = []
    for name in sorted(os.listdir(folder), key=str.lower):
        if name.lower().endswith('.sf2'):
            try:
                rows.append(read_sf2(os.path.join(folder, name)))
            except Exception as e:  # poškozený soubor: zapsat a pokračovat
                rows.append({'file': name, 'error': str(e)})
    if len(sys.argv) > 2:
        with io.open(sys.argv[2], 'w', encoding='utf-8') as f:
            json.dump(rows, f, ensure_ascii=False, indent=1)
    sys.stdout = io.TextIOWrapper(sys.stdout.buffer, encoding='utf-8')
    for r in rows:
        print(r)


if __name__ == '__main__':
    main()
