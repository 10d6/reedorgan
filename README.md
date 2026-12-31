# Reed Organ

An American parlour reed organ (pump organ) as a synth: a VST3/AU plugin and a
page in the browser, built on [synthkit](https://github.com/10d6/synthkit).
There are no samples or wavetables. Each of its 317 reeds is simulated: a brass
tongue swinging through a slot, driven by the air it lets through.

It follows an Estey-style instrument of about 1880-1900: five octaves (F1-F6),
stops split at middle C.

| Set | Bass (to B3) | Treble (from C4) |
|---|---|---|
| 8' | Melodia | Diapason |
| 8' | Dolce | Dulciana |
| 4' | Viola | Flute |
| 8' flute | | Melodia |
| 8' celeste | | Vox Jubilante |
| 16' flute | Bourdon | Bourdon |
| 16' | Sub-Bass (lowest 13 keys) | |

The **Vox Humana** is a paddle turned by the wind in front of the reeds: a slow
tremolo that takes a couple of seconds to get going.

Each stop also has a **volume**, which no real organ has.

A **Voicing** panel sets what a voicer would have, and we can only estimate: brightness,
bloom, release, how long reeds ring on, and how much their cells colour them.

An **Age** panel wears it out: dirt, leaks, buzzing reeds, notes that bleed into their
neighbours, and creaks.

An **Expression** tab makes it sing: notes that scoop up into pitch, and a vibrato that
grows in on held notes. The idea and the details come from Parlour.

Click a stop to draw it or push it in, or drag it part way. Low notes take a moment to speak and high ones start at once, as real reeds do.
How hard you play changes how a note starts, not how loud it is, as on a real one. *Touch Volume*
makes gentle notes softer if you'd rather; the *Expression* presets use it.

**The wind is real too.** Every reed draws air from one reservoir, so a big chord
can pull it down. Pumping is automatic unless you turn it off;
then tread with the page's two treadles, the left and right arrow keys, or a
keyboard's soft and sustain pedals. *Direct Wind* bypasses the reservoir, for
swells under the mod wheel.

| Controller | Moves |
|---|---|
| Mod wheel (CC 1) | how hard the player pumps |
| CC 11 or CC 4 | the knee swell |
| CC 66 (middle pedal) | Grand Organ |
| CC 92 | the Vox Humana |
| CC 64, CC 67 | right and left treadle |

**Couplers** make each key play an octave lower (bass) or higher (treble) as well.
**Grand Organ** brings on every stop at once, or gradually.

The reeds sit in a wooden **case** that rings with them, under a **swell** whose lids
the *Forte* stops can hold open. Keys, valves, stops, pedals and air make their
small **noises**; each has its own control, and off is off.

An **arpeggiator**, a **step sequencer** and a **modulation matrix** (twelve routes, four LFOs, two
drawn shapes) play and move it in ways no player could. The *Motion* presets show them.

**Still to come:** more presets, tuning by ear, and perhaps a harmonium
([plan](docs/PLAN.md)).

How it works: [docs/MODEL.md](docs/MODEL.md). Building it and running the
checks: [CLAUDE.md](CLAUDE.md). Measuring what a control does:
[tools/measure](tools/measure/README.md).

```
cmake -S . -B build -G Ninja && cmake --build build
./build/reed_lab                                  # the reeds against published measurements
./build/reed_organ_render --check . --out renders
```
