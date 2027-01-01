# How the sound is made

KB = the [reed organ knowledge base](https://github.com/10d6/instrument-research/blob/main/docs/free_reeds/reed_organ_physical_modeling_kb.md).

Most numbers here can be measured again: `reed_lab` for reeds, wind and fan,
[`tools/measure/`](../tools/measure/README.md) for what each control does, and
[`calibration/`](../calibration/README.md) against a real harmonium.

## 1. The parts

Feet → reservoir → chest, and keys and stops → how far each reed's pallet is
lifted → **317 reeds on one wind pressure**, whose flow draws that pressure down →
four groups across the keyboard, filtered down to the output rate → fan, swell
and room.

`src/Synth.cpp` plays in `processGlobal`. Its voices are silent: they carry each
key's pitch, so scales, bend and master tune reach the reeds.

## 2. One reed

After Adachi et al. (2026), with the KB's refit (§12):

    M (x'' + 2 ζ ω x' + ω² x) = -LW [ Kr (ρ/2)(U/S)² + (ρ/2) Cd |x'| x' ]
    ρ (d/S) U' = p - Kp (ρ/2)(U/hole)² - Kr (ρ/2)(U/S)²
    S = (L + W) √(gap² + fit² + twist²),   d = ½ √(S/π) + 0.7 mm
    sound = d/dt ( U - 0.39 LW x' )

`x` is the tip's height above the plate, `U` the flow, `S` the open area. The gap
is zero while the tip is inside the plate. A curved tongue crosses the plate over
a range of heights (a two-point average).

**The 0.7 mm** is new. The published jet length depends on the gap alone, and in
small reeds falls below the plate's own thickness; those reeds never start. With
it the published reed still attacks in 31 cycles (measured: 26-40) and falls
2.7 Hz/kPa (2.5), and the top octaves speak. It's a fit, not a measurement.

**A pallet's opening** goes as its travel cubed. The hole is far larger than the
reed's gap, so only the last of the travel throttles it: a straight ramp stopped
the air within 0.3 ms and clicked. A half-drawn stop is the same thing: at A4 the
Diapason is 2 dB softer and 6 cents flat half drawn, 11 dB and 47 cents at 0.3 (`stops.py drawn`).

**Letting go.** The pallet takes 45 ms to shut, by judgement; the note is gone long
before that. Shut in its cell, the tongue swings on against the trapped air, and a
tenth of the air it sweeps is still heard: a faint, nearly pure tone some 27 dB down,
44 after 0.2 s. Fitted to the harmonium, whose notes drop at once
and then trail off (part of that trail is the room it was recorded in).

## 3. The solver (`src/reed/ReedBank.h`)

Four times the output rate (twice above 50 kHz). Each step turns the tongue
exactly as a damped oscillator and solves the flow as a quadratic: no iteration,
stable at any gap. Four reeds at a time; only sounding reeds take a slot.

Against Runge-Kutta in double precision (`reed_lab solver`): within 0.03 cents,
0.06 dB in level and 0.21 dB in the second harmonic, from F0 to F7. Aliasing
below 16 kHz is about -77 dB. Cost on a 2.1 GHz Xeon: about 3 % of a core for 24
reeds and two fifths of a core for all 317.

Work whose answer is already known is skipped, never approximated: a slot whose
pallets and levels have arrived (`steady`), an output filter with only silence in
it, and a held key that nothing has changed (`Synth.cpp`, `tuneKey`). Anything new
that moves a reed must clear those. States that die away are dropped at 1e-20
(`rest()`), because WebAssembly can't flush denormals: without it, a browser page
left alone after one note took half a core. When making this faster, compare renders sample for sample.

## 4. The reeds (`src/reed/Scale.h`)

`design.cpp` searched at 29 pitches for sizes that speak at 400, 600 and 900 Pa
in about 15 cycles, preferring Milne's sizes. The scale is smooth curves through
those. All 317 speak (`reed_lab scale`).

| | F1 | C4 | F6 |
|---|---|---|---|
| Tongue length | 81 mm | 21 mm | 5.7 mm |
| Fit, each side | 0.08 mm | 0.04 mm | 0.014 mm |

These are *effective* sizes: what this simple model needs to behave like a reed.
The top reeds come out shorter and closer-fitting than real ones. Bass tongues are
up to 3 times heavier than plain brass (11 in the sub-bass); real ones are loaded.

**Attack.** The first scale built up at 0.10 per cycle; a real harmonium does
0.19 (`calibration/`), and Milne says American reeds are quicker still. Played at velocity 90 as
it comes, this one does 0.13-0.19 and takes 20-25 cycles from -30 to -5 dB (harmonium: 17). The
hardest touch with *Touch* full does 0.16-0.44 in 15-21, so the pallet, not the reed, sets much of it.

**Bloom.** On the harmonium the fundamental comes first and the upper harmonics
follow 15-30 ms later. Tongues are therefore bent (`bend`): a small swing hardly
chops the air, a full one does. The tip stands higher to match, which keeps the
settled tone within about 5 dB in every octave. It goes part of the way: 20 ms
before the fundamental is up, harmonics 6-12 are now 12-21 dB down, not 9-15; the
harmonium's are 40 down. More bend dulls the stops.

**Stops** differ in width, curve and twist, by Milne's rules: Melodia/Diapason
wide, Dolce/Dulciana narrow and curved, Vox Jubilante narrow and flat. The
amounts are by judgement.

**Tuning.** Each tongue is filed sharp so it sounds in tune at 600 Pa
(`Tuning.h`, generated). *Unevenness* adds each reed's own error, from a fixed
seed; at its default 2.4 cents rms.

## 5. The fan (`src/Fan.h`)

*Vox Humana* is a cardboard paddle turned by an air motor in front of the cells
(KB §2.5). Its speed is simulated: a push that goes as the motor's airflow, drag
as speed squared, rubbing bearings; pushed in, a brake and a weight that parks it
edge-on. At 600 Pa it gives 5.25 beats a second, two a turn, like the one rebuilt
paddle on record. It gives 4.3 at 300 Pa and 5.9 at 900: at most 1.41 times the
speed for twice the air. It takes about 2.3 s to get going and 1 to 3 to stop. A
stop drawn half way gives 3.4; under about an eighth it doesn't turn. *Beats* goes up to
20, faster than any we know of; above 5.25 the motor, brake and weight grow with it, so it
starts and stops as quickly.

What it covers loses mostly highs and a little level. At the default depth, treble
above 2 kHz swings about 7 dB and the lows about 3. **The depth is by ear:** nothing
measured says how deep a real one is. So are the card's warp (treble and bass
lag each other a little) and its smaller reach in the bass.

It acts on what leaves the cells, not on the wind, so pitch stays put. It uses
up to 0.4 L/s of wind (a guess), and makes no sound of its own yet.

## 6. The wind (`src/Wind.h`)

    reservoir:  C dp/dt = feet - reeds - fan - leaks - safety valve
    trunk:      L dq/dt = p - chest - R q          chest:  Cc dpc/dt = q - reeds

Each reed's flow comes from the reed model: 20 to 1,100 mL/s at 600 Pa, so a
four-part chord on two sets takes about 1.5 L/s. That is why nothing about the sag
is drawn by hand.

| | Value | From |
|---|---|---|
| Reservoir | 24 L over 250-950 Pa (34 mL/Pa); under 250 it hangs open and holds nothing | size and pressure as KB §2.1, §6; the split is a guess |
| A full stroke | 6 L | a sound reservoir takes four or fewer; ours five, as the feet fight the wind |
| Leaks | 0.13 L/s | several minutes to reopen; ours three |
| Safety valve | opens at 930 Pa | the top of the KB's range |
| Trunk and chest | 15 cm², 15 L | guesses: they lose 13 Pa per L/s |

**The automatic player** aims for the *Pumping* pressure, from 0 to 900 Pa. A good
one, it treads harder as a chord lands (within about an eighth of a second), one
foot after the other, and can't move more than about 10 L/s. A four-part chord
dips about 5 Pa; ten notes on every set sink to about 450 Pa and stay there (each
reed about 1.5 dB softer).

Asked for less wind, it also eases the safety valve open, so the organ fades in
about a second. That is **a liberty**, for the sake of playing: real feet can only
stop and wait, which takes ten seconds or more from a full reservoir.

**Direct Wind** shuts the reservoir off (a "ventil", KB §2.1), leaving 3 mL/Pa. The
wind then answers in about a tenth of a second going up; going down it has to wait
for the reeds to use it.

**By foot:** automatic pumping off, then the page's treadles, the left and right
arrows, or CC 67 and 64 (soft and sustain pedals). *Treading Speed* is a foot's
speed in full strokes a minute with no wind to push against; it comes back up
twice as fast. 36 a minute, in turn, holds a four-part chord.

The *Left* and *Right* treadle controls say how far down each foot is held, so they can
be modulated; the foot goes there at the treading speed and no faster. Pumping is what
moves it: held still, at any depth, it draws nothing. Moved this way they're heard only while
you play, as the automatic player's are.

`reed_lab wind` checks all of this. The player's habits are judgement: nothing
measured describes how someone pumps.

## 7. Couplers and Grand Organ

**A coupler** is a lever from each key to the *pallet* an octave away: down from the
keys below middle C, up from middle C (KB §2.2). It doesn't move the other key, so
it never chains, and a note held by both its key and a coupler is one pallet: the
reeds sound once. At the ends of the keyboard there is nothing to couple to. The
renders are identical to playing the extra notes by hand. The coupled reeds draw
their own wind.

**Grand Organ** lifts every mute as far as its slider goes, unless a stop is already
drawn further. Part way it's a crescendo, since barely open reeds don't speak yet.
It leaves the couplers and the Vox Humana alone. The real lever springs back; here
it stays where it's put, except on a pedal (CC 66).

**Stop volumes** (-24 to +12 dB) are not an organ's. They scale what a stop's reeds
send out and leave their wind, pitch and tone alone; the hiss goes with them. Like the
stops, each note can have its own.

## 8. Cells, swell and case (`src/Case.h`)

**Cells.** Each reed sits in a short tube, closed behind it and open in front, which
adds 6 dB around its own quarter-wave pitch: 1.1 kHz at F1, about 2 kHz at C4, 3.4
kHz at F6. Lengths follow real tongues (KB §2.4) plus the frame. Fuller stops have
longer cells, the Vox Jubilante shorter. How strongly a cell rings is a guess.

**Flutes.** The treble Melodia (30 reeds) and the Bourdon 16' (61) are flute stops (KB
§2.3; Milne's typical organ has both). Wide, curved, twisted tongues alone sounded
almost like the Diapason, so each speaks into a wooden *qualifying tube* instead of a
plain cell, as builders did to take off the metallic edge. It's a low-pass at 1.7 to 1.9
times the note that lets some edge by; harmonics 4 to 16 come out 11 to 25 dB lower
than the Diapason's at C4. One tube per reed and its strength are our choices: real ones
served two to six reeds. The bass Melodia is unchanged, and the Diapason continues its row.

**Swell.** Two lids, split at middle C. Shut, thin wood and gaps let lows through and
stop most highs. From shut to open is 6 dB, and about 14 dB above 2 kHz: modest, as
Milne says real ones are (KB §2.5). *I* and *II Forte* hold the bass and treble lids
open.

**Case.** The standing waves of a box 115 x 28 x 38 cm, the space round the reeds and
keys, up to 1.7 kHz, and three panel resonances. Each quarter of the keyboard sits
at its own place in them, so notes differ: within about 3 dB at the default. A
gentle roll-off above 5 kHz stands for cloth, felt and sound that comes out from
under the hands. The dimensions are typical ones, not a particular organ's, and the
damping is a guess: no open measurement of a reed organ's case exists.

## 9. Voicing

Controls for what a voicer settled and nobody has written down. As they come they
change nothing, bit for bit.

**Why not the reeds themselves.** Measured on every fifth reed: a softer or closer fit
(0.4 to 2 times) moves harmonics 6-12 by under 2 dB, and doubling the bend by 1 to 5,
unevenly, while reeds slow down and drift. So the reeds stay, and a filter after each
one splits off its upper harmonics (two poles, from twice its pitch plus 300 Hz).

- **Brightness:** those harmonics' level, 12 dB down to 12 up. Going up, the corner
  climbs too, or it would only be louder. The tone's centre moves by 0.5 to 2 times in the bass and
  0.8 to 1.2 at the top; loudness is held to about 1 dB (2 at the very top). Each note can have
  its own.
- **Bloom:** they wait for the tongue. Their level follows the fourth power of its
  swing against its full swing at 600 Pa (`kSwing`, from `reed_lab tune`). As
  the fundamental comes up, and 20 and 40 ms later, the harmonium's harmonics 6-12 are 20, 11 and
  5 dB down. Ours are 11, 6 and 3 without Bloom, 19, 9 and 4 at a quarter, 24, 20 and 15 at full:
  a quarter is the closest (`calibration/onset.py`). Less wind darkens
  the tone as well. The law is ours; only its result is fitted.
- **Release:** the pallet's travel, 10 to 500 ms (45).
- **Ring On:** the shut-in reed's ring, from a third to three times as long and from
  silent to twice as loud. A long one is also faded out, since leaking air would keep it
  going at -74 dB.
- **Cell Ring:** the cells' resonance, from none to 12 dB more. Not the flutes' tubes.

### Level and touch

How hard a key is pressed doesn't change a reed organ's loudness: the stops, swell and wind do.
**Touch Volume** (`key.volume`, 0 by default) adds what the real one lacks. A note's level is
multiplied by (velocity / 127) ^ (2 x Touch Volume), never below -40 dB, so the hardest touch is
always full and the knob only makes notes softer. At 0.5, velocity 64 is 6 dB down; at 1, 12 dB.
Coupled notes follow the key that was played. It is a choice, not a measurement. The
Expression presets use 0.4-0.6.

The whole output is halved (`kOutput`, -6 dB) after the case, so nothing inside the model
changes. Before that, Grand Organ with both couplers, the swell open and extra wind peaked up to
3 dB over full scale, held back only by synthkit's limiter; it now peaks at about -3 dBFS. In the
presets, ten notes at the hardest touch peak at -6 or less (`tools/measure/loudness.py`). Reeds'
peaks often coincide, so peaks stand 10-15 dB above the average level. Every stop volume
raised to +12 dB with all of that still reaches the limiter.

## 10. Age

The faults are Milne's and today's restorers' (KB §2.7); nobody has measured them, so
every amount is judgement. All are off as it comes, and then change nothing, bit for
bit. Which reeds suffer is drawn once (`wear`, in `prepare`), so an organ keeps its bad
notes. *Age* adds to each of the five.

- **Dirt:** weight and drag on the tongue: at full, a typical small reed has 1.4 times the mass and
  1.7 times the damping, so slow and soft speech comes out of the reed itself. Flatness
  is added on top, up to some tens of cents, since dust stops the small reeds first. Even
  the dirtiest (twice the mass, 2.7 times the damping) still speaks at 420 Pa.
- **Leaks:** air lost through the cloth, less air moved by each stroke, and a smaller
  reserve. The automatic player doesn't allow for it, so at full one note loses 3 dB and
  a big chord 10. By foot, the wind is gone two seconds after the last stroke.
- **Buzz:** up to nearly half of each row. When such a tongue passes through its slot it
  usually strikes: a 2 ms ring at 1.4 to 5 kHz, harder the wider it swings. A sound added to
  the note, not a contact in the reed's own motion.
- **Bleed:** up to seven cells in ten have a cracked wall, and a crack lets a sounding
  neighbour's air lift that reed's pallet part way. It speaks by itself, late and flat,
  mostly 8 to 15 dB down at full.
- **Creaks:** trains of slips knocking iron (520 to 1000 a second, a squeal) or wood (34 falling
  to 19, a creak) as a foot lands, and louder keys and pallets.

Buzz, Bleed and Creaks were first set 15 to 30 dB under the note, and couldn't be heard in
playing. They're now set by how far they stand above what the music masks.

Left out: stuck notes ("cyphers"), which would never stop; verdigris and cracked tongues.

## 11. Noises (`src/Noises.h`)

| | What | Level |
|---|---|---|
| Air | hiss at each quarter's reeds, in time with their puffs | **measured** (`calibration/hiss.py`): 50, 49, 58 and 71 dB under the note in the octaves from 700 Hz; a recorded harmonium has 50, 55, 54 and 71, each note up to about 8 either way |
| Breath | a puff as a pallet cracks open, before the reed swings; gone in about 0.1 s | set so the hiss leads the note at the harmonium's level: about 57 dB under it, 60 ms ahead |
| Keys and stops | a key landing on felt, a pallet sprung shut, a mute pulled or snapped down | by judgement |
| Pedals | footfalls, and air leaving the feeders | by judgement |

A knock is a short push and a grain of noise, put into the case where it happens, so
it rings there. The automatic player's feet are heard only while reeds are using
wind; resting, it tops up the leaks in silence. A stop that a patch sets while
loading makes no noise. Each control is off at zero and 12 dB up at full.

## 12. Arpeggiator, sequencer and modulation

The kit's, not an organ's. It shapes voices, and ours are silent, so each voice tells
the reeds what would have been done to it (`KeyVoice::render`): pitch, level, and the
stops as that note has them. Off, the sound is unchanged to the last bit.

- **One pitch is one key.** Overlapping notes hold it down; it's struck again only
  once it has come up.
- **Per note:** the stops and their volumes, Grand Organ, Touch Volume, Brightness, Scoop, and
  Vibrato's width, rate, delay and colour; and the kit's `sk.level`, `sk.pitch` and `sk.a4` (Tune).
  Everything else is shared, so per-note sources don't move it.
- **Pan** (`sk.pan`) is the kit's, at the output. It places single notes by panning their
  voices, and ours are silent, so only shared sources move it.
- **Note envelope:** off by default. It fades the reed under an open pallet; a release
  over 60 ms also lets the pallet down that slowly.
- **Phrase envelope:** followed here (`Phrase`), since the kit's shapes only voices and
  leaves the last note's end to the end of its step. The sequencer has one for all
  keys, where the kit's has one each.
- The right treadle is CC 64, which the kit would take as holding the arpeggiator's
  keys; it isn't passed on while that plays.

## 13. Expression (`src/Sing.h`)

Singing gestures, not an organ's, taken from [Parlour](https://github.com/10d6/parlour)
(its `docs/decisions.md`, D28 and D29, has the reasoning). Off, nothing changes, bit for
bit. They retune the tongues themselves while they sound, so the reeds slide.

- **Scoop:** a note starts up to 200 cents low and lands exactly, by *Ease in* (1-x)²,
  *S-curve* or *Late snap* 1-x³. It takes the set time, or about 20 swings of the reed
  if that's longer (at most 0.2 s). If a higher key follows within 35 ms, the two are a
  chord and the lower one slides home in 15 ms.
- **Vibrato:** waits from the landing, then grows along an S. *Natural* starts it up to 20 %
  slow and lets its rate wander 8 % and its width 25 %, all notes together. *Colour*
  moves the upper harmonics 4.5 dB each way with the pitch. With *Top voice*, a new top
  note silences the old one's in about 150 ms.
- **Measured** at A4 or A3, ±40 cents: 5.49 Hz for 5.5 set; inner notes and the finished scoop
  within 2 cents; colour at full, a 9-10 dB flicker above 2 kHz (Parlour: 9.5).
- Unlike Parlour, the mod wheel stays on Pumping, and Delay is reached by modulation or
  MIDI learn. Scoop, width, rate, delay and colour can differ from note to note.

## 14. Known limits

- **Attacks are a little slow** at an ordinary touch: 23 cycles against the harmonium's 17 (§4).
- **It starts on too little wind:** the published reed sounds at 100 Pa; measured
  reeds need about 200.
- **Bass gets no louder above 600 Pa,** and the Dolce's falls 1 to 2 dB. Real
  reeds level off too, but this isn't checked.
- **The sub-bass follows the wind:** its lowest note moves about 50 cents from
  400 to 900 Pa.
- **Wind moves pitch very little above C4** (under 2 cents). Milne heard no
  change; the harmonium shows a few cents.
- **Barely drawn stops go too flat:** A4 is 47 cents flat at 0.3 and two semitones at 0.2, 23 dB
  down, where a published model's partly closed pallet gives about 40 (KB §5). From about 0.15 down the reed doesn't
  speak. *Grand Organ* passes through this on its way up. It came with the cubed pallet opening (§2).
- **The case, the cells' strength and the knocks are by judgement,** and the room is
  synthkit's. The fan makes no sound of its own.
- **The room keeps a browser busy after the last note:** about a tenth of a core, from
  denormals inside synthkit's reverb. It also makes ready every space it has, some
  6 MB, for the one used here. Both are the kit's to change.
- **Tone is unverified.** Nothing measured says how bright an American organ's
  reeds are; that needs a recording.

## 15. Tried, not kept

- The KB's reed sizes (its §2.4): the lowest F and the top octave never spoke.
- A scale designed for 24-cycle attacks: half as quick as the harmonium.
- A pallet opening in a straight line: clicks on release.
- Five times every stop's own curve: more bloom, but the Dolce lost 10 dB at 1-2 kHz.
- Shut pallets leaking 0.4 %: a tone at -45 dB that ended in a click.
- A fan stopped by friction alone: at some moments it parked flat across the
  reeds and left them muffled. `reed_lab fan` lets go at 400 different moments.
- Letting the room's reverb stop while nothing feeds it: it came back slightly
  different (up to 0.02 of full scale) after a pause.
