# Calibration data

| File | What it is |
|---|---|
| `harmonium_330410.csv` | Each note of a real harmonium: pitch, how pitch moves with level, attack. Measured by `harmonium.py` |
| `harmonium.py` | The measurement; also run on our own renders, so the two compare like for like |
| `onset.py`, `release.py`, `hiss.py` | How notes start and end, and the air under them: same treatment for the recording and for our renders |
| `ours.json` | The scene to compare: 14 notes, 2.5 s apart |
| `takes.py` | Shared: where each note is in the recording |
| `reed_design.txt` | Output of `tools/lab/design.cpp` (750 tries a note); `tools/lab/fit_scale.py` draws the curves in `src/reed/Scale.h` through it |

To compare the two (the recording is a free download from Freesound, with a login):

```
./build/reed_organ_render calibration/ours.json --out ours.wav
python3 calibration/onset.py ours.wav --ours 2.5 14
python3 calibration/onset.py <330410....wav>
```

Measured 31 December 2026: hiss within 6 dB in every octave; harmonics follow the fundamental as
in the recording with *Bloom* at a quarter, too soon without; attacks 23 cycles against 17 at an
ordinary touch. Ours falls faster at the end of a note, partly because the recording has a room.

## The harmonium recording

"Harmonium samples, all keys and drones" by donyaquick, Freesound 330410, CC0.
The audio isn't stored here (167 MB); none of it is in the synth.

**It is a real instrument.** As a note gets louder its pitch falls, in 38 of 40
notes (median correlation -0.80), which is how a free reed answers wind. Each
note is out of tune by its own amount and starts at its own speed. It sounds
synthetic because two sets an octave apart sound on every key, recorded close,
with equalisation added by its maker.

**What it's good for:** attacks (growth 0.19 per cycle, median; -30 to -5 dB in
17 cycles) and how uneven a set of reeds is (about 3 cents rms).

**What it isn't:** a target for tone. The equalisation is unknown, it's an Indian
harmonium rather than an American organ, and the wind wasn't measured. Short
noises between notes, the room and the drones at the end are left out by the
note times in `harmonium.py`.
