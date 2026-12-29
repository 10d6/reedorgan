# How the sound is made

KB = the [reed organ knowledge base](https://github.com/10d6/instrument-research/blob/main/docs/free_reeds/reed_organ_physical_modeling_kb.md).

## 1. The parts

Keys and stops → how far each reed's pallet is lifted → **226 reeds on one wind
pressure** → four groups across the keyboard, filtered down to the output rate →
fan, swell and room. The wind is a fixed pressure (the *Wind* control) until stage 3.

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
Diapason is 1.6 dB softer and 5 cents flat half drawn, and 8 dB softer at 0.3.

## 3. The solver (`src/reed/ReedBank.h`)

Four times the output rate (twice above 50 kHz). Each step turns the tongue
exactly as a damped oscillator and solves the flow as a quadratic: no iteration,
stable at any gap. Four reeds at a time; only sounding reeds take a slot.

Against Runge-Kutta in double precision (`reed_lab solver`): within 0.02 cents,
0.03 dB in level and 0.25 dB in the second harmonic, from F0 to F7. Aliasing
below 16 kHz is about -77 dB. Cost on a 2.1 GHz Xeon: about 3 % of a core for 24
reeds and a quarter of a core for all 226.

## 4. The reeds (`src/reed/Scale.h`)

`design.cpp` searched at 29 pitches for sizes that speak at 400, 600 and 900 Pa
in about 15 cycles, preferring Milne's sizes. The scale is smooth curves through
those. All 226 speak (`reed_lab scale`).

| | F1 | C4 | F6 |
|---|---|---|---|
| Tongue length | 81 mm | 21 mm | 5.7 mm |
| Fit, each side | 0.08 mm | 0.04 mm | 0.014 mm |

These are *effective* sizes: what this simple model needs to behave like a reed.
The top reeds come out shorter and closer-fitting than real ones. Bass tongues are
up to 3 times heavier than plain brass (11 in the sub-bass); real ones are loaded.

**Attack.** The first scale built up at 0.10 per cycle; a real harmonium does
0.19 (`calibration/`), and Milne says American reeds are quicker still. This one
does 0.14-0.22 and takes 17-22 cycles from -30 to -5 dB (harmonium: 17).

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
stop drawn half way gives 3.4; under about an eighth it doesn't turn.

What it covers loses mostly highs and a little level. At the default depth, treble
above 2 kHz swings about 7 dB and the lows about 3. **The depth is by ear:** nothing
measured says how deep a real one is. So are the card's warp (treble and bass
lag each other a little) and its smaller reach in the bass.

It acts on what leaves the cells, not on the wind, so pitch stays put. It doesn't
yet use up wind (stage 3) or make a sound of its own.

## 6. Known limits

- **It starts on too little wind:** the published reed sounds at 100 Pa; measured
  reeds need about 200.
- **Bass gets no louder above 600 Pa,** and the Dolce's falls about 1 dB. Real
  reeds level off too, but this isn't checked.
- **The sub-bass follows the wind:** its lowest note moves about 50 cents from
  400 to 900 Pa.
- **Wind moves pitch very little above C4** (under 2 cents). Milne heard no
  change; the harmonium shows a few cents.
- **Barely drawn stops go the wrong way:** below about a third the pitch comes back
  up (A4: 2 cents sharp at 0.3, 7 at 0.2), where a real mute should keep
  flattening. At 0.1 the reed doesn't speak.
- **Stand-ins:** the swell is a low-pass and a level, the room is synthkit's.
  There's no case, no air noise and no action noise yet.
- **Tone is unverified.** Nothing measured says how bright an American organ's
  reeds are; that needs a recording.

## 7. Tried, not kept

- The KB's reed sizes (its §2.4): the lowest F and the top octave never spoke.
- A scale designed for 24-cycle attacks: half as quick as the harmonium.
- A pallet opening in a straight line: clicks on release.
- Shut pallets leaking 0.4 %: a tone at -45 dB that ended in a click.
- A fan stopped by friction alone: at some moments it parked flat across the
  reeds and left them muffled. `reed_lab fan` lets go at 400 different moments.
