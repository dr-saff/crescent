# Crescent: notes for Claude Code sessions

Crescent is a custom firmware for the M-VAVE FM-1. It is a fork of
[fm1-base](https://github.com/charlesvestal/fm1-base) (on felucca-bsp), and the app lives in `crescent/`.
`README.md` and `DESIGN.md` describe the platform. `docs/HARDWARE_BRINGUP.md` is the running log of what the
real hardware showed. This file is the handoff between sessions and machines: update it when the picture changes.

## The synth

- A single-part synth with an OP-1-style modal UI: one screen per button (active page button lit bright; SAVE pulses slowly when dirty).
  - **SEQ** (`STEP` default / `KEYS`; `STEP`: up to **64 steps** in stacked 1–4 rows of 16, `SELECT = LENGTH`, `K1 = STEP`, `K2 = RATE`, up to 12 notes/step; `KEYS`: `K4 = HOLD` with single-note tap-to-release).
  - **ARP** (`OFF` / `ARP` / `TURING` / `RAINTREE` / `MARBLY` / `DRONE`; `docs/MARBLES.md`; `TURING`, `MARBLY`, and `DRONE` support **1–64 steps** with adaptive `4×4`/`8×4`/`8×8` Turing grid + sub-1% low-`PROB` taper and auto-following 16-step Marbly pages; clocks & idle visuals freeze when no notes are held; switching active Arp modes preserves held/latched notes; tapping a lone held key releases it; `PLAY/STOP` stops the arp and releases all notes; `DRONE` latches up to 4 notes in Poly / 3 on capped engines + runs a second 64-step Marbly modulator).
  - **SEL** (oscillator: 24 Plaity engines + **Ringy** [Mutable Instruments Rings: `MODAL` / `SYMPATH` / `STRING` / `FM VOICE` via `SELECT`/`ALGORITHM`, 3-voice cap, reuses Plaits voice storage] + flash-backed `SAMPLER` [loads instrument defaults on entry & stashes/restores Plaity knobs; portamento selects keyzone from target note]; `K4 = AUX` on Plaity; `SELECT = SAMPLE` fullscreen list on Sampler).
  - **ENV** (continuous-shape ADSR with fine 1 ms low-end stepping: `SELECT = SHAPE`, `ALGORITHM = PORTAMENTO` `5 ms – 1.5 s`).
  - **EDIT** (6-mode filter: `LP 12`, `LP 24`, `BP 12`, `HP 12`, `NOTCH`, `COMB`; `K2 = RES` with screaming self-oscillation + electric green curve hue, bipolar `-100%..+100%` on `COMB` and `NOTCH`; `K3 = DRIVE` split pre+post analogue overdrive so resonance feeds straight into grit; `SELECT = ENV AMT` bipolar `-100%..+100%`; `K4 = KEY`).
  - **LFO** (`TRI` / `SQUARE` / `TURING` [1–64 steps, sub-1% `PROB`] / `MARBLY` [1–64 steps] / `ASR` / `STEPS`; `SELECT = DEST` across 35 destinations; `K4 = DEPTH` with fine low-end taper; `STEPS`: `ALGORITHM` picks step, `K2` its level).
  - **FX** (`FX1`) & **HOME** (`FX2`, series after `FX1`, defaults to `REVERB`): both share the full 12-mode stereo FX suite (scrollable list: `NONE` bypass, `DISTORT` [6 high-drive curves on `ALGORITHM`], `CLOUDY GRANULAR`, `CLOUDY STRETCH`, `CLOUDY LOOPING DELAY`, `CLOUDY SPECTRAL` [22.05 kHz 1024-pt STFT, exclusive to one slot], `BEADY`, `PING PONG`, `TAPE DELAY` [`FREE`/`SYNC` on `ALGORITHM`, 0–110% soft-saturating feedback, wow/flutter/wear, reuses `grain_buf`], `REVERB`, `RING MOD` [`FREE`/`TRACK` on `ALGORITHM`, diode-bridge wave morph, stereo quadrature spread], `RINGY` [`MODAL`/`SYMPATH`/`STRING`/`FM VOICE` on `ALGORITHM`, exclusive to one slot, reuses `grain_buf`]; `SELECT = MIX` with fine low-end taper; `ALGORITHM = PITCH -24..+24 st` on Cloudy/Beady; `OCT-` + `OCT+` chord toggles `FREEZE` without shifting octave).
  - **GLO** (persistent cursor across screen switches; `PRESET` moves cursor, `SELECT` or `K4` edits: `ABOUT`, `CLOCK`, `MIDI CH`, `PANIC`, `PERF` [live dual-core CPU/peak/late/build hash], `TEMPO`, `VOICES` [`POLY x4` / `MONO` / `UNISON x2` / `UNISON x3`]).
- Homage naming in UI & docs: Mutable Instruments-inspired engines/FX are named **Plaity**, **Ringy**, **Cloudy** (`Cloudy Granular`, `Cloudy Stretch`, `Cloudy Looping Delay`, `Cloudy Spectral`), **Beady**, and **Marbly**.
- Consistent `SELECT = LENGTH` across pattern/step screens: `STEP`, `TURING`, `MARBLY`, `DRONE` (all up to 64 steps).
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
  - GitHub Pages site (including `web/sampler/` → `sampler/`): `python3 tools/make_site.py ...` / `tools/publish_site.sh`
- Tests (host): all 22 scripts in `crescent/tests/*.txt` (`alpha`, `cloudy`, `distort`, `drone`, `filter`, `fx_viz`, `lfo`, `marbles`, `midi`, `modpreview`, `noisepreview`, `preset`, `reverb`, `ring_mod`, `rings`, `sampler`, `save`, `step`, `sync`, `tape_delay`, `turing`, `voices`) must pass.
- Flash: `python3 tools/fm1_install.py crescent/build/crescent.fwsc --yes`. `--info` shows what runs (`FM-1_37...`). Rescue: hold `OCT-` at power-on.
- Live debugging & stress-testing over USB:
  - `python3 tools/fm1_remote.py --port FM-1 log` / `crashes --elf crescent/build/crescent.elf`
  - `tools/run_stress.sh` / `python3 tools/fm1_stress_test.py` (drives USB MIDI sweeps + captures USB audio from `CRESCENT FM-1` at full scale independent of `MASTER`, checking dropouts/clipping/crashes).
- The app's C++ (Plaity, Rings, Cloudy reverb, Cloudy Stretch/Looping Delay/Spectral wrapper) **must** get the FPU flags. `build.py` fails if soft-float routines or 64-bit multiplies beside loads are linked.
- Keep `loader_font` omitted from `crescent/fm1.toml` so `ota.bin` stays well under m-bootloader's `23,324 B` limit.

## Status (2026-12-05)

- **Standing publish workflow (every finished batch of commits):**
  1. Verify all 22+ host tests (`crescent/tests/*.txt`) and the FM-1 device build pass.
  2. Push `main` to `origin/main` (`git push origin main`).
  3. Rebuild and publish the **`latest (unstable)`** Web Installer slot via `sh tools/publish_site.sh crescent unstable` (updates `gh-pages` `firmware/crescent-latest-unstable.fwsc`, `releases.json`, `install/`, `manual/`, `sampler/`, and `emu/` if `emcc` is available — or reuses existing `gh-pages/emu/` if `emcc` is absent — while preserving all numbered releases and `.rfm1` files).
  4. Remove untracked `crescent/web/` afterwards so the working tree stays clean.
  5. **Never cut a numbered release tag** (`vX.Y.Z`) or GitHub Release unless the user explicitly asks to cut a release.
- Confirmed working on FM-1 hardware (`v0.8.2` soak-tested; post-`v0.8.2` builds clean with `~24.6 KiB` free SRAM, zero soft-double, zero 64-bit mul): 4-voice polyphony (3-voice cap on heaviest engines: `String`, `Modal`, `Bass Drum`, `Snare Drum`, `Rings`), Core-2 offload for dual series FX (`FX1` → `FX2`) + Voice 3 + 10 Hz stereo DC blocker, tear-free `audio_aside` buffering, 44.1 kHz stereo USB audio recording (`CRESCENT FM-1`, auto-muting internal speaker while streaming; headphones unaffected), and full USB/TRS MIDI CC API (`crescent/docs/MIDI.md`).
- `SAVE` persists `OBJ_PATCH` (`PATCH_SIZE_V5`) and `OBJ_ARP` (`ARP_SAVED_V2`) via the append-only `CRL1` NOR log (`0x9B000`). The sequencer pattern is not persisted.
- See `docs/FUTURE_TASKS.md` and `docs/RELEASE_CHECKLIST.md` for completed post-alpha work and remaining `[NEEDS INPUT]` roadmap items.
