#!/usr/bin/env python3
"""Sada bicích vzorků ADPCM-A pro variantu YM2610 enginu FM Chips.

Ze šesti WAV (BD, SD, TOP, HH, TOM, RIM – stejné pořadí jako rytmus YM2608)
vyrobí soubor ym2610_adpcma.bin, který engine načte ze SD:fmchips/.

    python -I wav2adpcma.py BD.wav SD.wav TOP.wav HH.wav TOM.wav RIM.wav -o ym2610_adpcma.bin

Místo WAV lze dát "-" (nástroj bude ticho). WAV: PCM 8/16/24/32 bit, mono nebo
stereo (smíchá se), libovolný kmitočet – převzorkuje se lineárně na 18 518 Hz
(takt YM2610 8 MHz / 432). Každý vzorek se normalizuje na 90 % rozkmitu
(--no-normalize vypne), zakóduje do 4bit ADPCM-A (stejný kodér jako
CFMChipsCore::EncodeAdpcmA, obraz dekodéru ymfm) a doplní tichem na blok 256 B.

Formát souboru (fmchipscore.h): blok 0 = hlavička "ACRADPA1" + 6× (začátek,
konec) uint16 LE v blocích po 256 B (konec včetně), vzorky od bloku 1; celkem
nejvýš 1 MB (YM2610 porovnává jen 20 bitů adresy).
"""

import argparse
import math
import struct
import sys
import wave

RATE = 8000000 // 432
BLOCK = 256
MAX_SIZE = 1024 * 1024
NAMES = ["BD", "SD", "TOP", "HH", "TOM", "RIM"]

STEPS = [16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143,
         157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963,
         1060, 1166, 1282, 1411, 1552]
STEP_INC = [-1, -1, -1, -1, 2, 5, 7, 9]


def adpcm_next(acc, step, nibble):
    """Krok dekodéru ymfm adpcm_a_channel::clock: (akumulátor, krok, vzorek se znaménkem)."""
    delta = (2 * (nibble & 7) + 1) * STEPS[step] // 8
    if nibble & 8:
        delta = -delta
    acc = (acc + delta) & 0xFFF
    step = min(48, max(0, step + STEP_INC[nibble & 7]))
    return acc, step, acc - 0x1000 if acc >= 0x800 else acc


def encode(samples):
    """12bit vzorky se znaménkem -> bajty ADPCM-A (horní nibble první)."""
    out = bytearray((len(samples) + 1) // 2)
    acc = step = 0
    for i, target in enumerate(samples):
        best = None
        for d in range(16):
            a, s, v = adpcm_next(acc, step, d)
            err = abs(v - target)
            if best is None or err < best[0]:
                best = (err, d, a, s)
        _, d, acc, step = best
        if i % 2 == 0:
            out[i // 2] = d << 4
        else:
            out[i // 2] |= d
    return out


def decode(data):
    acc = step = 0
    out = []
    for b in data:
        for nibble in (b >> 4, b & 15):
            acc, step, v = adpcm_next(acc, step, nibble)
            out.append(v)
    return out


def read_wav(path):
    """WAV -> (kmitočet, mono float -1..1)."""
    with wave.open(path, "rb") as w:
        channels, width, rate, frames = w.getnchannels(), w.getsampwidth(), w.getframerate(), w.getnframes()
        raw = w.readframes(frames)
    values = []
    for i in range(0, len(raw), width):
        chunk = raw[i:i + width]
        if width == 1:
            values.append((chunk[0] - 128) / 128.0)
        else:
            values.append(int.from_bytes(chunk, "little", signed=True) / float(1 << (8 * width - 1)))
    mono = [sum(values[i:i + channels]) / channels for i in range(0, len(values), channels)]
    return rate, mono


def resample(samples, rate):
    if rate == RATE or not samples:
        return list(samples)
    n = max(1, int(len(samples) * RATE / rate))
    out = []
    for k in range(n):
        pos = k * rate / RATE
        i = int(pos)
        frac = pos - i
        a = samples[min(i, len(samples) - 1)]
        b = samples[min(i + 1, len(samples) - 1)]
        out.append(a + (b - a) * frac)
    return out


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("wavs", nargs=6, help="BD SD TOP HH TOM RIM (WAV nebo -)")
    parser.add_argument("-o", "--output", default="ym2610_adpcma.bin")
    parser.add_argument("--no-normalize", action="store_true", help="bez normalizace na 90 %% rozkmitu")
    args = parser.parse_args()

    blocks = []
    for name, path in zip(NAMES, args.wavs):
        if path == "-":
            pcm = []
        else:
            rate, mono = read_wav(path)
            pcm = resample(mono, rate)
            peak = max((abs(x) for x in pcm), default=0.0)
            if not args.no_normalize and peak > 0:
                pcm = [x * 0.9 / peak for x in pcm]
        samples = [max(-2048, min(2047, int(round(x * 2047)))) for x in pcm]
        # doplnění tichem na celé bloky (alespoň jeden)
        per_block = 2 * BLOCK
        total = max(1, (len(samples) + per_block - 1) // per_block) * per_block
        samples += [0] * (total - len(samples))
        data = encode(samples)
        back = decode(data)
        err = sum((a - b) ** 2 for a, b in zip(samples, back))
        sig = sum(a * a for a in samples)
        snr = 10 * math.log10(sig / err) if err and sig else float("inf")
        print("%-3s %-40s %6.3f s  %5d B  SNR %.1f dB" % (name, path, len(pcm) / RATE, len(data), snr))
        blocks.append(data)

    header = bytearray(b"ACRADPA1")
    start = 1
    for data in blocks:
        end = start + len(data) // BLOCK - 1
        header += struct.pack("<HH", start, end)
        start = end + 1
    header += bytes(BLOCK - len(header))
    image = bytes(header) + b"".join(bytes(d) for d in blocks)
    if len(image) > MAX_SIZE:
        sys.exit("error: %d bytes, the YM2610 set is limited to %d bytes" % (len(image), MAX_SIZE))
    with open(args.output, "wb") as f:
        f.write(image)
    print("%s: %d bytes" % (args.output, len(image)))


if __name__ == "__main__":
    main()
