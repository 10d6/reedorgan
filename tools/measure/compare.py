"""Did a change leave the sound alone? Every test scene in an old build and this one.

    cp build/reed_organ_render /tmp/old      # before the change
    python3 tools/measure/compare.py /tmp/old
    python3 tools/measure/compare.py /tmp/old --gain -6     # expected to be 6 dB quieter

A scene that ran into synthkit's limiter doesn't scale: compare it with `master` lower.
Scenes whose parameters the old build doesn't have are skipped.
"""
import argparse, glob, os
import numpy as np
from organ import run, db, RENDER

a = argparse.ArgumentParser(); a.add_argument('old'); a.add_argument('--gain', type=float, default=0); a = a.parse_args()
g = 10 ** (a.gain / 20) if a.gain else 1.
same = 0
import json
for f in sorted(glob.glob('tests/*.json')):
    name = os.path.basename(f)[:-5]
    with open(f) as h: scene = json.load(h)
    try: x, _ = run(scene, a.old)
    except SystemExit: print(f'{name}: the old build cannot play it'); continue
    y, _ = run(scene)
    if x.shape != y.shape: print(f'{name}: lengths differ'); continue
    e = np.abs(x * g - y).max()
    if e < 2e-6: same += 1
    else: print(f'{name}: differs, {db(e / max(np.abs(x).max() * g, 1e-9)):.0f} dB under its peak; old peak {db(np.abs(x).max()):.1f} dBFS')
print(same, 'scenes the same')
