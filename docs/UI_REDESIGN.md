# UI redesign: PRESET picks, SELECT and ALGORITHM hide (proposal, not built)

Status: proposed 2026-11-27. Built so far: **PRESET picks each screen's type** (the old ALGORITHM menus, moved
as they were), and **SELECT and ALGORITHM hidden**: each dial shows top left only while turned (1.5 s,
the last one turned; ALGORITHM's shows "-", nothing on it yet), and every visualization takes the whole area above
K1-K4, centred, under the title. K1-K4 and SELECT's roles unchanged. The user asked for
it: more controls per screen, and a minimal screen. Pick up from "Open questions" below.

## The idea

- **PRESET** takes over what ALGORITHM does today: it picks the screen's type from a menu.
- That frees **ALGORITHM** to be a parameter on every screen.
- **SELECT** and **ALGORITHM** are hidden. Each appears top left only while it's being turned (a dial with its
  name and value, in the spot SELECT's dial has today), and goes ~1.5 s after the last turn. They hold settings
  that are not changed often or played live: routing, mix, lengths, a type's secondary setting.
- **K1-K4** stay as they are: always on screen, the performance controls.
- The top-left corner is empty the rest of the time, so the visualizations get the whole upper area.

## Four controls, four jobs

| Control | Job | How it shows |
|---|---|---|
| PRESET | **What** the screen is: its type, from a menu | The full-height list while turning, then the name top right (the old "ALGORITHM always picks from a menu" rule moves here) |
| K1-K4 | **Playing**: what you reach for mid-performance | Always on screen |
| SELECT | **Where / how much**: routing, mix, amount, length | A dial top left while turning, then hidden |
| ALGORITHM | **Character**: the type's secondary setting | The same spot top left while turning |

On HOME, which has no type, PRESET picks the saved sound: real presets keep a home. On every screen PRESET picks
what the screen is; on HOME, what the whole synth is.

## Screen by screen

*(new)* marks a feature that doesn't exist yet: to be added one at a time after the remap.

### SEQ (PRESET: KEYS / STEP)

- KEYS: K4 HOLD, as now.
- STEP:
  - K1 LENGTH, K2 RATE, K3 GATE *(new: how much of each step the chord is held)*, K4 SWING *(new)*.
  - SELECT moves the step cursor. It shows on the grid, so it needs no popup.
  - ALGORITHM DIRECTION *(new)*: forward, backward, ping-pong, random.

### ARP (PRESET: OFF / ARP / TURING / MARBLY / RAINTREE / DRONE)

- ARP: K1 RATE, K2 OCTAVES, K3 GATE, K4 DIRECTION. SELECT HOLD. ALGORITHM SWING *(new)*.
- TURING: K1 PROB, K2 RANGE, K3 ACCENT, K4 LEGATO. SELECT LENGTH. ALGORITHM RATE (1/16 .. 1 bar): the
  "TURING-8th" variant, without a second algorithm.
- MARBLY: K1 RATE, K2 DEJA VU, K3 SPREAD, K4 BIAS. SELECT LENGTH. ALGORITHM JITTER *(new: timing
  looseness, strict grid to drunk)*; or STEPS (how firmly notes snap to the held chord).
- DRONE (added after this proposal): K1 RATE, K2 DEJA VU, K3 LENGTH, K4 DEPTH, SELECT DEST already; ALGORITHM
  could take SMOOTH (steps to glides) or its own second destination.
- RAINTREE: K1 SPEED, K2 CENTRE, K3 SPREAD, K4 BEND. SELECT TREE. ALGORITHM GROW: each click grows a new tree
  of the same type from a fresh seed.

### SEL (PRESET: the oscillator)

- K1-K3 the engine's parameters, K4 AUX on the Plaity engines.
- SELECT TUNE *(new: +-12 semitones)*.
- ALGORITHM GLIDE *(new: portamento time)*; matters most in MONO and UNISON.

### ENV (PRESET: AMP / FILTER *(new: a separate filter envelope; today the filter follows the amp one)*)

- K1-K4 ADSR.
- SELECT SHAPE (the curve).
- ALGORITHM: AMP RETRIGGER (on / legato); FILTER AMOUNT.

### EDIT, the filter (PRESET: the filter type: LP12, LP24, BP, HP, NOTCH, COMB)

- K1 CUT, K2 RES, K3 ENV AMT, K4 DRIVE. ENV AMT is a sweep you play: onto a knob.
- SELECT KEY tracking (a setup value).
- ALGORITHM ACCENT: how much an accent opens the filter (today fixed in voice.c: 2 octaves + 4 kHz, 4x drive).

### LFO (PRESET: the shape)

ALGORITHM is always the shape's setup value, which frees knobs:

- TRI / SQUARE: K1 RATE, K2 FADE *(new: fades in after a note starts)*. ALGORITHM RETRIG *(new: free, or
  restarted by each key)*.
- TURING: K1 PROB, K2 SLEW *(new: smooth to stepped)*, K3 RATE. ALGORITHM LENGTH.
- MARBLY: K1 RATE, K2 DEJA VU, K3 SPREAD (its own knob again, no longer riding on DEPTH). ALGORITHM LENGTH.
- ASR: K1 ATK, K2 SUS, K3 REL. ALGORITHM SLOPE (back).
- Every shape: K4 DEPTH, SELECT DEST.

### FX (PRESET: DISTORT / REVERB / CLOUDY GRANULAR / CLOUDY STRETCH / CLOUDY LOOPING DELAY / CLOUDY SPECTRAL / BEADY / PING PONG; SELECT is MIX on every one)

- **CLOUDY GRANULAR:** K1 POSITION, K2 SIZE, K3 DENSITY, K4 TEXTURE. ALGORITHM PITCH (+-2 octaves, in semitones). OCT- + OCT+ chord toggles FREEZE.
- **CLOUDY STRETCH:** K1 POSITION, K2 SIZE, K3 FEEDBACK, K4 TEXTURE (LP/HP + diffuser). ALGORITHM PITCH. OCT- + OCT+ chord toggles FREEZE.
- **CLOUDY LOOPING DELAY:** K1 TIME (START when frozen), K2 SIZE (LENGTH when frozen), K3 FEEDBACK, K4 TEXTURE. ALGORITHM PITCH. OCT- + OCT+ chord toggles FREEZE.
- **CLOUDY SPECTRAL:** K1 POSITION (6 spectral textures), K2 WARP, K3 DENSITY, K4 TEXTURE (quantize/filter). ALGORITHM PITCH. OCT- + OCT+ chord toggles FREEZE.
- **BEADY:** K1 TIME, K2 SIZE (DELAY at max), K3 DENSITY, K4 FEEDBACK. ALGORITHM PITCH. OCT- + OCT+ chord toggles FREEZE.
- **REVERB:** K1 DECAY, K2 HI DAMP, K3 LO DAMP, K4 WIDTH.
- **DISTORT:** K1 DRIVE (RATE on Bitcrush), K2 LEVEL, K3 TONE (BITS on Bitcrush), K4 TONE (Bitcrush). ALGORITHM selects the 6 curves.

### GLO

One list of every setting with its value: PRESET moves the cursor, SELECT edits.

## Open questions

1. **Hidden values can surprise.** An LFO quietly on the cutoff, or MIX at 0, gives no hint on screen. Proposal:
   a short line under the title top right for routing and mix values only ("-> CUTOFF" on LFO, "MIX 40%" on FX).
   Yes / no / which screens?
2. **ALGORITHM stops being a menu.** The rule "ALGORITHM always picks from a menu" (CLAUDE.md) moves to PRESET;
   ALGORITHM becomes a plain stepped or continuous value. OK?
3. **The popup:** only the control being turned (proposed), or both SELECT and ALGORITHM together? How long
   does it stay (1.5 s proposed)?
4. **Real presets on HOME's PRESET:** how many slots? Does SAVE write to the slot shown?
5. **MARBLY's ALGORITHM:** JITTER or STEPS?
6. **CLOUDY FREEZE and PITCH (resolved):** FREEZE is toggled by pressing OCT- and OCT+ together (suppressing octave shifts), and ALGORITHM controls PITCH (-24..+24 st) across all 4 Cloudy modes and Beady — no shift button needed.
7. **ENV FILTER:** is a second envelope worth its cost (an envelope per voice, per sample; the voices are the
   first core's whole load now, 50-70 %)?
8. **The order of work.** First the remap alone (mechanical: input, drawing, tests, docs move together), then
   the *(new)* items one at a time, cheapest first: GROW, SWING, PITCH, SLOPE, RETRIG; then the bigger ones:
   the FILTER envelope, the filter types.
9. **SAVE:** the remap moves values between controls, not storage; the saved patch and ARP objects keep their
   layout. New features (TUNE, GLIDE, SWING...) add fields: one more patch reset, or a new store object?
