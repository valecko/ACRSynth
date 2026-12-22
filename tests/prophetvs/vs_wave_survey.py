# Přehled vln Prophet VS 32-125 z harmonické tabulky (tools/vs_data/vs_wave_harmonics.txt):
# těžiště spektra (v harmonických), podíl lichých harmonických, nejvyšší harmonická nad -40 dB.
# Použito k výběru vln pro vlastní presety enginu ProphetVS (src/synth/prophetvs/prophetvsprograms.cpp).
#   C:\ProgramData\anaconda3\python.exe -I tests\prophetvs\vs_wave_survey.py
import math, os, sys
path = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'tools', 'vs_data', 'vs_wave_harmonics.txt')
for line in open(path):
    if line.startswith('#') or not line.strip():
        continue
    parts = line.split()
    wave = int(parts[0])
    harm = []
    for t in parts[3:]:
        h, db, q = t.split(':')
        harm.append((int(h), 10 ** (float(db) / 20)))
    e = sum(a * a for _, a in harm)
    cent = sum(h * a * a for h, a in harm) / e
    odd = sum(a * a for h, a in harm if h % 2) / e
    top = max(h for h, a in harm if a > 0.01)
    fund = sum(a * a for h, a in harm if h == 1) / e
    print(f'{wave:3d}  centroid {cent:5.1f}  odd {odd:4.2f}  fund {fund:4.2f}  top {top:2d}')
