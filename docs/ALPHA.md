# Crescent: alpha

The first working alpha of Crescent's own app (`crescent/`, on fm1-base/felucca-bsp): a single-part synth, OP-1
style -- one screen per function (SEQ, ARP, SEL, ENV, EDIT, LFO, FX, GLO, plus a plain HOME status screen), a
knob-per-function page, plain text, no drawings or animation this alpha.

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
| HOME | status | -- | -- | -- | -- | -- | -- |
| SEQ | sequencer | KEYS / STEP (see below) | STEP: length 2-16 | -- | -- | -- | KEYS: chord-hold |
| ARP | arp/Turing | DISABLED/ARP/TURING | ARP: direction; TURING: length | ARP: subdivision; TURING: probability | ARP: octaves | ARP: gate length | ARP: hold |
| SEL | oscillator | (unused) | which of 9 (3 stand-ins + 6 Plaits) | per-algorithm | per-algorithm | per-algorithm | per-algorithm |
| ENV | ADSR | (unused) | -- | attack | decay | sustain | release |
| EDIT | filter | (unused) | -- | cutoff | resonance | env amount | key track |
| LFO | LFO | destination | shape | rate | depth | -- | -- |
| FX | master FX | (unused) | clip/delay/reverb | per-algorithm | per-algorithm | per-algorithm | per-algorithm |
| GLO | settings | row | edit row | -- | -- | -- | -- |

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
