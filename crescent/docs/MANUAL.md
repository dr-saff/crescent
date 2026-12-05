# Crescent User Manual

Crescent is a modal polyphonic synthesizer firmware for the M-VAVE FM-1. Each panel button opens one dedicated
screen with live visualizations and four always-visible performance dials (`K1`–`K4`).

![Crescent Home screen](img/screen.png)

## Navigation & Core Controls

| Control | Role |
| --- | --- |
| **Screen buttons** (`HOME`, `SEQ`, `ARP`, `SEL`, `ENV`, `EDIT`, `LFO`, `FX`, `GLO`) | Switch screens (the active screen's button stays lit bright) |
| **`PRESET`** | Pick the active screen's mode or engine from a full-height menu |
| **`K1`–`K4`** | Main performance knobs for the current screen |
| **`SELECT`** | Hidden secondary dial (routing, mix, length, envelope shape) — appears top-left while turning |
| **`ALGORITHM`** | Hidden character dial (Distort mode, Cloudy/Beady Pitch `-24..+24 st`, LFO Steps cursor) — appears top-left while turning |
| **`OCT-` / `OCT+`** (single tap) | Shift keyboard octave (`-3..+3`, acts on release; visual feedback on the keys) |
| **`OCT-` + `OCT+` together** | Toggle **FX Freeze** without changing octave (lights both OCT LEDs while frozen) |
| **`PLAY`** | Stops the arpeggiator and releases all held/latched notes & voices (toggles transport in `STEP` mode) |
| **`REC`** | Toggle live step recording (in `STEP` mode) |
| **`SAVE`** | Save patch + ARP settings to flash (pulses slowly whenever the patch has unsaved edits) |

---

## Screens

### HOME — Global Cloudy Reverb
Dedicated full-control stereo Cloudy Reverb running after whichever master FX is active: `SELECT` sets `MIX` (0% bypasses reverb for zero CPU), `K1` `DECAY`, `K2` `LO DAMP`, `K3` `HI DAMP`, and `K4` `WIDTH`, with a live acoustic-ring visualization.

### SEL — Oscillators (25 Engines)
![Plaity Swarm oscillator](img/plaity.png)

- **24 Plaity engines** (labeled `PLAITY` under the title): `VIRT AN`, `WAVSHP`, `FM`, `GRAIN`, `WAVTBL`, `STRING`,
  `SWARM`, `MODAL`, `ADDITIVE`, `CHORD`, `NOISE`, `PARTICLE`, `BASS DR`, `SNARE`, `HI-HAT`, `SPEECH`, `VA VCF`,
  `PH DIST`, `TERRAIN`, `STR MCH`, `CHIPTUNE`, `SIX-OP 1`, `SIX-OP 2`, `SIX-OP 3`. `K1`–`K3` control Timbre, Morph,
  Harmonics; `K4` blends the engine's `AUX` output.
- **`SAMPLER`:** Flash-backed multi-sample oscillator (`SELECT` picks instrument; `K1`–`K4` set Start, Loop Start,
  Loop End, Crossfade). Custom banks can be created and uploaded with the Web Sample Bank Manager (`web/sampler/`).

### ENV — Amplifier & Filter Envelope
`K1`–`K4` set Attack, Decay, Sustain, Release; `SELECT` continuously morphs curve shape from exponential through
linear to logarithmic.

### EDIT — 6-Mode Filter
`PRESET` picks `LP 12`, `LP 24`, `BP 12`, `HP 12`, `NOTCH`, or `COMB`. `K1` Cutoff, `K2` Resonance, `K3` Drive,
`K4` Key Tracking; `SELECT` sets Filter Envelope Amount.

### LFO — 6-Shape Modulator
`PRESET` picks `TRI`, `SQUARE`, `TURING`, `MARBLY`, `ASR`, or `STEPS`. `SELECT` picks destination (35 destinations across Oscillator, Filter, Envelope, Master FX, Global Reverb, Arp/Drone, and Step Sequencer); `K4` sets Depth. On `STEPS`, `ALGORITHM` picks the step and `K2` sets its level.

### ARP — Generative Arpeggiators & Drone
![Raintree arpeggiator](img/raintree.png)
![Turing arpeggiator](img/turing.png)
![Marbly arpeggiator](img/marbly.png)

Switching between active Arp modes preserves your currently held/latched notes; `SELECT` consistently controls `LENGTH` across every pattern mode (`TURING`, `MARBLY`, `DRONE`, and `SEQ STEP`).

- **`ARP`:** Classic arpeggiator (`K1` Subdiv, `K2` Octaves, `K3` Gate, `K4` Direction, `SELECT` Hold).
- **`TURING`:** Mutating shift-register sequencer (`SELECT` Length, `K1` Prob, `K2` Accent, `K3` Legato, `K4` Range).
- **`RAINTREE`:** Space-colonization branching tree arpeggiator (`K1` Speed, `K2` Centre, `K3` Spread, `K4` Bend, `SELECT` Topology).
- **`MARBLY`:** Deja Vu cluster gates + Beta pitch shaper (`SELECT` Length, `K1` Gates, `K2` Deja Vu with `LOCK` notch, `K3` Bias, `K4` Spread).
- **`DRONE`:** Latches the latest held note/chord (up to 4 notes in Poly, 3 on capped engines) and runs a second Marbly modulator (`SELECT` Length, `K1` Rate, `K2` Deja Vu, `K3` Dest, `K4` Depth).

### SEQ — Keys & Step Sequencer
`PRESET` switches between `KEYS` (`K4` Chord Hold) and `STEP` (16-step polyphonic chord sequencer: `SELECT` Length,
`K1` Step cursor, `K2` Rate, `REC` live record, `PLAY` transport).

### FX — Dual-Core Stereo Master Effects
![Cloudy Granular FX](img/cloudy_granular.png)
![Cloudy Spectral FX](img/cloudy_spectral.png)
![Beady FX](img/beady.png)

`SELECT` is `MIX` on every FX. On all 4 **Cloudy** modes and **Beady**, `ALGORITHM` controls **`PITCH` (`-24..+24 st`)**
and pressing **`OCT-` + `OCT+` together** toggles **`FREEZE`**.

- **`DISTORT`:** 6 modes on `ALGORITHM` (`S-CURVE`, `HARD CLIP`, `FOLDBACK`, `TRI CLIP`, `SHRED`, `BITCRUSH`).
- **`CLOUDY GRANULAR`:** 8-grain overlap-add texture granulator (`POSITION`, `SIZE`, `DENSITY`, `TEXTURE` with diffuser past 75%).
- **`CLOUDY STRETCH`:** WSOLA pitch-shifter / time-stretcher (`POSITION`, `SIZE`, `FEEDBACK`, `TEXTURE`).
- **`CLOUDY LOOPING DELAY`:** Variable-speed tape & pitch-shifted delay (`TIME`, `SIZE`, `FEEDBACK`, `TEXTURE`); when frozen, turns into a seamless crossfaded micro-looper (`START`, `LENGTH`, `PITCH`).
- **`CLOUDY SPECTRAL`:** 22.05 kHz 1024-pt pipelined STFT phase vocoder (`POSITION` across 6 spectral textures, `WARP`, `DENSITY`, `TEXTURE` bin quantization/filtering).
- **`BEADY`:** Granular delay (`TIME`, `SIZE`, `DENSITY`, `FEEDBACK`; turn `SIZE` fully clockwise for pure tape delay).
- **`PING PONG`:** Tempo-synced stereo ping-pong delay (`TIME`, `FEEDBACK`, `TONE`, `WIDTH`).

### GLO — Global Settings & Performance Monitor
`PRESET` moves the cursor; `SELECT` or `K4` edits `TEMPO`, `VOICES` (`POLY x4`, `MONO`, `UNISON x2`, `UNISON x3`),
`CLOCK`, `MIDI CH`, `PANIC` (silences all voices & clears latched notes), `PERF` (live dual-core CPU, Peak, Late blocks, Voices/FX split — turn `SELECT`/`K4` to reset Peak), and `ABOUT`.

---

## MIDI Control

Crescent supports full external control of notes, parameters, oscillator engines, and transport over USB MIDI and TRS MIDI. See the **[MIDI Reference](MIDI.md)** for the complete CC, Program Change, and Transport tables.

---

## Rescue Mode

If an update ever fails or locks up, **hold `OCT-` while switching the FM-1 on** to boot into update-only mode,
then re-flash from the web installer or `tools/fm1_install.py`.
