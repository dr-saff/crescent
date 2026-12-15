# Crescent Post-v2.0 Backlog & Agent Handoff Specs

Living engineering backlog for **Crescent** (`dr-saff/crescent`, currently **`v2.0.0`**, `FM-1_37020000`).

Every task is tagged with one of two statuses:

- **`[READY]`** — Self-contained, unambiguous, and safe for an agent to pick up and implement straight away without user input.
- **`[NEEDS INPUT]`** — Has open product, UX, or artistic decisions; discuss the listed questions with the user before writing code.

---

## 0. Engineering Invariants (Read First!)

Any agent picking up a `[READY]` task **must** preserve these invariants:

1. **Hardware Constraints (FM-1 / AC7911B Dual-Core 32-bit DSP):**
   - **Flash & SRAM budget:** `crescent.bin <= 581,564 B`, total SRAM is 475,136 B (`~10.3 KiB` currently free, `8,192 B` kept spare). Do not bloat static buffers or `voice_t` / `fx_slot_t`; reuse the shared `fx_slot_t` union (`96,000 B` `grain_buf` / `clouds_reverb_t`) whenever adding new FX.
   - **Single-precision FPU only:** Zero `double` literals or `double` math (always use `f` suffixes and `fm_*` / `float` helpers). `tools/build.py` checks the ELF and fails if soft-double routines appear.
   - **No 64-bit multiplies inlined beside loads:** `tools/build.py` fails the build if the compiler emits a 64-bit multiply beside a load (e.g. avoid `uint64_t * uint64_t` or `uint64_t / uint64_t` in `lib/turing_machine.h` or DSP code).
   - **No `third_party/vendor/mutable-instruments/` or `bsp/` edits:** Keep vendored Mutable Instruments DSP and `felucca-bsp` untouched; write glue/wrappers under `crescent/`.
   - **Real-time audio safety:** No allocations, no blocking I/O, no `printf`, and no SPI flash erases on the audio path (`voice.c`, `fx.c`, `arp.c`).
2. **Save / Patch Backward Compatibility (`SAVE` & `CRP2` Presets):**
   - Existing `patch_t` fields (`crescent/state.h`) and `arp_saved_t` fields (`crescent/app.c`) are stored in forward-compatible delta-TLV format (`crescent/preset.h`, `CRP2` append-only 512 B log).
   - **Never reorder, resize, or change the meaning of existing TLV tags or enum values** (new `FX_*` algorithms MUST be appended after `FX_NONE` and before `N_FX`, positioned in the UI via `FX_ORDER[N_FX]`).
   - **Central Modulation Bus (`LFODEST_*` / `MOD_SOURCES`):** All modulators (`LFO`, `DRONE`, and any upcoming sequencer/mod lane) MUST share the single `LFODEST_*` enum (`N_LFODEST`), alphabetical `LFODEST_ORDER` (`NONE` pinned at top), `draw_lfodest_list()`, and `mod_t` (`MOD_SOURCES`, `mod_at()`, `mod_targets()`). To add a new modulator source, increment `MOD_SOURCES` in `crescent/state.h` and populate its `dest[i]` / `v[i]` slot.
3. **Documentation & Tests:**
   - Update `crescent/docs/MANUAL.md` (and `crescent/docs/MIDI.md` if MIDI CCs change) for every user-facing feature.
   - Add or extend host test scripts under `crescent/tests/*.txt` (all 26+ tests must pass).
   - Never commit `crescent/build/` or `crescent/web/`.
   - Keep `loader_font` omitted from `crescent/fm1.toml`.
4. **Build & Verification Commands:**
   ```bash
   # 1. Host simulator + full automated test suite (26+ tests)
   python3 tools/build.py crescent --host
   for t in crescent/tests/*.txt; do
     echo "=== $t ==="
     crescent/build/host/crescent_host "$t" || exit 1
   done

   # 2. FM-1 hardware firmware (verifies SRAM, single-precision FPU, no 64-bit mul, .ram_text)
   JIELI_TOOLCHAIN="$PWD/.toolchain/jieli/toolchain" \
   AC79_SDK="${AC79_SDK:-$HOME/fw-AC79_AIoT_SDK}" \
   python3 tools/build.py crescent

   # 3. Browser WASM emulator + RemoteFM1 .rfm1 (emcc on PATH)
   python3 tools/build.py crescent --web
   python3 tools/build.py crescent --rfm1
   ```
5. **Two-Branch (`main` Stable vs `dev` Unstable) & Release Policy (see [`docs/BRANCHING.md`](BRANCHING.md)):**
   - **`main` (stable branch):** Bug fixes, small incremental features, docs, and features explicitly graduated from `dev` by the user. Numbered releases (`vX.Y.Z`) are **always cut from `main`** (`sh tools/publish_site.sh crescent X.Y.Z`), updating `https://dr-saff.github.io/crescent/` (landing, manual, stable `emu/`, and `install/` defaulting to the latest numbered release) while **preserving** the existing `dev` unstable firmware & `emu-dev/`. Do not run `publish_site.sh crescent unstable` from `main`.
   - **`dev` (unstable / experimental branch):** Brand-new full features under active development (e.g. new oscillators, FX, sequencers) that must NOT reach `main` until explicitly approved. After finishing commits on `dev`, verify host tests + FM-1 build, `git push origin dev`, and run `sh tools/publish_site.sh crescent unstable` (then `rm -rf crescent/web`), updating `firmware/crescent-latest-unstable.fwsc`, `install-dev/` (`https://dr-saff.github.io/crescent/install-dev/`), and `emu-dev/` (`https://dr-saff.github.io/crescent/emu-dev/`) while **preserving** the public stable landing, manual, `emu/`, and `install/` default.
   - **Promotion rule:** You may merge `main` into `dev` to bring stable fixes into `dev`, but **never merge `dev` into `main`** unless the user explicitly asks to graduate a feature to stable.
   - **Do NOT cut a numbered release tag** (`vX.Y.Z`) or GitHub Release unless the user explicitly asks to cut a release.

---

## 1. Completed (`[DONE]` — Landed through `v1.1.0`)

1. **`[DONE]` Bipolar Filter Envelope Amount (`-100%..+100%`)** (`dd561bb`) — `patch.filter_env_amt` bipolar on `EDIT` `SELECT`, MIDI CC 77 (`64` = `0%`), `dial_bipolar` UI, downward cutoff ducking in `voice.c`, tested in `filter.txt` & `midi.txt`.
2. **`[DONE]` Negative Resonance for `COMB` & `NOTCH` Filters** (`dd561bb`) — signed `-1.0f..+1.0f` feedback on `COMB` (hollow odd-harmonic resonance) and `NOTCH` (inverted resonant formant peak) in `lib/filter_multi.h`, analytical magnitude curves, bipolar MIDI CC 71, tested in `filter.txt` & `midi.txt`.
3. **`[DONE]` Turing Machine: 64 Steps + Scaled-Down Grid + Sub-1% Low-`PROB` Sensitivity** (`667b992`) — `TM_MAX_LEN = 64` `uint64_t` shift register (zero 64-bit mul/div), `ARP_SAVED_V2` backward-compatible `tm_reg64`, padded adaptive `4×4`/`8×4`/`8×8` grid, symmetric 51-step `TM_PROB_STEPS` taper down to `0.1%`, tested in `turing.txt` & `lfo.txt`.
4. **`[DONE]` Marbles (Marbly) & DRONE up to 64 Steps** (`1fe3ba7`) — `MARBLES_MAX_LEN = 64`, auto-following 16-step pages with page indicator dots in `draw_marbles()`, 64-bar `DRONE` and `LFO` `MARBLES` views, tested in `marbles.txt`, `drone.txt`, & `lfo.txt`.
5. **`[DONE]` Step Sequencer (`STEP`) up to 64 Steps** (`1706566`) — `NSTEPS = 64` with stacked `1..4` rows of 16 cells in `draw_seq_screen()`, tested in `step.txt`.
6. **`[DONE]` Knob Taper & Low-End Sensitivity Audit** (`038277e`) — `step_fine_low()` (`0.5%` <6%, `1%` 6–16%, fractional `<10%` readout) on LFO/DRONE depth, Marbly `SPREAD`, FX1/FX2 `MIX`, and `DISTORT` `DRIVE`; `step_dejavu()` (`1%` around `LOCK`); `step_env_time()` (`1 ms` 1–20 ms) on `ENV` `A`/`D`/`R`.
7. **`[DONE]` Gritty Tape Delay FX (`FX_TAPE_DELAY`)** (`514d509`) — enum `9`, reuses `fx_slot_t.mem.grain_buf` (`0 B` extra SRAM), `FREE`/`SYNC` via `ALGORITHM`, slewed `TIME`, `0–110%` soft-saturating `FEEDBACK`, `WEAR` (wow/flutter/hiss/dropouts/HF erosion), `TONE`, animated reel-to-reel visual, tested in `tape_delay.txt`.
8. **`[DONE]` Ring Modulator FX (`FX_RING_MOD`)** (`375ca4a`) — enum `10`, `FREE` (`1 Hz..4 kHz`) / MIDI note-`TRACK` (`0.25×..4.0×`) via `ALGORITHM`, continuous sine→tri→diode-bridge `WAVE`, `0–180°` stereo quadrature `SPREAD`, post-LPF `TONE`, dual polar sideband ring visual, tested in `ring_mod.txt`.
9. **`[DONE]` Port of Mutable Instruments Rings (Voice + FX)** (`11f5e9f`) — `OSC_RINGS` (enum `25`, 3-voice cap, placement-new'd inside `voice_t.plaits_storage`, `PATCH_SIZE_V5`) and `FX_RINGS` (enum `11`, exclusive to one slot, placement-new'd inside `fx_slot_t.mem.grain_buf`) with `MODAL`, `SYMPATH`, `STRING`, and `FM VOICE` models, `CREDITS.md` attribution, and `rings.txt` test (`+4 B` total SRAM for both!).
10. **`[DONE]` Hosted Web Sample Bank Manager (`web/sampler/` on `gh-pages`)** (`1415be4`) — verified `web/sampler/index.html` (`CRSB` v1, `0x9D000..0xE0000`), bundled into `tools/make_site.py` (`out/sampler/`) with GoatCounter analytics and landing-page link in `crescent/site/landing.md`.
11. **`[DONE]` Tabled Bugfix: Sampler Multi-Zone Discontinuity & Portamento Keyzone Selection** (`114eeb0`) — `osc_handle_sampler_transition()` stashes/restores Plaity knobs and loads instrument defaults on entering `OSC_SAMPLER`; `osc_sampler_note_on_glide()` selects keyzone from target note; tested in `sampler.txt`.
12. **`[DONE]` 64-Slot Glitch-Free `CRP2` Preset Bank, Web Preset Manager & v1.0 Factory Bank** (`v0.9.0`–`v1.0.0`) — 64 OTA-safe TLV preset slots (`CRP2` append-only zero-erase log + `audio_ahead`), `00 INIT PATCH`, Quick-Save/Restore/Undo, `ORGANIC ARP` blank-unit first-boot default, and built-in 3-preset v1.0 Factory Bank + Performance Capture in `web/presets/index.html`.
13. **`[DONE]` `v1.0` Launch & Showcase Videos** — rendered 4-scene emulator-only promo cuts (`16:9` 48s, `9:16` 48s, `1:1` 22s) via `crescent_host` + `Pillow` + `ffmpeg`.
14. **`[DONE]` Polyphonic Animation Slowdown Fix** — converted `OSC_RINGS` SEL phase/decay, `RAINTREE` spring sub-stepping + excitation decay, and `EDIT` FFT falloff to wall-clock `dt_s`, raised visualizer `dt` clamps to `0.25s`, and stopped `sel_preview` from spinning full-screen redraws when polyphonic voices are busy in Live mode.
15. **`[DONE]` Filter `5 Hz` Floor & Subtle V/Oct Filter Envelope Amount** — lowered filter cutoff floor to `5 Hz` across `lib/filter_multi.h`, `voice.c`, `app.c`, and MIDI CC 74; switched positive ADSR filter envelope sweep to exponential V/Oct (`11.5` octaves); added `step_bipolar_fine_zero()` (`0.5%` <6%, `1%` 6–16%, `2%` above) with fractional `.5%` dial readout.
16. **`[DONE]` Reverb `0%` Send Visual Freeze Bugfix** — replaced wall-clock `now_ms` inside `draw_fx_reverb()` with accumulated `rev_t[slot]` that only advances when `mix > 0%` and audio is live, and gated both `FX1`/`FX2` Reverb animation checks on `fx_slot_mix_eff(slot) > 0.001f`.
17. **`[DONE]` Plaity Virtual Analog Sub-Semitone Detune & Centralized Modulation Bus (`MOD_SOURCES`)** — added symmetric `±5c`, `±12c`, `±25c`, `±50c` stops around `UNI` on `PLAITY VIRT AN` `K3 DETUNE` (`step_va_detune` + unified cent/semitone formatter `fmt_st_ex`, zero preset/MIDI breakage); parameterized `mod_t` with `MOD_SOURCES` and shared `mod_at()` / `mod_targets()` over the single `LFODEST_*` / `LFODEST_ORDER` target list so `LFO`, `DRONE`, and any upcoming sequencer/modulator share the exact same 43 destinations.
18. **`[DONE]` 5-Mode LFO Triggers (ASR/TRIANGLE/SQUARE) & `GLO → LEGATO` (Mono/Unison)** — expanded `LFO` `MODE` on `ASR`, `TRIANGLE`, and `SQUARE` to `FREE`, `NOTE`, `NOTE LEG`, `FREE RST`, and `FREE LEG` (bipolar single-cycle one-shot on `TRIANGLE`/`SQUARE`, unipolar on `ASR`, legato-aware across overlapping keys & Turing/Arp glides); added alphabetical `GLO → LEGATO` (`OFF`/`ON`, `PTAG_ENV_LEGATO`, MIDI CC 68) skipping envelope retrigger on overlapping keys in `MONO` and `UNISON` modes only (not `POLY`).
19. **`[DONE]` Plaity Modal `MALLET` (`K4` / `AUX`) Makeup Gain Boost** — applied a `3.5×` aux makeup boost for `PLAITS_MODAL` in `crescent/plaits_wrap.cc` (protected by `fast_soft_limit`), making the raw mallet strike impulse clearly audible over the 24-mode resonator at normal attack times.
20. **`[DONE]` Default / Template Patch When Creating a New Patch (`PRESETS`)** — added global `patch.default_preset_slot` (`PTAG_DEF_PRESET = 0x3C`, `0` = `00 INIT PATCH`, `1..64` = user slot, `0 B` extra SRAM), `SELECT` `TEMPLATE` picker (cycles `00 INIT` + occupied slots, marked `D` in the list, auto-resets if cleared), and `K4` `NEW` (`TURN>`) on empty slots to start fresh from the template without overwriting any slot until `SAVE`.

---

## 2. Open Post-v2.0 Backlog

Do **not** implement `[NEEDS INPUT]` items without aligning on the listed design questions with the user first.

### [READY] 0. UI Bugfix: Move `KA` & `KS` Parameter Overlays to `K1` Position (Fixes `STEP SEQ` Readability)
- **Symptom:** In `STEP SEQ`, turning `ALGORITHM` (`KA`, probability / `A:B` trig condition) draws its overlay at the top-left of the screen, directly overlapping the active yellow step cell — making the readout unreadable whenever the yellow step sits under it.
- **General Fix (next release):** Render `KA` (`ALGORITHM`) and `KS` (`SELECT`) transient parameter overlays in the bottom-left **`K1`** knob slot (over a clean solid black backdrop, replacing the `K1` dial while turned) instead of at the top-left of the screen across standard UI screens, avoiding collisions with top-aligned step grids, titles, and visualizers.
- **Files:** `crescent/app.c` (`select_knob` / `algo_knob` / `select_pct` helpers and callers across `STEP`, `FX`, `SEL`, `EDIT`, `ENV`, `LFO`, `ARP`, `SEQ`), plus host visual verification screenshots.

### [READY] 0b. UI Bugfix: Reflect Active `STEP SEQ` Parameter Locks on Target Knobs
- **Symptom:** When `STEP SEQ` plays back parameter locks (P-Locks), the corresponding destination knobs on other screens (`SEL`, `EDIT`, `ENV`, `LFO`, `FX`, `HOME`, `ARP`) do not visually show the active locked value / modulation indicator (unlike LFO / Drone / Costeria modulation).
- **Fix (next release):** Feed active P-Lock overrides (`plock_apply()` / effective locked values on the playing step) into the knob / modulation-dot rendering path so target dials visually reflect the locked step's parameter value (and/or show an active lock indicator) while `STEP SEQ` is playing.
- **Files:** `crescent/plock.h` (query active P-Lock value/presence per `LFODEST_*`) and `crescent/app.c` (`knob` / `mod_targets` / per-screen draw functions), plus host visual verification in `crescent/tests/step_plock.txt`.

### [NEEDS INPUT] 1. Audio-Rate Modulation ("Audio-Rate LFO")
Use live audio tapped from the oscillator or filter as an audio-rate modulation source (filter FM, cross-mod, metallic/ring-mod textures).

- **Open Questions:**
  - Should this be a new `LFO` shape (e.g. `AUDIO` tapping post-osc or post-filter mono sum) or a per-voice modulation route (`voice.c`) so chords don't intermodulate polyphonically?
  - Which destinations should be supported at audio rate (Cutoff, Pitch/FM, Timbre, Morph, Amp/AM)?
  - Acceptable voice-count cap if per-voice audio-rate modulation increases CPU on heavy Plaits engines?

### [ON DEV] 2. Unconventional Chorus / Phaser FX — `SAP` (`FX_SAP`)
Implemented on `dev` (`FX_SAP = 14`, available in both FX1 and FX2, `+0 B` extra static SRAM via `fx_slot_t.mem.grain_buf`, `+0 B` `patch_t`) with 5 botanical hybrid algorithms selectable via `ALGORITHM`, each paired with a bespoke 240×154 live visual in `crescent/sap_viz.h`:
- `0 LATEX`: Self-PM / L↔R Cross-FM through-zero flanger (`CENTER`, `SELF-PM`, `X-FM`, `DAMP`).
- `1 WOUND`: Ghost-Multiply phaser morphing `dry + AP(dry)` → `dry × AP(dry)` (`CENTER`, `GHOST`, `RESO`, `RATE`).
- `2 CONE`: Kleimola 12-stage quadrature audio-rate all-pass FM (`FREQ`, `INDEX`, `BIAS`, `WAVE` `SIN +FB`/`S&H -FB`).
- `3 SLICE`: Starved-BBD 4-tap chaos swarm driven by a live Core-2 3D Lorenz attractor (`CHAOS`, `DRIFT`, `STARVE`, `SPUTTR`).
- `4 BURL`: Whirlpool Feber mashup — envelope-whipped counter-rotating 16th-order Hilbert SSB shifter + wavefold ↔ L×R cross-ring feedback (`SPIN`, `VORTEX`, `MORPH`, `WHIP`).
- **Held back from `v2.0` (`dev`-only):** Not ready for `main` — keep `FX_SAP` on `dev` and exclude it when graduating `v2.0` features (`RIFTIA`, `RAINS`, `DRYADS`/`TRYADS`, `PARCH`, `COSTERIA`, `STEP` P-Locks, `GLO → LARGE UI`, performance optimizations) to `main`. (Bonus: omitting `FX_SAP` + `sap_viz.h` also frees ~12+ KiB Flash headroom on `main`.)

### [NEEDS INPUT] 3. Unquantized Tape Sequencer (`SEQ`)
Free-running real-time note/chord loop recorder (unquantized timing like an OP-1 / magnetic tape loop, with overdub and loop-length/varispeed potential).

- **Open Questions:**
  - Should it be a new mode inside the `ARP` screen (alongside `STEP`, `TURING`, `MARBLES`, `DRONE`, `RAINTREE`) or a mode toggle inside `STEP`?
  - Exact live workflow for `REC`, `PLAY`, overdub, undo/clear, and setting loop length (first-pass length vs bar-locked vs free ms)?
  - Should it support varispeed / half-speed / reverse playback, and how many events should fit in SRAM / `SAVE`?

### [NEEDS INPUT] 4. Curated Factory Sampler Bank
Replace/expand the 6 procedural factory instruments in `crescent/factory_bank.crsb` (`FM1B_RES` resource region at `0xCB000..0xDFFFF`) with curated original / CC0 / license-safe recordings.

- **Open Questions:**
  - User needs to select/provide the source recordings (and verify licenses/credits for `CREDITS.md`), target instruments, and flash budget split.

### [NEEDS INPUT] 5. RemoteFM1 (`.rfm1`) iOS Hardware Verification & Listing
`crescent-1.1.0.rfm1` is already built and published on `gh-pages`.

- **Open Questions / Manual Steps:**
  - Test `crescent-1.1.0.rfm1` on physical iOS/macOS RemoteFM1 to verify audio, UI, and touch responsiveness.
  - Submit listing request/PR to `Quixotic7/RemoteFM1FW` once verified.

---

## 3. Beyond Crescent 1.0 (`[RESEARCH / BRAINSTORM]`)

Longer-horizon ideas to research and evaluate after `v1.0`. Ideas here may turn into standalone oscillators, existing-engine recipes, arpeggiators, FX, or Voice + FX hybrids depending on preliminary DSP and UX research.

### Upcoming `dev` Features — One-Line Pitches
- **Dryads and Tryads:** Overdrive two and three resonators with feedback. Wild and hard to tame, embrace their energy.
- **Costeria:** Sequence via the growth and evolution of bacterial colonies. Life finds a way.
- **Rains:** Shower drops on various materials. From cool drizzle to warm monsoon.
- **Riftia:** Explore additive madness and exotic tuning systems. From the abyss to outer space.
- **Parch:** Record notes and automation with a classic tape workflow. The simplest stories are the best.

### [RESEARCH] 1. "Saffisms" — New Oscillator / Instrument Category (`OSCFAM_SAFFISMS`)
A new top-level instrument category on `SEL` (alongside `PLAITY`, `RINGY`, and `SAMPLER`) housing original Dr. Saff sound-design engines, with preliminary feasibility and placement research tracked in **[`docs/SAFFISMS.md`](SAFFISMS.md)**.

- **Idea #1 — `RAINS` (Hybrid Rainstick / Micro-Percussion / Bell Swarm):**
  - Hybrid swarm, noise, and lightweight harmonic/resonant physical model of many small voices: morphs from an atonal cascading rainstick (noisy micro-clicks tumbling down a tube) to jingle bells / bell-tree / large shaken frames of tiny bells & micro-cymbals as drop tonality and release increase.
  - **Proposed Controls (All 6 Knobs — `K1`–`K4` + `SELECT` + free `ALGORITHM`):** Tonality (`K1`), Release (`K2`), Spread (`K3` — simultaneous tonal bells + dry clicks), Density/Flow (`K4`), Stereo Width/Pitch (`SELECT`), plus the free **`ALGORITHM` (`KA`)** knob (e.g. decoupling `PHYSICS/MODE` — `DRIZZLE`/`RAINSTICK`/`SHAKER`/`GUSTS` — from density, or choosing `MATERIAL/SCALE` body).
  - **Dual Voice + FX Potential:** Like `RINGY` (`OSC_RINGS` + `FX_RINGS`), `RAINS` could also live as a stereo FX (`FX_RAINS`) — especially notable because Crescent's voice bus is currently mono while Core 2's FX slots are natively stereo (0 B extra static SRAM via `plaits_storage` / `fx_slot_t.mem.grain_buf`). Visual sketches explored: Tilted Rainstick Tube, Shaken Bell Frame, Dark Pond Ripples, and Cymbal Canopy. See **[`docs/SAFFISMS.md`](SAFFISMS.md)**.
- **Idea #2 — `COSTERIA` (Vegetal Growth / Cellular Automata Sequencer-Arp):**
  - Organic sequencer/arp driven by continuously growing/mutating vegetal bodies (mycelium, lichen, vines, excitable cellular automata) — **dissonant and wild by nature** (clashing microtonal clusters via `voice_note_on_bend()`, blooms, crowding, and die-back), likely living on the `ARP` screen.
  - Very light on SRAM (`~256–768 B`, or `0 B` if unioned with `rt_branches`) and CPU; see **[`docs/SAFFISMS.md`](SAFFISMS.md)** for preliminary notes and open questions.
- **Idea #3 — `RIFTIA` (Dissonant / Non-Western Additive Oscillator — 4ms Ensemble Oscillator–Inspired):**
  - 16-partial additive/ensemble synth tuned to dissonant, non-Western & inharmonic intervals (Compressed Gourd, Pelog, Slendro, rare Consonant Oasis, Bohlen-Pierce, Chladni Plate, Prime Clang, Golden Spiral) with **6-knob layout**: `K1 CENTR`, `K2 SHAPE`, `K3 TUNING`, `K4 DETUNE` (divergent opposing detune), `SELECT BUMPS`, and **`ALGORITHM TWIST`** (4ms Ensemble Oscillator–inspired Phase-Warp → Wavefold → adjacent-partial Cross-FM, ~2–3 FLOPs/partial, 0 B extra SRAM inside `plaits_storage`).
  - **Visual direction:** Dark 3D chiaroscuro **Calcite Tumor-Chimneys** with solid-black occlusion and seamlessly merged amorphous lobes/burls (true log-frequency X spacing, amplitude height, opposing lean/crook for detune, optional `TWIST`-reactive deformation & crater rim heat). See **[`docs/SAFFISMS.md`](SAFFISMS.md)**.
- **Idea #4 — Coupled Physical Models with Strong Mutual Feedback & Analog Overdrive *(working name TBD)*:**
  - Physical-modeling oscillator combining multiple coupled resonators with strong mutual cross-feedback and embedded analog-style overdrive/saturation inside the feedback paths (pushing from sympathetic resonance into nonlinear lock-in, pitch-pulling, and gritty self-oscillation). See **[`docs/SAFFISMS.md`](SAFFISMS.md)**.

### [RESEARCH] 2. New FM-1 Firmware Concept — Single Organic System / DNA-Mix Synth
A **completely separate firmware idea** (sibling to Crescent on `fm1-base`), tracked in **[`docs/ORGANIC_FIRMWARE_IDEA.md`](ORGANIC_FIRMWARE_IDEA.md)**:

- Replaces separate modal screens/components (`OSC`, `FILTER`, `ENV`, `SEQ`) with a **single unified organic system**.
- Components act as **DNA** dropped into the mix that alters the whole organism with **no untangling**: each combination produces its own bespoke set of controls, and mutating a combination mutates the controls too.
- Two main implementation paths to research: (1) start with a small limited set of oscillator/filter/sequencer genes and **pre-compute** how combinations work, vs. (2) a **dynamic runtime-emergent** engine (more open-ended, more challenging under FM-1 CPU/SRAM constraints) — or a fixed-CPU hybrid chassis.



