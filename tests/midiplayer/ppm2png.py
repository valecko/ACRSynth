# ppm2png.py – převod snímků obrazovky host testu player_app_test (PPM) na PNG k prohlédnutí.
# Použití: python.exe -I tests\midiplayer\ppm2png.py <složka se snímky app_*.ppm> [<výstupní složka>]
import glob
import os
import sys

from PIL import Image

src = sys.argv[1]
dst = sys.argv[2] if len(sys.argv) > 2 else src
os.makedirs(dst, exist_ok=True)
for path in sorted(glob.glob(os.path.join(src, "app_*.ppm"))):
    out = os.path.join(dst, os.path.splitext(os.path.basename(path))[0] + ".png")
    Image.open(path).save(out)
    print(out)
