"""How a note ends: harmonics every 10 ms from the moment the key comes up, low notes and high.
Median, dB against the held note. The recording's room is in its tail.

    python3 calibration/release.py <330410....wav>
    python3 calibration/release.py <render.wav> --ours 2.5 14
"""
import numpy as np
from scipy.signal import oaconvolve
from takes import load, fundamental

m, fs, notes = load(); T = np.arange(-.02, .2, .02); H = []; F = []
for a, b in notes:
    s = m[int(a * fs):int(b * fs)]; f0 = fundamental(s, fs)
    if f0 < 170: continue
    k = np.hanning(int(.02 * fs)); k /= k.sum(); n = np.arange(len(s))
    h = [np.sqrt(sum((2 * np.abs(oaconvolve(s * np.exp(-2j * np.pi * f0 * j * n / fs), k, 'same'))) ** 2 for j in r)) for r in ([1], [2, 3, 4], range(5, 9))]
    st = [np.median(v[int(len(v) * .35):int(len(v) * .65)]) for v in h]; e = h[1] / st[1]
    i = np.minimum((len(e) - 1 - np.argmax(e[::-1] > .56) + T * fs).astype(int), len(s) - 1); H.append([20 * np.log10(v[i] / q + 1e-6) for v, q in zip(h, st)]); F.append(f0)
H, F = np.array(H), np.array(F); print('%-18s' % 'ms', *('%4.0f' % (t * 1e3) for t in T))
for name, sel in (('under 300 Hz', F < 300), ('over 400 Hz', F >= 400)):
    if sel.any():
        for j, q in enumerate(('h1', 'h2-4', 'h5-8')): print('%-18s' % f'{name} {q}', *('%4.0f' % v for v in np.median(H[sel][:, j], 0)))
