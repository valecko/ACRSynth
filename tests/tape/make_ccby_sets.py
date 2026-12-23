"""Převodník pásků PicoFaceMT (Mellotron M400S, nahrávky Taijiguy, CC BY 4.0) na sady WAV enginu Tape.

  C:\\ProgramData\\anaconda3\\python.exe -I tests\\tape\\make_ccby_sets.py <ZIP snapshotu> <výstup> [<výstup> ...]

<ZIP snapshotu> = archive\\src\\picovintage\\PicoVintageSynthCollection-523cf0d3807b00a039381f55cfd3e8a229b8ca28.zip
(čte se přímo ze ZIPu, nic se nerozbaluje). <výstup> = složka tape (např. out\\sdcard\\tape, out\\win\\tape);
do každé zapíše 10 podsložek (jedna na pásek) a přepíše v nich existující soubory.

Zdroj: instruments/PicoFaceMT/src/data/mello_*.cpp – pole int16 (mono, 22 050 Hz) a tabulka zón
{keyLo, keyHi, root, cents, start, end, loopStart, loopEnd}: 12 nahrávek na pásek (jedna na tři
klávesy G2–F5), každá = náběh + smyčka ~1 s s prolínáním 250 ms (pcm[loopEnd + k] = pcm[loopStart + k]).

Engine Tape smyčky nezná (jeden vzorek = celý pásek, max. 12 s), proto převodník smyčku rozvine:
pcm[start:loopEnd] a pak opakovaně pcm[loopStart:loopEnd] do délky 12 s (CTapeSet::MaxSeconds).
Žádné převzorkování ani normalizace (obojí dělá engine: 48 kHz, společné měřítko sady).
Soubor <nota>.wav (např. "G#2.wav", C4 = nota 60) = kořenová nota zóny; blok smpl nese tutéž
kořenovou notu a původní smyčku (pro přehrávače se smyčkami). Klávesy mezi kořeny hraje engine
nejbližším vzorkem (při shodě vzdáleností nižším) – na několika klávesách jiná nahrávka než v
PicoFaceMT (např. A#2: G#2 + 2 místo C3 − 2), transpozice nejvýš ±2 půltóny jako tam.
Ke každé sadě zapíše CREDITS.txt (autor, licence, změny) – CC BY 4.0 vyžaduje uvedení autora.
"""
import os
import re
import struct
import sys
import zipfile

DATA_DIR = 'instruments/PicoFaceMT/src/data/'
RATE = 22050
TAPE_SECONDS = 12  # CTapeSet::MaxSeconds
NAMES = ['C', 'C#', 'D', 'D#', 'E', 'F', 'F#', 'G', 'G#', 'A', 'A#', 'B']

CREDITS = """{name} - Mellotron tape set for the ACRSynth Tape engine
==========================================================

Recordings: Taijiguy, sampled from a 1973 Mellotron M400S (serial #500).
Licence: Creative Commons Attribution 4.0 International (CC BY 4.0),
https://creativecommons.org/licenses/by/4.0/

Taken from PicoFaceMT by Michi71 (PicoVintageSynthCollection,
https://github.com/Michi71/PicoVintageSynthCollection, commit {commit},
instruments/PicoFaceMT/src/data/{source}).

Changes: in PicoFaceMT each recording was cut to its attack plus a
crossfaded loop of about one second, and one recording is kept per three
keys. For ACRSynth the loop is repeated to a length of {seconds} s and each
recording is written as a 16-bit mono WAV at 22050 Hz named by its root note
(C4 = MIDI note 60). Provided without warranty.
"""


def note_name(note):
    return '%s%d' % (NAMES[note % 12], note // 12 - 1)


def parse_tape(text):
    """Vrátí (název, pcm, zóny) ze zdrojového souboru mello_*.cpp."""
    m = re.search(r'// ([^\n:]+): (\d+) samples, (\d+) Hz\s*const int16_t (kPcm_\w+)\[\] = \{(.*?)\};', text, re.S)
    if not m:
        raise ValueError('PCM array not found')
    name, count, rate = m.group(1), int(m.group(2)), int(m.group(3))
    pcm = [int(v) for v in m.group(5).replace('\n', '').split(',') if v.strip()]
    if len(pcm) != count or rate != RATE:
        raise ValueError('%s: %d samples (expected %d), %d Hz' % (name, len(pcm), count, rate))
    z = re.search(r'const Zone kZones_\w+\[\] = \{(.*?)\n\};', text, re.S)
    zones = [tuple(int(v) for v in row.split(','))
             for row in re.findall(r'\{([-\d,\s]+)\}', z.group(1))]
    return name, pcm, zones


def unroll(pcm, start, end, loop_start, loop_end):
    total = TAPE_SECONDS * RATE
    if loop_start >= loop_end:  # jednorázová nahrávka
        return pcm[start:end]
    out = list(pcm[start:loop_end])
    loop = pcm[loop_start:loop_end]
    while len(out) < total:
        out.extend(loop)
    return out[:total]


def wav_bytes(samples, root, loop_start, loop_end):
    data = struct.pack('<%dh' % len(samples), *samples)
    fmt = struct.pack('<HHIIHH', 1, 1, RATE, RATE * 2, 2, 16)
    # smpl: výrobce, produkt, perioda (ns), unity note, pitch fraction, SMPTE ×2, počet smyček, data;
    # smyčka: id, typ 0 (dopředu), začátek, konec (včetně), zlomek, počet 0 (nekonečně)
    smpl = struct.pack('<9I', 0, 0, 1000000000 // RATE, root, 0, 0, 0, 1, 0)
    smpl += struct.pack('<6I', 0, 0, loop_start, loop_end - 1, 0, 0)
    body = b'WAVE' + b'fmt ' + struct.pack('<I', len(fmt)) + fmt
    body += b'smpl' + struct.pack('<I', len(smpl)) + smpl
    body += b'data' + struct.pack('<I', len(data)) + data
    return b'RIFF' + struct.pack('<I', len(body)) + body


def main():
    if len(sys.argv) < 3:
        print(__doc__)
        return 1
    zip_path = sys.argv[1]
    commit = re.search(r'([0-9a-f]{40})', os.path.basename(zip_path))
    commit = commit.group(1) if commit else 'unknown'
    with zipfile.ZipFile(zip_path) as z:
        sources = sorted(n for n in z.namelist()
                         if DATA_DIR in n and re.search(r'/mello_(?!bank|click|data)\w+\.cpp$', n))
        tapes = [(os.path.basename(n),) + parse_tape(z.read(n).decode('utf-8')) for n in sources]
    if len(tapes) != 10:
        print('expected 10 tapes, found %d' % len(tapes))
        return 1

    for out_root in sys.argv[2:]:
        total = 0
        for source, name, pcm, zones in tapes:
            folder = os.path.join(out_root, name)
            os.makedirs(folder, exist_ok=True)
            for key_lo, key_hi, root, cents, start, end, loop_start, loop_end in zones:
                if cents != 0:
                    raise ValueError('%s: zone %d has %d cents (not supported)' % (name, root, cents))
                samples = unroll(pcm, start, end, loop_start, loop_end)
                data = wav_bytes(samples, root, loop_start - start, loop_end - start)
                with open(os.path.join(folder, note_name(root) + '.wav'), 'wb') as f:
                    f.write(data)
                total += len(data)
            with open(os.path.join(folder, 'CREDITS.txt'), 'w', newline='\r\n') as f:
                f.write(CREDITS.format(name=name, commit=commit, source=source, seconds=TAPE_SECONDS))
            print('%-20s %2d recordings, keys %s-%s, roots %s' % (
                name, len(zones), note_name(zones[0][0]), note_name(zones[-1][1]),
                ' '.join(note_name(zz[2]) for zz in zones)))
        print('%s: %d tapes, %.1f MB' % (out_root, len(tapes), total / 1e6))
    return 0


if __name__ == '__main__':
    sys.exit(main())
