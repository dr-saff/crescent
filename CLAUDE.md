# Crescent: notes for Claude Code sessions

Crescent is a custom firmware for the M-VAVE FM-1. It is a fork of
[fm1-base](https://github.com/charlesvestal/fm1-base) (on felucca-bsp), and the app lives in `crescent/`.
`README.md` and `DESIGN.md` describe the platform. `docs/HARDWARE_BRINGUP.md` is the running log of what the
real hardware showed. This file is the handoff between sessions and machines: update it when the picture changes.

## The synth (the user's design)

- A single-part synth with an OP-1-style modal UI: one screen per button. SEQ (KEYS/STEP), ARP
  (off/ARP/TURING/RAINTREE/MARBLES; `docs/MARBLES.md`), SEL (oscillator: 3 own + 24 Plaits engines), ENV, EDIT (filter), LFO (TRI/SQUARE/TURING/MARBLES/ASR;
  K4 = DEST; TURING/MARBLES are tempo-locked stepped versions of the arps),
  FX (CLIP, REVERB, CLOUDS, BEADS: Clouds/Beads-style granular; the Clouds reverb send is GLO REVERB), GLO (REVERB, VOICES:
  POLY x3 / MONO / UNISON x2 / UNISON x3).
- UI rules the user set:
  - **ALGORITHM always picks from a menu** (a full-height list while turning, then a label).
  - SELECT is a knob-style control top-left.
  - K1-K4 are Digitakt-style dials, each with its name and value underneath.
  - **No grey backgrounds**: outlines instead.
  - Palette: Digitakt yellow `#FFB800`, warm white, light green for "alive" things (playheads, read heads).
  - Minimal motion, except live visualizations.
- The RAINTREE arp spec is in `docs/raintree_midi_arpeggiator_specification.md`.

## Build, flash, debug

- Toolchain: `JIELI_TOOLCHAIN=~/.jieli/toolchain AC79_SDK=~/fw-AC79_AIoT_SDK`; on macOS, podman with a
  `docker` shim. See `docs/HARDWARE_BRINGUP.md` Phase 0 to set up a new machine.
- Builds:
  - Device: `.venv/bin/python tools/build.py crescent`
  - Simulator: `tools/build.py crescent --host`
  - Browser emulator: `tools/build.py crescent --web`
- Tests (host): `crescent/build/host/crescent_host crescent/tests/{alpha,step,reverb,marbles,turing,voices,lfo}.txt OUTDIR` (all must pass).
- Flash: `.venv/bin/python tools/fm1_install.py crescent/build/crescent.fwsc --yes`. `--info` shows what runs:
  identity `FM-1_9000`. macOS may show the MIDI port under an old cached name ("Mutable Dreams FM-1").
  Rescue: hold OCT- at power-on.
- Live debugging over USB:
  - `.venv/bin/python tools/fm1_remote.py --port FM-1 log`: crashes, supply rails, timer gaps. Its `late` is
    TIMER5's late ticks, not late audio blocks.
  - The same tool can drive the panel: tap/turn/key.
  - `crashes`/`stats` need `crash_history`/`debug_stats = true` in `crescent/fm1.toml` (off now). `screen` is
    empty: the app doesn't feed the screen reader.
  - Record the FM-1's audio over USB: `ffmpeg -f avfoundation -i ":CRESCENT FM-1" -t 30 out.wav`. It is taken
    after MASTER, so MASTER must be up.
- The app's C++ (Plaits, the Clouds reverb wrapper) **must** get the FPU flags. It once didn't: everything ran as
  soft-float, and Plaits overran and sounded detuned and aliased. `build.py` now fails if soft-float routines
  are linked.

## Status (2026-11-26)

- On the user's FM-1: current `main`. Plaits is **confirmed by ear** (the FPU fix works). Engine levels were matched
  in the host (WAVETABLE was ~25 dB low).
- The analog clock is **dropped** for good (the TRS jack is MIDI in only; findings stay in
  `docs/HARDWARE_BRINGUP.md` Phase 5).
- HOME shows the live audio CPU %, its peak and the late (overrun) audio blocks: the way to check load on the device.

## Next

1. The FX run on the second core (`cpu2 = true`, `cpu2_fallback`; app.c's `fx_job`), one block behind (+5.8 ms):
   CLOUDS with the LFO on its knobs, or RAINTREE keeping all voices busy, overran one core (PEAK 97 %, late
   blocks). HOME shows "FX (CORE 2)" or "FX (1 CORE)". On the device (6a7c542+), RAINTREE + CLOUDS + the LFO on CLOUDS:
   CPU ~70s %, PEAK 79 %, LATE 0, VOICES 50-70 %, FX 20 % (on core 2). The voices now set the ceiling.
2. User to try on hardware: TURING (RANGE/ACCENT/LEGATO), MARBLES, LFO TURING/MARBLES/ASR, GLO VOICES, the Clouds
   reverb, the STEP sequencer, RAINTREE (latching; CENTRE/SPREAD over +-2 octaves; a new tree from a fresh seed on every pick, grown on screen).
3. LFO, every shape: SELECT = DEST, K4 = DEPTH (MARBLES: DEPTH is its SPREAD). ASR: SLOPE left the panel.
4. Possible debug improvements: a `speak()` so `fm1_remote screen` works; screen mirroring if the RAM allows.
