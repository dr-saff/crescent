# Crescent Post-Alpha Backlog & Agent Handoff Specs

Living engineering backlog for **Crescent** (`dr-saff/crescent`, currently **`v0.8.2`** Public Alpha, `FM-1_37000802`).

Every task is tagged with one of two statuses:

- **`[READY]`** — Self-contained, unambiguous, and safe for an agent to pick up and implement straight away without user input.
- **`[NEEDS INPUT]`** — Has open product, UX, or artistic decisions; discuss the listed questions with the user before writing code.

---

## 0. Engineering Invariants (Read First!)

Any agent picking up a `[READY]` task **must** preserve these invariants:

1. **Hardware Constraints (FM-1 / AC7911B Dual-Core 32-bit DSP):**
   - **SRAM budget:** Total SRAM is 475,136 B (`~27 KiB` currently free, `8,192 B` kept spare). Do not bloat static buffers or `voice_t` / `fx_slot_t`; reuse the shared `fx_slot_t` union (`96,000 B` `grain_buf` / `clouds_reverb_t`) whenever adding new FX.
   - **Single-precision FPU only:** Zero `double` literals or `double` math (always use `f` suffixes and `fm_*` / `float` helpers). `tools/build.py` checks the ELF and fails if soft-double routines appear.
   - **No 64-bit multiplies inlined beside loads:** `tools/build.py` fails the build if the compiler emits a 64-bit multiply beside a load (e.g. avoid `uint64_t * uint64_t` or `uint64_t / uint64_t` in `lib/turing_machine.h` or DSP code).
   - **No `third_party/vendor/mutable-instruments/` or `bsp/` edits:** Keep vendored Mutable Instruments DSP and `felucca-bsp` untouched; write glue/wrappers under `crescent/`.
   - **Real-time audio safety:** No allocations, no blocking I/O, no `printf`, and no SPI flash erases on the audio path (`voice.c`, `fx.c`, `arp.c`).
2. **Save / Patch Backward Compatibility (`SAVE`):**
   - Existing `patch_t` fields (`crescent/state.h`) and `arp_saved_t` fields (`crescent/app.c`) are stored verbatim in the append-only `CRL1` NOR flash log (`512 B` record slot).
   - **Never reorder, resize, or change the meaning of existing fields** in `patch_t` or `arp_saved_t`.
   - **Never insert new enum values before existing ones** (e.g. new `FX_*` algorithms MUST be appended **after `FX_NONE`** and before `N_FX` in `crescent/state.h`, and positioned in the UI via `FX_ORDER[N_FX]` in `crescent/app.c`).
   - If you append new fields to `patch_t`, define a new `PATCH_SIZE_V5` constant, accept both older and newer sizes in `patch_load()` (`crescent/app.c`), and initialize the new fields to defaults when loading older saves. Same for `arp_saved_t` (`ARP_SAVED_V1`, `ARP_SAVED_V2`, etc.).
3. **Documentation & Tests:**
   - Update `crescent/docs/MANUAL.md` (and `crescent/docs/MIDI.md` if MIDI CCs change) for every user-facing feature.
   - Add or extend host test scripts under `crescent/tests/*.txt` (all 19+ tests must pass).
   - Never commit `crescent/build/` or `crescent/web/`.
   - Keep `loader_font` omitted from `crescent/fm1.toml`.
4. **Build & Verification Commands:**
   ```bash
   # 1. Host simulator + full automated test suite (19+ tests)
   python3 tools/build.py crescent --host
   for t in crescent/tests/*.txt; do
     echo "=== $t ==="
     crescent/build/host/crescent_host --script "$t" || exit 1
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
5. **Release Policy:**
   - Do **not** cut a numbered release tag or push `gh-pages` unless explicitly asked; work on `main` (or a feature branch if requested) and verify all builds + host tests pass.

---

## 1. Ready to Start Now (`[READY]` — No User Input Needed)

Tasks are ordered roughly from smallest/lowest-risk to largest.

### [READY] 1. Bipolar Filter Envelope Amount (`-100%..+100%`)
Allow inverted / ducking filter sweeps on `EDIT` `SELECT` by making `patch.filter_env_amt` bipolar (`-1.0f..+1.0f`).

- **Key Files & Symbols:**
  - `crescent/state.h`: `patch_t.filter_env_amt` (already a `float`, currently clamped `0.0f..1.0f`).
  - `crescent/app.c`:
    - `EDIT` `EN_SELECT` handler (`~L1265`): step `patch.filter_env_amt` in `-1.0f..+1.0f` (e.g. `0.02f` step, snapping cleanly through `0.0f`).
    - MIDI CC 77 (`~L774`): map `0..127` bipolarly (`(val - 64) / 63.0f` or `val == 0 -> -1.0f`, `64 -> 0.0f`, `127 -> +1.0f`) and update `crescent/docs/MIDI.md` + `crescent/tests/midi.txt`.
    - `EDIT` filter curve & envelope preview (`~L3519`): clamp `env_amt` to `-1.0f..+1.0f` and draw downward envelope sweep when negative.
    - `EDIT` `SELECT` display (`~L3679`): switch from `select_pct("AMT", ...)` to a centered bipolar bar/label (`-100%..0%..+100%`).
    - `patch_load()` (`~L260`): clamp `patch.filter_env_amt` to `-1.0f..+1.0f` (existing `0..1` patches remain 100% compatible!).
    - Test getter `filter_env_amt_pct` (`~L5344`): support negative percentages (`-100..100`).
  - `crescent/voice.c` (`~L390`): `base_env_amt = p->filter_env_amt`; verify downward cutoff modulation (`cutoff * 2^(env * env_amt * octaves)` or existing octave-scaling math) stays strictly within safe cutoff bounds (`20 Hz..18 kHz`) and never produces NaN/denormals.
- **Tests & Docs:**
  - Extend `crescent/tests/filter.txt` to test negative `ENV AMOUNT` (`-100%`), verify audio darkens during envelope attack/decay and `SAVE`+reload preserves negative `filter_env_amt`.
  - Update `crescent/tests/midi.txt` if CC 77 becomes bipolar; check `crescent/tests/preset.txt`.
  - Document in `crescent/docs/MANUAL.md` and `crescent/docs/MIDI.md`.

---

### [READY] 2. Negative Resonance for `COMB` & `NOTCH` Filters
Allow negative feedback on `FILTER_COMB` (inverted feedback produces hollow, odd-harmonic clarinet-like resonances) and negative resonance on `FILTER_NOTCH` (or phase-inverted notch / peak behavior — keep `LP 12`, `LP 24`, `BP 12`, `HP 12` unipolar `0..100%`).

- **Key Files & Symbols:**
  - `lib/filter_multi.h`:
    - `FILTER_COMB` (`~L109-L199`): accept signed resonance `-1.0f..+1.0f`. Positive `r` uses `+fb * delayed`, negative `r` uses `-|fb| * delayed` (same soft-clip stability limiter so self-oscillation stays controlled and bounded).
    - `filter_comb_mag()` (`~L239`): update the analytical magnitude response `|H(f)|` for signed `fb` so the `EDIT` screen draws the shifted odd-harmonic comb peaks accurately!
    - `FILTER_NOTCH` (`~L139-L238`): for `FILTER_NOTCH`, signed `reso` in `-1.0f..+1.0f` can either widen/invert the notch feedback or morph from narrow resonant notch (`+`) through flat (`0`) to resonant inverse/peak-accented notch (`-`) — ensure stability (strictly bounded pole radius, zero NaNs/blowups) and match the analytical curve in `crescent/app.c` (`~L3439-L3477`).
  - `crescent/app.c`:
    - `EDIT` `K2` (`~L1267`): when `patch.filter_type == FILTER_COMB || patch.filter_type == FILTER_NOTCH`, allow `patch.filter_reso` down to `-1.0f` (centered bipolar knob display `-100%..+100%`, green highlight when self-oscillating near `±100%`).
    - When switching `filter_type` away from `COMB`/`NOTCH` to `LP`/`BP`/`HP`, clamp `patch.filter_reso` into `0.0f..1.0f` (e.g. `fabsf` or `0.0f` clamp — `fm_fabsf` preserves intensity nicely, or clamp `>= 0.0f`; choose one cleanly and document it).
    - `patch_load()`: clamp `filter_reso` to `-1.0f..+1.0f` for `COMB`/`NOTCH`, `0.0f..1.0f` otherwise (backward-compatible with all saved patches).
    - `EDIT` curve rendering (`~L3420-L3480`) and `K2` label (`~L3693`).
  - `crescent/voice.c`: ensure `reso + mod` is clamped to `-1.0f..+1.0f` for `COMB`/`NOTCH` and `0.0f..1.0f` for other types.
- **Tests & Docs:**
  - Extend `crescent/tests/filter.txt` with negative resonance checks on `COMB` and `NOTCH`, verify non-zero bounded audio output, no NaN/clipping blowup at `-100%`, and `SAVE`+reload round-trip.
  - Document in `crescent/docs/MANUAL.md`.

---

### [READY] 3. Turing Machine: Up to 64 Steps + Scaled-Down Grid + Sub-1% Low-`PROB` Sensitivity
Combine three closely related Turing upgrades in one cohesive pass (or cleanly split sub-commits):

1. **64-step shift register:**
   - `lib/turing_machine.h`:
     - Widen `tm_t.shift_register` from `uint16_t` to `uint64_t`, allow `length` in `1..64`.
     - **Critical FM-1 gotcha:** Avoid `(1ULL << 64)` undefined behavior (`uint64_t mask = (tm->length >= 64) ? ~0ULL : ((1ULL << tm->length) - 1ULL);`) and **never use 64-bit multiply/divide** in `tm_degree()` — derive the degree from the low 8 bits (or `min(length, 16)` low bits, matching classic 8-bit Turing DAC behavior) using 32-bit math only, and verify `tools/build.py crescent` reports `ok no 64-bit multiply inlined beside a load`.
     - Seed full 64 bits in `tm_init()` and `tm_randomize()` using two `tm__xorshift32()` calls.
   - `crescent/arp.c` & `crescent/app.c`:
     - Raise `arp.tm_length` and `patch.lfo_tm_length` limits from `1..16` to `1..64` (encoder handlers, MIDI CC handlers, knob bar scaling `0..63`, `SELECT` display).
     - `lfo_tm_level()` (`crescent/app.c ~L1715`): update parameter from `uint16_t reg` to `uint64_t reg` and read bit window cleanly for lengths up to 64.
     - `arp_saved_t` (`crescent/app.c ~L326`): keep existing `uint16_t tm_reg` for the low 16 bits and append `uint64_t tm_reg64;` (or `uint32_t tm_reg_hi; uint16_t tm_reg_mid;`) at the end with `ARP_SAVED_V2` size check so old `v0.8.x` saves still load cleanly and locked 64-step loops survive `SAVE`/reboot.
2. **Scaled-down Turing grid layout (`draw_turing_grid()` in `crescent/app.c ~L2416`):**
   - Currently `cell = (CONTENT_Y1 - CONTENT_Y0 - 3 * gap) / 4` touches the top title and bottom knob area.
   - Add vertical padding (e.g. `top_pad = 6..8 px`, `bot_pad = 6..8 px`) so the grid clears the header title and has breathing room above the bottom knobs at **all** lengths `1..64`.
   - Adapt grid dimensions dynamically to `L`:
     - `L <= 16`: `4×4` (slightly scaled down with padding)
     - `17..32`: `8×4` (or `6×6` / `8×4`)
     - `33..64`: `8×8` (fits cleanly in `~110×110 px` centered, e.g. `cell = 11..12 px`, `gap = 2..3 px`).
   - Also check the LFO Turing bar graph (`crescent/app.c ~L3720`) so it renders cleanly up to 64 bars without overflowing or zero-width bars (at `L > 32`, `bar_w >= 2 px` or thin 1–2 px ticks across `224 px` width).
3. **Fine sub-1% sensitivity at low `PROB` (both ARP `TURING` `K1` and LFO `TURING` `K2`):**
   - Currently `PROB` steps linearly by `0.02f` (2%), which is too fast for slowly evolving 16–64 step melodies.
   - Implement a non-linear encoder step / taper for `PROB` (keep internal `tm.probability` as true probability `0.0f..1.0f` so DSP, MIDI, and saved patches stay clean and meaningful!):
     - Example click progression from `0%` (`LOCK`): `0.0%` → `0.1%` → `0.2%` → `0.3%` → `0.5%` → `0.7%` → `1.0%` → `1.5%` → `2%` → `3%` → `4%` → `5%` → `6%` → `8%` → `10%` → … → `50%` → … → `99%` → `99.5%` → `99.8%` → `100%` (`x2 LOCK`) (mirroring fine sensitivity near `100%` too is a nice bonus for slowly drifting inverted loops!).
     - Display one decimal place below `10%` (e.g. `"0.1%"`, `"0.5%"`, `"2.5%"`) and integer `%` from `10%..99%` (and `"LOCK"` at `0%`, `"x2 LOCK"` at `100%`).
     - Verify `lib/turing_machine.h` RNG resolution supports `0.001f` (`1/65536 ≈ 0.000015`, so 16-bit roll already has 65× finer resolution than `0.1%`!).
- **Tests & Docs:**
  - Extend `crescent/tests/turing.txt` and `crescent/tests/lfo.txt` to test `length = 64`, low sub-1% `PROB`, and `SAVE`+reload of a 64-step register.
  - Capture a host screenshot of `ARP` `TURING` at `L=16` and `L=64` to visually confirm header/knob clearance.
  - Update `crescent/docs/MANUAL.md`.

---

### [READY] 4. Marbles (Marbly) & DRONE up to 64 Steps
Expand `MARBLES_MAX_LEN` from `16` to `64` across ARP `MARBLES`, `DRONE`, and LFO `MARBLES`.

- **Key Files & Symbols:**
  - `lib/marbles_seq.h`: `#define MARBLES_MAX_LEN 64` (line 12).
    - **SRAM check:** Raising `16 → 64` adds `~1.34 KiB` to `marbles_t` (`gate_seq.loop`, `note_seq.loop`, `viz_u[64][4]`, `viz_g[64]`), `+192 B` each to `lfo_mb_seq` and `dr_seq`, and `+288 B` to `draw_marbles()`'s static `mb_viz_*` arrays → **~2.0 KiB total** (fits comfortably in the ~27 KiB free SRAM; verify exact free SRAM via `tools/build.py crescent`).
  - `crescent/arp.c` (`~L707, L789`): already uses `MARBLES_MAX_LEN`; check `LFODEST_ARP_LEN` modulation range (`8.0f` vs wider if desired, keep bounded `1..MARBLES_MAX_LEN`).
  - `crescent/app.c`:
    - `arp_saved_t` (`mb_length`, `dr_length`) and `patch_t` (`lfo_mb_length`) are already `uint8_t` and already clamped to `1..MARBLES_MAX_LEN` (`~L362, L378, L804, L895, L1093, L1097, L1332`) — **zero save-format breakage**.
    - `draw_marbles()` (`~L2575-L2820`): currently lays out all `1..16` steps on one screen. For `length > 16`, use **auto-following 16-step pages** (showing the 16-step page `[page*16 .. min(length, (page+1)*16))` containing the active playhead, plus a subtle page indicator like 4 small dots or `1/4`..`4/4` in the corner) so the marble dots, sockets, and flight arcs stay large, legible, and free of overlap with the header/knobs.
    - `DRONE` bar visualizer (`~L2904`) and `LFO` `MARBLES` bar visualizer (`~L3723`): handle `L` up to `64` cleanly without zero-width bars or horizontal overflow across the 224 px canvas width.
- **Tests & Docs:**
  - Extend `crescent/tests/marbles.txt`, `crescent/tests/drone.txt`, and `crescent/tests/lfo.txt` to test `length = 64` and `SAVE`+reload persistence.
  - Capture host screenshots of `ARP` `MARBLES` at `L=16` and `L=64` (across page boundaries) to confirm clean rendering.
  - Update `crescent/docs/MANUAL.md` and `crescent/docs/MIDI.md`.

---

### [READY] 5. Step Sequencer (`STEP`) up to 64 Steps
Expand `SEQ` `STEP` mode from `16` steps to `64` steps (`NSTEPS` `16 → 64`).

- **Key Files & Symbols:**
  - `crescent/state.h`: `#define NSTEPS 64` (line 20). `step_t` is `4 B` (`int8_t notes[4]`), so `seq.steps[64]` adds only `+192 B` SRAM. (`seq_t` is volatile session state and not in NOR `SAVE`, so zero save-format breakage.)
  - `crescent/seq.h` & `crescent/seq.c`: `seq_set_length()` (`~L120`) and `seq_tick_sample()` (`~L353`) already clamp against `NSTEPS` — verify `edit_step` and `playhead` wrap/clamp cleanly across `2..64` (and `seq.edit_step` / `K1` stepping handles 64 steps smoothly).
  - `crescent/app.c`:
    - `STEP` MIDI CC 109 (`~L902`), `SELECT` length handler (`~L1036`), and `select_num("LENGTH", ...)` (`~L2283`) already reference `NSTEPS`; verify `LFODEST_SEQ_LEN` mod scaling (`~L2171`, `crescent/seq.c`).
    - `draw_seq_step()` (`~L2294-L2320`): currently draws all `seq.length` steps in a single horizontal row (`cw = 224 / seq.length`, which shrinks to `3 px` at `64`). Switch to **stacked rows of up to 16 steps**:
      - `length <= 16`: 1 full-height row (identical to today).
      - `17..32`: 2 rows of up to 16 cells.
      - `33..48`: 3 rows of up to 16 cells.
      - `49..64`: 4 rows of up to 16 cells (`cw = 14 px`, cell height `~22–26 px` with `3–4 px` row gaps, fitting cleanly between `CONTENT_Y0` and `CONTENT_Y1` with breathing room from header and knobs).
      - Preserve pitch marks inside each filled cell (clamp/scale mark height so chords remain readable in 4-row mode), beat marks every 4 steps, green playhead highlight, and white outline on `seq_target_step(&seq)`.
- **Tests & Docs:**
  - Extend `crescent/tests/step.txt` to set `length = 64`, edit steps in row 3/4 (e.g. step 48 & 64) via `K1` + `REC`, verify playhead advances through all 64 steps and plays the stored chords, and verify `REC` off / `K1`-pinned editing still passes.
  - Capture host screenshots of `SEQ` `STEP` at `length = 16`, `32`, and `64` to visually verify layout and clearance.
  - Update `crescent/docs/MANUAL.md` and `crescent/docs/MIDI.md`.

---

### [READY] 6. Knob Taper & Low-End Sensitivity Audit
After implementing sub-1% `TURING` `PROB`, audit other continuous controls across Crescent where a linear `0.02f` (2%) step feels coarse at the low end, and apply musical/perceptual tapers where clearly beneficial without breaking saved patches or existing test expectations.

- **Candidate Controls to Audit (`crescent/app.c`):**
  - LFO depth (`lfo_depth`) and DRONE depth (`arp.dr_depth`) — subtle vibrato/filter shimmer benefits from `0.5%–1%` steps below `10%`.
  - Marbles `DEJA VU` / `SPREAD` / `BIAS` near `0%` and `100%` (slow mutation).
  - Envelope `A` / `D` / `R` and `PORTAMENTO` at short times (verify current exponential curve resolution).
  - FX `MIX` / `WET` and `REVERB` send at subtle levels (`1%–15%`).
  - `DISTORT` drive at gentle saturation levels.
- **Rules:**
  - Store **physical / linear values** in `patch_t` / `arp_saved_t` so saved patches remain 100% compatible; apply the fine stepping in encoder handlers (e.g. a shared helper `step_fine_low(val, delta)` or table-driven stepping) and format `<10%` cleanly when fractional.
  - Update any host tests whose exact click-count assertions are affected, and document any noticeable knob-feel improvements in `CHANGELOG.md`.

---

### [READY] 7. Gritty Tape Delay FX (`FX_TAPE_DELAY`)
Add a warm, degrading tape-delay effect available in both `FX1` (`FX`) and `FX2` (`HOME`).

- **Design & Controls:**
  - **Append enum:** Add `FX_TAPE_DELAY` **after `FX_NONE`** (before `N_FX`) in `crescent/state.h`, and place it beside `FX_PINGPONG` in `FX_ORDER[N_FX]` in `crescent/app.c`.
  - **Memory:** Reuse `fx_slot_t.u.grain_buf` (`48,000` `int16_t` samples = `96,000 B`, ~1.09 s mono or ~0.54 s stereo at 44.1 kHz) — **zero extra SRAM**.
  - **Knobs (`K1`–`K4`) & `SELECT`:**
    - `K1 TIME` — delay time (slewed smoothly for classic tape pitch-warble on knob turns; optionally tempo-synced divisions or free ms, or `SELECT` toggles Free / Sync).
    - `K2 FDBK` — feedback (`0%..110%` with soft tape saturation in the feedback loop so >95% self-oscillates musically without digital clipping).
    - `K3 WEAR` — combined wow/flutter LFO modulation + subtle tape hiss/dropout grit + high-frequency rolloff/erosion per repeat.
    - `K4 MIX` — dry/wet mix.
    - `SELECT` (optional): tape tone/head mode (e.g. `FREE` / `SYNC` or `WARM` / `DARK` / `LO-FI`).
  - **Live Visual (`crescent/app.c`):** Minimalistic reel-to-reel / tape-head visual (two spinning reels whose speed tracks delay time, with wobble/flutter jitter scaling with `WEAR` and feedback glow).
- **Files:** `crescent/state.h`, `crescent/fx.h`, `crescent/fx.c`, `crescent/app.c`, `crescent/docs/MANUAL.md`, new/extended test in `crescent/tests/fx_viz.txt` (or `tape_delay.txt`).
- **Performance:** Verify Core-2 FX headroom stays well within budget (`tools/build.py crescent` builds clean, no soft-double, zero SRAM increase).

---

### [READY] 8. Ring Modulator FX (`FX_RING_MOD`)
Add an audio-rate stereo ring modulator / carrier-shaper effect available in both `FX1` (`FX`) and `FX2` (`HOME`).

- **Design & Controls:**
  - **Append enum:** Add `FX_RING_MOD` **after `FX_NONE`** (before `N_FX`) in `crescent/state.h`, and add to `FX_ORDER[N_FX]`.
  - **Memory:** Negligible state (carrier phase oscillator + stereo phase offset / tone filter inside `fx_slot_t`, no delay buffer required).
  - **Knobs (`K1`–`K4`) & `SELECT`:**
    - `K1 FREQ` — carrier frequency (log sweep from slow tremolo ~`1 Hz` up to metallic audio rate ~`4 kHz`; optional `SELECT` key-track mode tracking last played MIDI note ratio!).
    - `K2 WAVE` — continuous carrier shape morph: pure sine → triangle/odd harmonics → soft-clipped square/diode-ring grit (nonlinear diode bridge emulation adds classic vintage ring-mod bite).
    - `K3 STEREO` (or `GRIT`) — stereo carrier quadrature / phase-offset spread (or diode saturation / tone filter).
    - `K4 MIX` — dry/wet mix.
  - **Live Visual (`crescent/app.c`):** Minimalistic Lissajous / sideband interference ring waveform reacting to carrier frequency, wave shape, and live audio amplitude.
- **Files:** `crescent/state.h`, `crescent/fx.h`, `crescent/fx.c`, `crescent/app.c`, `crescent/docs/MANUAL.md`, host test verifying non-zero modulated output and `SAVE`+reload.

---

### [READY] 9. Port of Mutable Instruments Rings (Voice + FX)
Port the vendored MIT-licensed Mutable Instruments `rings` DSP (`third_party/vendor/mutable-instruments/rings/`) as **both**:
1. A synth voice engine (resonator excited by internal exciter / mallet / noise burst, or Plaits-style selectable resonator models), and
2. An FX slot processor (`FX_RINGS`, appended after `FX_NONE`) fed by the synth's stereo audio path — completing the classic **Plaits → Rings → Clouds** signal chain on FM-1!

- **Key Files & Constraints:**
  - Vendored DSP already present at `third_party/vendor/mutable-instruments/rings/` (MIT license — **do not modify vendored files**; wrap them in `crescent/rings_wrap.cc` / `crescent/rings_wrap.h`, mirroring `crescent/plaits_wrap.cc` and `crescent/clouds_wrap.cc`).
  - **SRAM & CPU Budget (Critical!):**
    - Measure exact memory footprint of `rings::Part` / `rings::Strummer` / `rings::Reverb` (skip `rings::Reverb` since Crescent already has Clouds Reverb in FX2!).
    - For `FX_RINGS`, place Rings' delay/reverb/resonator working buffers inside `fx_slot_t.u` (the `96,000 B` shared union — restrict `FX_RINGS` to at most one FX slot if needed, just like `FX_CLOUDY_SPECTRAL`!).
    - For Voice mode, check per-voice SRAM and CPU carefully; cap polyphony (e.g. 2–3 voices or Rings' native internal 4-voice polyphony in a single shared `rings::Part` instance!) so FM-1 stays strictly under SRAM and real-time CPU limits (`< 90%` peak).
    - **Build checks:** Update `crescent/fm1.toml` (`o2` / C++ wrapper list) and verify `tools/build.py crescent`, `--host`, `--web`, and `--rfm1` all link cleanly (remember `build_rfm1()` compiles `cxx_objs` via `em++`).
- **Tests & Docs:**
  - Add `crescent/tests/rings.txt` testing both Voice and FX modes, non-zero audio output, mode switching, and `SAVE`+reload.
  - Update `CREDITS.md` (Rings attribution), `crescent/docs/MANUAL.md`, and `crescent/fm1.toml`.

---

### [READY] 10. Hosted Web Sample Bank Manager (`web/sampler/` on `gh-pages`)
Publish the existing browser Sample Bank Manager (`web/sampler/index.html`) on GitHub Pages (`https://dr-saff.github.io/crescent/sampler/`) so users can assemble and flash custom `CRSB` sample banks directly from the browser.

- **Key Files & Symbols:**
  - `web/sampler/index.html` (already exists in repo, 70 KB).
  - `tools/make_site.py`: copy `web/sampler/` into `out/sampler/`, inject the same cookie-free GoatCounter snippet (`https://dr-saff.goatcounter.com/count`) used on `index.html` / `manual/` / `emu/`, and add a link to `sampler/` from the landing page (`crescent/site/landing.md` / `tools/make_site.py`).
  - `tools/publish_site.sh`: verify `sampler/` is carried into the `gh-pages` tree cleanly.
  - Verify `web/sampler/index.html` uses the right FM-1 Web MIDI SysEx protocol / Crescent flash bank address (`0x9D000..0xDFFFF`, `268 KiB`) and doesn't hardcode stale firmware names or identities.
- **Verification:** Run `tools/make_site.py` locally, inspect `crescent/build/site/sampler/index.html` and links, and verify there are no broken relative asset paths.

---

### [READY] 11. Tabled Bugfix: Sampler Multi-Zone Discontinuity & Portamento Keyzone Selection
Fix the two known Sampler issues documented in `docs/RELEASE_CHECKLIST.md`:
1. Switching from Plaits to `OSC_SAMPLER` without changing instruments inherits Plaits's `osc_k[0..3]` (e.g. default `L.START 55% > L.END 30%`, collapsing to a 32-frame loop that jumps pitch at zone boundaries until an instrument change reloads defaults).
2. `osc_sampler_note_on()` selects the keyzone from `pitch_cur` rather than `pitch_target` during portamento.

- **Key Files:** `crescent/osc.c` / `crescent/voice.c` / `crescent/app.c` / `crescent/tests/sampler.txt`.
- **Note:** If working in the original local VM workspace, check `git stash list` (`stash@{0}` contains an earlier prototype — inspect with `git stash show -p stash@{0}` without dropping it until verified).
- **Tests:** Extend `crescent/tests/sampler.txt` to cover switching directly from Plaits → Sampler without re-selecting instrument, and portamento across keyzone boundaries.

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
