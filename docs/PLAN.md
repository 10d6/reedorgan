# Development plan

Written 28 December 2026, before any code; a copy of the owner's plan document.
**Status (31 December 2026):** stages 1 to 5 done, and most of 6: drawknobs, treadles, gauges and
tabs (sliders took the place of drawn knee levers, by request; no stop combinations yet). From
stage 7: ageing, 23 presets and a comparison with a harmonium; left are listening rounds, final tuning
and a check in Ableton Live. Stage 8 isn't started. Added on request, not in the plan: flute stops
(317 reeds, not 226), stop volumes, voicing controls, arpeggiator, sequencer, modulation, Expression
and Touch Volume. No version has been released.

The rest of this page is the plan as written. What was learned since is in [MODEL.md](MODEL.md), which
wins where the two differ.

**Decided:** an Estey-style parlour organ; name "Reed Organ", id `reed-organ`,
plugin code `Reed`. The Freesound harmonium is real and calibrates the attacks
([calibration](../calibration/README.md)).

## Approach

Simulate every reed in the organ from its physics, all drawing on one shared wind supply. No samples or wavetables make the tone. A prototype shows this is affordable: the full organ has 226 reeds, and one processor core ran about 1,700 natively and 1,150 in WebAssembly.

- **First instrument:** an Estey-style American parlor organ, about 1880–1900, five octaves, the reference chosen in the research.
- **Where the realism comes from:** slow bass speech, wind that sags under big chords, stops that change pitch as well as volume, and reeds that differ from one another.
- **Main limit:** the research found no open recording of an American reed organ. The physics can be checked against published measurements, but the case, noises and overall balance need recordings or your ear.
- **First playable build:** stage 2 of 8, one stop across the full keyboard.

## What is known, and what the prototype found

The research settles the mechanism and the instrument’s layout. It does not yet give a set of reeds that all speak. I ported its reed model to C++ and ran it across the compass to find out.

**Settled by the research** ([knowledge base](https://github.com/10d6/instrument-research/blob/main/docs/free_reeds/reed_organ_physical_modeling_kb.md))

- The tongue sets the pitch; wind mostly sets loudness and brightness. Keys are on/off valves, so key velocity does not control volume.
- The published accordion-reed model reproduces its measured pitch to 0.05 Hz. A refit with a closer fit and a longer air jet also speaks in a realistic time.
- Milne’s 1930 voicing rules (set, curve, twist, fit, frame) map onto model parameters and mostly behave as he describes.

**New from the prototype**

| Finding | Evidence | What the plan does |
| --- | --- | --- |
| The reed can be solved cheaply | A closed-form step at 48 kHz matches a 1 MHz reference: 264.84 Hz, same swing, harmonics within 0.1 dB | Simulate every reed directly |
| It needs 4× oversampling | Aliased energy below 16 kHz is −37 dB at 48 kHz, −57 dB at 96 kHz and −77 dB at 192 kHz (264 Hz reed) | Run the reeds at 192 kHz, then filter down once per output group |
| The research’s reed sizes do not all speak | With its scale at 600 Pa, tested one note per octave, F1, F6 and F7 (4′ stop) stay silent and F5 takes 0.5 s | Stage 1 derives a new reed scale |
| The model’s air jet gets too short in small reeds | In the top octaves it can fall below 0.5 mm, shorter than a 2 mm reed plate. Adding a fixed 0.5–0.8 mm still meets the benchmark (26–35 cycles) and lets far more top-octave voicings sound | Adopt a plate-length term, fitted in stage 1 |
| Low reeds need weighted tongues | F1 speaks in about 140–210 ms, 11–22 cents flat, once the tongue is 2–4× heavier. Milne says real bass tongues are thickened or loaded | Add a loading curve below about C2 |
| The 16′ sub-bass is unsolved | No voicing tried passed at F0 (21.8 Hz) | First risk to retire in stage 1 |

**One correction to the research.** The refit study counts the air swept by the tongue at full area, where the repo’s own notes say 0.39 of it. At 0.39, doubling a reed’s width adds 1.3 dB rather than 3.3 dB, and brightness barely changes (2.39 → 2.18, not 2.41 → 1.75). So the claim that the model now clearly reproduces Milne’s width rule is too strong.

## The instrument

One manual, F1–F6 (61 keys), with stops split between B3 and C4 as Estey did.

| Set | Bass stop | Treble stop | Reeds |
| --- | --- | --- | --- |
| A, 8′ | Melodia | Diapason | 61 |
| B, 8′ | Dolce | Dulciana | 61 |
| C, 4′ | Viola | Flute | 61 |
| D, 8′ celeste | none | Vox Jubilante, about 3 beats a second at middle C, faster above | 30 |
| Sub-bass, 16′ | F1–F2 keys | none | 13 |

- **Mechanical stops:** bass and treble octave couplers, Forte I and II, Vox Humana (a wind-driven fan tremolo).
- **Knee levers:** Grand Organ (every stop on) and swell.
- **Wind:** two treadles, a spring-held reservoir, 0.3–0.9 kPa of suction.
- **Stop knobs are continuous.** A half-drawn stop is softer and slightly flat, as on a real mute.
- **Later instruments on the same engine:** the French harmonium (pressure wind, Expression stop, percussion) and the Indian harmonium.

## Sound engine

The reeds and the wind form a loop: pressure drives the reeds, and their combined airflow lowers the pressure. That loop is why a big chord sags and why notes affect one another.


Feet · Treadle strokes, or an automatic player · that answers the reservoir level\
Keys, stops, couplers, knee levers · Notes come from synthkit after its · transpose, scale and arpeggiator\
Wind: reservoir and chest · Spring, leaks and relief valve set the · pressure; one value for the whole organ\
Pallets and mutes · How open each reed cell is. A partly open · one is softer and pulls the pitch flat\
pressure\
total airflow\
226 reeds, each simulated at 192 kHz · Tongue, gap and air jet for every reed, four at a time. Each has its own size, set, curve, twist and fit. · Output is the change in airflow plus the air the tongue sweeps. Silent reeds cost nothing.\
Cells, swell, tremolo fan and case · Filters and short reflections per set, from · cabinet dimensions. The fan turns with the · wind, about 5 beats a second\
Noises, room and output · Key, pallet, stop and treadle sounds follow · the action; then the synthkit reverb and · limiter

**Reed.** The research’s lumped tongue with a finite plate, light air drag and the plate-length term. Curve and twist soften how the gap opens. A thin plate gives the American dished frame: quicker, softer, smoother.

**Speech.** Notes start from rest and grow by themselves, so slow bass and quick treble come from the reed, not an envelope. On release the pallet closes and the tongue rings down.

**Reed-to-reed variation.** Fixed small differences in tuning, fit and set per reed, seeded so every render repeats. An age control widens them.

**Tremolo.** The fan changes each set’s loudness and brightness at the cell mouths. Its rate follows the wind.

**Stand-ins kept to a minimum.** The case and mechanical noises are filters and shaped noise, because no measurements exist. They sit after the reeds, so replacing them never disturbs the physics.

## Fit with synthkit

The organ is a normal synthkit synth that sounds in `processGlobal`, because its reeds share one wind supply. This is the route [API.md](https://github.com/10d6/synthkit/blob/main/API.md) describes for physical models whose parts are coupled. No kit change is needed to start.

- **Notes:** take them from `ctx.events()`; voices stay silent and only track keys. Each reed exists once, so a coupler and a key can share it. A count per pallet decides when it closes.
- **Note level in multis:** apply `MidiEvent::gain` to the reed’s output, never to the wind.
- **Tuning:** use the event’s pitch plus synthkit’s scale, `sk.a4` and bend, then a small correction table so each reed sounds in tune at normal wind.
- **Feature flags:** `sustainPedal: false`, no amp envelope, poly only, multis on. Bach-style counter and echo stay off.
- **Controllers:** CC 11 and CC 4 move the knee swell; the mod wheel sets how hard the player pumps.
- **Velocity:** affects only how fast the pallet opens, with a depth control that starts low.
- **Treadles:** page messages, as in the kit’s `examples/reed`. An automatic player pumps by default, so keys always sound.
- **Page:** the kit’s panels until stage 6, then an organ cabinet of its own with drawstops, knee levers, treadles and a wind gauge.

The existing `examples/reed` is a useful template for the page and messages. Its sound is an oscillator and filter, so none of its audio code carries over.

## Build order

Each stage is one or more pull requests with a playable preview from stage 2 on. The riskiest question, whether every reed speaks, comes first.

| Stage | Builds | Done when |
| --- | --- | --- |
| 1. Reed lab | synthkit scaffold; reference and fast reed solvers; an offline tool that derives the reed scale for each set | Solvers agree within 0.5 cent and 0.5 dB. The benchmark reed attacks in 26–40 cycles and falls about 2.5 Hz/kPa. All 226 reeds speak at 400, 600 and 900 Pa |
| 2. One stop | Set A across 61 keys at fixed wind; pallets opening and closing; tuning table | Every note within 1 cent at 600 Pa; no clicks; synthkit’s checks and stress runs pass; you have played it |
| 3. Wind | Reservoir, chest, relief valve, treadles, automatic pumping, bypass for direct foot expression | A held full chord lowers the wind and recovers; stopping the feet lets the sound die away; no-wind is silent |
| 4. Full stop list | Sets B, C, D and sub-bass; continuous mutes; couplers; Grand Organ | Each stop is distinct by ear; a half-drawn stop is softer and flatter; the full organ stays within the speed budget |
| 5. Body and air | Cells, case, swell shutters, fan tremolo, air noise, key and treadle noise, room | Every control swept through its range with its effect measured; noise stops when playing stops |
| 6. Cabinet page | Drawstops, knee levers, treadles, gauge, stop combinations | Works by mouse, touch and MIDI, in the browser and in the plugin window |
| 7. Calibration and presets | Fit to recordings, listening rounds, wear and age, factory registrations | Agreed listening targets met; plugin zips pass in Ableton Live |
| 8. Harmoniums | Pressure wind, Expression, percussion, second reed scale | Same tests as stages 1–5 with harmonium parameters |

Speed is checked at every stage with the full organ sounding: at most a quarter of a core natively and half a core in the browser. The bare reeds already take about 13 % and 20 %.

## Judging realism

Three kinds of evidence, in this order of trust:

1. **Published reed measurements.** Pitch against wind, attack time, the smaller second puff of air (about 0.3–0.4 of the main one), a starting threshold near 0.2 kPa, and sound up to 3.5 kPa. These run as automatic tests.
2. **Recordings.** Compare spectrum, attack and beating with the [evaluation tools](https://github.com/10d6/instrument-research/blob/main/docs/evaluation/README.md). Only CC0 material may shape anything shipped; commercial sample sets are for listening only.
3. **Your ear.** Short blind comparisons at stages 2, 4, 5 and 7. The string-model work found that listening catches faults the scores miss.

**Recordings, best first**

- Your own, of any playable American reed organ: each stop, every third key, soft, normal and hard pumping, plus releases, noises and tremolo. A suction gauge reading makes them far more useful.
- [Freesound 330410](https://freesound.org/people/donyaquick/sounds/330410/), a CC0 harmonium with every key. The research lists it, but it needs a login to download.
- VCSL harmonicas (CC0), useful for free-reed attack and pitch only.

## Risks

| Risk | Why it matters | Response |
| --- | --- | --- |
| Sub-bass and the 4′ top octave will not speak reliably | 13 and about 12 reeds; the prototype failed or was slow there | Widen the search in stage 1. If physics still fails, start those reeds with a small push and record it as a known shortcut |
| Fit, jet length and drag trade against each other | Several combinations match the same data, so “correct” is not unique | Fix one jet law for all reeds, fit the fewest parameters, keep rejected fits on file |
| The case is a guess | No open measurement of a reed organ’s case or swell exists | Build it from cabinet dimensions, label it as tuned by ear, replace it when recordings arrive |
| Dynamics are narrow | The prototype’s middle C gains only about 6.5 dB from 200 to 900 Pa. It also sounds at 100 Pa, below the measured threshold | Check against measurements in stage 1. Leave the real range as the default, since swell and stops do most of the work |
| Voicing changes detune reeds | Altering set or fit shifts pitch by several cents or more | Ship fixed voicings with their own tuning tables first; add live voicing controls later |
| Air noise has no research behind it | The knowledge base lists mechanical noises but not the hiss of the jets | Model it as noise gated by each reed’s airflow, and tune it by ear |

## Decisions that were needed

- [x] **Permanent identity.** Settled as proposed. The scaffold proposes name “Reed Organ”, id `reed-organ`, plugin code `Reed`. The id and code cannot change after release.
- [x] **Recordings.** The harmonium was downloaded and measured; still none of an American organ. Can you record a reed organ, or download the Freesound harmonium? This affects final realism more than any other choice here.
- [ ] **Sound target.** Is there a recording or instrument you want it to resemble? Otherwise the target is a well-kept Estey, close and fairly dry.

Unless you say otherwise: A440 by default with period presets at A435, light wear, harmoniums after the American organ is finished, and CC 11 on the knee swell.

## Appendix: prototype method

The solver advances the tongue exactly over each step as a damped oscillator, and solves the airflow through the gap as a quadratic, so it needs no iteration and stays stable when the gap nearly closes. With *S* the gap area, *d* the jet length and *p* the wind, the flow obeys:

```latex
\rho \frac{d}{S}\,\dot U = p - \frac{\rho}{2}\left(\frac{K_p}{S_c^2} + \frac{K_r}{S^2}\right) U^2, \qquad d = \tfrac{1}{2}\sqrt{S/\pi} + \lambda
```

The term λ is the proposed plate length; the research’s version has λ = 0 and a multiplier on the first term.

- **Reference check:** the same code run as a fourth-order Runge–Kutta solver gives 265.16 Hz for the published reed, matching the research’s own scripts.
- **Speed:** 128 reeds at 192 kHz, four at a time with 128-bit SIMD, on a 2.1 GHz Xeon. One second took 0.074 s natively and 0.11 s in Node’s WebAssembly. It leaves out the shared wind, noise, case and output filters.
- **Compass search:** 420 voicings per note for each jet law at 600 Pa, varying tongue length, set, clearance and plate thickness, plus a bass search with loaded tongues.
- **Not yet tested:** reeds sharing one wind supply, pallet closing, curve and twist, air noise, and single precision against the reference.

**Sources:** [instrument-research](https://github.com/10d6/instrument-research) at `ce9924d`, [synthkit](https://github.com/10d6/synthkit) at `c19fd70`, [reedorgan](https://github.com/10d6/reedorgan) (empty).
