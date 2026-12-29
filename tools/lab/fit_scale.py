"""Smooth curves through the designed reeds: python3 tools/lab/fit_scale.py [--write]
Reads calibration/reed_design.txt (tools/lab/design.cpp's output, 750 tries) and prints, or writes
into src/reed/Scale.h, the cubic laws in log2(f / middle C)."""
import re, sys, os
import numpy as np
root = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..')
rows = []
for line in open(os.path.join(root, 'calibration', 'reed_design.txt')):
    m = re.match(r'm(\d+)\s+([\d.]+) cost\s+([\d.]+) L\s+([\d.]+) load ([\d.]+) set ([\d.]+) fit ([\d.]+) plate ([\d.]+)', line)
    rows.append([float(v) for v in m.groups()])
d = np.array(rows); u = np.log2(d[:, 1] / 261.6256); w = 1 / np.sqrt(3 + d[:, 2])
path = os.path.join(root, 'src', 'reed', 'Scale.h'); s = open(path).read()
for name, col, pat in (('length', 3, r'(r\.L = 1e-3 \* law\()[^)]*'), ('load', 4, r'(u < 0 \? law\()[^)]*'), ('set', 5, r'(r\.set = 1e-3 \* law\()[^)]*'),
                       ('fit', 6, r'(r\.clearance = 1e-3 \* law\()[^)]*'), ('plate', 7, r'(r\.plate = 1e-3 \* law\()[^)]*')):
    y = np.log(d[:, col]); keep = u < 0.2 if name == 'load' else u < 99
    p = np.polyfit(u[keep], y[keep], 3, w=w[keep]); r = y[keep] - np.polyval(p, u[keep])
    text = ', '.join('%.4f' % c for c in p); print('%-7s %s   rms %.0f %%' % (name, text, 100 * r.std()))
    s, n = re.subn(pat, lambda m: m.group(1) + text, s); assert n == 1, name
if '--write' in sys.argv: open(path, 'w').write(s)
