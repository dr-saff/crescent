# Crescent Post-v2.0 Backlog & Agent Handoff Specs

Living engineering backlog for **Crescent** (`dr-saff/crescent`, currently **`v2.2.0`**, `FM-1_37020200`).

Every task is tagged with one of these statuses:

- **`[READY]`** — Self-contained, unambiguous, and safe for an agent to pick up and implement straight away without user input.
- **`[ON DEV]`** — Experimental work living on `dev`, held back from `main` until approved.
- **`[NEEDS INPUT]`** — Has open product, UX, or artistic decisions; discuss the listed questions with the user before writing code.
- **`[RESEARCH]`** — Longer-horizon exploration / sibling firmware concept.

---

## 0. Engineering Invariants (Read First!)

Any agent picking up a `[READY]` task **must** preserve these invariants:

1. **Hardware Constraints (FM-1 / AC7911B Dual-Core 32-bit DSP):**
   - **Flash & SRAM budget (`main`):** `crescent.bin <= 581,564 B` (`581,516 B` used in `v2.2.0`, `48 B` free — reclaim Flash before adding sizable code), total SRAM `475,136 B` (`448,848 B` used, `26,288 B` free, `8,192 B` kept spare). Do not bloat static buffers or `voice_t` / `fx_slot_t`; reuse the shared `fx_slot_t` union (`96,000 B` `grain_buf` / `clouds_reverb_t`) whenever adding new FX.
   - **Single-precision FPU only:** Zero `double` literals or `double` math (always use `f` suffixes and `fm_*` / `float` helpers). `tools/build.py` checks the ELF and fails if soft-double routines appear.
   - **No 64-bit multiplies inlined beside loads:** `tools/build.py` fails the build if the compiler emits a 64-bit multiply beside a load (e.g. avoid `uint64_t * uint64_t` or `uint64_t / uint64_t` in `lib/turing_machine.h` or DSP code).
   - **No `third_party/vendor/mutable-instruments/` or `bsp/` edits:** Keep vendored Mutable Instruments DSP and `felucca-bsp` untouched; write glue/wrappers under `crescent/`.
   - **Real-time audio safety:** No allocations, no blocking I/O, no `printf`, and no SPI flash erases on the audio path (`voice.c`, `fx.c`, `arp.c`).
2. **Save / Patch Backward Compatibility (`SAVE` & `CRP2` Presets):**
   - Existing `patch_t` fields (`crescent/state.h`) and `arp_saved_t` fields (`crescent/app.c`) are stored in forward-compatible delta-TLV format (`crescent/preset.h`, `CRP2` append-only 512 B log).
   - **Never reorder, resize, or change the meaning of existing TLV tags or enum values** (new `FX_*` algorithms MUST be appended after `FX_NONE` and before `N_FX`, positioned in the UI via `FX_ORDER[N_FX]`).
   - **Central Modulation Bus (`LFODEST_*` / `MOD_SOURCES`):** All modulators (`LFO`, `DRONE`, `COSTERIA`, and any upcoming sequencer/mod lane) MUST share the single `LFODEST_*` enum (`N_LFODEST`), alphabetical `LFODEST_ORDER` (`NONE` pinned at top), `draw_lfodest_list()`, and `mod_t` (`MOD_SOURCES`, `mod_at()`, `mod_targets()`).
3. **Documentation & Tests:**
   - Update `crescent/docs/MANUAL.md` (and `crescent/docs/MIDI.md` if MIDI CCs change) for every user-facing feature.
   - Add or extend host test scripts under `crescent/tests/*.txt` (all 36+ tests must pass).
   - Never commit `crescent/build/` or `crescent/web/`.
   - Keep `loader_font` omitted from `crescent/fm1.toml`.
4. **Build & Verification Commands:**
   ```bash
   # 1. Host simulator + full automated test suite (36+ tests)
   python3 tools/build.py crescent --host
   mkdir -p /tmp/crescent_test_out
   for t in crescent/tests/*.txt; do
     echo "=== $t ==="
     crescent/build/host/crescent_host "$t" /tmp/crescent_test_out || exit 1
   done
   rm -rf /tmp/crescent_test_out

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
   - **`dev` (unstable / experimental branch):** Brand-new full features under active development that must NOT reach `main` until explicitly approved. Keep `dev` linearly rebased on `origin/main` (`git push --force-with-lease origin dev`), verify host tests + FM-1 build, and publish unstable via `sh tools/publish_site.sh crescent unstable` (then `rm -rf crescent/web`).
   - **Promotion rule:** Rebase `dev` onto `main` to bring stable fixes into `dev`, but **never merge `dev` into `main`** unless the user explicitly asks to graduate a feature to stable.
   - **Do NOT cut a numbered release tag** (`vX.Y.Z`) or GitHub Release unless the user explicitly asks to cut a release.

---

## 1. Completed (`[DONE]`)

### Shipped through `v1.1.0`
1. **Bipolar Filter Envelope Amount (`-100%..+100%`)** & **Negative Resonance for `COMB` / `NOTCH`** (`dd561bb`).
2. **64-Step Turing Machine** (with adaptive `4×4`/`8×4`/`8×8` grid & sub-1% `PROB` taper, `667b992`), **64-Step Marbly & DRONE** (`1fe3ba7`), and **64-Step `STEP SEQ`** (`1706566`).
3. **Knob Taper & Low-End Sensitivity Audit** (`038277e`), **Filter `5 Hz` Floor & V/Oct Env Sweep**, and **Plaity `VIRT AN` Sub-Semitone Detune (`±5c..±50c`)**.
4. **FX Pack (`v1.0`–`v1.1`):** Gritty Tape Delay (`FX_TAPE_DELAY`), Ring Modulator (`FX_RING_MOD`), Mutable Instruments Rings Voice + FX (`OSC_RINGS` / `FX_RINGS`), and Reverb `0%` Send Visual Freeze fix.
5. **Web Tools & Presets:** 64-slot glitch-free `CRP2` Flash Bank, Web Preset Manager (`web/presets/`), Web Sample Bank Manager (`web/sampler/`), Sampler multi-zone/portamento fixes, and `v1.0` launch showcase videos.
6. **Modulation & Envelope Polish:** Centralized `MOD_SOURCES` bus, 5-mode LFO triggers (`FREE`/`NOTE`/`NOTE LEG`/`FREE RST`/`FREE LEG`), `GLO → LEGATO`, Plaity Modal `MALLET` makeup gain boost, and `PRESETS` Default/Template Patch (`SELECT TEMPLATE` + `K4 NEW`).

### Shipped in `v2.0.0` (`da7ea8e`, `010f4c5`)
7. **`RIFTIA` (`OSC_RIFTIA`):** 16-partial additive synth with 18 exotic/non-Western tuning systems, spectral comb `CARVE`, and `TWIST` (phase-warp → cross-FM → wavefold).
8. **`DRYADS` & `TRYADS` (`OSC_DRYAD` / `OSC_TRYAD` + `FX_DRYAD` / `FX_TRYAD`):** Coupled 2- and 3-body physical-modeling resonators with mutual feedback, asymmetric analogue overdrive, 15/17-stop cross-material `MORPH`, and continuous Larsen ↔ vactrol-sag `CYCLE`.
9. **`RAINS` (`OSC_RAINS`):** Stochastic multi-material droplet synthesizer morphing across `ICE`, `METAL`, `CRYSTAL`, `GLASS`, and `WOOD`.
10. **`COSTERIA` (`SEQ_COSTERIA`):** 2D bacterial-colony cellular-automaton sequencer with per-colony modulation destinations and organic spatial sampling.
11. **`PARCH` (`SEQ_TAPE`):** Unquantized real-time tape loop recorder for notes and continuous parameter automation with live erase toggles.
12. **`STEP SEQ` Parameter Locks & Elektron `A:B` Trig Conditions:** Per-step absolute P-Locks, trigless sustain locks, and combined `%` probability (0–50%) + `1:2..8:8` cycle conditions (50–100%).
13. **`GLO → LARGE UI`:** High-readability mode with 2×2 parameter grid, fullscreen giant knob popups, 5-row large-font menus, and enlarged `PERF`/`ABOUT`/`PRESETS` views.
14. **Dual-Core & HIL Optimization Pass, Live USB Performance Capture, `v2.0` Factory Presets & YouTube Trailer.**
15. **RemoteFM1 Listing (`Quixotic7/RemoteFM1FW`):** Automated `Author .rfm1 sync` live — `crescent-2.0.0.rfm1` automatically synced from the `v2.0.0` GitHub Release (ABI 6, passing audio/LCD checks at `7.8×` real time).

### Shipped in `v2.2.0` (`b3f2f92`)
16. **Move `KA` & `KS` Overlays to `K1` Slot & Reflect Active `STEP SEQ` P-Locks Live on Target Knobs** (`6017fdc`, `dab40cf`).
17. **Seamless Note-Preserving `HOME + SAVE` Quick-Restore & Undo Reload** (`0e6822c`).
18. **Evocative `COUPLE`, `DRIVE` & `FILTER` Labels on Dryads & Tryads** (`d812506`, `095c5b8`) and **Costeria `GROW` → `GROWTH`** (`2da276d`).
19. **RemoteFM1 Metadata & Obsidian Amber Custom Skin** (`da845f1`).
20. **`SAP` Botanical Phase / Chorus Hybrid FX (`FX_SAP`)** — 5 algorithms (`BURL`, `CONE`, `LATEX`, `SLICE`, `WOUND`) with wireframe bark visuals (`lib/fx_sap.h`, `crescent/sap_viz.h`).
21. **Full `BEADY` (Beads) & `CLOUDY` Page 2 Upgrade + Alphabetical Two-Column FX Menu** (`6e3abca`, `dab40cf`, `255248a`).
22. **`BARK` 2-Page Timbre Super-Processor (`DISTORT` + `RING MOD` + `DRYAD` Drive)** (`472cafb`) & **4-Mode Filter Drive (`DRYAD`/`FOLD`/`TUBE`/`FUZZ`)** (`405a5df`).
23. **UI Anti-Aliasing Polish (SDF `K1` knobs, Wu AA Rains/Dryads/Tryads, restored Rains geode hull & back mushrooms), DSP Performance Pass & 16-Preset Factory Bank (`16 ABYSSAL TRYTON`)** (`949204f`, `cb0d5d3`, `255248a`, `970a926`).

---

## 2. Open Post-v2.2 Backlog

Do **not** implement `[NEEDS INPUT]` items without aligning on the listed design questions with the user first.

### `[NEEDS INPUT]` 1. Second LFO (`LFO 2`) & LFO Page 2 (Warbly Smoothing + Extra Shaping)
Add a second independent LFO (`LFO 2`, sharing all 5 shapes and the central `MOD_SOURCES` / `LFODEST_*` bus, including `LFO 1 ↔ LFO 2` cross-modulation) **without** blocking a second knob page (`P2`) for LFOs (specifically to add continuous **`SMOOTH` / `SLEW`** to `WARBLY`, plus optional Page 2 shaping such as `STEPS` slew, `TRIANGLE`/`SQUARE` symmetry/PW & phase offset, and unipolar/bipolar polarity).

- **Candidate UI Designs (Slot Switching vs. Page 2):**
  - **Option A (Recommended — Mirrors `v2.2.0` FX UI):**
    - **`PRESET` opens a two-column menu:** left column (yellow, `PRESET`) selects **`LFO 1`** / **`LFO 2`** (showing each slot's active shape/dest); right column (green, `ALGORITHM`) selects the shape (`ASR`, `SQUARE`, `STEPS`, `TRIANGLE`, `WARBLY`).
    - **Re-tapping `LFO` flips `P1 ↔ P2`** (100% consistent with `FX` and `HOME` on `BARK`/`BEADY`/`CLOUDY`), unlocking `WARBLY` `SMOOTH`/`SLEW` and Page 2 controls on every shape without hold timers or shift combos.
  - **Option B (Elektron-Style 1-Tap Slot Switch + Hold for Page 2):**
    - **Short-tap `LFO`** toggles **`LFO 1 ↔ LFO 2`** directly (`PRESET` stays a direct 1-column shape menu with zero muscle-memory change).
    - **Long-press `LFO` (`≥ 350 ms`)** flips **`P1 ↔ P2`** (same single-button hold idiom as `SAVE`).
  - **Option C (Strictly Single-Page LFOs, No Page 2):**
    - **Short-tap `LFO`** toggles **`LFO 1 ↔ LFO 2`**.
    - Move `WARBLY` `LENGTH` into a secondary column or share/repurpose a knob so `SMOOTH` fits directly on Page 1 (trades away room for `STEPS` slew, `TRI`/`SQR` phase/PW, and future LFO params).
- **Engineering & Open Questions:**
  - Confirm preferred UI option (A, B, or C) and which Page 2 parameters to include per shape (at minimum `WARBLY` `SMOOTH`, optionally `STEPS` `SMOOTH`, `TRI`/`SQR` `SYMM`/`PHASE`/`POLARITY`, `ASR` `CURVE`).
  - Confirm whether `LFO 2` shares full `LFODEST_*` cross-modulation (e.g. `LFO1` modulating `LFO2` knobs and vice versa) and new sparse TLV tags (`PTAG_LFO2_*`, 100% backward compatible).
  - Note: `v2.2.0` has `48 B` Flash free (`581,516 / 581,564 B`), so implementation must be preceded by a quick Flash-reclaim pass (e.g. cold helper `noinline` / table dedup).

### `[NEEDS INPUT]` 2. Audio-Rate Modulation ("Audio-Rate LFO")
Use live audio tapped from the oscillator or filter as an audio-rate modulation source (filter FM, cross-mod, metallic/ring-mod textures).

- **Open Questions:**
  - Should this be a new `LFO` shape (e.g. `AUDIO` tapping post-osc or post-filter mono sum) or a per-voice modulation route (`voice.c`) so chords don't intermodulate polyphonically?
  - Which destinations should be supported at audio rate (Cutoff, Pitch/FM, Timbre, Morph, Amp/AM)?
  - Acceptable voice-count cap if per-voice audio-rate modulation increases CPU on heavy Plaits engines?

### `[NEEDS INPUT]` 3. Curated Factory Sampler Bank
Replace/expand the 6 procedural factory instruments in `crescent/factory_bank.crsb` (`FM1B_RES` resource region at `0xCB000..0xDFFFF`) with curated original / CC0 / license-safe recordings.

- **Open Questions:**
  - Source recordings, license verification for `CREDITS.md`, target instruments, and flash budget split.

### `[TODO]` 4. jamesos-plaits: Ask About the Engine Changes' Licence
[aarongrando/jamesos-plaits](https://github.com/aarongrando/jamesos-plaits) (Aaron Grando) reworks the 24 Plaits engines for the FM-1 (41–51% less render time than Plaits 1.2 at 396 MHz, up to ~60% with only the main output used, which is Plaity's case). The package is **GPL-3.0-only** as a whole, but the modified engine `.cc`/`.h` files keep only Emilie Gillet's MIT notice; `upstream/plaits_config.h`, `upstream/plaits/wavetable_pack.h`, `upstream/plaits/dsp/drums/kit_random.h` and `tools/pack_plaits_waves.py` are explicitly GPL-3.0-only.

- Open a friendly issue asking him to confirm the engine changes are MIT (usable in MPL-2.0 Crescent), and offer contributions back (MPL-2.0 → GPL is fine, MPL §3.3): stock JieLi-clang support, our per-engine benchmarks on that toolchain, our shared-arena / 3-voice Speech work if it fits his voice model.
- Do **not** take the GPL-only files (they would make the Crescent firmware GPL).

### `[TODO]` 5. jamesos-plaits: Trial Port of the Biggest Wins
Port one or two engines' optimisations (e.g. **Speech**, **Filter Noise**) onto our vendored `third_party/vendor/mutable-instruments` copy (via a Crescent-side overlay, never editing the submodule) and measure on **our** toolchain (stock JieLi pi32v2 clang, not his pi32v2-llvm 23 + R3 scheduler).

- Measure: per-engine CPU (GLO PERF / perf_cap), Flash delta (headroom only ~1.7 KB: his DSP units are `-O3` with unrolling), and sound vs stock (his Harmonic/Modal render in 24-sample chunks).
- Wait for the licence answer (task 4) before shipping anything taken from his files.

### `[TODO]` 6. Further Flash Reclamation (if needed beyond Boot-Generated SRAM LUTs)
Boot-generating `rings` + `clouds` pure-math LUTs into SRAM (`crescent/lut_ram.cc`) already reclaimed **~28.7 KiB** of main app Flash while speeding up DSP. If future features (e.g., Granular Sampler mode or additional engines) need more Flash headroom, two clean options remain:

- **Option A — LZ4 On-Demand Compression of Single-Engine Tables (~40–47 KiB Flash, 0 B permanent SRAM):**
  - We already ship `tools/lz4blk.py`. Compress `plaits::syx_bank_0/1/2` (`12,288 B`, ~2× → ~6 KiB saved) and `plaits::bank_0..4` (`~10.5 KiB`, ~2× → ~5 KiB saved), unpacking only the active patch/bank into existing scratch/arena memory on demand.
  - Compress `plaits::wav_integrated_waves` (`50,688 B`, 192 integrated 128-sample `int16_t` wavetables) with delta + LZ4 (~2.5–3× → **~30–35 KiB Flash saved**), unpacking only when `OSC_PLAITS_WAVETABLE` is active (into scratch/arena or an on-demand SRAM buffer).
- **Option B — Offload Static Tables to the Resource Region (`crescent-res.bin`):**
  - `crescent.bin` has a `581,564 B` partition cap, whereas `PLAT_DATA` (`0x9D000..0xDFFFF`) has `268 KiB` (`184 KiB` user sample bank + `84 KiB` factory resource region). Large read-only engine tables (like `wav_integrated_waves`) can be moved into `crescent-res.bin` (with a small resource-region expansion if needed) at 0 B permanent SRAM cost.

---

## 3. Longer-Horizon Research (`[RESEARCH]`)

### `[RESEARCH]` 1. New FM-1 Firmware Concept — Single Organic System / DNA-Mix Synth
A **completely separate firmware idea** (sibling to Crescent on `fm1-base`), tracked in **[`docs/ORGANIC_FIRMWARE_IDEA.md`](ORGANIC_FIRMWARE_IDEA.md)**:

- Replaces separate modal screens/components (`OSC`, `FILTER`, `ENV`, `SEQ`) with a **single unified organic system**.
- Components act as **DNA** dropped into the mix that alters the whole organism with **no untangling**: each combination produces its own bespoke set of controls, and mutating a combination mutates the controls too.
- Two main implementation paths to research: (1) start with a small limited set of oscillator/filter/sequencer genes and **pre-compute** how combinations work, vs. (2) a **dynamic runtime-emergent** engine (more open-ended, more challenging under FM-1 CPU/SRAM constraints) — or a fixed-CPU hybrid chassis.

---

## 4. Diagnostics / Watchlist

- **Step Sequencer Stop-at-End-of-Sequence (Unconfirmed):** One-off report of `STEP SEQ` stopping at the end of a sequence; has not recurred and could not be reproduced.
- Likely user error (accidental `PLAY/STOP` tap) or an incoming MIDI `0xFC` Stop message received while `GLO CLOCK = INT`; keep an eye out if it ever recurs.
