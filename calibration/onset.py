"""How a note starts: the fundamental, the harmonics and the hiss, every 20 ms around the moment the
fundamental is up. Median over the notes, dB against each one's own steady level.

    python3 calibration/onset.py <330410....wav>
    python3 calibration/onset.py <render.wav> --ours 2.5 14
"""
import numpy as np
from scipy.signal import oaconvolve
from takes import load, fundamental

m, fs, notes = load(); T = np.arange(-.12, .3, .02); H = []; Z = []; still = []
SETS = {'h1': [1], 'h2-4': range(2, 5), 'h6-12': range(6, 13), 'h14-24': range(14, 25)}
for a, b in notes:
    s = m[int(a * fs):int(b * fs)]; f0 = fundamental(s, fs)
    if f0 < 100: continue
    k = np.hanning(int(.04 * fs)); k /= k.sum(); n = np.arange(len(s))
    amp = lambda f: 2 * np.abs(oaconvolve(s * np.exp(-2j * np.pi * f * n / fs), k, 'same'))
    steady = lambda v: np.median(v[int(len(v) * .35):int(len(v) * .65)])
    h = {q: np.sqrt(sum(amp(f0 * j) ** 2 for j in r)) for q, r in SETS.items()}
    z = np.sqrt(np.mean([amp(f0 * (j + .5)) ** 2 for j in range(int(1500 / f0), int(5000 / f0), max(1, int(3500 / f0 / 8)))], 0))   # between harmonics
    up = np.argmax(h['h1'] > .5623 * steady(h['h1'])); i = np.maximum((up + T * fs).astype(int), 0)
    H.append([20 * np.log10(v[i] / steady(v) + 1e-6) for v in h.values()]); Z.append(20 * np.log10(z[i] / steady(h['h1']) + 1e-9)); still.append(20 * np.log10(steady(z) / steady(h['h1'])))
row = lambda name, v: print('%-14s' % name, *('%4.0f' % q for q in v))
row('ms', T * 1e3)
for q, v in zip(SETS, np.median(H, 0)): row(q, v)
row('hiss under h1', np.median(Z, 0)); print('  and in the held note', '%.0f' % np.median(still))
