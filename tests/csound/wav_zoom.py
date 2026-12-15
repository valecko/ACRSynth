# ACRSynth: výřez WAV (16bit stereo) kolem zadaného času do PNG – průběh levého
# kanálu a jeho 2. diference (tím se hledají kliky z detektoru csound_test).
#   python -I wav_zoom.py <soubor.wav> <čas ms> [šířka ms] <výstup.png>
import sys
import wave

import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt
import numpy as np

path, t_ms = sys.argv[1], float(sys.argv[2])
width = float(sys.argv[3]) if len(sys.argv) > 4 else 40.0
out = sys.argv[-1]
w = wave.open(path)
rate = w.getframerate()
x = np.frombuffer(w.readframes(w.getnframes()), dtype=np.int16).reshape(-1, 2)[:, 0] / 32768.0
a = max(0, int((t_ms - width / 2) * rate / 1000))
b = min(len(x), int((t_ms + width / 2) * rate / 1000))
t = np.arange(a, b) * 1000.0 / rate
d2 = np.zeros(b - a)
d2[2:] = x[a + 2:b] - 2 * x[a + 1:b - 1] + x[a:b - 2]
fig, ax = plt.subplots(2, 1, figsize=(12, 6), sharex=True)
ax[0].plot(t, x[a:b], lw=0.7)
ax[0].set_ylabel('signal')
ax[1].plot(t, d2, lw=0.7, color='r')
ax[1].set_ylabel('2nd difference')
ax[1].set_xlabel('ms')
fig.tight_layout()
fig.savefig(out, dpi=80)
