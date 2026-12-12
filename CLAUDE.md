# Crescent: notes for Claude Code sessions

Crescent is a custom firmware for the M-VAVE FM-1. It is a fork of
[fm1-base](https://github.com/charlesvestal/fm1-base) (on felucca-bsp), and the app lives in `crescent/`.
`README.md` and `DESIGN.md` describe the platform. `docs/HARDWARE_BRINGUP.md` is the running log of what the
real hardware showed. This file is the handoff between sessions and machines: update it when the picture changes.

## The synth

- A single-part synth with an OP-1-style modal UI: one screen per button (active page button lit bright; no blinking SAVE LED). All menus are sorted alphabetically with `DISABLED`/`NONE` pinned at the top.
  - **SEQ** (`KEYS` / `STEP`; `KEYS`: 2-row 3-octave OP-1 keyboard + 3-mode Hold `OFF`/`NOTE`/`CHORD` on `K4`; `STEP`: up to **64 steps** in stacked 1–4 rows of 16, `SELECT = LENGTH`, `K1 = STEP`, `K2 = RATE`, up to 12 notes/step).
  - **ARP** (`DISABLED` / `ARP` / `DRONE` / `MARBLY` / `RAINTREE` / `TURING`; `docs/MARBLES.md`; `TURING`, `MARBLY`, and `DRONE` support **1–64 steps**; `ARP` runs free with 16 OP-1 rhythmic patterns; `RAINTREE` picks topology on `ALGORITHM` only and uses root-distance `CENTRE`/`SPREAD`; `DRONE` has hybrid sync/free rate down to `1/64` and targets all 43 modulation destinations including LFO parameters).
  - **SEL** (`PLAITY` [24 engines with bespoke 3D live visuals, named K4 aux knobs, `VIRT AN` `±5c/±12c/±25c/±50c` sub-semitone detune stops, Speech subtitles, BPM-clocked Chiptune arp, DX7 patch names on Six-Op] / `RINGY` [Mutable Instruments Rings: `MODAL` / `SYMPATH` / `STRING` / `FM VOICE`, 3-voice cap, Smoked Gold soundbox & inverted `DAMP` on `STRING`/`SYMPATH`] / `SAMPLER` [flash multi-sampler, alphabetical instrument list]).
  - **ENV** (`ADSR` continuous-shape + `GATE` Buchla 292 vactrol gate; `ALGORITHM = PORTAMENTO` `5 ms – 1.5 s`).
  - **EDIT** (6-mode filter: `BP 12`, `COMB`, `HP 12`, `LP 12`, `LP 24`, `NOTCH`; `5 Hz` floor, screaming self-oscillation, live key-tracked resonance curve, bipolar `-100%..+100%` on `COMB`/`NOTCH`, split pre+post `DRIVE`, bipolar exponential V/Oct `SELECT = ENV AMT` with fine `0.5%/1%` stepping around `0%`).
  - **LFO** (`ASR` / `SQUARE` / `STEPS` / `TRIANGLE` / `WARBLY`; 5 trigger modes `FREE`, `NOTE`, `NOTE LEG`, `FREE RST`, `FREE LEG` on `ASR`/`TRIANGLE`/`SQUARE`; `SELECT = DEST` across **43 destinations** on the shared `LFODEST_*` / `MOD_SOURCES` bus incl. `LFO K1–K4/KA` and `FX1/2 FRZ`; `WARBLY` uses hybrid sync/free rate down to `1/64`).
  - **FX** (`FX1`) & **HOME** (`FX2`, defaults to `REVERB`, `GLO → FX ROUTE` `SERIES`/`PARALLEL`/`FX2 WET`): both share the alphabetical 12-mode stereo FX suite (`NONE` at top, `BEADY`, `CLOUDY GRANULAR`, `CLOUDY LOOPING DELAY`, `CLOUDY SPECTRAL` [22.05 kHz **2048-pt** 6-stage FFT + 3D Glass Plates, exclusive to one slot], `CLOUDY STRETCH`, `DISTORT`, `PING PONG`, `REVERB`, `RING MOD`, `RINGY` [exclusive to one slot], `TAPE DELAY`); all 4 delays share the mirrored hybrid sync/free `TIME` knob; `OCT-` + `OCT+` toggles `FREEZE` strictly on the active freeze-capable FX screen and highlights both OCT LEDs only while viewing that frozen FX screen.
  - **GLO** (persistent cursor, 10 alphabetical rows: `ABOUT`, `CLOCK`, `FX ROUTE`, `LEGATO` [Mono/Unison envelope legato, MIDI CC 68], `MIDI CH`, `PANIC`, `PERF` [incl. battery `%`], `TEMPO`, `VISUALS` [`LIVE`/`WAVE`], `VOICES`, plus K1 battery gauge and title-bar low/charging/full battery icon).
- Homage naming in UI & docs: Mutable Instruments-inspired engines/FX are named **Plaity**, **Ringy**, **Cloudy**, **Beady**, and **Marbly**.
- Consistent controls: `SELECT = LENGTH` across note-pattern screens (`STEP`, `TURING`, `MARBLY`, all up to 64 steps); across all modulators (`LFO` and `DRONE`), `SELECT = DEST`, `ALGORITHM = LENGTH` (for step-based `STEPS`, `WARBLY`, `DRONE`), and `K4 = DEPTH`/`SPREAD`.
- UI rules:
  - **First click on closed `PRESET` / `SELECT` list menus** opens the fullscreen list highlighting the current item without changing selection; subsequent clicks step normally.
  - `SELECT` and `ALGORITHM` are hidden: a dial top-left only while turned.
  - `K1`–`K4` are Digitakt-style dials, each with its name and value underneath.
  - **No grey backgrounds**: outlines instead.
  - **Visual style (preferred going forward):** Pure-black (`#000000`) occlusion wireframe — **no colored fills or textures**, minimal color palette, and 3D relief/interior details conveyed strictly through **softer/darker wire shades** (as in `RAINS`).
  - Palette: Digitakt yellow `#FFB800`, warm white, light green for "alive" things (playheads, read heads, high-resonance glow).
- The RAINTREE arp spec is in `docs/raintree_midi_arpeggiator_specification.md`.

## Build, flash, debug

- Toolchain: `JIELI_TOOLCHAIN=~/.jieli/toolchain AC79_SDK=~/fw-AC79_AIoT_SDK`; on macOS, podman with a
  `docker` shim. See `docs/HARDWARE_BRINGUP.md` Phase 0 to set up a new machine.
- Builds:
  - Device: `python3 tools/build.py crescent` (or `--release X.Y.Z`)
  - Simulator: `python3 tools/build.py crescent --host`
  - Browser emulator: `python3 tools/build.py crescent --web`
  - RemoteFM1: `python3 tools/build.py crescent --rfm1` (or `--rfm1 --release X.Y.Z`)
  - GitHub Pages site (including `web/sampler/` → `sampler/` and `web/presets/` → `presets/`): `python3 tools/make_site.py ...` / `tools/publish_site.sh`
- Tests (host): all **26** scripts in `crescent/tests/*.txt` (`alpha`, `cloudy`, `distort`, `drone`, `env_gate`, `filter`, `fx_viz`, `lfo`, `marbles`, `midi`, `modpreview`, `noisepreview`, `perf_cap`, `plaity_viz`, `preset`, `presets`, `reverb`, `ring_mod`, `rings`, `sampler`, `save`, `step`, `sync`, `tape_delay`, `turing`, `voices`) must pass.
- Flash: `python3 tools/fm1_install.py crescent/build/crescent.fwsc --yes`. `--info` shows what runs (`FM-1_37...`). Rescue: hold `OCT-` at power-on.
- Live debugging & stress-testing over USB:
  - `python3 tools/fm1_remote.py --port FM-1 log` / `crashes --elf crescent/build/crescent.elf`
  - `tools/run_stress.sh` / `python3 tools/fm1_stress_test.py` (drives USB MIDI sweeps + captures USB audio from `CRESCENT FM-1` at full scale independent of `MASTER`, checking dropouts/clipping/crashes).
- The app's C++ (Plaity, Rings, Cloudy reverb, Cloudy Stretch/Looping Delay/Spectral wrapper) **must** get the FPU flags. `build.py` fails if soft-float routines or 64-bit multiplies beside loads are linked.
- Keep `loader_font` omitted from `crescent/fm1.toml` so `ota.bin` stays well under m-bootloader's `23,324 B` limit.
- App Flash ceiling: `crescent.bin <= 581,564 B`, SRAM `<= 475,136 B` (`8,192 B` kept spare). The 83 KiB factory sample bank (`crescent/factory_bank.crsb`) lives in the `FM1B_RES` resource region (`APP_RES_BASE = 0xCB000`, `21` sectors = `84 KiB`, packed into `.fwsc`), leaving `0x9D000..0xCAFFF` (`184 KiB`) for user sample banks and reclaiming ~80 KiB of app Flash. `APP_BACKUP_BUF` borrows main-loop `ui_scratch[3840]` for 0 B extra SRAM.

## Two-Branch Workflow & Channels (`main` vs `dev`) — Read `docs/BRANCHING.md`

- **`main` (stable):** Bug fixes, small incremental features, docs, and numbered releases (`vX.Y.Z`). Numbered releases are cut **only from `main`** (`sh tools/publish_site.sh crescent X.Y.Z`), updating `/`, `/manual/`, `/emu/`, `/presets/`, `/sampler/`, and `/install/` (defaulting to `X.Y.Z`) while **preserving** `dev`'s `crescent-latest-unstable.fwsc` and `/emu-dev/`. Do **not** run `publish_site.sh crescent unstable` from `main` (that belongs to `dev`).
- **`dev` (unstable / experimental):** Brand-new full features under active development (new oscillators, FX, sequencers). Push to `origin/dev` and publish via `sh tools/publish_site.sh crescent unstable` (then `rm -rf crescent/web`), updating `firmware/crescent-latest-unstable.fwsc`, `/install-dev/` (defaults to `latest (unstable)`), and `/emu-dev/` while **preserving** the public stable site and `/install/` default.
- **Promotion rule:** Always **rebase `dev` on top of `origin/main`** (`git fetch origin && git rebase origin/main` + `git push --force-with-lease origin dev`); **never merge `dev` into `main`** unless the user explicitly asks to graduate a feature to stable. Never cut a numbered release tag or GitHub Release unless explicitly requested.
- Full details & multi-agent coordination rules: **`docs/BRANCHING.md`**.

## Status (2026-12-10 — `v1.1.0`)

- **`v1.1.0` shipping state (`FM-1_37010100`):** 4-voice polyphony (3-voice cap on heaviest engines), Core-2 offload for dual FX + Voice 3 + 10 Hz DC blocker, `audio_aside` + `audio_ahead` buffering, 44.1 kHz stereo USB audio recording, 10 kHz encoder scan, glitch-free append-only `CRP2` 64-slot preset log (`crescent/preset.h`, TLV format), first-boot default **`ORGANIC ARP`** on blank units (never overwriting existing saves/presets), built-in **v1.0 Factory Bank** (`ORGANIC ARP`, `AETHERIC CALLS`, `FUNGAL GROWTHS`) in `web/presets/index.html`, 5-mode LFO triggers (`FREE`/`NOTE`/`NOTE LEG`/`FREE RST`/`FREE LEG`), Mono/Unison `GLO → LEGATO`, `5 Hz` filter floor + exponential V/Oct `ENV AMT`, `VIRT AN` sub-semitone detune stops, and centralized `MOD_SOURCES` modulation bus.
- See `docs/BRANCHING.md`, `docs/FUTURE_TASKS.md`, and `docs/RELEASE_CHECKLIST.md` for workflow, completed work, and remaining roadmap items.
