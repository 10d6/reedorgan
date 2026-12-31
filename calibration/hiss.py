"""The air's hiss under held notes, dB against the tone, in octaves from 700 Hz: read from the gaps
between harmonics, so it needs notes above about 230 Hz.

    python3 calibration/hiss.py <330410....wav>
    python3 calibration/hiss.py <render.wav> --ours 2.5 14
"""
import numpy as np
from takes import load, fundamental

m, fs, notes = load(); OCT = (700, 1400, 2800, 5600); R = []
for a, b in notes:
    s = m[int(a * fs):int(b * fs)]; f0 = fundamental(s, fs)
    if f0 < 230: continue
    s = s[int(len(s) * .25):int(len(s) * .75)]; N = min(16384, len(s) // 2); w = np.hanning(N)
    p = np.mean([np.abs(np.fft.rfft(s[i:i + N] * w)) ** 2 for i in range(0, len(s) - N, N // 2)], 0); f = np.arange(len(p)) * fs / N
    tone = p[(f > 60) & (f < 12000)].sum() * fs / N
    R.append([10 * np.log10(np.percentile(p[(f >= o) & (f < 2 * o)], 15) * o / tone + 1e-20) for o in OCT])
R = np.array(R); print('Hz    ', *('%6d' % o for o in OCT)); print('median', *('%6.0f' % v for v in np.median(R, 0))); print('range ', *('%.0f to %.0f' % (a, b) for a, b in zip(R.min(0), R.max(0))))
