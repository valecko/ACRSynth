# Délky cyklu 12bitového LFSR Atari Lynx (Mikey) pro sady odboček zpětné vazby.
# Nový bit = NOT parita (shift & taps), výstup bit 0. Vypíše sady s periodou 2, 15, 31 a >= 1000.
# Použito pro volbu odboček v ApplyLynx (chipscore.cpp): obdélník, Poly4, Poly5, šum.
#   C:\ProgramData\anaconda3\python.exe -I tests\chips\lynx_taps.py
import itertools
bits=[0,1,2,3,4,5,7,10,11]
def period(taps):
    m=sum(1<<b for b in taps); s=0; seen={}
    for i in range(10000):
        if s in seen: return i-seen[s], seen[s]
        seen[s]=i
        p=bin(s&m).count('1')&1
        s=((s<<1)|(p^1))&0xFFF
    return None
res={}
for r in range(1,4):
    for t in itertools.combinations(bits,r):
        pr=period(t)
        res.setdefault(pr[0],[]).append((t,pr[1]))
for k in sorted(res):
    if k in (2,15,31) or k>=1000: print(k,res[k][:4])
