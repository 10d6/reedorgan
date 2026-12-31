"""Shared by the scripts here: play the organ through the render tool and read the sound back.

Run them from the repo's root after building (`cmake --build build`). They need numpy, scipy and
soundfile. RENDER=path picks another build, to measure an older one.
"""
import glob, json, os, subprocess, tempfile
import numpy as np, soundfile as sf
from scipy.signal import oaconvolve

RENDER = os.environ.get('RENDER', './build/reed_organ_render')
STOPS = ['subbass', 'melodia', 'dolce', 'viola', 'diapason', 'dulciana', 'flute', 'vox',
         'melodia.treble', 'bourdon.bass', 'bourdon.treble']
PLAIN = ('melodia', 'diapason')          # the stops an unchanged organ starts with
QUIET = {'noise.action': 0, 'noise.feet': 0, 'noise.air': 0}


def note(key, on=0., off=2., vel=90):
    return [{'t': on, 'on': key, 'vel': vel}, {'t': off, 'off': key}]


def chord(keys, on=0., off=2., vel=90):
    return [e for k in keys for e in note(k, on, off, vel)]


def run(scene, render=None):
    """Render one scene (a dict as in tests/*.json). Returns stereo samples and the rate."""
    with tempfile.TemporaryDirectory() as d:
        s, w = os.path.join(d, 's.json'), os.path.join(d, 's.wav')
        with open(s, 'w') as f:
            json.dump(scene, f)
        r = subprocess.run([render or RENDER, s, '--out', w], capture_output=True, text=True)
        if r.returncode:
            raise SystemExit(r.stdout + r.stderr)
        return sf.read(w)


def play(params, events, length, stops=PLAIN, mod=(), noises=False):
    """Bare reeds unless asked: no room, no unevenness, no noises. Mono."""
    p = {**{'stop.' + s: float(s in stops) for s in STOPS}, 'room.mix': 0, 'reeds.uneven': 0,
         **({} if noises else QUIET), **params}
    x, fs = run({'patch': {'synthkit': 1, 'synth': 'reed-organ', 'patchVersion': 1, 'name': 'measure',
                           'params': p, 'mod': list(mod)}, 'length': length, 'events': events})
    return x.mean(1), fs


def presets():
    return sorted(glob.glob('presets/*/*.json'))


def db(v):
    return 20 * np.log10(v + 1e-12)


def level(x, fs, a, b):
    return db(x[int(a * fs):int(b * fs)].std())


def hz(key):
    return 440 * 2 ** ((key - 69) / 12)


def cents(x, fs, key, window=.03):
    """Pitch over time against the key's own, from the phase of the fundamental."""
    n = np.arange(len(x)); h = np.hanning(int(window * fs)); h /= h.sum()
    z = oaconvolve(x * np.exp(-2j * np.pi * hz(key) * n / fs), h, 'same')
    return 1200 * np.log2(np.maximum(1 + np.diff(np.unwrap(np.angle(z))) * fs / 2 / np.pi / hz(key), .1))


def spectrum(x, fs, a, b):
    s = x[int(a * fs):int(b * fs)]
    return np.arange(len(s) // 2 + 1) * fs / len(s), np.abs(np.fft.rfft(s * np.hanning(len(s)))) ** 2
