# Fit of the STK engine tuning correction (tool, see TESTS_STK.md).
# Input: cents measured by "build_stk_test.sh tuning" at A2, A3, A4, A5 without
# correction. Model: effective period = a * passed period + e (samples at 48 kHz);
# CStkCore passes period (P - e) / a for a target period P (Programs[].PeriodScale,
# .PeriodOffset in src/synth/stk/stkcore.cpp).
# Usage: python fit_tuning.py  (edit MEASURED below)
import numpy as np

SR = 48000
P = np.array([SR / 110, SR / 220, SR / 440, SR / 880])
MEASURED = {  # 2026-12-08, STK 6aacd35, cents at A2 A3 A4 A5
    'Saxophone': [-11, -7, -18, -35],
    'Flute': [42, 29, 26, 30],
    'Stiff String': [-5, -9, -16, -32],
    'Sitar': [-5, -8, -15, -39],
    'Mandolin': [-8, -18, -25, -40],
    'Bowed String': [-1, 2, 6, 15],
}
for name, cents in MEASURED.items():
    effective = P * 2 ** (-np.array(cents, float) / 1200)
    (a, e), *_ = np.linalg.lstsq(np.vstack([P, np.ones(4)]).T, effective, rcond=None)
    print(f"{name:13s} PeriodScale {a:.5f}  PeriodOffset {e:+.3f}")
