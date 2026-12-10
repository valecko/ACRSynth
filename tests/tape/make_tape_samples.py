"""Generátor syntetických sad pásků pro engine Tape (testy, ne Mellotron).

  C:\\ProgramData\\anaconda3\\python.exe tests\\tape\\make_tape_samples.py <složka tape>

Vytvoří tři sady s různým pojmenováním a formátem souborů (ověřují čtení not z názvů):
  Test Flute    G2–F5 (35 kláves), "Flute G2.wav", "Flute G#2.wav"; 48 kHz 16 bit mono, 9 s
  Test Strings  G2–F5, "STR_Ab2.wav" (bémoly); 44,1 kHz 24 bit stereo, 6 s (kratší než pásek)
  Test Choir    každá 3. klávesa G2–F5, čísla MIDI "043.wav"; 48 kHz 16 bit mono, 8,5 s
Zvuky jsou syntetické (aditivní syntéza + šum), volně použitelné. Existující soubory se přepíšou.
"""
import os
import sys
import wave

import numpy as np

NAMES_SHARP = ['C', 'C#', 'D', 'D#', 'E', 'F', 'F#', 'G', 'G#', 'A', 'A#', 'B']
NAMES_FLAT = ['C', 'Db', 'D', 'Eb', 'E', 'F', 'Gb', 'G', 'Ab', 'A', 'Bb', 'B']
LOW, HIGH = 43, 77  # G2–F5 (C4 = 60), jako Mellotron M400


def freq(note):
    return 440.0 * 2.0 ** ((note - 69) / 12.0)


def envelope(n, rate, attack, release=0.3):
    env = np.ones(n)
    a = int(attack * rate)
    r = int(release * rate)
    env[:a] = np.linspace(0, 1, a)
    env[-r:] *= np.linspace(1, 0, r)
    return env


def flute(note, rate, seconds, rng):
    t = np.arange(int(seconds * rate)) / rate
    f = freq(note)
    s = np.sin(2 * np.pi * f * t) + 0.25 * np.sin(4 * np.pi * f * t) + 0.08 * np.sin(6 * np.pi * f * t)
    breath = np.convolve(rng.standard_normal(len(t)), np.ones(8) / 8, mode='same') * 0.04
    return (s * 0.5 + breath) * envelope(len(t), rate, 0.06) * (1 - 0.15 * t / seconds)


def strings(note, rate, seconds, rng, detune):
    t = np.arange(int(seconds * rate)) / rate
    f = freq(note) * detune
    s = np.zeros(len(t))
    for h in range(1, 16):
        if h * f > rate * 0.45:
            break
        s += np.sin(2 * np.pi * h * f * t + rng.uniform(0, 2 * np.pi)) / h
    return s * 0.35 * envelope(len(t), rate, 0.25)


def choir(note, rate, seconds, rng):
    t = np.arange(int(seconds * rate)) / rate
    f = freq(note)
    s = np.zeros(len(t))
    for h in range(1, 24):
        if h * f > rate * 0.45:
            break
        hf = h * f
        # formanty "aa": 700 Hz a 1200 Hz
        amp = np.exp(-((hf - 700) / 250) ** 2) + 0.6 * np.exp(-((hf - 1200) / 300) ** 2) + 0.05
        s += amp * np.sin(2 * np.pi * hf * t * (1 + 0.003 * np.sin(2 * np.pi * 5 * t)))
    return s / max(np.max(np.abs(s)), 1e-9) * 0.6 * envelope(len(t), rate, 0.15)


def write(path, data, rate, bits):
    data = np.atleast_2d(data)
    if data.shape[0] < data.shape[1]:
        data = data.T
    data = np.clip(data, -1, 1)
    with wave.open(path, 'wb') as w:
        w.setnchannels(data.shape[1])
        w.setsampwidth(bits // 8)
        w.setframerate(rate)
        if bits == 16:
            w.writeframes((data * 32767).astype('<i2').tobytes())
        else:
            v = (data * 8388607).astype('<i4').reshape(-1)
            b = np.stack([(v & 0xFF), (v >> 8) & 0xFF, (v >> 16) & 0xFF], axis=1).astype(np.uint8)
            w.writeframes(b.tobytes())


def main():
    out = sys.argv[1] if len(sys.argv) > 1 else 'tape'
    rng = np.random.default_rng(1)

    d = os.path.join(out, 'Test Flute')
    os.makedirs(d, exist_ok=True)
    for n in range(LOW, HIGH + 1):
        name = f'Flute {NAMES_SHARP[n % 12]}{n // 12 - 1}.wav'
        write(os.path.join(d, name), flute(n, 48000, 9.0, rng), 48000, 16)

    d = os.path.join(out, 'Test Strings')
    os.makedirs(d, exist_ok=True)
    for n in range(LOW, HIGH + 1):
        name = f'STR_{NAMES_FLAT[n % 12]}{n // 12 - 1}.wav'
        left = strings(n, 44100, 6.0, rng, 1.0)
        right = strings(n, 44100, 6.0, rng, 1.002)
        write(os.path.join(d, name), np.stack([left, right]), 44100, 24)

    d = os.path.join(out, 'Test Choir')
    os.makedirs(d, exist_ok=True)
    for n in range(LOW, HIGH + 1, 3):
        write(os.path.join(d, f'{n:03d}.wav'), choir(n, 48000, 8.5, rng), 48000, 16)

    print('sets written to', out)


if __name__ == '__main__':
    main()
