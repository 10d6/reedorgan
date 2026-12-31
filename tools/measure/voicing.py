"""What the Voicing panel does: brightness, bloom, release, ring and cells (docs/MODEL.md §9).

    python3 tools/measure/voicing.py
"""
import numpy as np
from organ import play, note, level, spectrum


def centre(x, fs):
    f, X = spectrum(x, fs, 1.2, 1.9); a = np.sqrt(X); return (a * f)[f < 16000].sum() / a[f < 16000].sum()


def loudness(x, fs):   # roughly K-weighted: 4 dB more above 1.5 kHz, less under 60 Hz
    f, X = spectrum(x, fs, 1.2, 1.9); return 10 * np.log10((X * 10 ** (.4 * (f > 1500)) * (f ** 4 / (f ** 4 + 60. ** 4))).sum())


print('Brightness: centre of the tone (times plain) and change in loudness, dB')
for k in range(31, 90, 6):
    b = play({}, note(k), 3)
    print(f'  key {k}', '  '.join('%+.1f: x%.2f %+.1f' % (q, centre(*r) / centre(*b), loudness(*r) - loudness(*b))
                                 for q in (-1, -.5, .5, 1) for r in [play({'voice.brightness': q}, note(k), 3)]))
T = (.02, .05, .1, .2, .4, .8, 1.6)
print('After letting go, level against the note at', T, 's')
for p in [{'voice.release': q} for q in (.01, .045, .15, .5)] + [{'voice.ring': q} for q in (0, .5, 1)]:
    x, fs = play(p, note(60), 5); s = level(x, fs, 1.5, 1.9)
    print('  %-22s' % ' '.join('%s %g' % i for i in p.items()), *('%5.0f' % (level(x, fs, 2 + t, 2.03 + t) - s) for t in T))
print('Cell Ring: change in dB by octave from 250 Hz')
def octaves(x, fs): f, X = spectrum(x, fs, 1, 1.9); return np.array([10 * np.log10(X[(f >= a) & (f < 2 * a)].sum()) for a in (250, 500, 1000, 2000, 4000)])
for k in (48, 65):
    for q in (0, 1): print(f'  key {k} at {q}', *('%+.1f' % v for v in octaves(*play({'voice.cells': q}, note(k), 3)) - octaves(*play({}, note(k), 3))))
