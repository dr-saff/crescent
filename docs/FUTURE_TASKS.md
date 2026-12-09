# Crescent Post-Alpha Backlog & Agent Handoff Specs

Living engineering backlog for **Crescent** (`dr-saff/crescent`, currently **`v0.8.2`** Public Alpha, `FM-1_37000802`).

Every task is tagged with one of two statuses:

- **`[READY]`** — Self-contained, unambiguous, and safe for an agent to pick up and implement straight away without user input.
- **`[NEEDS INPUT]`** — Has open product, UX, or artistic decisions; discuss the listed questions with the user before writing code.

---

## 0. Engineering Invariants (Read First!)

Any agent picking up a `[READY]` task **must** preserve these invariants:

1. **Hardware Constraints (FM-1 / AC7911B Dual-Core 32-bit DSP):**
   - **SRAM budget:** Total SRAM is 475,136 B (`~24.6 KiB` currently free, `8,192 B` kept spare). Do not bloat static buffers or `voice_t` / `fx_slot_t`; reuse the shared `fx_slot_t` union (`96,000 B` `grain_buf` / `clouds_reverb_t`) whenever adding new FX.
   - **Single-precision FPU only:** Zero `double` literals or `double` math (always use `f` suffixes and `fm_*` / `float` helpers). `tools/build.py` checks the ELF and fails if soft-double routines appear.
   - **No 64-bit multiplies inlined beside loads:** `tools/build.py` fails the build if the compiler emits a 64-bit multiply beside a load (e.g. avoid `uint64_t * uint64_t` or `uint64_t / uint64_t` in `lib/turing_machine.h` or DSP code).
   - **No `third_party/vendor/mutable-instruments/` or `bsp/` edits:** Keep vendored Mutable Instruments DSP and `felucca-bsp` untouched; write glue/wrappers under `crescent/`.
   - **Real-time audio safety:** No allocations, no blocking I/O, no `printf`, and no SPI flash erases on the audio path (`voice.c`, `fx.c`, `arp.c`).
2. **Save / Patch Backward Compatibility (`SAVE`):**
   - Existing `patch_t` fields (`crescent/state.h`) and `arp_saved_t` fields (`crescent/app.c`) are stored verbatim in the append-only `CRL1` NOR flash log (`512 B` record slot).
   - **Never reorder, resize, or change the meaning of existing fields** in `patch_t` or `arp_saved_t`.
   - **Never insert new enum values before existing ones** (e.g. new `FX_*` algorithms MUST be appended **after `FX_NONE`** and before `N_FX` in `crescent/state.h`, and positioned in the UI via `FX_ORDER[N_FX]` in `crescent/app.c`).
   - If you append new fields to `patch_t`, define a new `PATCH_SIZE_V*` constant (currently `PATCH_SIZE_V5`), accept both older and newer sizes in `patch_load()` (`crescent/app.c`), and initialize the new fields to defaults when loading older saves. Same for `arp_saved_t` (currently `ARP_SAVED_V2`).
3. **Documentation & Tests:**
   - Update `crescent/docs/MANUAL.md` (and `crescent/docs/MIDI.md` if MIDI CCs change) for every user-facing feature.
   - Add or extend host test scripts under `crescent/tests/*.txt` (all 22+ tests must pass).
   - Never commit `crescent/build/` or `crescent/web/`.
   - Keep `loader_font` omitted from `crescent/fm1.toml`.
4. **Build & Verification Commands:**
   ```bash
   # 1. Host simulator + full automated test suite (22+ tests)
   python3 tools/build.py crescent --host
   for t in crescent/tests/*.txt; do
     echo "=== $t ==="
     crescent/build/host/crescent_host "$t" || exit 1
   done

   # 2. FM-1 hardware firmware (verifies SRAM, single-precision FPU, no 64-bit mul, .ram_text)
   JIELI_TOOLCHAIN="$PWD/.toolchain/jieli/toolchain" \
   AC79_SDK="${AC79_SDK:-$HOME/fw-AC79_AIoT_SDK}" \
   python3 tools/build.py crescent

   # 3. Browser WASM emulator + RemoteFM1 .rfm1 (source emsdk first!)
   . "${EMSDK:-$HOME/.emsdk}/emsdk_env.sh"
   python3 tools/build.py crescent --web
   python3 tools/build.py crescent --rfm1
   ```
5. **Release & Unstable Deploy Policy:**
   - **After finishing any batch of commits on `main`:** verify host tests + FM-1 device build, **push `main`** (`git push origin main`), and **rebuild & publish the `latest (unstable)` Web Installer** (`sh tools/publish_site.sh crescent unstable`, then clean untracked `crescent/web/`) so the user can install the latest build directly from `https://dr-saff.github.io/crescent/install/`.
   - **Do NOT cut a numbered release tag** (`vX.Y.Z`) or GitHub Release unless the user explicitly asks to cut a release.

---

## 1. Completed (`[DONE]` — All 11 Former `[READY]` Tasks Landed on `main`)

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

---

## 2. Needs User Input Before Starting (`[NEEDS INPUT]`)

Do **not** implement these without aligning on the listed design questions with the user first.

### [NEEDS INPUT] 1. Audio-Rate Modulation ("Audio-Rate LFO")
Use live audio tapped from the oscillator or filter as an audio-rate modulation source (filter FM, cross-mod, metallic/ring-mod textures).

- **Open Questions:**
  - Should this be a new `LFO` shape (e.g. `AUDIO` tapping post-osc or post-filter mono sum) or a per-voice modulation route (`voice.c`) so chords don't intermodulate polyphonically?
  - Which destinations should be supported at audio rate (Cutoff, Pitch/FM, Timbre, Morph, Amp/AM)?
  - Acceptable voice-count cap if per-voice audio-rate modulation increases CPU on heavy Plaits engines?

### [NEEDS INPUT] 2. Unconventional Chorus / Phaser FX
The user generally dislikes standard/cheesy chorus and phaser effects — brainstorm distinctive, musical alternatives before implementing.

- **Open Questions:**
  - Which direction sounds most compelling? Candidates to pitch:
    1. **BBD / Tape-Warble Random-Drift Ensemble** (asymmetric chaotic drift, dark anti-aliasing rolloff, subtle vinyl/clock patina).
    2. **Barber-Pole / Shepard Endless Phaser** (continuous unidirectional spectral sweep that never reverses).
    3. **Envelope / Pitch-Tracked Resonator Phaser** (all-pass notches tuned to the played note or reacting dynamically to pick/note transients).
    4. **Through-Zero Asymmetric Tape Flanger** (zero-crossing metallic cancellations + tape saturation).
  - Should it be one multi-mode FX slot (`MOD` / `PHASE` with `SELECT` mode picker) or a single focused algorithm?

### [NEEDS INPUT] 3. Unquantized Tape Sequencer (`SEQ`)
Free-running real-time note/chord loop recorder (unquantized timing like an OP-1 / magnetic tape loop, with overdub and loop-length/varispeed potential).

- **Open Questions:**
  - Should it be a new mode inside the `ARP` screen (alongside `STEP`, `TURING`, `MARBLES`, `DRONE`, `RAINTREE`) or a mode toggle inside `STEP`?
  - Exact live workflow for `REC`, `PLAY`, overdub, undo/clear, and setting loop length (first-pass length vs bar-locked vs free ms)?
  - Should it support varispeed / half-speed / reverse playback, and how many events should fit in SRAM / `SAVE`?

### [NEEDS INPUT] 4. Curated Factory Sampler Bank
Replace/expand the 6 procedural factory instruments in `crescent/sampler_bank.h` with curated original / CC0 / license-safe recordings.

- **Open Questions:**
  - User needs to select/provide the source recordings (and verify licenses/credits for `CREDITS.md`), target instruments, and flash budget split.

### [NEEDS INPUT] 5. Multi-Slot Preset Bank
Flash storage for saving, naming, and recalling multiple user patches.

- **Open Questions:**
  - UX for browsing, saving, and naming slots without slowing down Crescent's instant 1-button `SAVE` flow (e.g. `SHIFT + SAVE` vs a dedicated preset screen vs slot picker on `HOME`/`PRESET`).
  - How many slots (e.g. 8 / 16 / 32) and which flash sectors to allocate (currently `OBJ_PATCH`+`OBJ_ARP` use 4 sectors = 16 KiB for the glitch-free append-only `CRL1` log; user sample bank is `0x9D000..0xDFFFF`).
  - Whether factory read-only presets should ship alongside user slots.

### [NEEDS INPUT] 6. `v1.0` Launch & Showcase Video
Scripted musical performances rendered frame-locked via `crescent_host` (audio + pixel-sharp 240×240 screen visualizations) and composited with titles/callouts (`Pillow` + `ffmpeg`).

- **Open Questions:**
  - Musical direction, tempo/key/vibe, which engines/FX/sequencers to highlight, and target video length/aspect ratio (YouTube landscape vs Shorts/Reels).

### [NEEDS INPUT] 7. RemoteFM1 (`.rfm1`) iOS Hardware Verification & Listing
`crescent-0.8.2.rfm1` is already built and attached to the `v0.8.2` GitHub Release.

- **Open Questions / Manual Steps:**
  - Test `crescent-0.8.2.rfm1` on physical iOS/macOS RemoteFM1 to verify audio, UI, and touch responsiveness.
  - Submit listing request/PR to `Quixotic7/RemoteFM1FW` once verified.

### [NEEDS INPUT] 8. Plaity Modal `MALLET` (`K4` / `AUX`) Audibility Tweak
In Plaits' `ModalVoice::Render`, `aux` is the raw 0.5–3 ms filtered mallet impulse at note-on. Under Crescent's default `10 ms` ADSR attack and 1:1 pre-limiter blend in `crescent/plaits_wrap.cc`, `MALLET` is mostly attenuated/masked unless `ENV ATTACK` is turned down near `0 ms`.

- **Open Questions:**
  - Preferred way to make `MALLET` clearly audible across normal patches: boost `aux` makeup gain (e.g. `2.5–3×`) and/or crossfade against `out` in `plaits_voice_render()`, shape/lengthen the mallet transient slightly, or let the `MALLET` impulse bypass slow `ENV` attack ramps?

### [READY] 9. Bugfix: Animations Slow Down in Polyphonic Mode
When playing polyphonically (multiple voices active simultaneously), screen animations visibly slow down as the audio ISR consumes more CPU time and lowers the main-loop `app_frame()` FPS.

- **Root Cause & Fix Direction:**
  - Several visualizers advance phase/decay by fixed per-frame constants instead of real elapsed wall-clock `dt_s` from `plat_ms()` (for example `pv_anim_t += 0.055f`, `rings_hit *= ...`, and `pv_tk[]` / `pv_hit` steps in `crescent/app.c` & `crescent/plaity_viz.h`, whereas `draw_fx_reverb()` already integrates with real `dt_s`).
  - Audit all visualizers (`draw_plaity_viz`, `draw_sel_screen`, `draw_fx_*`, `draw_raintree`, `draw_marbles`, `draw_lfo_screen`) to step animations and decay envelopes using clamped wall-clock `dt_s` (from `plat_ms()`, e.g. `fm_clampf(dt_ms * 0.001f, 0.005f, 0.12f)`) so visual motion keeps consistent real-time speed even when UI FPS dips under polyphony; also profile polyphonic CPU headroom (`PERF` load %) to check whether any unnecessary per-frame redraw work (`sel_preview`, full-screen clears, etc.) is compounding the FPS drop.

---

## 3. Beyond Crescent 1.0 (`[RESEARCH / BRAINSTORM]`)

Longer-horizon ideas to research and evaluate after `v1.0`. Ideas here may turn into standalone oscillators, existing-engine recipes, arpeggiators, FX, or Voice + FX hybrids depending on preliminary DSP and UX research.

### [RESEARCH] 1. "Saffisms" — New Oscillator / Instrument Category (`OSCFAM_SAFFISMS`)
A new top-level instrument category on `SEL` (alongside `PLAITY`, `RINGY`, and `SAMPLER`) housing original Dr. Saff sound-design engines, with preliminary feasibility and placement research tracked in **[`docs/SAFFISMS.md`](SAFFISMS.md)**.

- **Idea #1 — `RAINS` (Hybrid Rainstick / Micro-Percussion / Bell Swarm):**
  - Hybrid swarm, noise, and lightweight harmonic/resonant physical model of many small voices: morphs from an atonal cascading rainstick (noisy micro-clicks tumbling down a tube) to jingle bells / bell-tree / large shaken frames of tiny bells & micro-cymbals as drop tonality and release increase.
  - **Proposed Controls:** Tonality of raindrops, release of raindrops, spread of tonality & release (allowing tonal bells and dry atonal clicks simultaneously), dynamic distribution (drizzle / rainstick cascades / shaken bursts), and stereo spread.
  - **Dual Voice + FX Potential:** Like `RINGY` (`OSC_RINGS` + `FX_RINGS`), `RAINS` could also live as a stereo FX (`FX_RAINS`) — especially notable because Crescent's voice bus is currently mono while Core 2's FX slots are natively stereo (0 B extra static SRAM via `plaits_storage` / `fx_slot_t.mem.grain_buf`).
  - See **[`docs/SAFFISMS.md`](SAFFISMS.md)** for full preliminary research (comparison with `PLAITY PARTICLE`/`SWARM`/`MODAL`, `RINGY`, and `RAINTREE`; CPU/SRAM feasibility; stereo-bus tradeoff; control mapping; and open design questions).
- **Idea #2 — `COSTER'S DREAM` (Vegetal Growth / Cellular Automata Sequencer-Arp):**
  - Organic sequencer/arp driven by continuously growing/mutating vegetal bodies (mycelium, lichen, vines, excitable cellular automata) — **dissonant and wild by nature** (clashing microtonal clusters via `voice_note_on_bend()`, blooms, crowding, and die-back), likely living on the `ARP` screen.
  - Very light on SRAM (`~256–768 B`, or `0 B` if unioned with `rt_branches`) and CPU; see **[`docs/SAFFISMS.md`](SAFFISMS.md)** for preliminary notes and open questions.

### [RESEARCH] 2. New FM-1 Firmware Concept — Single Organic System / DNA-Mix Synth
A **completely separate firmware idea** (sibling to Crescent on `fm1-base`), tracked in **[`docs/ORGANIC_FIRMWARE_IDEA.md`](ORGANIC_FIRMWARE_IDEA.md)**:

- Replaces separate modal screens/components (`OSC`, `FILTER`, `ENV`, `SEQ`) with a **single unified organic system**.
- Components act as **DNA** dropped into the mix that alters the whole organism with **no untangling**: each combination produces its own bespoke set of controls, and mutating a combination mutates the controls too.
- Two main implementation paths to research: (1) start with a small limited set of oscillator/filter/sequencer genes and **pre-compute** how combinations work, vs. (2) a **dynamic runtime-emergent** engine (more open-ended, more challenging under FM-1 CPU/SRAM constraints) — or a fixed-CPU hybrid chassis.



