# Crescent Post-v2.0 Backlog & Agent Handoff Specs

Living engineering backlog for **Crescent** (`dr-saff/crescent`, currently **`v2.0.0`**, `FM-1_37020000`).

Every task is tagged with one of these statuses:

- **`[READY]`** — Self-contained, unambiguous, and safe for an agent to pick up and implement straight away without user input.
- **`[ON DEV]`** — Experimental work living on `dev`, held back from `main` until approved.
- **`[NEEDS INPUT]`** — Has open product, UX, or artistic decisions; discuss the listed questions with the user before writing code.
- **`[RESEARCH]`** — Longer-horizon exploration / sibling firmware concept.

---

## 0. Engineering Invariants (Read First!)

Any agent picking up a `[READY]` task **must** preserve these invariants:

1. **Hardware Constraints (FM-1 / AC7911B Dual-Core 32-bit DSP):**
   - **Flash & SRAM budget (`main`):** `crescent.bin <= 581,564 B` (`~556.7 KiB` used, `~24.8 KiB` free), total SRAM `475,136 B` (`~449.2 KiB` used, `~25.9 KiB` free, `8,192 B` kept spare). Do not bloat static buffers or `voice_t` / `fx_slot_t`; reuse the shared `fx_slot_t` union (`96,000 B` `grain_buf` / `clouds_reverb_t`) whenever adding new FX.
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
   - Add or extend host test scripts under `crescent/tests/*.txt` (all 35+ tests must pass).
   - Never commit `crescent/build/` or `crescent/web/`.
   - Keep `loader_font` omitted from `crescent/fm1.toml`.
4. **Build & Verification Commands:**
   ```bash
   # 1. Host simulator + full automated test suite (35+ tests)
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

### Landed Post-`v2.0.0` on `main` (ready for `v2.0.1` / next release)
16. **Move `KA` & `KS` Overlays to `K1` Slot** (`6017fdc`) — prevents `STEP SEQ` probability/condition popups from obscuring active yellow step cells.
17. **Reflect Active `STEP SEQ` P-Locks Live on Target Knobs** (`6017fdc`) — animates target screen dials, values, curves, and Large UI bars during active P-Locks (`0 B` extra SRAM).
18. **Seamless Note-Preserving `HOME + SAVE` Quick-Restore & Undo Reload** (`0e6822c`) — preserves physically held notes, latched notes, running `STEP`/`PARCH` playheads, and living `COSTERIA` colonies when restoring within the same sequencer mode.
19. **Evocative `COUPLE` & `FILTER` Labels on Dryads & Tryads** (`d812506`) — Dryads `COUPLE` (`SOLO`/`BLOOM`/`SURGE`/`CLASH`/`HOWL`) & `FILTER` (`DEEP`/`WARM`/`OPEN`/`CRISP`/`GLASS`), Tryads `COUPLE` (`SOLO`/`BLOOM`/`SWIRL`/`TWIST`/`CLASH`/`STORM`) & `FILTER` (`DEEP`/`PRISM`/`OPEN`/`GLEAM`/`GLASS`) across `SEL`, `FX1`/`FX2`, Large UI, and `STEP SEQ` P-Locks.

---

## 2. Open Post-v2.0 Backlog

Do **not** implement `[NEEDS INPUT]` items without aligning on the listed design questions with the user first.

### `[ON DEV]` 1. Experimental `SAP` FX (`FX_SAP`) & Costeria Label Tweak
- **`FX_SAP = 14`** (available in FX1 & FX2, `+0 B` extra SRAM via `fx_slot_t.mem.grain_buf`, bespoke visuals in `crescent/sap_viz.h`): 5 botanical hybrid chorus/phaser algorithms (`LATEX`, `WOUND`, `CONE`, `SLICE`, `BURL`). Held back from `v2.0.0` until sound design & performance are polished.
- **Costeria `K2` label rename** (`GROW` → `GROWTH`, keeping `SHRINK`/`STAY`/`ROAM`/`GROW` values): currently sitting on `dev`.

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

### `[NEEDS INPUT]` 4. RemoteFM1 Card Polish (`RemoteFM1Metadata.json`) *(Optional)*
`crescent-2.0.0.rfm1` is **already live** in `Quixotic7/RemoteFM1FW` via nightly `author-rfm1-sync.yml` (with `site`, Web Preset Manager `editor`, and USB MIDI `port` configured). However, its catalog card still displays the truncated `v1.1` Firmware Hub summary and screenshot.

- **Optional Enhancement:** Add a root `RemoteFM1Metadata.json` (per `Quixotic7/RemoteFM1FW/docs/REMOTEFM1-METADATA.md`) with:
  - Updated `v2.0` `card.tag` (≤40 chars), `card.what` (≤600 chars, highlighting Riftia, Dryads/Tryads, Rains, Costeria, Parch, Large UI), and a `512×512` square `card.image`.
  - Optional custom Crescent dark-amber `skin.theme` (`body`/`key`/`knob`/`led`/`bezel`) for the on-screen FM-1 in RemoteFM1.

---

## 3. Longer-Horizon Research (`[RESEARCH]`)

### `[RESEARCH]` 1. New FM-1 Firmware Concept — Single Organic System / DNA-Mix Synth
A **completely separate firmware idea** (sibling to Crescent on `fm1-base`), tracked in **[`docs/ORGANIC_FIRMWARE_IDEA.md`](ORGANIC_FIRMWARE_IDEA.md)**:

- Replaces separate modal screens/components (`OSC`, `FILTER`, `ENV`, `SEQ`) with a **single unified organic system**.
- Components act as **DNA** dropped into the mix that alters the whole organism with **no untangling**: each combination produces its own bespoke set of controls, and mutating a combination mutates the controls too.
- Two main implementation paths to research: (1) start with a small limited set of oscillator/filter/sequencer genes and **pre-compute** how combinations work, vs. (2) a **dynamic runtime-emergent** engine (more open-ended, more challenging under FM-1 CPU/SRAM constraints) — or a fixed-CPU hybrid chassis.
