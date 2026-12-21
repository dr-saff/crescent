# Crescent User Manual

Crescent is a modal polyphonic synthesizer firmware for the M-VAVE FM-1. Each panel button opens one dedicated
screen with live visualizations and four always-visible performance dials (`K1`–`K4`).

![Crescent Home screen](img/screen.png)

## Navigation & Core Controls

| Control | Role |
| --- | --- |
| **Screen buttons** (`HOME`, `SEQ`, `ARP`, `SEL`, `ENV`, `EDIT`, `LFO`, `FX`, `GLO`) | Switch screens (the active screen's button stays lit bright) |
| **`PRESET`** | Pick the active screen's mode or engine from an alphabetical full-height menu (`DISABLED`/`NONE` always at the top; first click opens the menu without changing selection) |
| **`K1`–`K4`** | Main performance knobs for the current screen |
| **`SELECT`** | Hidden secondary dial (routing, mix, length, envelope shape, or list menu) — appears top-left while turning |
| **`ALGORITHM`** | Hidden character dial (SEL sub-engine/model/sample/Body/Twist/Morph, ENV Portamento, Raintree topology, Marbly Note Length, STEP per-step `PROB`, Costeria `Y TGT`, Distort mode, Reverb/Ping Pong Width, Tape Delay Tone, Ring Mod Free/Track, Ringy/Dryads/Tryads FX model/Morph, Cloudy/Beady Pitch `-24..+24 st`, LFO Sync/Free/Length) — appears top-left while turning |
| **`OCT-` / `OCT+`** (single tap) | Shift keyboard octave (`-3..+3`, acts on release; visual feedback on the keys) |
| **`OCT-` + `OCT+` together** | Toggle **FX Freeze / Cycle** strictly for the currently displayed freeze-capable FX screen (`FX` or `HOME`) without changing octave (or press `FX` / `HOME` again while already on that screen); both OCT LEDs light only while viewing that frozen FX screen so octave +/- stays readable everywhere else. On `SEQ STEP`, clears all parameter locks on the current step |
| **`PLAY`** | Stops the arpeggiator and releases all held/latched notes & voices (toggles transport in `STEP` and `PARCH` modes) |
| **`REC`** | Toggle recording in `STEP` (step record) and `PARCH` (live unquantized overdub) modes — LED off when off, full red when recording |
| **`SAVE`** (short tap) | Open the **`PRESETS`** screen (`00 INIT PATCH` + 64 OTA-safe user slots); while on `PRESETS`, store / confirm |
| **`SAVE`** (hold `≥ 450 ms`) | Glitch-free **Quick-Save** Working Patch + globals to flash (zero sector erases, no audio blip) |
| **`HOME` + `SAVE`** | **Quick-Restore** from last Quick-Save / loaded preset without leaving your current screen; a **2nd `HOME` + `SAVE`** toggles **Undo Reload** |

---

## Screens

### HOME — FX2 (Series / Parallel Stereo FX Slot, Defaults to Cloudy Reverb)
Full second stereo FX slot running after `FX` (FX1; routing configurable via `GLO → FX ROUTE`), defaulting to **Cloudy Reverb** (`SELECT` Mix, `K1` Decay, `K2` Lo Damp, `K3` Hi Damp, `K4` Diffuse, `ALGORITHM` Width). Turn `PRESET` to pick any algorithm from the alphabetical 14-mode FX suite — with **`NONE`** bypass at the top, **Beady**, **Cloudy**, **Distort**, **Dryads**, **Ping Pong**, **Ring Mod**, **Ringy**, **Tape Delay**, and **Tryads** — with `ALGORITHM` for sub-modes / Morph / Pitch (`-24..+24 st`) and `HOME` re-press or `OCT-` + `OCT+` for Freeze / Cycle. *(Cloudy Spectral and Ringy FX can run in either `FX` or `HOME`, one slot at a time — enabling classic **Plaity → Ringy → Cloudy** chains.)*

### SEL — Oscillators (7 Instruments, 30 Engines)
![Plaity Particle oscillator](img/plaity_particle.png)
![Ringy Modal resonator](img/ringy_modal.png)
![Rains oscillator](img/rains.png)
![Riftia oscillator](img/riftia.png)
![Dryads oscillator](img/dryads.png)
![Tryads oscillator](img/tryads.png)

`PRESET` picks the top-level instrument alphabetically (**`DRYADS`**, **`PLAITY`**, **`RAINS`**, **`RIFTIA`**, **`RINGY`**, **`SAMPLER`**, or **`TRYADS`**); `ALGORITHM` (`KA`) selects the model, engine, material morph, twist, or sample inside each instrument (remembering your last Plaity engine when switching between instruments):

- **`DRYADS`:** Two coupled physical-modeling resonators driven into mutual feedback and asymmetric analogue overdrive (*wild and hard to tame, embrace their energy*; capped to 3 voices). `K1` `COUPLE` (continuous mutual-feedback regimes: `SOLO` → `BLOOM` → `SURGE` → `CLASH` → `HOWL`), `K2` `DRIVE` (asymmetric triode + wavefold saturation: `CLEAN` → `GLOW` → `GRIT` → `FOLD` → `BURN`), `K3` `RATIO` (continuous frequency ratio between the two bodies), `K4` `FILTER` (in-loop bipolar tilt: `DEEP` → `WARM` → `OPEN` → `CRISP` → `GLASS`), `SELECT` `CYCLE` (continuous Larsen ↔ vactrol-sag oscillation), and `ALGORITHM` `MORPH` (15-stop continuous cross-material path across `WOOD`, `SKIN`, `METAL`, `REED`, and `TWIN-T`).
- **`PLAITY` (24 engines via `ALGORITHM`):** `ADDITIVE`, `BASS DR`, `CHIPTUNE`, `CHORD`, `FM`, `GRAIN`, `HI-HAT`,
  `MODAL`, `NOISE`, `PARTICLE`, `PH DIST`, `SIX-OP 1`, `SIX-OP 2`, `SIX-OP 3`, `SNARE`, `SPEECH`, `STR MCH`, `STRING`,
  `SWARM`, `TERRAIN`, `VA VCF`, `VIRT AN`, `WAVSHP`, `WAVTBL`. Each engine shows engine-specific parameter names, real
  musical units, named `K4` aux controls, and bespoke live visuals (toggleable via `GLO → VISUALS` `LIVE`/`WAVE`).
  `SPEECH` shows the spoken word as a live subtitle (`NUM` numbered `0/10`..`10/10`), `SIX-OP 1/2/3` show DX7 patch
  names over 16 star constellations, `VIRT AN` `K3` `DETUNE` includes symmetric sub-semitone stops (`±5c`, `±12c`,
  `±25c`, `±50c`) around `UNI`, and `CHIPTUNE` auto-clocks its internal 1/32 arp to the master BPM.
- **`RAINS`:** Stochastic multi-material droplet synthesizer (*shower drops on various materials — from cool drizzle to warm monsoon*; up to 4 voices). `K1` `TONE` (dark/pure ↔ bright/attack), `K2` `PITCH` (per-body pitch spread), `K3` `SCATR` (timbral/spatial scatter), `K4` `FLOW` (organic rain density), `SELECT` `ENV` (V-shaped envelope: `0%` long soft triangle swell → `50%` tight click → `100%` crisp percussive strike with full decay), and `ALGORITHM` `BODY` (continuous morph through `ICE`, `METAL`, `CRYSTAL`, `GLASS`, and `WOOD`).
- **`RIFTIA`:** 16-partial additive synthesizer with exotic tuning systems (*from the abyss to outer space*; up to 4 voices). `K1` `CENTR` (spectral focus), `K2` `SHAPE` (harmonic spread/tilt), `K3` `TUNING` (18 tuning systems: `12-TET`, `JUST`, `PYTHAG`, `MEANTN`, `MINOR`, `FIFTHS`, `WHOLE`, `DIMIN`, `CHROM`, `J.CHRM`, `GOURD`, `PELOG`, `SLENDRO`, `OASIS`, `BOHLEN`, `CHLADNI`, `PRIME`, `GOLDEN`), `K4` `DETUNE` (organic partial spread), `SELECT` `CARVE` (spectral comb peaks), and `ALGORITHM` `TWIST` (phase-warp → cross-FM → soft wavefold).
- **`RINGY`:** Physical-modeling resonator synth powered by Mutable Instruments Rings (`ALGORITHM` or `SELECT` picks
  `MODAL`, `SYMPATH`, `STRING`, or `FM VOICE`; `K1`–`K4` control Structure/Chord/Ratio, Brightness, Damping, and
  Position/Feedback; automatically capped to 3 voices to preserve DSP headroom). Following Mutable Instruments Rings, `DAMP`
  runs consistently across all four models from `0%` (short/heavily damped, full felt cushions) to `100%` (long/infinite ring, open strings).
- **`SAMPLER`:** Flash-backed multi-sample oscillator (`ALGORITHM` or `SELECT` opens the alphabetical fullscreen
  instrument list; `K1`–`K4` set Start, Loop Start, Loop End, Crossfade). Switching into `SAMPLER` automatically loads
  the active instrument's loop defaults while preserving your Plaity knob positions for when you switch back, and
  portamento selects keyzones from the target note. Build and flash custom `CRSB` sample banks from your browser using
  the **[Web Sample Bank Manager](https://dr-saff.github.io/crescent/sampler/)**.
- **`TRYADS`:** Three coupled physical-modeling resonators arranged in an equilateral feedback triangle with asymmetric analogue overdrive (capped to 3 voices). `K1` `COUPLE` (continuous 3-edge feedback topologies: `SOLO` → `BLOOM` → `SWIRL` → `TWIST` → `CLASH` → `STORM`), `K2` `DRIVE` (per-edge triode + wavefold drive: `CLEAN` → `SPARK` → `BITE` → `SNARL` → `BLAZE`), `K3` `RATIO` (11 harmonic & xenharmonic triad voicings: `SUB5`, `UNISN`, `MINOR`, `SUS4`, `LYDN`, `5THS`, `JUST7`, `DARK9`, `XENO`, `BELL`, `2OCT`), `K4` `FILTER` (3-edge spectral prism: `DEEP` → `PRISM` → `OPEN` → `GLEAM` → `GLASS`), `SELECT` `CYCLE` (3-phase vactrol-sag oscillation), and `ALGORITHM` `MORPH` (17-stop continuous 3-body cross-material path across `WOOD`, `SKIN`, `METAL`, `REED`, and `TWIN-T`).

### ENV — Amplifier/Filter Envelope, Vactrol Gate & Portamento
`PRESET` switches between **`ADSR`** and **`GATE`**:
- **`ADSR`:** `K1`–`K4` set Attack, Decay, Sustain, Release (with fine 1 ms low-end stepping below 20 ms); `SELECT` continuously morphs curve shape from exponential through linear to logarithmic.
- **`GATE`:** Buchla 292-inspired, filter-agnostic vactrol gate driving both the VCA and whichever filter is selected on `EDIT` (`LP 12`, `LP 24`, `BP 12`, `HP 12`, `NOTCH`, or `COMB`). `K1` `RISE` (`1 ms – 1.0 s`), `K2` `FALL` (`15 ms – 4.0 s`), `K3` `HOLD` (`0%` pure percussive strike/ping → `100%` sustained gate), `K4` `RING` (nonlinear two-stage luminescent CdS tail & subtle organic filter knock). `SELECT` sets bipolar **`AMT` (`-100%..+100%`)** synced directly with `EDIT`'s `AMT` (auto-defaults to `+75%` when switching from `ADSR` at `0%`), pulling the cutoff closed toward rest for positive `AMT` (so it works immediately even at `18 kHz`) and ducking downward on strike for negative `AMT`.
- **`ALGORITHM` (`KA`):** Sets **Portamento / Glide** time (`OFF`, `5 ms – 1.5 s`) across both `ADSR` and `GATE` in Poly, Mono, and Unison modes.

### EDIT — 6-Mode Resonant Filter & Analogue Overdrive
`PRESET` picks `BP 12`, `COMB`, `HP 12`, `LP 12`, `LP 24`, or `NOTCH`. `K1` Cutoff (`5 Hz – 18 kHz`, closing all the
way below the audible band on `LP 12`/`LP 24`), `K2` Resonance (pushes into
screaming self-oscillation at high settings, lighting the filter curve electric green with live key-tracked resonance
cutoff position; **bipolar `-100%..+100%`** on `COMB` for hollow odd-harmonic clarinet resonances and on `NOTCH` for
inverted resonant formant peaks), `K3` Drive (`0–100%`), `K4` Key Tracking; `SELECT` sets **bipolar Filter Envelope Amount (`-100%..+100%`)** with fine
`0.5%`/`1%` stepping around `0%` and musical exponential V/Oct sweeps for both upward and inverted/ducking filter sweeps; **`ALGORITHM` (`KA`)** selects the **Drive Character**:
- **`DRYAD` (default):** Pre-filter asymmetric triode + West-Coast triangle wavefold sculpted by the filter, followed by warm post-triode saturation.
- **`FOLD`:** Pre-filter warm triode into the filter, followed by Dryad's post-filter West-Coast wavefolder (cutoff/resonance sweeps modulate fold depth).
- **`TUBE`:** Pure hot asymmetric analog triode driving straight into `LP 24`'s ladder saturators and SVF nonlinear resonance (zero wavefold).
- **`FUZZ`:** Crescent's original heavy post-filter overdrive for thick squashed saturation.

### LFO — 5-Shape Modulator
`PRESET` picks **`ASR`**, **`SQUARE`**, **`STEPS`**, **`TRIANGLE`**, or **`WARBLY`**. `SELECT` picks destination from an alphabetical list (`NONE` at top; **44 destinations** across Oscillator — including **`OSC PITCH`** up to `±24 ST` with symmetric fine-cent stops `±5c / ±12c / ±25c / ±50c / ±1 ST` around `0` — Filter, Envelope, LFO, FX1 incl. `FX1 FRZ`, FX2 incl. `FX2 FRZ`, Arp/Drone, and Step Sequencer — freeze targets engage when modulation is `≥ 0` and release when `< 0`); `K4` sets Depth (or `SPREAD` on `WARBLY`, with fine 0.5% low-end stepping below 6%, displayed directly in cents/semitones when targeting `OSC PITCH`):
- **`TRIANGLE` / `SQUARE`:** `ALGORITHM` switches **`HZ`** (free rate `0.02–20.0 Hz`) vs **`SYNC`** (tempo-locked musical divisions from `8 BAR` down to `1/32`, clockwise always faster); `K1` Rate (`Hz` or tempo division), `K2` **`MODE`** (`FREE` continuous loop, `NOTE` bipolar one-shot cycle on every note resting at 0, `NOTE LEG` one-shot skipping legato notes, `FREE RST` continuous loop resetting phase on every note, `FREE LEG` continuous loop resetting except on legato), `K3` bipolar **`FADE`** (`OFF` at center, `+10 ms – +4.0 s` Fade In on note attack, `-10 ms – -4.0 s` Fade Out on note attack), `K4` Depth.
- **`WARBLY`:** 1–64 step Deja Vu random/looping modulator (`K1` hybrid sync/free **Rate**: `4 BAR`..`1/64` left of noon, free `15 ms`..`8.0 s` right of noon; `K2` Deja Vu, `K3` **Bias**, `K4` **Spread** using Marbles' Beta distribution curves, `ALGORITHM` Length `1–64`).
- **`ASR`:** Attack / Sustain / Release envelope modulator (`K1` Attack, `K2` Sustain, `K3` Release, `K4` Depth; `ALGORITHM` selects the same 5 **`MODE`** options: `FREE` bipolar loop, `NOTE` unipolar one-shot on every note, `NOTE LEG` one-shot skipping legato notes, `FREE RST` bipolar loop resetting on every note, `FREE LEG` bipolar loop resetting except on legato).
- **`STEPS`:** 1–16 step bipolar sequence (`K1` Rate, `K2` Value, `K3` edit Step, `ALGORITHM` Length `1–16`).

### ARP — Generative Arpeggiators & Drone
![Raintree arpeggiator](img/raintree.png)
![Turing arpeggiator](img/turing.png)
![Marbly arpeggiator](img/marbly.png)

`PRESET` picks **`DISABLED`** (pinned at top), **`ARP`**, **`DRONE`**, **`MARBLY`**, **`RAINTREE`**, or **`TURING`**. Switching between active Arp modes preserves your currently held/latched notes; `SELECT` controls `LENGTH` across note-pattern modes (`TURING`, `MARBLY`, and `SEQ STEP`, all up to **64 steps**), while across modulators (`LFO`, `DRONE`) `SELECT` picks **`DEST`**. When no notes are held, clocks and visuals freeze cleanly; tapping a lone held key releases it; `PLAY/STOP` stops the arp and releases all notes.

- **`ARP`:** Free-running classic arpeggiator (never resets after 256 notes) with auto-scaled pitch display (`K1` Subdiv, `K2` Octaves, `K3` Gate, `K4` Direction, `SELECT` 16 OP-1 rhythmic patterns).
- **`DRONE`:** Latches the latest held note/chord (up to 4 notes in Poly, 3 on capped engines) and runs a dedicated 64-step Warbly modulator with controls matching `LFO → WARBLY` (`SELECT` Dest across all 44 targets including `OSC PITCH`, LFO parameters & `FX1/2 FRZ`, `ALGORITHM` Length `1–64`, `K1` hybrid sync/free Rate down to `1/64`, `K2` Deja Vu, `K3` bipolar Bias, `K4` Spread).
- **`MARBLY`:** 64-step 3D Deja Vu carousel/conveyor drum & Crisp Modern ivory/ebony 3D keybed (`SELECT` Gate Length `1–64`, `ALGORITHM` Note Length — **`SYNC`** at `0` or independent **`1–64`** polyrhythmic note loop — `K1` Gates, `K2` Deja Vu with fine 1% resolution around `LOCK`, `K3` Bias, `K4` Spread).
- **`RAINTREE`:** Space-colonization branching tree arpeggiator (`K1` Speed, `K2` Centre, `K3` Spread — highlighting and selecting branches by distance from the root — `K4` Bend, `ALGORITHM` Topology; `SELECT` disabled).
- **`TURING`:** 64-step mutating shift-register sequencer with 3D bevelled `4×4` / `8×4` / `8×8` bit tiles (`SELECT` Length `1–64`, `K1` Prob down to `0.1%` near `LOCK`/`x2 LOCK`, `K2` Accent, `K3` Legato, `K4` Range).

### SEQ — Sequencers (`COSTERIA`, `KEYS`, `PARCH`, `STEP`)
![Costeria bacterial colony sequencer](img/costeria.png)
![Parch tape loop recorder](img/parch.png)
![Step sequencer with parameter locks](img/step_plock.png)

`PRESET` switches alphabetically between **`COSTERIA`**, **`KEYS`**, **`PARCH`**, and **`STEP`**:
- **`COSTERIA`:** 2D bacterial-colony cellular automaton sequencer (*sequence via the growth and evolution of bacterial colonies — life finds a way*; Eden dendritic coral growth, perimeter lysis, and Brownian chemotaxis on a borderless `44×28` Petri dish). Playing a note seeds a sustained drone colony at that pitch's Y position and a random X position (1 colony in Mono/Unison, up to 4 non-mixing colonies in Poly across every oscillator engine, each rendered in its own yellow/green/lime/ivory hue with an organic Marching-Squares membrane border), starting in **`ROAM`** by default. When an `ARP` mode (such as `MARBLY`, `ARP`, `TURING`, or `RAINTREE`) is active, living Costeria colonies feed their evolving microtonal notes directly into the arpeggiator. **One living colony is always selected:** pressing any living colony's key selects it (its key LED blinks while on the Costeria page, its header swatch and bottom `K1–K4` dials tint to its color, and its membrane highlights), and turning **any knob** (`SELECT X TGT`, `ALGORITHM Y TGT`, `K1 RATE`, `K2 GROWTH`, `K3 SLEW`, `K4 DEPTH`) edits **only the selected colony**. Each colony can therefore modulate its own independent X and Y targets simultaneously across all 44 synth/FX destinations (defaulting to `Y = PITCH` microtonal pitch and `X = OSC K1`). Each slot remembers its X/Y mod destination assignment across colony death/recreation and saves those assignments with the patch (without saving live colony cells or knob state). `K2 GROWTH` steers the selected colony through 4 zones: **`SHRINK`** (`0–30%`, perimeter lysis down to death), **`STAY`** (`30–45%`, stasis), **`ROAM`** (`45–65%`, Brownian drift preserving size, default for new colonies), and **`GROW`** (`65–100%`, dendritic branching overgrowth). Pressing a living key never kills its colony — the only way to retire a colony is to turn its `K2 GROWTH` into `SHRINK` until it shrinks to zero cells. Once all 4 slots (1 in Mono) are occupied, pressing an extra key fails cleanly until an existing colony is shrunk to death.
- **`KEYS`:** Live 2-row 3-octave OP-1 keyboard display with unified 3-mode Hold on `K4` (`OFF` momentary, `NOTE` tap-to-toggle notes, `CHORD` smart chord latch).
- **`PARCH`:** Live unquantized tape-loop recorder (*record notes and automation with a classic tape workflow — the simplest stories are the best*). Arm **`REC`** and press **`PLAY`** to overdub live notes (up to 8-note polyphony with oldest-note erasure) and live knob automation from **any screen** (`SEL`, `EDIT`, `ENV`, `LFO`, `FX`, `HOME`, `ARP`) onto a scrolling parchment loop. `SELECT` or `K1` sets loop **`LENGTH`** (`2–128` 1/16th steps). While playing, `K2` **`ERASE N`**, `K3` **`ERASE P`**, and `K4` **`CLEAR`** toggle live continuous playhead erasure of notes, parameter automation, or both; while stopped, `K2`/`K3` show stored note/automation counts (`NN`/`NP`) and turning `K2`/`K3`/`K4` clears notes, automation, or the entire tape immediately. Recorded loops save cleanly inside presets.
- **`STEP`:** **64-step** polyphonic chord & Elektron-style **Parameter-Lock** sequencer with stacked 1–4 rows of 16 steps (`SELECT` Length `2–64`, `ALGORITHM` per-step **Trig Probability & Condition**: first half `0%–100%` `PROB` with `100%` at noon, second half Elektron **`A:B` `COND`** `1:2`, `2:2`, `1:3`, …, `8:8`, `K1` Step cursor, `K2` Rate, `K3` **`DEST`** lock target across all 44 `LFODEST_*` destinations including `OSC PITCH` with 57 fine-around-0 stops, `K4` **`LOCK`** absolute value, `REC` step record, `PLAY` transport).
  - **Notes:** With **`REC` off**, playing keys adds live notes temporarily without modifying steps; while stopped, turning `K1` auditions that step's chord and P-Locks. With **`REC` on**, pressing keys toggles notes on the target step (even while `PLAY` is running with `K1` pinned to any step).
  - **Parameter Locks (`K3 DEST` / `K4 LOCK`):** Every step independently stores up to **6 simultaneous absolute parameter locks** across Oscillator (including `OSC PITCH` `-24..+24 ST` with `±5c / ±12c / ±25c / ±50c` fine stops around `0 ST`), Filter, Envelope/Gate, FX1/FX2 (including Freeze), Arp, LFO, and Seq targets. First click on `K3` opens the fullscreen destination list showing all locked values on the current step right-aligned in green. When `(step, dest)` is unlocked, `K4` shows a dim arc at the base patch value labeled **`OFF`**; turning `K4` locks smoothly from base without jumping, turning CCW one click past `0%` unlocks back to `OFF`, and pressing **`OCT-` + `OCT+`** on `SEQ` clears all locks on the current step.
  - **Trigless Lock Trigs (Sustain):** A step with **no notes and ≥ 1 P-Lock** renders as a hollow bright-yellow cell and **sustains** the currently sounding note (or active Arp chord) without retriggering while applying its locked parameters in place. Pure empty rests release notes while holding the previous trig's P-Locks through its release tail.

### FX — FX1 (Dual-Core Stereo Master Effects)
![Cloudy Granular FX](img/cloudy_granular.png)
![Cloudy Spectral FX](img/cloudy_spectral.png)
![Beady FX](img/beady.png)

Both `FX` (FX1) and `HOME` (FX2) share the same alphabetical **9-family** stereo FX menu (**`NONE`** pinned at the top) with a two-column layout: FX families on the left (yellow) and the highlighted family's sub-modes on the right (green). While the `PRESET` list is open, turn **`ALGORITHM`** to pick the sub-mode on the right without closing the list; multi-mode FX (`BARK`, `RINGY`, `SAP`) also continue to support turning `ALGORITHM` directly when the list is closed. `SELECT` is `MIX` on every FX Page 1 (with fine 0.5% stepping below 6%). All 4 delay FX (**`BEADY`**, **`CLOUDY LOOP DLY`**, **`DELAY PING PONG`**, **`DELAY TAPE`**) share a unified **mirrored hybrid `K1 TIME` knob**: left of noon (`< 50%`) snaps to tempo-synced musical subdivisions (`1/2` at 7 o'clock down to `1/32` near noon), and at/right of noon (`≥ 50%`) sweeps smooth free delay time (`ms`/`s`, shortest near noon).

On **`BARK`**, **`BEADY`**, and **`CLOUDY`**, re-tapping **`FX`** (on FX1) or **`HOME`** (on FX2) while already on that FX screen flips **`Page 1 ↔ Page 2`** (automatically resetting to Page 1 when navigating away). On `BEADY`/`CLOUDY`, **`FREEZE`** lives on Page 2 `ALGORITHM` as `OFF/ON` and remains directly toggleable from either page via **`OCT-` + `OCT+`**. On single-page **`DRYADS`**, re-tapping `FX`/`HOME` or pressing `OCT-` + `OCT+` toggles **`CYCLE`**.

- **`NONE`:** Clean zero-CPU bypass.
- **`BARK` (`<BITCRUSH / DRYAD / FOLDBACK / HARD CLIP / S-CURVE / SHRED / TRI CLIP>`):** 2-page stereo timbre/distortion + Ring Modulator super-processor running both stages simultaneously in series (with transparent backward compatibility for legacy `DISTORT` and `RING MOD` patches):
  - **Page 1 (Drive / Crush):** 7 modes selected by `ALGORITHM` — `S-CURVE`, `HARD CLIP`, `FOLDBACK`, `TRI CLIP`, `SHRED` (`K1 DRIVE` `0–+39 dB`, `K2 LEVEL`, `K3 BIAS` stereo opposing asymmetry, `K4` bipolar `TONE` `LP / FLAT / HP`), `BITCRUSH` (`K1 RATE`, `K2 LEVEL`, `K3 BITS`, `K4 TONE`), and `DRYAD` (Dryad/Tryad-style stereo asymmetric triode + West-Coast wavefold + dynamic rail sag: `K1 DRIVE` `0–+19 dB`, `K2 LEVEL`, `K3 FOLD`, `K4 TONE`). A green **`RM`** badge appears next to `P1` whenever Page 2 Ring Mod is active.
  - **Page 2 (Ring Mod):** Audio-rate stereo ring modulator & vintage diode-bridge waveshaper running in series with Page 1 (`K1 FREQ`/`RATIO`, `K2 WAVE` `SINE / TRI / DIODE`, `K3 SPREAD` `MONO / 0–180 DEG`, `K4 ORDER` `PRE` RM→Drive / `POST` Drive→RM, `SELECT RM MIX` `0% = zero-CPU bypass`, `ALGORITHM MODE` `FREE / TRACK`).
- **`BEADY` (`<COLD / SCORCH / SUNNY / TAPE>`):** Full stereo Mutable Instruments Beads-inspired granular & delay processor. Sub-mode picks recording quality & buffer length: `COLD` (44.1 kHz 16-bit, `1.05 s`), `SCORCH` (22 kHz 8-bit µ-law + wow/flutter + hot cassette saturation, `4.18 s`), `SUNNY` (33 kHz 12-bit, `1.39 s`), and `TAPE` (22 kHz 16-bit warm soft-clip, `2.09 s`).
  - **Page 1:** `K1 TIME` (hybrid sync/free scaled to quality), `K2 SIZE` (bipolar `< 33%` reverse grains long→short, `33–97%` forward grains short→long, `≥ 97%` smooth crossfade into pitched stereo **Delay Mode**), `K3 DENSITY` (CCW regular, **noon = `NOTE`** keyboard/Seq/Arp note-on grain seeding, CW random; in Delay Mode: clock `DIV` ratios / stereo `SPREAD`), `K4 SHAPE` (`SQR → DECAY → BELL → SWELL` grain envelope; tap envelope in Delay Mode), `SELECT MIX`, `ALGORITHM PITCH` (`-24..+24 st` with fine-cent detents).
  - **Page 2:** `K1 TIME RND`, `K2 SIZE RND` (becomes **`TONE`** bandwidth filter in Delay Mode), `K3 PITCH RND`, `K4 SHAPE RND` (4 bipolar `-100..+100%` attenurandomizers with auto stereo panning), `SELECT FEEDBACK` (per-media saturation & soft limiter), `ALGORITHM FREEZE` (`OFF / ON`).
- **`CLOUDY` (`<GRANULAR / LOOP DLY / SPECTRAL / STRETCH>`):** All 4 Mutable Instruments Clouds engines under one menu entry:
  - **`GRANULAR`:** 8-grain stereo texture granulator (`POSITION`, `SIZE`, `DENSITY` with `NOTE` noon seeding, `TEXTURE` envelope + diffuser past 75%).
  - **`LOOP DLY`:** Variable-speed tape & pitch-shifted delay (`TIME` hybrid sync/free, `SIZE`, `FEEDBACK`, `TEXTURE`); when frozen, becomes a seamless crossfaded micro-looper.
  - **`SPECTRAL`:** 22.05 kHz **2048-pt** 6-stage Core-2 pipelined STFT phase vocoder with **3D Glass Plates** visualizer (`SLOT` 1–6, bipolar `WARP`, `BLUR`, `TEXTURE`; exclusive to one FX slot).
  - **`STRETCH`:** WSOLA pitch-shifter / time-stretcher (`POSITION`, `SIZE`, `FEEDBACK`, `TEXTURE`).
  - **Page 2 (all Cloudy modes):** `K1 STEREO` (`0–100%` stereo width/spread), `K2 QUALITY` (`HI-FI` 16-bit / `LO-FI` 8-bit µ-law crunch; `--` on Spectral), `K3 SMEAR` (`0–100%` extra diffusion/blur), `K4 GRAIN RND` (`0–100%` Granular position/pitch jitter; `--` on other modes), `SELECT FEEDBACK` (linked to P1 `K3` on Stretch/Loop), `ALGORITHM FREEZE` (`OFF / ON`).
- **`DELAY` (`<PING PONG / TAPE>`):**
  - **`PING PONG`:** Stereo ping-pong delay (`K1 TIME` hybrid `1/2–1/32` sync / `10–544 ms` free, `K2 FEEDBACK`, `K4 TONE` `LP Hz / OPEN`, `ALGORITHM WIDTH` `MONO–WIDE`).
  - **`TAPE`:** Gritty reel-to-reel stereo tape delay (`K1 TIME` hybrid `1/2–1/32` sync / `25–1000 ms` free with pitch-warble slew, `K2 FEEDBACK` `0–110%`, `K3 WEAR`, `K4 DRIVE` `0–+22 dB`, `ALGORITHM TONE` `LP / WARM / HP`).
- **`DRYADS` (`<DUO / TRIO>`):** Stereo coupled physical-modeling feedback resonators tracking the last played MIDI note (`DUO` = 2-body Dryads: `COUPLE` `SOLO / BLOOM / SURGE / CLASH / HOWL`, `DRIVE` `CLEAN / GLOW / GRIT / FOLD / BURN`, `RATIO`, `FILTER` `DEEP / WARM / OPEN / CRISP / GLASS`, `MORPH` across 15 cross-material pairs; `TRIO` = 3-body Tryads: `COUPLE` `SOLO / BLOOM / SWIRL / TWIST / CLASH / STORM`, `DRIVE` `CLEAN / SPARK / BITE / SNARL / BLAZE`, `RATIO` 11 voicings, `FILTER` `DEEP / PRISM / OPEN / GLEAM / GLASS`, `MORPH` across 17 3-body triples; `FX`/`HOME` re-tap or `OCT-` + `OCT+` toggles `CYCLE`).
- **`REVERB`:** Stereo Cloudy Reverb (`K1 DECAY` `0.4s–INF`, `K2 LO DAMP`, `K3 HI DAMP`, `K4 DIFFUSE`, `ALGORITHM WIDTH`).
- **`RINGY` (`<FM VOICE / MODAL / STRING / SYMPATH>`):** Stereo Mutable Instruments Rings resonator processor (`STRUCT`, `BRIGHT`, `DAMP` — MI Rings convention `0%` short/damped → `100%` long/open ring across all four models — `TUNE` `-24..+24 st` around last played MIDI note; exclusive to one FX slot).
- **`SAP` (`<BURL / CONE / LATEX / SLICE / WOUND>`):** Unconventional stereo phase/chorus hybrid FX with 5 botanical algorithms and bespoke wireframe bark visuals: **`BURL`** (Hilbert SSB whirlpool with transient whip & cross-RM fold), **`CONE`** (Kleimola audio-rate all-pass FM), **`LATEX`** (elastic self-PM / cross-FM through-zero flanger with tape/BBD warmth), **`SLICE`** (starved-BBD Lorenz chaos swarm), and **`WOUND`** (ghost-multiply resonant SVF phaser).

### GLO — Global Settings, Large UI, Battery & Performance Monitor
![Large UI high-readability mode](img/large_ui.png)

`PRESET` moves the alphabetical cursor across 12 settings (remembered across screen switches); `SELECT` or `K4` edits **`ABOUT`**, **`CLOCK`**, **`FX ROUTE`** (`SERIES` `FX1 → FX2`, `PARALLEL` `FX1 + FX2` without dry doubling, `FX2 WET`), **`LARGE UI`** (`OFF` / `ON` — high-readability "old eyes" mode replacing animations with a crisp 2×2 high-contrast parameter grid, fullscreen giant turned-knob popups, 5-row large-font menus, enlarged `PERF`/`ABOUT`/`PRESETS` views, and zero animation overhead; persisted globally across reboots), **`LEGATO`** (`OFF` / `ON` — when `ON`, overlapping notes in `MONO`, `UNISON x2`, and `UNISON x3` glide/change pitch without retriggering the envelope; does not apply in `POLY 2-4`), **`MIDI CH`**, **`PANIC`** (silences all voices & clears latched notes), **`PERF`** (live dual-core CPU, Peak, Late blocks, Battery `%`, Voices/FX split, build hash — turn `SELECT`/`K4` to reset Peak), **`SCALE`** (microtonal & non-tempered tuning applied uniformly to keyboard, MIDI, all sequencers, arpeggiators, keytracking, and note-tracked FX; `K4`/`SELECT` picks across 14 scales — **`12-TET`**, **`19-EDO`**, **`24-EDO`**, **`31-EDO`**, **`BOHLEN-P`**, **`CARLOS A`**, **`HARMONIC`**, **`JUST`**, **`MAQAM`**, **`MEANTONE`**, **`PELOG`**, **`PYTHAG`**, **`SLENDRO`**, **`WERCK 3`** — and `K3`/`ALGORITHM` sets the **`ROOT`** note `C..B`; saved per patch), **`TEMPO`**, **`VISUALS`** (`LIVE` / `WAVE`), and **`VOICES`** (`POLY 2-4`, `MONO`, `UNISON x2`, `UNISON x3` — polyphony scales automatically between 2 and 4 voices depending on oscillator and FX load). A battery load gauge sits at the bottom-left (`K1` position) on `GLO`, and on all other screens the title bar automatically shows a low (`≤ 15%`), charging, or full-while-charging battery icon just left of the title.

### PRESETS — 64-Slot Glitch-Free Preset Bank, Factory Bank & Web Manager
Tap **`SAVE`** from any screen to open the **`PRESETS`** browser (`00 INIT PATCH` + 64 OTA-safe user slots stored in a zero-erase append-only `CRP2` flash log outside the firmware update region, using a forward-compatible TLV format that survives firmware updates):
- **First-boot default & Factory Bank:** A brand-new blank FM-1 (and the online browser emulator) boots straight into **`ORGANIC ARP`** without writing to or overwriting any user slot on reinstall, while **`00 INIT PATCH`** stays clean and neutral. All 16 curated factory presets (**`01 ORGANIC ARP`**, **`02 AETHERIC CALLS`**, **`03 FUNGAL GROWTHS`**, **`04 CHTHONIC BASS`**, **`05 SPECTRANCE`**, **`06 SHIMMERY WAVES`**, **`07 WAVERING SHIMS`**, **`08 DRIFTING IN`**, **`09 RAINING DOWN`**, **`10 LIMPING DIPLO`**, **`11 GROVE DUEL`**, **`12 TRYADIC DANCE`**, **`13 COSTERS DRYADS`**, **`14 BANSHEES`**, **`15 RINGING SHRUTI`**, **`16 ABYSSAL TRYTON`**) are built into the **[Web Preset Manager](https://dr-saff.github.io/crescent/presets/)** so you can audition them live or load them into empty slots anytime.
- **What presets store:** All synth parameters (`SEL`, `ENV`/`GATE`, `EDIT`, `LFO`, `FX1`, `FX2`, `FX ROUTE`, `LEGATO`, `SCALE` + `ROOT`, `VOICES`), `ARP` settings, and the **`SEQ` pattern** (mode, `STEP` length/rate/notes/per-step P-Locks/trig probabilities, `PARCH` tape notes & automation, and `COSTERIA` per-slot X/Y mod targets — stored sparsely so empty patterns add 0 B). **`TEMPO`, `CLOCK`, `MIDI CH`, and `LARGE UI` stay untouched** when loading a preset.
- **Direct knob controls:**
  - `PRESET` or `K1` (`SLOT`): scroll `00 INIT PATCH` and `01..64`.
  - `SELECT` (`TEMPLATE`): choose the default template patch (`00 INIT` or any occupied slot, marked `D` in the list; persisted globally).
  - `ALGORITHM`: jump in banks of 8 (`01, 09, 17…`).
  - `K2` (`LOAD`): turn **right** to load the highlighted slot live (keyboard stays active for auditioning); turn **left** to revert to the patch you had before opening `PRESETS`.
  - `SAVE` tap: store the current Working Patch to the highlighted slot (stores immediately to an empty slot as `PRESET NN`, or prompts `OVERWRITE NN? SAVE` for 3 s if occupied, keeping the existing custom name).
  - `K3` (`RENAME`): inline 14-character renamer (`K1` cursor `1..14`, `K2` character `A–Z 0–9 - + / space`, `K3` backspace, `K4` trim to end, `SAVE` commits, any page button cancels).
  - `K4` (`NEW` on empty slots / `CLEAR` or `CANCEL` on occupied slots): on an empty slot, turn **right** (`NEW`) to start fresh from your configured default template (`SELECT TEMPLATE`) without overwriting any slot until you tap `SAVE`; on an occupied slot, turn **right** to arm `CLEAR NN? SAVE` and turn **left** (`CANCEL`) to cancel cleanly.
- **Quick-Save & Quick-Restore (Elektron-style):** Long-press `SAVE` (`≥ 450 ms`) on any other screen for a glitch-free Working Patch save (0 sector erases); press **`HOME` + `SAVE`** to reload from the last Quick-Save or loaded preset without leaving your current screen, and press **`HOME` + `SAVE`** a second time to **Undo Reload**.
- **Web Preset Manager, Live USB Diagnostic & `CR1:` Share Strings:** Open the **[Web Preset Manager](https://dr-saff.github.io/crescent/presets/)** in Chrome or Edge to browse, rename, drag-to-swap, audition live, load the **Factory Bank**, capture performances (`.crescent-perf.json` + USB `.wav`), run one-click **Live USB Diagnostics** (snapshot full state, CPU/Core-1/Core-2 telemetry, voice/FX load, and crash history over USB), export/import `.crescent.json` presets & full 64-slot `.crescentbank.json` backups over live USB-MIDI, and copy/paste compact **`CR1:`** clipboard strings (name-free, CRC-16 verified) for sharing on forums and chat.

---

## USB Audio & MIDI Control

- **USB Audio Recording:** Connect over USB to record 44.1 kHz stereo audio directly from **`CRESCENT FM-1`** at full scale (independent of the `MASTER` volume knob). The internal speaker mutes automatically while USB audio is actively streaming; headphones remain live.
- **MIDI Control:** Full external control of notes, parameters, oscillator engines, and transport over USB MIDI and TRS MIDI. See the **[MIDI Reference](MIDI.md)** for the complete CC, Program Change, and Transport tables.

---

## Hardware Notes

- **Power-On Speaker Clicks (Expected):** Hearing two brief clicks through the internal speaker when switching the FM-1 on — one immediately at the power switch and a second a fraction of a second later — is normal FM-1 hardware behavior and is not meant to be remediated. The first click is the speaker amplifier powering up on the supply rail, and the second is the external I2S DAC waking from power-down and biasing its analog output when I2S clocks start (Crescent streams pure digital silence throughout boot, and the FM-1 board has no software-controlled speaker-amp mute pin).

---

## Rescue Mode

If an update ever fails or locks up, **hold `OCT-` while switching the FM-1 on** to boot into update-only mode,
then re-flash from the web installer or `tools/fm1_install.py`.
