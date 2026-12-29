# Reed Organ

An American parlour reed organ (pump organ) as a synth: a VST3/AU plugin and a
page in the browser, built on [synthkit](https://github.com/10d6/synthkit).
There are no samples or wavetables. Each of its 226 reeds is simulated: a brass
tongue swinging through a slot, driven by the air it lets through.

It follows an Estey-style instrument of about 1880-1900: five octaves (F1-F6),
stops split at middle C.

| Set | Bass (to B3) | Treble (from C4) |
|---|---|---|
| 8' | Melodia | Diapason |
| 8' | Dolce | Dulciana |
| 4' | Viola | Flute |
| 8' celeste | | Vox Jubilante |
| 16' | Sub-Bass (lowest 13 keys) | |

Low notes take a moment to speak and high ones start at once, as real reeds do.
Key speed changes how a note starts, not how loud it is. The mod wheel is the
wind, and an expression pedal (CC 11 or CC 4) the knee swell.

**So far:** the reeds, all five sets, half-drawn stops. **Still to come:** the
bellows and treadles, couplers, the case, tremolo and noises, and a cabinet to
play it from ([plan](docs/PLAN.md)). The swell and room are stand-ins.

How it works: [docs/MODEL.md](docs/MODEL.md). Building it and running the
checks: [CLAUDE.md](CLAUDE.md).

```
cmake -S . -B build -G Ninja && cmake --build build
./build/reed_lab                                  # the reeds against published measurements
./build/reed_organ_render --check . --out renders
```
