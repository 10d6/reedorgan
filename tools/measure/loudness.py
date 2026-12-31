"""How loud is it, how near full scale, and what does touch do? (docs/MODEL.md, Level and touch)

    python3 tools/measure/loudness.py

Peaks are read with `master` at -30 dB and scaled back, so synthkit's limiter can't hide them.
"""
import json, os
import numpy as np
from organ import run, chord, presets, db, level, STOPS

CHORDS = {'1 note': [60], '4 parts': [48, 55, 60, 64], '10 notes': [31, 36, 43, 48, 55, 60, 64, 67, 72, 79]}


def loud(patch, keys, params=(), vel=90):
    """True peak and held level, dBFS, before the limiter; the patch's own master is kept."""
    with open(patch) as f: base = json.load(f)['params'].get('master', 0)
    x, fs = run({'patch': os.path.basename(patch)[:-5], 'params': {**dict(params), 'master': base - 30}, 'length': 5,
                 'events': chord(keys, 0, 4, vel)})
    return db(np.abs(x).max()) + 30, level(x, fs, 1.5, 3.9) + 30


INIT = 'presets/init.json'
print('peak / held level, dBFS, hardest touch')
for p in presets():
    print(f'  {os.path.basename(p)[:-5]:22}', '  '.join('%s %5.1f/%5.1f' % (n, *loud(p, k, vel=127)) for n, k in CHORDS.items()))
full = {'grand': 1, 'swell': 1, 'couple.bass': 1, 'couple.treble': 1, 'wind.pressure': 900}
print('  everything on         ', '  '.join('%s %5.1f/%5.1f' % (n, *loud(INIT, k, full)) for n, k in CHORDS.items()))
print('  and volumes at +12    ', '%5.1f/%5.1f with 10 notes' % loud(INIT, CHORDS['10 notes'], {**full, **{'volume.' + s: 12 for s in STOPS}}))
print('level against the hardest touch, at velocity 20, 45, 64, 90, 127')
for t in (0, .5, 1):
    r = loud(INIT, [60], {'key.volume': t}, 127)[1]
    print('  Touch Volume %.1f' % t, *('%+.1f' % (loud(INIT, [60], {'key.volume': t}, v)[1] - r) for v in (20, 45, 64, 90, 127)))
