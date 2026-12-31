"""What the Age panel does, and whether it can be heard (docs/MODEL.md §10).

    python3 tools/measure/age.py [dirt|leaks|heard|creaks ...]

`heard` and `creaks` ask how far a fault stands above what the note itself masks, in the third-octave
band where it stands out most. Level against the note misleads: faults 15-30 dB down were inaudible.
Rough masking (10 dB a band upward, 25 down): over about 6 dB is plainly heard, under 0 is not.
"""
import sys
import numpy as np
from organ import play, note, chord, level, spectrum, cents, db

BANDS = [(100 * 2 ** (i / 3), 100 * 2 ** ((i + 1) / 3)) for i in range(21)]


def bands(x, fs, a, b):
    f, X = spectrum(x, fs, a, b); return np.array([10 * np.log10(X[(f >= l) & (f < h)].sum() + 1e-20) for l, h in BANDS])


def masks(e):
    n = range(len(e)); return np.array([max(e.max() - 55, *(e[j] - (10 * (i - j) if i >= j else 25 * (j - i)) for j in n)) for i in n]) - 4


def dirt():
    keys = range(29, 90, 6); base = {k: play({}, note(k), 2.2) for k in keys}
    for d in (.3, .6, 1):
        print('dirt', d, '(key: cents, dB)', '  '.join('%d: %+.0f %+.0f' % (k, np.median(cents(x, fs, k)[fs:int(1.8 * fs)]) - np.median(cents(base[k][0], fs, k)[fs:int(1.8 * fs)]),
              level(x, fs, 1, 1.8) - level(*base[k], 1, 1.8)) for k in keys for x, fs in [play({'age.dirt': d}, note(k), 2.2)]))


def leaks():
    for keys, on in (((60,), ('diapason',)), ((41, 48, 53, 57, 60, 65, 69, 72), ('melodia', 'diapason', 'dolce', 'dulciana', 'viola', 'flute'))):
        a = play({}, chord(keys, .5, 4), 4.5, on)
        print('leaks,', len(keys), 'notes, dB after 3 s:', *('%.1f: %+.1f' % (l, level(*play({'age.leaks': l}, chord(keys, .5, 4), 4.5, on), 3.5, 3.8) - level(*a, 3.5, 3.8)) for l in (.3, .6, 1)))


def heard():
    for name in ('buzz', 'bleed'):
        for v in (.35, .7, 1):
            o = []
            for k in range(36, 86):
                a, fs = play({}, note(k), 2.1); d = play({'age.' + name: v}, note(k), 2.1)[0] - a
                if db(d.std()) > -140: o.append(round((bands(d, fs, .9, 1.9) - masks(bands(a, fs, .9, 1.9))).max()))
            print(name, v, '%d of 50 notes changed, %d plainly heard; dB over the mask:' % (len(o), sum(q > 6 for q in o)), *o)


def creaks():
    ev = chord((60, 64, 67), 0, 8); a, fs = play({}, ev, 9, noises=True)
    for v in (.35, .7, 1):
        d = play({'age.creaks': v}, ev, 9, noises=True)[0] - a
        print('creaks', v, 'dB over the mask each half second:', *(round(max((bands(d, fs, t + u, t + u + .25) - masks(bands(a, fs, t + u, t + u + .25))).max() for u in (0, .25))) for t in np.arange(.25, 7.7, .5)))


for what in sys.argv[1:] or ['dirt', 'leaks', 'heard', 'creaks']: globals()[what]()
