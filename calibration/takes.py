"""Which part of the recording is which: shared by the scripts here.

`load()` reads the harmonium recording named on the command line, or one of our own renders of
evenly spaced notes: `<render.wav> --ours <seconds apart> <how many>`. `ours.json` is such a scene.
"""
import sys
import numpy as np, soundfile as sf

# start and end of each of the 40 notes in Freesound 330410, s
NOTES = [(0,10.8),(10.9,22.2),(22.5,31.2),(31.4,39.9),(40.1,50.2),(51.2,61.7),(61.9,71.2),(71.3,80.5),(80.6,88.5),(88.5,99.3),(99.3,108.4),(108.4,116.3),(116.4,125),(125,128.7),(128.7,136.7),(136.7,144.1),(144.1,153.1),(153.1,161),(161,169),(169,179.1),(179.1,189.4),(189.4,200.1),(200.1,209.2),(209.2,219.2),(219.2,228.3),(228.3,239.4),(239.4,249.1),(249.1,259.6),(259.6,270.1),(270.1,280),(280,291.4),(291.4,301.6),(301.6,311.4),(311.4,318.6),(318.6,328.8),(328.8,337.3),(337.3,346.6),(346.6,355),(355,363.8),(363.8,373.6)]


def load():
    x, fs = sf.read(sys.argv[1]); notes = NOTES
    if '--ours' in sys.argv:
        i = sys.argv.index('--ours'); d = float(sys.argv[i + 1]); notes = [(k * d, k * d + d) for k in range(int(sys.argv[i + 2]))]
    return x.mean(1), fs, notes


def fundamental(s, fs):
    """The lowest set's pitch, from the middle of a note."""
    mid = s[int(len(s) * .35):int(len(s) * .65)]; N = len(mid)
    X = np.abs(np.fft.rfft(mid * np.blackman(N), 2 * N)); f = np.arange(len(X)) * fs / 2 / N; L = np.log(X + 1e-3); c = np.arange(90, 620, .2)
    f0 = c[sum(np.interp(c * k, f, L) for k in (1, 2, 3, 4, 5)).argmax()]; i = (f > f0 * .985) & (f < f0 * 1.015)
    return f[i][X[i].argmax()]
