# Crescent: alpha

> **Current UI & Naming Note (2026-12-03):** This document preserves the original alpha bring-up
> notes. In the current UI and documentation, Crescent's Mutable Instruments-inspired homages are
> named **Plaity** (24 SEL engines), **Marbly** (ARP & LFO), **Beady** (FX), and **Cloudy**
> (`Cloudy Granular`, `Cloudy Stretch`, `Cloudy Looping Delay`, `Cloudy Spectral`, plus the shared
> Cloudy reverb). See `CLAUDE.md`, `docs/UI_REDESIGN.md`, and `docs/HARDWARE_BRINGUP.md` for the
> current screen map and hardware status.

The first working alpha of Crescent's own app (`crescent/`, on fm1-base/felucca-bsp): a single-part synth, OP-1
style -- one screen per function (SEQ, ARP, SEL, ENV, EDIT, LFO, FX, GLO, plus a plain HOME status screen), a
knob-per-function page, mostly plain text -- plus a visualization filling most of the center of most screens
(see below). Animation stays the exception, not the rule: only a boot logo, ARP's RAINTREE mode (its generated
tree vibrates on a note-fire), and LFO (a live phase cursor) move on their own; everything else is static until
a knob changes it.

## Build and test

```sh
.venv/bin/python tools/build.py crescent --host   # native, no toolchain: crescent/build/host/crescent_host
.venv/bin/python tools/build.py crescent --web     # browser emulator: crescent/build/emu/
crescent/build/host/crescent_host crescent/tests/alpha.txt crescent/build/host
```

`crescent/tests/alpha.txt` exercises every screen (with a screenshot each), plays a note through the default
oscillator/envelope/FX chain and checks the audio is real and non-silent, cycles SEL's ALGORITHM through all nine
slots (capturing a WAV for two of the real Plaits engines), cycles ARP's three modes, records a couple of STEP
sequencer steps and runs the transport, and checks SAVE persists across a simulated reboot. It passes in full.

The real device build (JieLi pi32v2 toolchain) is **not** touched or verified by this alpha -- no toolchain or
Docker setup exists in this environment this session. `tools/build.py`'s new C++ support (`cxx` in fm1.toml) only
wires into the `--host` and `--web` paths; extending it to the firmware path is listed as a TODO below.

## Screen map

| Button | Screen | SELECT | ALGORITHM | K1 | K2 | K3 | K4 |
| --- | --- | --- | --- | --- | --- | --- | --- |
| HOME | status | -- (no SELECT role) | -- | -- | -- | -- | -- |
| SEQ | sequencer | KEYS: mode switch; STEP: length 2-16 | STEP: step-index select | -- | -- | -- | chord-hold |
| ARP | arp/Turing/Raintree | ARP: hold; TURING: length; RAINTREE: topology (picks+regrows); DISABLED: inert | DISABLED/ARP/TURING/RAINTREE | ARP: subdiv; TURING: probability; RAINTREE: Speed | ARP: octaves; RAINTREE: Centre | ARP: gate length; RAINTREE: Spread | ARP: direction; RAINTREE: Bend |
| SEL | oscillator | Plaits engines: AUX mix; stand-ins: inert (unwired) | which of 9 (3 stand-ins + 6 Plaits) | per-algorithm | per-algorithm | per-algorithm | per-algorithm |
| ENV | ADSR | curve (LINEAR/EXPONENTIAL) | -- | attack | decay | sustain | release |
| EDIT | filter | env amount | -- | cutoff | resonance | drive (new) | key track |
| LFO | LFO | depth | shape | rate | destination | -- | -- |
| FX | master FX | mix (uniform across all 5) | clip/delay/reverb/cloud/beads | per-algorithm | per-algorithm | per-algorithm | free (unused) |
| GLO | settings | row (unchanged) | edit row | -- | -- | -- | -- |

SELECT is now universally a knob-style control (dial + short name + current value, top-left on every screen,
same as K1-4); the screen title moved to top-right to make room. See "SELECT becomes a real, consistent
control" below for the full reassignment and why each thing landed where it did.

PLAY and REC are global transport controls (SEQ's STEP play/stop and record), not tied to whichever screen is
showing. Pressing SEQ again while already on it cycles KEYS/STEP (see the SELECT note below).

## Judgment calls (the spec was open here)

- **SEQ's SELECT, in STEP mode, can't also cycle back to KEYS.** The spec gives SELECT two jobs on this screen
  ("cycles modes" generally, "selects a step" in STEP) that conflict once you're in STEP: if SELECT moves the
  edit step, it can't also leave STEP. Resolved as: SELECT still moves KEYS -> STEP (no conflict there); pressing
  the SEQ button again while already on the SEQ screen cycles the mode instead (an OP-1-style "press the mode
  button again" gesture), which is the only way back to KEYS.
- **STEP mode is one note per step**, not a chord per step. Simpler, and consistent with "a simple step
  sequencer"; chords are KEYS mode's job (with KNOB4's hold).
- **REC** is a plain on/off toggle (lights SAVE... no, lights nothing distinct yet -- it's reflected only in
  `app_say`), live-recording into whichever step the playhead is on while PLAY runs; without PLAY running, keys
  write directly into the step SELECT has chosen. No micro-timing, as asked.
- **ARP's "as played" direction** reads as "up" this alpha: there's no separate press-order bookkeeping yet (the
  held-note set is sorted ascending for UP/DOWN/RANDOM already). A real implementation needs a small ring buffer
  of press order; noted as a TODO.
- **ARP_RANDOM reuses the Turing machine's own RNG** (`arp->tm.rng_state`) rather than keeping a second generator,
  since `arp_t` already carries one regardless of mode. Harmless (the two uses never run in the same mode) but
  worth knowing if arp.c ever needs the Turing machine's randomness to be reproducible independent of ARP mode use.
- **TURING's pitch pool is the current held-note set**, sorted ascending; the register's degree indexes into it.
  `tm_gate()`'s bit decides whether a step sounds at all (a rest otherwise) -- the classic module's behavior.
- **LFO's destination list** (SELECT: NONE/CUTOFF/OSC K1-4) reinterprets the spec's "any of SELECT / ALGORITHM /
  K1-4": modulating *which* algorithm is selected isn't a continuous, modulatable thing, so ALGORITHM's slot
  became CUTOFF (the single most useful classic LFO target) and SELECT's slot is a genuine no-op, matching SEL's
  own unused SELECT. LFO modulation of OSC K1-4 only applies to the three stand-in oscillators, not the six
  Plaits engines (their timbre/morph/harmonics aren't live-modulated this alpha) -- a natural follow-up.
- **Filter**, per the correction partway through this alpha, lives on its own EDIT screen (K1-4: cutoff,
  resonance, env amount, key track), not as ENV's second page. ENV is ADSR only, SELECT unused.
- **GLO** is a flat 4-row list (TEMPO, CLOCK source, MIDI channel, PANIC) -- not deep, as the brief allowed.
- **4-voice polyphony, oldest-note-steal.** Velocity is read but not yet shaped into the sound (envelope peak /
  noise amount scaling by velocity is a natural follow-up, not done this alpha).
- **External MIDI clock** (`GLO`'s CLOCK source = EXTERNAL) is a setting that exists but isn't wired to anything
  yet -- the transport always runs on its own internal tempo regardless. Follow-up.

## SEL: nine oscillator slots

ALGORITHM cycles, in order: **Bass**, **Harm**, **SawX** (the three original approximations from the previous
session, `lib/osc_bass.h`/`osc_harm.h`/`osc_sawx.h`, unchanged), then six real **Mutable Instruments Plaits**
engines, run unmodified from `third_party/vendor/mutable-instruments/plaits` (MIT): **Virtual Analog**,
**Waveshaping**, **FM**, **Grain**, **Wavetable**, **String**. Six of Plaits' sixteen, chosen for spread across
classic analog, waveshaping/folding, FM, granular/formant, wavetable and physical-modelling character; the other
ten (Additive, Chord, Speech, Swarm, Noise, Particle, Modal, the three percussion engines) are easy to add later
via the identical pattern in `lib/plaits_voice.h`/`crescent/plaits_wrap.cc`.

K1-3 map to Plaits' own `timbre`/`morph`/`harmonics` (its real "three main knobs"); K4 is unused for now. For the
three stand-ins, K1-4 map to each one's existing setters as before (Bass: saturate/fold/noise; Harm:
brightness/rectify; SawX: shape/saw_mod/noise).

**The wrapper technique** (placement-new into a fixed-size arena, a `stmlib::BufferAllocator` for the handful of
engines that ask it for scratch, one concrete `Engine` subclass instantiated per voice, swapped on an algorithm
change) is the same one [KARMA](https://github.com/eatyourgreensstudio-dotcom/karma-fm1) (GPL-3.0-only,
`firmware/mi/plx.cc`) uses to run real Plaits on this same JieLi pi32v2 toolchain family on actual FM-1 hardware
-- read for the pattern, not copied; this is an independent implementation with a different storage layout and a
different subset of engines. Plaits itself is Emilie Gillet / Mutable Instruments, MIT. The wrapper
(`lib/plaits_voice.h`, `crescent/plaits_wrap.cc`) is MPL-2.0, matching `lib/osc_*.h`'s convention.

**Bugs found and fixed while wiring this up** (both in the vendored, unmodified engines -- worth knowing if
porting more of them, or if they ever misbehave on real hardware):
- `WavetableEngine::LoadUserData()` writes `kNumBanks * kNumWavesPerBank` (4*64=256) pointers into a `wave_map_`
  it only ever allocates `kNumWavesPerBank` (64) slots for. Harmless on real Plaits hardware, where the shared
  scratch pool an engine's `BufferAllocator` draws from is much bigger than any one engine's own math assumes;
  with a small, tightly-sized arena here it silently overflowed into whatever followed in memory. Fixed by
  giving the arena (and `PLAITS_VOICE_BYTES`) generous headroom rather than patching the vendored engine.
- `StringEngine` is three full physically-modelled strings (`kNumStrings = 3`), each needing its own ~5 KiB of
  delay-line scratch (`plaits/dsp/physical_modelling/string.h`'s `kDelayLineSize`) -- about 16 KiB total, not the
  ~1 KiB a glance at `string_engine.cc`'s own two `Allocate` calls suggests (those are `StringEngine`'s own, on
  top of what each of the three `StringVoice`s asks for independently).
- `WavetableEngine`'s raw output, un-normalized by this wrapper (it skips Plaits' own `voice.cc`
  LPG/post-processing chain entirely, applying Crescent's ADSR and filter instead), peaked around 19x the other
  engines'. Plaits' own per-engine `out_gain` constants (in `plaits/dsp/voice.cc`) don't fully explain the spread
  either (confirmed by testing, not derived from them). Each engine in `plaits_wrap.cc` gets an empirical makeup
  gain (one note, mid-parameter measurement, not a full sweep) followed by `fm_tanhf` as a deliberate safety
  limiter, not just character -- if an engine's level complaints come up with real playing, start there.

**`String` is Plaits' own `already_enveloped = true` engine**: its three strings have their own pluck/decay
built in, on top of which Crescent still applies its own ADSR (the same for every SEL slot, per the spec). The
two envelopes stack; it still sounds fine, just worth knowing if the String slot's envelope behaves a little
differently from the others.

**Tuning**: Plaits assumes a sample rate of 47872.34 Hz baked into its pitch math
(`plaits/dsp/dsp.h`'s `kCorrectedSampleRate`); this codebase runs at 44100 Hz. Rather than resample,
`plaits_voice_note_on` shifts the note up by `12*log2(47872.34/44100)` (~1.42) semitones before handing it to the
engine, the same fix KARMA's `plx.cc` makes for the same reason on the same hardware.

## FX: reverb

FX's REVERB algorithm is `lib/reverb_plate.h`, a fresh Dattorro-topology plate reverb (J. Dattorro, 1997, a
published structure, not anyone's code) -- a stand-in for a closer port of Mutable Instruments Clouds' reverb
(`third_party/vendor/mutable-instruments/clouds/dsp/fx/reverb.h`, MIT, vendored and available), per the session's
earlier decision to hold off on that port for now. Delay line lengths are sized down for a small device, not
taken from the paper; retune via the `REVERB_PLATE_*` defines if it needs to be smaller or richer.

## Known TODOs (not done this alpha)

- Real device (JieLi pi32v2) build path for the C++ (Plaits) sources: unverified, no toolchain in this session.
  `tools/build.py`'s device-firmware function would need the same `cxx`-aware treatment as `build_host`/
  `build_web` got, plus KARMA-style minimal shim headers for whatever `<algorithm>`/`<cmath>`/`<cstring>`/
  `<cstdio>`/`<cstdlib>` bits Plaits/stmlib actually pull in on that toolchain (find out by trying to compile and
  seeing what's missing -- don't guess upfront) if the full headers aren't available there, same as KARMA's
  `firmware/cxx/`.
- Clouds' own reverb, ported instead of `reverb_plate.h`.
- ARP "as played" direction (needs a small press-order ring, not just a sorted held-set).
- LFO modulation of the six Plaits engines' timbre/morph/harmonics (currently stand-ins only).
- External MIDI clock actually driving the transport (the GLO setting exists, nothing reads it yet).
- Velocity shaping (envelope peak / noise amount by velocity).
- A preset bank (PRESETS does nothing yet, as specified for this alpha).
- Ten more Plaits engines (Additive, Chord, Speech, Swarm, Noise, Particle, Modal, Bass/Snare/HiHat drum) are
  straightforward to add via the same `plaits_wrap.cc` pattern.

## UI refinements (after trying the browser emulator)

- **Option lists** (SEQ mode, ARP mode/direction, SEL's nine algorithms, LFO shape/destination, FX algorithm, GLO's
  rows) now all go through one shared `list_options()`: every choice shown, the current one highlighted (filled,
  inverted text), scrolled/centred so it's always visible even when the list is longer than fits (SEL's nine).
  Two lists can sit side by side on one screen (ARP: mode + direction; LFO: shape + destination).
- **Knobs are a rotary dial**, not a bar: a dim full ring, a brighter filled arc from the dead-zone start to the
  current value, and a center-to-edge line at the exact angle. Sweep matches a real potentiometer: value 0 is
  7 o'clock (210 deg), value 1 is 5 o'clock (510 deg, i.e. 150 deg mod 360), travelling clockwise the long way
  through 12 -- 300 deg of travel, a 60 deg dead zone at the bottom. `device/gfx.c` has no circle/arc primitive,
  so the ring and arc are plotted point-by-point (`cv_pset`) from the angle's trig, and the indicator is a single
  `cv_line` from the dial's centre.
- Every dial shows an abbreviated label under it (CUT, RES, ATK...) and its value under that; whichever one was
  last turned shows its *full* name at the top, where the screen title normally sits, for 1.5 s (long enough to
  read, short enough to feel transient), then the screen title returns.
- Found while wiring the dial up: `device/gfx.c`'s off-screen canvas defaults to 240x144 (`APP_CANVAS_PX`, sized
  for X0X's two-band layout), but `draw()` here draws the full 240x240 screen in one `cv_begin`/`cv_blit` pass --
  without `app.h` declaring the full `APP_CANVAS_PX`, anything below y=144 was silently clipped the whole time
  (the original bar knobs' labels included, just not obviously enough to notice). Fixed in `app.h`.
- **PLAY/STOP now also panics** (`voice_all_off` + `arp_panic`) on top of its normal transport start/stop, in
  either direction, regardless of SEQ sub-mode: the reliable way to silence a stuck note (KEYS mode's chord-hold
  latch, most likely) rather than only the exact release gesture the latch itself defines.

## Boot logo and color theme

`crescent/colors.h` replaces `device/gfx.c`'s generic, 5-palette-selectable `C_HI`/`C_AMB`/`C_WHITE` with three
fixed constants: `CR_YELLOW` (`#FFB800`, Digitakt 1's yellow, the dominant accent -- dials, the current choice
in a list, "this is on/active"), `CR_WHITE` (`#F0E8D8`, a warm off-white, a second highlight distinct from
yellow -- a cursor/position marker), and `CR_GREEN` (`#96E1AA`, a light, easy green -- "alive" feedback: the
transport actually running, a RAINTREE branch that just fired). The theme-independent neutrals
(`C_BLACK`/`C_LINE`/`C_DIM`/`C_GRAY`) stay as they were: they're plain greys in every built-in palette already,
so they fit this theme too without needing their own Crescent-specific names.

The boot logo (`assets/crescent.jpeg`, user-supplied) is converted once, by hand, into a compiled-in RGB565
array (`crescent/logo_data.h`, via `tools/gen_logo.py`: crop to square, resize to 96x96 with Lanczos, pack
RGB565), not through `device/res.c`'s resource-region mechanism -- that machinery is for large, separately
transferred, update-time data (samples, and the like); a small fixed boot image doesn't need an install-time
transfer step, and a compiled-in array is verifiable in host-sim the same way everything else here is. It is
*not* wired into `tools/build.py`'s build graph like the fonts/words are: a boot logo doesn't change often
enough to earn that; regenerate it by hand if `assets/crescent.jpeg` ever changes. `app.c` draws it itself for
`BOOT_SPLASH_MS` (2 s) before the first real draw, in its own cross-platform state (not `device/main_fm1.c`'s
`APP_SPLASH` hook, which is device-only and invisible to host-sim) -- so it's something `tests/alpha.txt` can
actually wait out and verify past, rather than a part of the device build that stays unverified like the
firmware path itself.

## RAINTREE: a 4th ARP mode (procedural trees)

ARP gained a 4th mode, RAINTREE, implementing `docs/raintree_midi_arpeggiator_specification.md` -- a design
written for a generic MIDI/MPE arpeggiator -- adapted to drive this codebase's own voice engine directly rather
than emit real MIDI (there is none to emit here). ALGORITHM cycles and *regrows* one of six named topologies
(Broad Oak, Tall Conifer, Weeping Willow, Desert Scrub, Lightning/Coral, Asymmetric Bonsai) in a single action,
collapsing the spec's separate preset-select and grow-trigger steps into one, per simplification agreed for
this adaptation. K1-4 are Speed, Centre, Spread, Bend, exactly as the spec defines them. The held-note set is
the same mechanism ARP/TURING already use (`held[]`/`held_sorted()` in `arp.c`), not a second implementation.

**Growth** (`arp_raintree_grow`, `crescent/arp.c`): the Space Colonization algorithm (Runions, Lane &
Prusinkiewicz, 2007), run once per ALGORITHM change on the control/UI thread, never the audio ISR. Each
topology seeds its attraction points inside its own crown-envelope shape (an ellipse, cone, or rectangle, with
its own point count, influence/kill radii, step length, and gravity/tropism bias), grows an initial trunk
straight up until a point enters its tip's influence radius, then alternates associate/step/kill passes up to
`K_max` = 64 branches. Pipe-model thickness (`r_parent^2.2 = sum(r_child^2.2)`) is computed tip-to-root in a
single descending pass over the node array: every child is guaranteed a strictly higher index than its parent
by construction (new nodes are always appended), so one reverse sweep visits every child before its parent and
the accumulation is exact without a second pass or an explicit tree walk.

**Firing** (`arp_raintree_tick`): the spec's Poisson inter-onset timer (`dt = -ln(U)/lambda`), implemented on
the same per-sample clock ARP/TURING already divide down for their own subdivisions -- not a separate timer
mechanism. Each event picks a branch weighted toward thicker ones (so structural branches fire more reliably,
as intended), maps it to a note via Centre/Spread against the held set (with octave wraparound for spans beyond
the held set's size), and fires it with a thickness-driven velocity and a length-and-Speed-driven gate length,
through a new `voice_note_on_bend()` (`crescent/voice.c`) that applies Bend's cents deviation as a real
fractional-semitone offset straight to the oscillators' Hz -- not as outgoing MIDI pitch bend, since this engine
has no MIDI output path. `plaits_voice_note_on()` took the same float-note change so the six Plaits engines bend
too, not just the three stand-in oscillators.

**Not implemented: per-voice stereo pan** (spec section 3.4's `64 + round(x_pos * 50)`). The render pipeline
sums every voice to mono before duplicating to L/R (`app_render` in `app.c`); there is no per-voice pan state
anywhere in the engine. Building real panning felt like more scope than one ARP mode should force onto the
whole audio path, so it's left out rather than half-built -- RAINTREE's other three expression dimensions
(pitch via Bend, velocity via thickness, gate length via branch length and Speed) are implemented in full.

**Visualization**, explicitly asked for as the one exception (besides the boot logo) to this alpha's otherwise
static screens: branches draw as lines (`cv_line`), brighter/double-drawn for higher pipe-model thickness, dim
grey otherwise. A branch that just fired gets `excitation = 1.0`, decaying by x0.85 every redraw of this screen;
while `excitation > 0.05` its drawn tip jitters by a small random offset perpendicular to the branch, scaled by
the current excitation -- the "vibrate on note-trigger" effect asked for. `app_frame` force-redraws the ARP
screen continuously while RAINTREE is showing (the only screen that does), so the decay/jitter is actually
visible rather than only updating on the next unrelated input. Verified in host-sim: `tests/alpha.txt`
screenshots three topologies and a new `rt_excited` expectation confirms a held chord excites a branch for real
within 400 ms of entering the mode.

## FX: two granular algorithms

FX gained two more algorithms, FX_GRAIN_CLOUD and FX_GRAIN_BEADS, in the spirit of Mutable Instruments' Clouds
(a frozen-buffer "texture" granulator) and Beads (a pitched granular delay) -- technique read from
`third_party/vendor/mutable-instruments/{clouds,beads}/dsp/grain.h` for the general approach (a circular
capture buffer, each grain a read position/phase-increment/envelope, overlap-added into the output), not
ported: Crescent's version has no LUT-based envelopes and no interpolated-buffer class, just linear
interpolation matching the rest of this plain-C codebase. Both share one capture buffer and one 8-grain pool
(`fx_grain_common` in `crescent/fx.c`) rather than doubling the memory for two near-identical engines; the
buffer is 1 s mono (~172 KB) -- deliberately shorter than Clouds' typical few seconds, a bounded choice for an
alpha on embedded RAM, long enough for both a felt "freeze" texture and a useful granular-delay time.

- **CLOUD**: K1 Position (how far into the last second of captured audio grains center on, near-live to a
  second ago), K2 Size (20-400 ms), K3 Density (2-40 Hz spawn rate, i.e. how much grains overlap), K4 Mix.
  Pitch and position get a small fixed random jitter per grain (the brief's "randomized position/size/pitch"),
  rather than consuming a 4th knob slot on something that reads better as texture than as a tunable parameter.
- **BEADS**: K1 Delay (~0.5-790 ms behind the write head, read continuously rather than frozen), K2 Pitch
  (+-1 octave transpose per grain -- Beads' signature move Clouds' texture mode doesn't make), K3 Density (grain
  rate traded against grain size: glitchy/stuttery at high density, sparser and more percussive at low),
  K4 Mix. Feedback (echoes re-entering the capture ring) is a fixed internal constant, not a 5th control --
  a deliberate, bounded simplification rather than a knob this alpha has room for.

Verified in host-sim: `tests/alpha.txt` screenshots both algorithms' per-algo knob labels (the FX screen's knob
labels are now per-algorithm throughout, `FX_K_LABELS` in `app.c`, matching every other screen's convention --
previously they were generic "K1".."K4" placeholders) and plays a sustained note through each, checking the
output peak is real and audible (above -40 dBFS) but not clipping (below -0.3 dBFS): -19.9 dBFS for CLOUD,
-19.7 dBFS for BEADS in the test's exact settings.

## SEL's knob labels, and option lists as a transient overlay

Two more fixes/additions, caught verifying the previous round:

- **SEL's knob labels were still the generic "K1".."K4" placeholders** (`SEL_PARAM_NAMES`) the title popup used,
  even though the dials themselves showed real abbreviations on every other screen by then. Fixed the same way
  FX's were: `SEL_K_LABELS[N_OSC][4]` gives each of the three stand-ins its own setters' names (Bass:
  SAT/FOLD/NOISE; Harm: BRIGHT/RECT; SawX: SHAPE/SAWMOD/NOISE) and all six Plaits engines TIMBRE/MORPH/HARM
  (K4 unused everywhere), used by both the dial labels and the title popup.

- **Option lists (SEQ mode, ARP mode/direction/topology, SEL's nine algorithms, LFO shape/destination, FX
  algorithm, GLO's rows) are now a transient fullscreen overlay, not a permanent side panel.** They used to sit
  permanently at the screen's left, always on screen; now `list_options()` (unchanged itself) is only ever
  called by `draw_hot_list()`, fullscreen, for exactly as long as its controlling knob is the most recently
  touched one -- the same `last_param_at`/`PARAM_POPUP_MS` (1.5 s) window `title()`'s full-name popup already
  used, reused rather than reinvented (`touch_list()`, a thin wrapper over `touch_param()` that also records
  *which* list, so `draw()` knows which one to show). Once that window elapses, or any other control is
  touched (a plain `touch_param()` call clears it immediately), it collapses to a small "current choice" label
  (`list_label()`) where the list used to start, and the screen's own knobs/visualization fill the rest. Every
  list site was converted the same way, including ARP's RAINTREE topology, which had been a one-off `cv_text`
  readout rather than a real list -- it's now `list_options`-driven like direction and mode, consistent with
  everything else.

## Five visualizations, filling most of each screen's center

Raintree's tree (already built, previous round) is now full-width (`8,54` to `232,148`, was `120,52` to
`224,146`) now that the permanent list it used to share the screen with is gone. Four more screens got the same
treatment -- all in the same plain-line, `cv_line`/`cv_pset`, `colors.h`-monochrome-yellow style, no new drawing
technique beyond what Raintree and the dials already established. **Per the coordinator's own scope note, ARP's
TURING mode and SEQ's STEP mode deliberately get nothing this round** -- undecided what those should look like.

- **ENV**: the classic ADSR shape -- rises to peak over Attack, falls to the Sustain level over Decay, a
  plateau at Sustain, falls to zero over Release. Attack/Decay/Release each get a pixel width between a floor
  and a ceiling scaled by their own knob value (not literal milliseconds -- at the extremes every stage would
  otherwise be an indistinguishable sliver or blow out the whole width); Sustain's plateau is a fixed
  representative width, its real duration being open-ended (held as long as a key is down). Recomputed fresh
  every draw -- cheap geometry, no caching needed.
- **EDIT**: the filter's real frequency response, not a stylized curve. `edit_render_response()` actually runs
  `lib/filter_lp12.h`'s own `filter_lp12_set`/`filter_lp12_process` against a sine at each of 48 log-spaced
  frequencies (20 Hz-18 kHz), settles past the filter's own transient, and takes the settled peak as that
  frequency's measured gain -- the genuine coefficients, not a derived formula for this specific SVF variant
  that might not match. Cached and only recomputed when CUTOFF/RESONANCE actually change (a few thousand filter
  calls is nothing for a one-off on a knob turn, not worth repeating every frame). The resonance bump's height
  tracks the Resonance knob because the real filter actually resonates more -- confirmed in a screenshot at
  RES=0.2 (gentle) vs. RES~0.7 (a clear peak).
- **SEL**: the literal waveform of whichever oscillator/Plaits engine is selected, rendered through the exact
  same `osc_*_render`/`plaits_voice_render` calls `app_render` uses for real audio -- not a lookalike. A fixed
  reference pitch (2 cycles across the 120-sample preview buffer) that doesn't track whatever's actually
  playing; refreshed on ALGORITHM/K1-4 change (`sel_preview_dirty`), not every frame -- the three stand-ins are
  nearly free to re-render, but a Plaits engine's render is real synthesis, not worth repeating when nothing
  asked it to. A dedicated Plaits storage buffer and dedicated stand-in oscillator instances, separate from the
  real voices, so the preview never disturbs actual playback.
- **LFO**: the selected shape (triangle/square/random) over one cycle, animated -- a vertical cursor sweeps
  across in sync with the real, live `lfo_phase` (`app_frame` now force-redraws this screen continuously, the
  same treatment Raintree's tree gets, the only two deliberate exceptions to "no animation" besides the boot
  logo). RANDOM has no history buffer to scroll back through, so its "waveform" is an illustrative staircase (a
  deterministic function of position, not the live held sample) -- a judgment call, not the literal value;
  the cursor sweeping over it is still the real thing.

Verified in host-sim: `tests/alpha.txt` screenshots all five at more than one parameter value/topology/shape
each, confirming the shape actually changes (ENV's attack/sustain, EDIT's resonance peak, SEL's BASS vs. SAWX
waveform and a NOISE-knob change, LFO's triangle vs. square), plus one screenshot of a fullscreen list mid-turn
and one past the timeout showing it collapsed with the tree behind it.

## Nine small fixes

A round of small fixes from the user, two of them real bugs:

- **ENV's SELECT was unused; now cycles LINEAR/EXPONENTIAL**, a real change to `lib/envelope_adsr.h`'s segment
  generation (`envelope_adsr_t` gained a `curve` field and both a `*_coef` -- EXP -- and `*_rate` -- LINEAR --
  set of per-stage constants, computed together in `envelope_adsr_set` so switching curve mid-patch needs no
  re-touch of A/D/R). LINEAR moves at a constant rate for a full 0..1 sweep in the given time (so a release let
  go partway through attack/decay finishes proportionally sooner, the usual behavior for a rate-based linear
  envelope); EXPONENTIAL is this file's original asymptotic-approach segments, unchanged. The ADSR
  visualization's segments are now actually curved for EXPONENTIAL (`draw_env_segment`, `env_exp_progress`: the
  same per-sample recurrence `envelope_adsr_process` uses, sampled at a fixed resolution for the shape alone --
  a segment's pixel width already encodes its real duration) and straight for LINEAR, so the picture matches
  the real curve, not just always showing straight lines that happened to also be correct for one of the two.

- **FX's K4 is now "mix" on CLIP too**, matching the other four algorithms (`fx_clip` in `crescent/fx.c`: added
  a dry/wet blend around the existing drive/level math). Defaults to fully wet so CLIP's prior
  always-100%-wet behavior doesn't quietly change for existing patches.

- **Real bug: the transient list was dropping out almost immediately during continuous turning**, not staying
  up for the full 1.5 s idle window it was supposed to. Root cause: every list-driven touch *also* called
  `app_say`, whose own fullscreen toast (900 ms, `msg_until`) took drawing priority over the list
  (`draw()`'s old if/else order) -- so turning the knob again before that 900 ms lapsed (which any real
  continuous turning does) just restarted the toast, and the list itself was never actually on screen except
  in the ~600 ms gap after the *last* touch, right before it collapsed. Not a stale-timestamp bug as first
  suspected -- `last_param_at` was being refreshed correctly on every tick throughout. Fixed by dropping the
  redundant `app_say` call from every `touch_list()` call site (the fullscreen list already shows the current
  choice, in context, strictly more informative than a two-word toast) and, for extra robustness, reordering
  `draw()` so a hot list is checked ahead of `msg_until` regardless.

- **Real bug: turning ARP's HOLD (K4) and SEQ's chord-hold (K4) blanked the rest of the screen.** Same root
  cause as above, one level simpler: both booleans called `app_say` alongside `touch_param`, so flipping either
  triggered the same fullscreen toast every other plain knob touch on those two screens doesn't. (The user's
  own report named "SEL, K4" -- SEL's K4 is a plain oscillator parameter with no hold logic at all; the
  coordinator traced it to these two instead.) Fixed by dropping `app_say` from both, leaving `touch_param`'s
  small transient label, same as GATE/SPEED/every other plain knob already behaved.

- **SEL's oscillator waveform preview now auto-scales to the rendered buffer's actual min/max every redraw**,
  rather than assuming a fixed peak. Root cause: the preview window (2 cycles at a fixed reference pitch) is
  exact for a single-voice oscillator, but SawX sums several intentionally-detuned voices that can't all be
  commensurate with any short window at once -- so the combined waveform's actual peak within that window
  varies depending on where it happened to land, and a fixed assumed scale sometimes left it looking tiny.
  Auto-scaling is the robust fix either way, per the user's own steer, so the buffer length/reference pitch
  were left as they were rather than chasing integer-cycle alignment that SawX's multi-voice design can't fully
  satisfy regardless.

- **LFO's cursor is now a small dot on the curve** (`cv_rect`, 3x3px, `CR_GREEN`) at the exact (phase, value)
  point, not a full-height vertical bar -- `lfo_shape_value()` factored out of the waveform-drawing loop so the
  cursor and the trace always agree on the curve's value at any given phase.

- **EDIT now shows the actual filtered oscillator waveform, dim, behind the frequency-response curve.** Reuses
  SEL's own preview buffer (`sel_preview`, kept current regardless of which screen is showing -- the oscillator
  only ever changes via SEL's own input handling) run through a `filter_lp12_t` with EDIT's live
  cutoff/resonance (`draw_edit_filtered_wave`), recomputed fresh every draw rather than cached: 120
  `filter_lp12_process` calls is nothing, and it needs no dirty-tracking of its own that way. New
  `CR_YELLOW_DIM` in `colors.h` (CR_YELLOW at ~37% brightness) for this kind of secondary-layer-behind-the-main-
  curve use.

- **GLO's value readout no longer looks like a K4 dial.** `draw_glo_screen` used to draw it with `knob_num()`
  at column 3 -- the same screen position a real K4 dial occupies on every other screen -- even though GLO is
  the one screen where ALGORITHM, not a K knob, edits the selected row (SELECT picks the row; intentional,
  GLO's own menu-like exception to the knob-grid screens). Replaced with a plain labeled readout (no dial at
  all) and an explicit "TURN ALGORITHM TO EDIT" hint, so the actual control is unambiguous.

- **Every knob now shows both its name and its current value.** Audited every `knob()` call site; the ones
  missing a value were all generic 0..1 controls with no more specific unit, so a new `knob_pct()` helper
  (percentage, rounded) covers them uniformly -- ARP's GATE/PROB/Raintree's four, SEL's and FX's per-algorithm
  K-knobs, ENV's SUS, EDIT's RES/AMT/KEY, LFO's DEPTH. `knob_num()` (ATK/DCY/REL, CUT/Hz, RATE/cHz, BPM, MIDI
  CH) already had real units and needed no change.

Verified in host-sim: `tests/alpha.txt` now has a dedicated continuous-turning sequence (three separate touches
of ARP's DIRECTION list, 300 ms apart, each screenshotted still fullscreen, confirming the list bug fix),
a screenshot of the HOLD toggle immediately after turning it (confirming the screen stays intact), ENV's
LINEAR curve next to its existing EXPONENTIAL shot, EDIT's dim filtered-waveform layer, SEL's SawX waveform now
filling its height, LFO's dot, all three GLO rows' new readout, and FX's CLIP screen showing MIX. Full test
suite and `--web` build still pass clean.

## SELECT becomes a real, consistent control everywhere

A universal layout change plus a full per-screen reassignment of SELECT's role, worked out by the coordinator
(the table above has the result; this section has the reasoning and what moved where).

**Layout**: SELECT now gets the same knob-style representation as K1-4 -- a dial, a short name, the current
value -- positioned top-left on every screen (`select_knob`/`select_pct`/`select_num`, thin wrappers over a new
`knob_at`/`knob_pct_at`/`knob_num_at` that K1-4's own `knob`/`knob_pct`/`knob_num` now also resolve through, so
there's one drawing routine, not two). The screen title moved top-right to make room (`title()`'s text is now
right-aligned to x=232, same margin as the left edge's x=8). `CONTENT_Y0`/`CONTENT_Y1` (84..148, was 54..148)
is the new shared top of every screen's visualization/content area, below SELECT's dial/label/value and above
the K1-4 row -- every visualization (Raintree's tree, SEL's waveform, ENV's shape, EDIT's response curve and
filtered-wave layer, LFO's waveform) lost a little vertical room (94px tall, now 64px) to make space. A screen
whose ALGORITHM still drives its own list (ARP's mode, SEL's/LFO's/FX's algorithm) shows that list's collapsed-
state label at (124, 36) instead of competing with SELECT's dial for the old (8, 36) spot. HOME has no SELECT
role and draws no dial at all, per the brief -- just its title moving, same as everywhere else.

**Per-screen reassignment** (follows the coordinator's table exactly; two small corrections arrived mid-round,
folded in below):

- **FX: SELECT = MIX**, uniform across all 5 algorithms (`patch.fx_mix`, a new field -- was each algorithm's
  own `fx_k[3]`; `fx.c` reads the new field directly). K4 is free on every algorithm now; left unused rather
  than inventing a speculative 4th param, per the brief -- a candidate for a later round.
- **SEL: SELECT = AUX mix, Plaits engines only** (a mid-round correction: the original brief's "output level"
  idea was replaced with this instead). Every Plaits `Engine::Render()` call actually produces two signals,
  `out` and a second `aux` one, that this wrapper used to throw away entirely -- `plaits_voice_render()` gained
  an `aux_mix01` parameter and now blends `aux` in additively before the per-engine makeup gain and safety
  limiter (`out + aux*aux_mix01`, then the existing `fm_tanhf`); at `aux_mix01 = 0` this is byte-for-byte the
  old out-only behavior. SELECT is **deliberately inert** (no dial drawn at all) on the three stand-in
  oscillators, which have no aux signal -- the user wants to decide separately what goes there later, so this
  stays unwired rather than owning a placeholder that would just be thrown away.
- **LFO: SELECT = DEPTH** (was K2); K2 is freed for the destination (was SELECT), now a plain K-knob discrete
  choice (dial position = index, valtext = name) rather than a fullscreen list -- the same convention ARP's
  SUBDIV/direction already established for a modest-sized enum on a K-knob, reused rather than invented fresh.
- **EDIT: SELECT = Env Amount** (was K3); K3 is freed for a **new, real pre-filter overdrive** (`patch.filter_
  drive`, 0..1): a gated tanh soft clip in `voice.c`, applied to the raw oscillator signal before it reaches
  `filter_lp12_process` -- `if (drive > 0) raw = fm_tanhf(raw * (1 + drive*11))`, so `drive = 0` (the default)
  is an exact passthrough, not just a very-low-gain version of the effect. A real DSP addition, not cosmetic,
  per the brief.
- **ARP: ALGORITHM now exclusively picks the sub-mode** (DISABLED/ARP/TURING/RAINTREE -- was SELECT); **SELECT
  is context-sensitive per sub-mode**, taking over whatever that sub-mode used to put on ALGORITHM, since
  ALGORITHM is now taken: ARPEGGIATE -> HOLD (was K4; K4 freed for DIRECTION, was ALGORITHM); TURING ->
  sequence length (was ALGORITHM); RAINTREE -> topology select+regrow (was ALGORITHM, same one-action-does-both
  design as before); DISABLED -> inert (nothing meaningful, matching SEL's inert treatment for the stand-ins).
- **SEQ (STEP mode): SELECT and ALGORITHM simply swap roles.** SELECT becomes length (was ALGORITHM);
  ALGORITHM becomes the step-index select (was SELECT). KEYS mode's SELECT (switch to STEP) is unchanged.

**The reported bug** ("changing SEQ's step length hides/blanks the screen") was exactly the same root cause
fixed last round for ARP's hold and SEQ's chord-hold: `input_seq`'s STEP-length branch (now on SELECT) was
still calling `app_say("LENGTH", "")` alongside `touch_param`, whose 900ms fullscreen toast blanked the step
grid it had just redrawn. Fixed by dropping that call, same as the hold toggles. Swept the rest of `input_arp`
while in there for the identical pattern and found two more: SUBDIVISION and OCTAVES (both plain K-knobs
already showing their value via the dial itself) also called `app_say` redundantly -- removed both. TURING's
own length `app_say` moved along with the control to SELECT, still redundant with the dial there, so it was
dropped too. The five remaining `app_say` call sites (octave up/down, PLAY/STOP, REC, SAVE/SAVE FAILED, PANIC)
stay as they are: each is a global action with no persistent on-screen readout of its own, so the toast is the
only feedback, not a redundant second display of something already visible.

Verified in host-sim: every screen's SELECT dial and the top-right title are in `tests/alpha.txt`'s
screenshots throughout (every `shot` from this point on in the file shows the new layout); SEL's AUX mix is
confirmed both inert on a stand-in (`osc_aux_mix_pct` stays 0 after turning SELECT on BASS) and live on a
Plaits engine (30% after turning SELECT on Virtual Analog, with an audio capture confirming it's actually
audible and non-clipping); EDIT's new DRIVE is confirmed with its own audio capture; ARP's HOLD-on-SELECT and
DIRECTION-on-K4 are confirmed with hard `arp_hold`/`arp_direction` expectations, not just screenshots; the
SEQ length bug fix is confirmed with a screenshot of the step grid immediately after the length change (still
visible, not blanked) plus a hard `seq_length` expectation.

## Real bug: PLAY/STOP silently broke every note after the first press

**The report**: PLAY/STOP didn't seem to drive the STEP sequencer or ARP/TURING's clocking "anymore." Traced,
not guessed: `seq_tick_sample`/`arp_tick_sample` and the note-trigger chain underneath them (`arp_note_in` ->
`voice_note_on_bend`) were all genuinely firing on schedule -- confirmed by direct state checks (`seq.playhead`
advancing, `voices[0].note`/`gate_on` set correctly) -- yet captured audio was total silence (-180 dBFS) for
*any* note triggered after the first PLAY or STOP press of a session, regardless of trigger path (STEP, ARP,
even a plain physical key). The flag-level checks this alpha's tests had been using (`any_voice_active`,
`rt_excited`) don't look at actual sample output, so this had been invisible to every test run before now.

**Root cause**: `voice_all_off()` (called by PLAY/STOP's panic behavior, `b6e9c43`, a few rounds before this
one -- not from this round's SELECT remap) called `envelope_adsr_init()` per voice. That's correct the first
time, at `voice_init_all()` before anything has ever set real coefficients -- but as a repeatable panic path it
zeroes `attack_coef`/`decay_coef`/`release_coef` (now `attack_inc`/etc., see below) with nothing to ever
recompute them, since `voice_apply_env_times()` only runs from `settings_load()` or an actual ENV knob turn.
Every voice's envelope was stuck with a zero attack rate after the first panic: gate_on correctly, stage
correctly enters `ENV_ATTACK`, value never leaves 0, forever. Fixed with a new `envelope_adsr_silence()` that
drops only the running state (stage, `t`, value), leaving the coefficients alone -- `voice_all_off` uses that
instead of `envelope_adsr_init()` now.

**Verified with real scripted audio captures** (not just screenshots or the `running`/`active` flags that
missed this the first time): `tests/alpha.txt` now has a `wav` capture of STEP mode actually playing back (1.8s,
confirmed non-silent and non-clipping) and another of RAINTREE firing a held chord, both placed *after* the
suite's first PLAY press, specifically to catch a regression of this exact bug.

## SEQ: the "press SEQ again to cycle KEYS/STEP" gesture is gone

Removed per the user's own request -- it didn't match how every other screen picks its sub-mode (ARP uses
ALGORITHM; SEQ's own STEP sub-screen now uses SELECT for length, same pattern). Mode-switching lives entirely
on SELECT now: KEYS -> turning SELECT switches to STEP (unchanged from the previous round); STEP -> SELECT is
length, per the existing remap, so there's no SELECT-driven way back to KEYS from STEP. Judgment call to avoid
a dead end: SEQ stays a plain navigation button everywhere else, but pressing it while already on STEP mode
resets to KEYS -- a one-way "home," not the removed toggle/cycle.

## ENV's SELECT is now continuous, not a 2-way toggle

A correction mid-round: the LINEAR/EXPONENTIAL 2-way toggle added a couple of rounds back wasn't what the user
wanted. SELECT is now a single continuous knob, `patch.env_shape` (0..1, replacing the old `env_curve` enum):
0 is snappy/exponential-feeling, 0.5 is linear, 1 is slow-starting/logarithmic-feeling. `lib/envelope_adsr.h`
no longer has a linear-rate/exponential-recurrence branch at all -- every stage now runs on a normalized
progress `t` (a fixed per-sample increment set by the stage's duration) reshaped by one function,
`envelope_adsr_shape(t, shape01) = t^p`, `p = 2^((shape01-0.5)*4)` (the exponent 4 is tuned by feel, not
derived). Release now starts from `release_start`, the value actually captured at gate-off, rather than always
assuming a full 1.0 -- correct behavior for a release let go mid-attack/decay, which the previous two
implementations both got right for LINEAR but not for the EXPONENTIAL recurrence.

The ADSR visualization reuses `envelope_adsr_shape()` directly so the picture always matches the real curve.
First attempt at this had a real bug, caught by screenshot before committing: scaling *both* the x (time) and
y (value) pixel coordinates by `shape(t)` parametrizes the straight line between a segment's endpoints for
*any* function of `t` -- every sub-step just landed back on the same line, unevenly spaced, no visible curve at
all. Fixed by keeping x linear in `t` and shaping only y, which is what actually bows the line.

## Boot logo, bigger

`tools/gen_logo.py`'s default size went from 96 to 144 (`crescent/logo_data.h` regenerated at 144x144) --
noticeably bigger relative to the 240x240 screen, per the user's own feel; the "CRESCENT" text underneath is
unchanged, `draw_boot_splash()` already centers both from `CRESCENT_LOGO_W`/`H` so no layout code needed to
change.

## The transient list/popup window is shorter

`PARAM_POPUP_MS` (the hot-list fullscreen window and the knob full-name popup both use this one constant, by
design -- see the transient-list round) went from 1.5s to 950ms, per the user's feel that picking a mode via
ALGORITHM felt a bit slow to collapse.

## FX's K4: a one-knob reverb send, always present

K4 (free since MIX moved to SELECT, flagged as a candidate for later) is now a Clouds-style reverb send that
runs *in series after* whichever `fx_algo` just processed the signal, regardless of which one is selected --
turning it up adds reverb on top of clip/delay/reverb/cloud/beads every time, not an alternative to them.
"One-knob": a single 0..1 control sweeps both wet mix and decay/room size together as it's turned up (`decay =
0.3 + k4*0.65`, mix = k4 directly), the classic simple/foolproof one-knob-reverb pattern rather than two
separate parameters.

**Built on `lib/reverb_plate.h`, not a fresh port of Clouds' own `clouds/dsp/fx/reverb.h`.** Read the Clouds
file first, specifically to make this call: it's the same Griesinger/Dattorro topology `reverb_plate.h`
already implements (four allpass diffusers on the input, then a loop of two cross-coupled allpass+delay
tanks) -- the only real difference is Clouds' LFO-modulated delay-line interpolation for a slow shimmer/chorus
smear. Not worth a second, heavier DSP engine (Clouds' own 16K-sample `FxEngine`, a 12-bit delay format, its
own LFO plumbing) for that one textural difference when the plate reverb already vendored and working here
gives a real, good send in the same family. Its own `reverb_plate_t` instance (`fx->send_reverb`), independent
of `FX_REVERB`'s own (`fx->reverb`) -- so the send still works, deliberately reverb-on-reverb, even when
FX_REVERB is the active algorithm too.

Verified in host-sim with a real audibility test, not just a screenshot: a short, fast note, released well
before its own envelope or FX_REVERB's own tail would still be ringing, captured in the silent window
afterward. With K4 maxed: -3.0 dBFS (clearly audible reverb tail). With K4 at 0, same note, same window: -180
dBFS (true digital silence -- proves the tail in the first capture is genuinely the reverb, not some other
leftover signal). Repeated on DELAY (a second, different `fx_algo`) with K4 maxed: -17.0 dBFS, confirming the
send layers on top of a different algorithm's own processing as designed.

## LFO: FX destinations, and a looping ASR shape

**Destinations**: LFODEST gained `LFODEST_FXK1`..`LFODEST_FXK4`, alongside the existing CUTOFF/OSC K1-4.
Applied in `app_render`, not `voice.c`: a destination in that range builds a local `patch_t` copy with just
that one `fx_k[]` slot modulated (`fx_k[slot] + lfo_value*depth`, clamped) and passes *that* to `fx_process`
instead of the real `patch`, the same never-modulate-the-saved-patch pattern `voice_render_sample` already
uses for OSC K1-4. (A full `patch_t` struct copy every sample is more than strictly necessary -- fine for
host/web, worth revisiting once real device CPU budget is being measured.)

**LFO_ASR**: a free-running, self-looping ASR envelope as a 5th shape. Reuses `lib/envelope_adsr.h`'s engine
directly (a dedicated `lfo_asr_env` instance) rather than a second implementation: attack rises to 1.0, an
intentionally tiny fixed decay (5ms) snaps it to the Sustain level, then `lfo_process` calls
`envelope_adsr_gate_off` the instant it sees `ENV_SUSTAIN` -- no dwell, straight into release -- and
`envelope_adsr_gate_on` again the instant it goes idle, so it loops forever. K4 (Slope) is
`envelope_adsr_set_shape`, the exact continuous exponential<->linear<->logarithmic control ENV's SELECT uses.

**While ASR is selected, K1-4 become Attack/Sustain/Release/Slope** (K1/K3 the usual 0-4s mapping, K2/K4 0..1),
per the user's exact spec. SELECT stays DEPTH/Amount, unchanged -- it already meant the same thing the user
asked for. **Judgment call** on the one thing the spec left open: with K1-4 fully spoken for, there's no slot
left for DESTINATION while ASR is selected. Rather than inventing a new control, DESTINATION simply keeps
whatever it was last set to from another shape -- still fully live in the background, just not reachable (or
shown) from the LFO screen while ASR owns K1-4. The waveform visualization's static preview and live cursor
both needed their own ASR-specific handling (`lfo_asr_shape_value`/`lfo_asr_frac`, mapping onto the same
0..1 display space as every other shape, weighted by Attack/Release's actual relative durations) since ASR
has no `lfo_phase` of its own to read -- it runs entirely on `lfo_asr_env`'s stage/t instead.

Verified in host-sim: a destination reaching FX K1, with a real audio capture confirming it doesn't break
anything audibly; two ASR screenshots at different Attack/Release/Slope settings showing the shape visibly
respond (a fast, narrow, plateaued rise at Slope=0% vs. a slow, wide attack and a quick release at the other
settings); a real audio capture with ASR modulating CUTOFF confirming it's actually driving something, not
just a UI-only shape.

## Future Ideas (Internal Notes)

Exploratory ideas kept in implementation notes (not a public roadmap or commitment):

- **USB Audio (in/out):** Currently disabled in `crescent/fm1.toml` because USB isochronous audio overhead caused audio glitching under synth + dual-core FX load. Re-enabling it cleanly requires further CPU/interrupt-budget optimization.
- **More Oxi One–inspired sequencers:** Especially its Turing-like / Stochastic / Matriceal generative sequencer modes.
- **Beady alternative modes:** Explore Mutable Instruments Beads' additional character/quality modes (e.g. Warm/Scorched cassette tape saturation, 12-bit sunny digital delay) and any alternate granular/delay behaviors.
- **More oscillator engines:** Deep-dive DSP recreations inspired by Noise Engineering's **SawX** (supersaw / phase-modulated saw swarm), **Harm** (additive harmonic / spectral folding), and **Bass** (sub-oscillator / folded bass) voices.
- **Alternative UI display modes:**
  - **Minimal / hidden-dials mode:** Hide the bottom `K1–K4` dials so visualizations take over the full screen (showing dials transiently only while turned).
  - **Animated parameter glyphs (Elektron Syntakt–style and beyond):** Replace standard rotary dials with expressive, bespoke per-parameter animations.
- **Presets (save & recall):** Multi-slot patch storage in flash for saving, naming, and recalling user patches directly on the FM-1.
- **User presets & custom samples (preserved across firmware updates):** Let players import/export their own presets and custom sample banks (e.g., via Web MIDI / companion uploader or SD/USB storage) and keep them intact across firmware updates.
- **Crescent vs. Full Moon mode:** Curated **Crescent** mode (focused, streamlined set of the best engines/options) alongside an optional **Full Moon** mode unlocking every engine, mode, and advanced option.
- **Crash report & debug info submission:** A convenient way for players to pull FM-1 crash records, build ID, and diagnostic/debug info (e.g., directly from the web installer/companion page over Web MIDI) and copy or submit a pre-filled bug report.
