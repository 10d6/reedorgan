# Measuring the organ

Scripts that answer "what does this control really do?" by playing the organ and reading the
sound back. They're for people, not CI: they print numbers and pass no judgement. Run them from
the repo's root after building; they need Python with numpy, scipy and soundfile.

| Script | Answers |
|---|---|
| `compare.py OLD` | Did a change leave every test scene's sound alone? Keep the old render tool first |
| `loudness.py` | Peak and level of every preset, headroom, Touch Volume |
| `stops.py` | Each stop's harmonics; half-drawn stops; stop volumes; couplers; Vox Humana |
| `voicing.py` | Brightness, Release, Ring On, Cell Ring |
| `age.py` | Dirt and leaks; whether buzz, bleed and creaks can be *heard* over the notes |
| `expression.py` | Scoop shapes, which notes scoop, vibrato's width, rate and colour, hand-over |
| `organ.py` | What the others share: write a new one by importing from it |

Elsewhere: `reed_lab` measures single reeds, the wind and the fan; `calibration/` compares notes'
starts, ends and hiss with a real harmonium; `tools/page_check.cjs` checks the page;
`synthkit/tools/stress.py` looks for stuck notes.

**Traps.** `loudness.py` reads peaks with `master` down, because above 0 dBFS the limiter hides
them. A preset's own `master` counts: overriding it once made *Full Organ* look 4 dB louder than it
is. The Vox Jubilante is tuned sharp, so look for its harmonics where they are, not at the key's.
Random settings change path when anything draws a different number of random values, so a changed
scene isn't always a changed sound.
