# Crescent: notes for Claude Code sessions

Crescent is a custom firmware for the M-VAVE FM-1. It is a fork of
[fm1-base](https://github.com/charlesvestal/fm1-base) (on felucca-bsp), and the app lives in `crescent/`.
`README.md` and `DESIGN.md` describe the platform. `docs/HARDWARE_BRINGUP.md` is the running log of what the
real hardware showed. This file is the handoff between sessions and machines: update it when the picture changes.

## The synth

- A single-part synth with an OP-1-style modal UI: one screen per button (active page button lit bright; SAVE pulses slowly when dirty).
  - **SEQ** (`STEP` default / `KEYS`; `STEP`: `SELECT = LENGTH`, `K1 = STEP`, `K2 = RATE`, up to 12 notes/step; `KEYS`: `K4 = HOLD` with single-note tap-to-release).
  - **ARP** (`OFF` / `ARP` / `TURING` / `RAINTREE` / `MARBLY` / `DRONE`; `docs/MARBLES.md`; clocks & idle visuals freeze when no notes are held; switching active Arp modes preserves held/latched notes; tapping a lone held key releases it; `PLAY/STOP` stops the arp and releases all notes; `DRONE` latches up to 4 notes in Poly / 3 on capped engines + runs a second Marbly modulator).
  - **SEL** (oscillator: 24 Plaity engines + flash-backed `SAMPLER`; `K4 = AUX` on Plaity; `SELECT = SAMPLE` fullscreen list on Sampler).
  - **ENV** (continuous-shape ADSR: `SELECT = SHAPE`, `ALGORITHM = PORTAMENTO` `5 ms – 1.5 s`).
  - **EDIT** (6-mode filter: `LP 12`, `LP 24`, `BP 12`, `HP 12`, `NOTCH`, `COMB`; `K2 = RES` with screaming self-oscillation + electric green curve hue; `K3 = DRIVE` split pre+post analogue overdrive so resonance feeds straight into grit; `SELECT = ENV AMT`; `K4 = KEY`).
  - **LFO** (`TRI` / `SQUARE` / `TURING` / `MARBLY` / `ASR` / `STEPS`; `SELECT = DEST` across 35 destinations; `K4 = DEPTH`; `STEPS`: `ALGORITHM` picks step, `K2` its level).
  - **FX** (`FX1`) & **HOME** (`FX2`, series after `FX1`, defaults to `REVERB`): both share the full stereo FX suite (`NONE` bypass, `DISTORT` [6 high-drive curves on `ALGORITHM`], `CLOUDY GRANULAR`, `CLOUDY STRETCH`, `CLOUDY LOOPING DELAY`, `CLOUDY SPECTRAL` [22.05 kHz 1024-pt STFT, exclusive to one slot], `BEADY`, `PING PONG`, `REVERB`; `SELECT = MIX`; `ALGORITHM = PITCH -24..+24 st` on Cloudy/Beady; `OCT-` + `OCT+` chord toggles `FREEZE` without shifting octave).
  - **GLO** (persistent cursor across screen switches; `PRESET` moves cursor, `SELECT` or `K4` edits: `ABOUT`, `CLOCK`, `MIDI CH`, `PANIC`, `PERF` [live dual-core CPU/peak/late/build hash], `TEMPO`, `VOICES` [`POLY x4` / `MONO` / `UNISON x2` / `UNISON x3`]).
- Homage naming in UI & docs: Mutable Instruments-inspired engines/FX are named **Plaity**, **Cloudy** (`Cloudy Granular`, `Cloudy Stretch`, `Cloudy Looping Delay`, `Cloudy Spectral`), **Beady**, and **Marbly**.
- Consistent `SELECT = LENGTH` across pattern/step screens: `STEP`, `TURING`, `MARBLY`, `DRONE`.
- UI rules:
  - **First click on closed `PRESET` / `SELECT` list menus** opens the fullscreen list highlighting the current item without changing selection; subsequent clicks step normally.
  - `SELECT` and `ALGORITHM` are hidden: a dial top-left only while turned.
  - `K1`–`K4` are Digitakt-style dials, each with its name and value underneath.
  - **No grey backgrounds**: outlines instead.
  - Palette: Digitakt yellow `#FFB800`, warm white, light green for "alive" things (playheads, read heads, high-resonance glow).
- The RAINTREE arp spec is in `docs/raintree_midi_arpeggiator_specification.md`.

## Build, flash, debug

- Toolchain: `JIELI_TOOLCHAIN=~/.jieli/toolchain AC79_SDK=~/fw-AC79_AIoT_SDK`; on macOS, podman with a
  `docker` shim. See `docs/HARDWARE_BRINGUP.md` Phase 0 to set up a new machine.
- Builds:
  - Device: `.venv/bin/python tools/build.py crescent` (or `--release X.Y.Z`)
  - Simulator: `python3 tools/build.py crescent --host`
  - Browser emulator: `python3 tools/build.py crescent --web`
- Tests (host): all 18 scripts in `crescent/tests/*.txt` (`alpha`, `cloudy`, `distort`, `drone`, `filter`, `fx_viz`, `lfo`, `marbles`, `midi`, `modpreview`, `noisepreview`, `preset`, `reverb`, `sampler`, `step`, `sync`, `turing`, `voices`) must pass.
- Flash: `python3 tools/fm1_install.py crescent/build/crescent.fwsc --yes`. `--info` shows what runs (`FM-1_90...`). Rescue: hold `OCT-` at power-on.
- Live debugging & stress-testing over USB:
  - `python3 tools/fm1_remote.py --port FM-1 log` / `crashes --elf crescent/build/crescent.elf`
  - `tools/run_stress.sh` / `python3 tools/fm1_stress_test.py` (drives USB MIDI sweeps + captures USB audio from `CRESCENT FM-1` at full scale independent of `MASTER`, checking dropouts/clipping/crashes).
- The app's C++ (Plaity, Cloudy reverb, Cloudy Stretch/Looping Delay/Spectral wrapper) **must** get the FPU flags. `build.py` fails if soft-float routines or 64-bit multiplies beside loads are linked.
- Keep `loader_font` omitted from `crescent/fm1.toml` so `ota.bin` stays well under m-bootloader's `23,324 B` limit.

## Status (2026-12-05)

- Confirmed working on FM-1 hardware: 4-voice polyphony (3-voice cap on heaviest engines: `String`, `Modal`, `Bass Drum`, `Snare Drum`), Core-2 offload for dual series FX (`FX1` → `FX2`) + Voice 3 + 10 Hz stereo DC blocker, tear-free `audio_aside` buffering, 44.1 kHz stereo USB audio recording (`CRESCENT FM-1`, auto-muting internal speaker while streaming; headphones unaffected), and full USB/TRS MIDI CC API (`crescent/docs/MIDI.md`).
- `SAVE` persists `OBJ_PATCH` and `OBJ_ARP` (`0x9B000`). The sequencer pattern is not persisted.
- See `docs/RELEASE_CHECKLIST.md` for remaining `v0.8.0` alpha launch tasks and post-alpha roadmap.
