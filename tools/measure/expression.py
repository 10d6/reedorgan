"""Scoops and vibrato, read from the phase of the fundamental (docs/MODEL.md §13).

    python3 tools/measure/expression.py
"""
import numpy as np
from scipy.signal import butter, sosfiltfilt, oaconvolve
from organ import play, note, cents

T = (.05, .07, .09, .11, .13, .15, .2, .3, .5)
def at(c, fs, ts=T): return ' '.join('%.0f' % c[int(t * fs)] for t in ts)
def swing(c, fs, t): s = c[int(t * fs):int((t + .2) * fs)]; return (s.max() - s.min()) / 2

x, fs = play({}, note(69, 0, 3), 3.2); plain = cents(x, fs, 69)
print('Scoop 100 cents, 200 ms, at A4: cents at', T)
for c, name in enumerate(('Ease in', 'S-curve', 'Late snap')):
    x, _ = play({'scoop.depth': 100, 'scoop.time': .2, 'scoop.curve': c}, note(69, 0, 3), 3.2); print(f'  {name:10}', at(cents(x, fs, 69) - plain, fs))
# with notes held together their partials leak in: 10-20 cents either way at 0.5 s is the measurement
print('Which notes scoop: cents at 0.1 and 0.5 s, for G4 soft, A4 hard, D5 soft over a held C3')
ev = note(48, 0, 4) + note(67, .5, 1.4, 60) + note(69, 1.5, 2.4, 120) + note(74, 2.5, 3.6, 60)
for on in range(5):
    x, _ = play({'scoop.depth': 100, 'scoop.time': .3, 'scoop.on': on}, ev, 4)
    print('  Scoop On', on, '|', ' | '.join(at(cents(x, fs, k), fs, (t + .1, t + .5)) for k, t in ((67, .5), (69, 1.5), (74, 2.5))))
x, _ = play({'vib.depth': 40, 'vib.natural': 0, 'vib.colour': 0}, note(69, 0, 4), 4); c = cents(x, fs, 69, .02)
s = c[int(1.5 * fs):int(3.8 * fs)][::48]; E = np.abs(np.fft.rfft((s - s.mean()) * np.hanning(len(s)), 16384))
print('Vibrato 40 cents at 5.5 Hz: width each 0.2 s from 0.2:', *('%.0f' % swing(c, fs, t) for t in np.arange(.2, 2, .2)), '| rate %.2f Hz' % (E.argmax() * fs / 48 / 16384))
for q in (0, .3, 1):
    x, _ = play({'vib.depth': 40, 'vib.natural': 0, 'vib.colour': q}, note(57, 0, 4), 4)
    y = sosfiltfilt(butter(4, [2000, 8000], 'bp', fs=fs, output='sos'), x); h = np.hanning(int(.04 * fs))
    e = 10 * np.log10(oaconvolve(y ** 2, h / h.sum(), 'same'))[int(1.5 * fs):int(3.8 * fs)]; print('Colour %.1f: flicker above 2 kHz %.1f dB' % (q, np.percentile(e, 97) - np.percentile(e, 3)))
x, _ = play({'vib.depth': 40, 'vib.natural': 0}, note(57, 0, 5) + note(64, .5, 5) + note(69, 2.5, 5), 5)
print('Top voice hands over to A4 at 2.5 s: width', ' | '.join('%d: ' % k + ' '.join('%.0f' % swing(cents(x, fs, k, .05), fs, t) for t in ts) for k, ts in ((57, (1, 2)), (64, (1.8, 2.8, 3.5)), (69, (2.8, 4)))))
