"""
concat_demo.py - ACRSynth sound demo: joins the per-engine demo WAVs
(out/demo/<engine>.wav, written by tests/demo/build_demo.sh) into one file
out/demo/ACRSynth_demo.wav and writes the track list ACRSynth_demo.txt with the
start time of every sound.

Usage (from the repository root, Anaconda Python):
    C:\\ProgramData\\anaconda3\\python.exe tests\\demo\\concat_demo.py
"""

import os
import struct
import sys
import wave

ENGINES = [
    ("hammond", "Hammond (setBfree)"),
    ("dexed", "DX7 (Synth_Dexed)"),
    ("opl3", "OPL3 (ymfm)"),
    ("minisynth", "MiniSynth (MiniSynth Pi)"),
    ("open303", "Open303 (TB-303)"),
    ("plaits", "Plaits (Mutable Instruments)"),
    ("amy", "AMY (Juno-6 / DX7 / bicí)"),
]
RATE = 48000
GAP_SECONDS = 1.5


def mmss(seconds):
    return f"{int(seconds) // 60}:{seconds % 60:04.1f}"


def main():
    folder = sys.argv[1] if len(sys.argv) > 1 else os.path.join("out", "demo")
    frames = bytearray()
    lines = ["ACRSynth – ukázka zvuků enginů", "=" * 32, ""]
    gap = b"\x00\x00\x00\x00" * int(GAP_SECONDS * RATE)

    for name, title in ENGINES:
        wav_path = os.path.join(folder, name + ".wav")
        with wave.open(wav_path, "rb") as w:
            assert w.getframerate() == RATE and w.getnchannels() == 2 and w.getsampwidth() == 2
            data = w.readframes(w.getnframes())
        offset = len(frames) / 4 / RATE
        lines.append(f"{mmss(offset)}  {title}  ({name}.wav)")
        with open(os.path.join(folder, name + ".txt"), encoding="utf-8") as t:
            for row in t:
                time, sound = row.rstrip("\n").split("\t", 1)
                lines.append(f"    {mmss(offset + float(time))}  {sound}")
        lines.append("")
        frames += data + gap

    out_wav = os.path.join(folder, "ACRSynth_demo.wav")
    with wave.open(out_wav, "wb") as w:
        w.setnchannels(2)
        w.setsampwidth(2)
        w.setframerate(RATE)
        w.writeframes(bytes(frames))

    lines.append(f"Celkem {mmss(len(frames) / 4 / RATE)}, 48 kHz stereo.")
    with open(os.path.join(folder, "ACRSynth_demo.txt"), "w", encoding="utf-8") as t:
        t.write("\n".join(lines) + "\n")
    print("\n".join(lines))
    print(f"-> {out_wav}")


if __name__ == "__main__":
    main()
