# Crescent: notes for Claude Code sessions

Crescent is a custom firmware for the M-VAVE FM-1. It is a fork of
[fm1-base](https://github.com/charlesvestal/fm1-base) (on felucca-bsp), and the app lives in `crescent/`.
`README.md` and `DESIGN.md` describe the platform. `docs/HARDWARE_BRINGUP.md` is the running log of what the
real hardware showed. This file is the handoff between sessions and machines: update it when the picture changes.

## The synth (the user's design)

- A single-part synth with an OP-1-style modal UI: one screen per button (active page button lit bright; SAVE pulses slowly when dirty). SEQ (KEYS/STEP; STEP: SELECT=LENGTH, K1=STEP, K2=RATE), ARP
  (off/ARP/TURING/RAINTREE/MARBLY/DRONE; `docs/MARBLES.md`; switching active Arp modes and pressing PLAY/STOP keep held/latched notes; DRONE holds the newest held note, 3 in POLY x3, and
  adds a second MARBLY modulator), SEL (oscillator: 24 Plaity engines + SAMPLER), ENV, EDIT (filter), LFO
  (TRI/SQUARE/TURING/MARBLY/ASR/STEPS; SELECT = DEST [CUTOFF, OSC K1-4/KS/KA, FX K1-4/KS/KA], K4 = DEPTH; TURING/MARBLY are tempo-locked stepped versions
  of the arps; STEPS: up to 16 levels set by hand, ALGORITHM picks the step, K2 its value), FX (DISTORT [6 modes on
  ALGORITHM], CLOUDY GRANULAR, CLOUDY STRETCH, CLOUDY LOOPING DELAY, CLOUDY SPECTRAL [22.05 kHz 1024-pt STFT],
  BEADY, PING PONG; SELECT = MIX; ALGORITHM = PITCH -24..+24 st on Cloudy/Beady; OCT- + OCT+
  chord toggles FREEZE without shifting octave; stereo out), HOME (dedicated global Cloudy Reverb: SELECT=MIX, K1=DECAY, K2=HI DAMP, K3=LO DAMP, K4=WIDTH, runs after every FX), GLO (a
  list always on screen, PRESET the cursor, SELECT or K4 the value: ABOUT, CLOCK, MIDI CH, PANIC, PERF [live dual-core CPU/peak/late], TEMPO, VOICES).
- Homage naming in UI & docs: Mutable Instruments-inspired engines/FX are named **Plaity**, **Cloudy** (`Cloudy
  Granular`, `Cloudy Stretch`, `Cloudy Looping Delay`, `Cloudy Spectral`), **Beady**, and **Marbly** to make clear
  they are FM-1-tailored homages rather than unmodified eurorack modules.
- Consistent `SELECT = LENGTH` across pattern/step screens: STEP (`SELECT` Length, `K1` Step, `K2` Rate), TURING (`SELECT` Length, `K1` Prob, `K2` Accent, `K3` Legato, `K4` Range), MARBLY (`SELECT` Length, `K1` Gates, `K2` Deja Vu, `K3` Bias, `K4` Spread), DRONE (`SELECT` Length, `K1` Rate, `K2` Deja Vu, `K3` Dest, `K4` Depth).
- DEJA VU past LOCK (shuffle): the loop is drawn in its own order and the read head jumps among the values.
- UI rules the user set:
  - **PRESET always picks from a menu** (a full-height list while turning, then a label): each screen's type, what
    ALGORITHM did until the redesign's first step. ALGORITHM holds per-screen secondary settings (e.g. DISTORT's 6 curves, Cloudy/Beady PITCH; docs/UI_REDESIGN.md).
  - SELECT and ALGORITHM are hidden: a dial top left only while turned.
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
- Tests (host): `crescent/build/host/crescent_host crescent/tests/{alpha,distort,step,reverb,marbles,turing,voices,lfo,drone,filter,fx_viz,sync,sampler,preset,modpreview,noisepreview,cloudy}.txt OUTDIR` (all must pass).
- Flash: `.venv/bin/python tools/fm1_install.py crescent/build/crescent.fwsc --yes`. `--info` shows what runs:
  identity `FM-1_9000`. macOS may show the MIDI port under an old cached name ("Mutable Dreams FM-1").
  Rescue: hold OCT- at power-on.
- Live debugging over USB:
  - `.venv/bin/python tools/fm1_remote.py --port FM-1 log`: crashes, supply rails, timer gaps. Its `late` is
    TIMER5's late ticks, not late audio blocks.
  - The same tool can drive the panel: tap/turn/key.
  - `crashes`/`stats` need `crash_history`/`debug_stats = true` in `crescent/fm1.toml` (`crash_history` is on: a
    SIX-OP load crashed once, 2026-11-26, not reproduced; read it with `fm1_remote.py crashes --elf crescent/build/crescent.elf`). `screen` is
    empty: the app doesn't feed the screen reader.
  - Record the FM-1's audio over USB: `ffmpeg -f avfoundation -i ":CRESCENT FM-1" -t 30 out.wav`. It is taken
    after MASTER, so MASTER must be up.
- The app's C++ (Plaity, Cloudy reverb, Cloudy Stretch/Looping Delay/Spectral wrapper) **must** get the FPU flags.
  It once didn't: everything ran as soft-float, and Plaity overran and sounded detuned and aliased. `build.py` now
  fails if soft-float routines are linked.

## Status (2026-12-03)

- On the user's FM-1: current `main` confirmed working: Plaity, the second core (FX on it: RAINTREE +
  CLOUDY GRANULAR + LFO on FX peaks at 79 %, no late blocks), the STEP sequencer, TURING's accent, CENTRE/SPREAD/BEND.
- All 4 Cloudy modes (`CLOUDY GRANULAR`, `CLOUDY STRETCH`, `CLOUDY LOOPING DELAY`, `CLOUDY SPECTRAL`) now build
  and link cleanly for both host and real FM-1 hardware, aliasing `fx->grain_buf` (~155 KiB, +16 B SRAM total).
  Cloudy Spectral runs 2x decimated (22.05 kHz) with a 2048-pt `ShyFFT` + `FrameTransformation` pipelined across
  4 audio blocks per hop so peak Core-2 work stays bounded (~1 ms/block).
- The FX run on the second core (`cpu2 = true`, `cpu2_fallback`; app.c's `fx_job`), one block behind (+5.8 ms).
  HOME shows "FX (CORE 2)" or "FX (1 CORE)". The voices (50-70 %, first core) now set the ceiling.
- SAVE writes the patch (OBJ_PATCH) and the ARP screen (OBJ_ARP, 0x9B000). The sequencer is not saved.
- The update loader's screen is in Crescent's colours and font (fm1.toml `loader_theme`, `loader_font`; build.py
  swaps them into a build-dir copy, felucca-bsp untouched).
- The analog clock is **dropped** for good (findings in `docs/HARDWARE_BRINGUP.md` Phase 5).

## Next

1. **The UI redesign** in `docs/UI_REDESIGN.md`. Done: PRESET picks the type from a menu on every screen; SELECT
   and ALGORITHM hidden, shown top left only while turned (app.c draw_ctl_popup), the visualizations over the whole
   upper area; ALGORITHM wired on DISTORT (mode), LFO STEPS (cursor), and Cloudy/Beady (PITCH). Next: give ALGORITHM
   its remaining roles; start from the open questions. Remap first, new features after, one at a time.
2. **STEP: edit the sequence while it runs** (the user's request, not started). Today, running, a key only writes
   with REC on (to the nearest step, quantized, notes added, never removed); without REC it just plays along, and
   the cursor (SELECT) and its toggle edit work only when stopped (seq.c seq_key_event). Wanted: change the pattern
   live: e.g. the cursor's step editable while running (toggle notes in/out, clear a step), the cursor shown on the
   grid while it plays. Decide with the user how it reads against REC's live recording.
3. User to try on hardware: DRONE, MARBLY, LFO TURING/MARBLY/ASR, GLO VOICES, CLOUDY GRANULAR / STRETCH /
   LOOPING DELAY / SPECTRAL (with OCT-/OCT+ FREEZE & ALGORITHM PITCH), BEADY (delay mode).
4. The watcher's 17 ms TIMER5 gaps were each seen right after a flash: likely the boot. Unconfirmed.
5. Possible debug improvements: a `speak()` so `fm1_remote screen` works; screen mirroring if the RAM allows.
