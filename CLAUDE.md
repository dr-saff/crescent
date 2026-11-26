# Crescent: notes for Claude Code sessions

Crescent is a custom firmware for the M-VAVE FM-1. It is a fork of
[fm1-base](https://github.com/charlesvestal/fm1-base) (on felucca-bsp), and the app lives in `crescent/`.
`README.md` and `DESIGN.md` describe the platform. `docs/HARDWARE_BRINGUP.md` is the running log of what the
real hardware showed. This file is the handoff between sessions and machines: update it when the picture changes.

## The synth (the user's design)

- A single-part synth with an OP-1-style modal UI: one screen per button. SEQ (KEYS/STEP), ARP
  (off/ARP/TURING/RAINTREE/MARBLES; `docs/MARBLES.md`), SEL (oscillator: 3 own + 24 Plaits engines), ENV, EDIT (filter), LFO (TRI/SQUARE/TURING/MARBLES/ASR;
  K4 = DEST; TURING/MARBLES are tempo-locked stepped versions of the arps),
  FX (clip, Clouds reverb, Clouds/Beads-style granular; K4 = one-knob Clouds reverb send everywhere), GLO (VOICES:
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

- `main` has the first hardware round merged with another agent's 8 Plaits 1.2 engines (24 in all). It builds,
  all tests pass, and 32,856 B of SRAM are free.
- On the user's FM-1: the build **before** that merge (the hardware round, without the 8 new engines).

## Next

1. Flash the current `main`. Confirm **by ear** and with a USB recording that the Plaits engines sound right
   with the FPU fix. Compare a recording with the host's render of the same engine.
2. User to try on hardware: the Clouds reverb and its K4 send, the reworked STEP sequencer (keys sound, the same
   note clears a step, REC quantizes, SELECT = step, K1 = length), TURING, RAINTREE, and the EDIT envelope view.
3. Parked: an analog clock. TRS **out** is impossible: the jack is a MIDI input only. TRS **in** might work (the
   test plan is in `docs/HARDWARE_BRINGUP.md` Phase 5). The open question to the user: USB MIDI clock out, and/or a
   sync pulse on one audio channel.
4. Possible debug improvements: turn on `crash_history`/`debug_stats`; a `speak()` so `fm1_remote screen` works;
   screen mirroring if the RAM allows.
