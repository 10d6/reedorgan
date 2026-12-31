"""Each stop's tone, how a half-drawn one behaves, stop volumes, couplers and Vox Humana.

    python3 tools/measure/stops.py [tone|drawn|volumes|couplers|fan ...]
"""
import sys
import numpy as np
from scipy.signal import butter, sosfiltfilt
from organ import play, note, chord, level, hz, cents, db, STOPS

BASS, OCT = {'subbass', 'melodia', 'dolce', 'viola', 'bourdon.bass'}, {'subbass': -1, 'bourdon.bass': -1, 'bourdon.treble': -1, 'viola': 1, 'flute': 1}
KEY = {s: 31 if s == 'subbass' else 48 if s in BASS else 69 for s in STOPS}


def tone():
    print('harmonics against the first, dB, and the centre of the tone')
    for s in STOPS:
        k = 31 if s == 'subbass' else 50 if s in BASS else 60
        x, fs = play({}, note(k, 0, 3.4), 3.5, [s]); x = x[int(1.5 * fs):int(3.3 * fs)]; w = np.hanning(len(x))
        X = 2 * np.abs(np.fft.rfft(x * w, 2 ** 20)) / w.sum(); f = np.arange(len(X)) * fs / 2 ** 20; f0 = hz(k) * 2. ** OCT.get(s, 0)
        i = np.abs(f - f0) < f0 * .03; f0 = f[i][X[i].argmax()]   # the Vox Jubilante is tuned sharp
        h = np.array([X[np.abs(f - f0 * j) < max(1.5, f0 * .01)].max() for j in range(1, 17)])
        print(f'  {s:15} key {k}  2:%4.0f 3:%4.0f 4:%4.0f 6:%4.0f 8:%4.0f 12:%4.0f 16:%4.0f  centre %.0f Hz'
              % (*(db(h[j - 1] / h[0]) for j in (2, 3, 4, 6, 8, 12, 16)), (h * np.arange(1, 17) * f0).sum() / h.sum()))


def drawn():
    print('Diapason at A4, part drawn: level and pitch against fully drawn')
    a, fs = play({}, note(69), 2.2, ['diapason']); c = np.median(cents(a, fs, 69)[fs:int(1.8 * fs)])
    for d in (.7, .5, .3, .2, .1):
        x, _ = play({'stop.diapason': d}, note(69), 2.2, ['diapason'])
        l = level(x, fs, 1, 1.8) - level(a, fs, 1, 1.8)
        print('  %.1f: %+.1f dB' % (d, l), 'silent' if l < -40 else '%+.1f cents' % (np.median(cents(x, fs, 69)[fs:int(1.8 * fs)]) - c))


def volumes():
    print('stop volumes: this stop at -12 and +12, and with every other stop at +12 (should be 0)')
    for s in STOPS:
        g = lambda v: level(*play({'volume.' + t: a for t, a in v.items()}, note(KEY[s], 0, 2.4), 2.5, [s]), 1.5, 2.3)
        a = g({}); print(f'  {s:15} %+.1f %+.1f %+.2f dB' % (g({s: -12}) - a, g({s: 12}) - a, g({t: 12 for t in STOPS if t != s}) - a))


def couplers():
    T, B = {'couple.treble': 1}, {'couple.bass': 1}
    every = [s for s in STOPS]
    for what, a, b in (('C5 coupled is C5 and C6', (T, chord([72])), ({}, chord([72, 84]))),
                       ('F3 coupled is F3 and F2', (B, chord([53])), ({}, chord([53, 41]))),
                       ('it never chains', (T, chord([60])), ({}, chord([60, 72]))),
                       ('a shared pallet sounds once', (T, chord([72, 84])), ({}, chord([72, 84]))),
                       ('nothing beyond the ends', ({**T, **B}, chord([85, 30])), ({}, chord([85, 30])))):
        x, y = play(*a, 3)[0], play(*b, 3)[0]; print(f'  {what:30}', 'identical' if np.array_equal(x, y) else 'DIFFERS')
    x, y = play({'grand': 1}, chord([29, 53, 60, 69]), 3)[0], play({}, chord([29, 53, 60, 69]), 3, every)[0]
    print(f"  {'Grand Organ is every stop':30}", 'identical' if np.array_equal(x, y) else 'DIFFERS')


def fan():
    print('Vox Humana: tremolo heard above 2 kHz')
    for b in (2.5, 5.25, 12, 20):
        x, fs = play({'stop.voxhumana': 1, 'fan.beats': b}, chord([60, 69], 0, 7.9), 8)
        m = sosfiltfilt(butter(4, 2000, 'hp', fs=fs, output='sos'), x); h = np.hanning(int(.015 * fs))
        e = np.sqrt(np.convolve(m ** 2, h / h.sum(), 'same'))[5 * fs:int(7.8 * fs)][::48]
        E = np.abs(np.fft.rfft((e - e.mean()) * np.hanning(len(e)), 16384)); f = np.arange(len(E)) * fs / 48 / 16384; i = (f > 1.5) & (f < 35)
        print('  set %.2f Hz: %.2f Hz, swing %.1f dB' % (b, f[i][E[i].argmax()], db(np.percentile(e, 95) / np.percentile(e, 5))))


for what in sys.argv[1:] or ['tone', 'drawn', 'volumes', 'couplers', 'fan']: globals()[what]()
