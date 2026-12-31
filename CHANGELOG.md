# Crescent Release Notes

Full release history for Crescent firmware on the M-VAVE FM-1. Previous releases can be flashed or rolled back at any time via the [Web Installer](https://dr-saff.github.io/crescent/install/).

---

## `v3.0.0`

- **UI Unification (`EDIT` = Oscillator, `SEL` = Filter) & 4-Voice Polyphony:**
  - Unified button layout with Flare 3.0: **Oscillators** now live on **`EDIT`** and the **6-Mode Filter** lives on **`SEL`**.
  - Reclaimed ~95 KiB of SRAM (8-bit palette canvas, shared voice arena, control-rate LFO, compact arp/marbles) and 24.3 KiB of Flash (boot-generated Rings/Clouds SRAM LUTs), supporting **4-voice polyphony** across most engines (`PLAITY`, `RAINS`, `RIFTIA`, `SAMPLER`, `SWARMZ`; heaviest physical-modeling/drum/6-op engines cap cleanly at 3 voices, `PARTICLE` at 2) while expanding both FX slots to full Clouds-spec buffers.
- **New `SWARMZ` Oscillator (`EDIT`, 8 Instruments / 31 Engines Total):**
  - Added 4-voice, 8-oscillator **`SWARMZ`** morphing continuously from **Saw → Supersaw → Additive** (`K1 SHAPE`, fine low-spread `K2 SPREAD` with sticky unfurl, `K3 TUNING` across all 18 Riftia tuning worlds, `K4 XMOD`, root-heavy low `SELECT TILT`, and `ALGORITHM MOD` sweeping **Chain FM → Ring Mod → Feedback Chaos**) paired with the **Migrating Flock** wireframe visualizer (15× frozen shadows & phosphor thread).
- **Granular `SAMPLER` (`SCAN` / `CLOUD` / `HIT`) & 9-Instrument CC0 Factory Sample Bank:**
  - Added MicroFreak-inspired **Granular modes** selectable via `ALGORITHM`: **`CLASSIC`** (`START`, `L.START`, `L.LEN`, `XFADE`), **`SCAN`** (bipolar `±4.0X` scrub with noon `FRZ` sustain freeze, click-free grain norm & phosphor trails), **`CLOUD`** (ambient droplet scatter with clean edge reflection & de-clicked 5th-note voice steal), and **`HIT`** (percussive bursts with click-free 1.5 ms attack ramp & dual-zone `SYNC | 1SHOT | HZ` rate), backed by a 24 KiB SRAM instrument cache and live grain pitch glide during portamento, pitch bend, and vibrato.
  - Replaced the factory sample bank with a **143 KiB** denoised 12-TET CC0 bank of **9 instruments** (`AMEN`, `BRASS`, `E.PIANO`, `GLASS`, `HARP`, `KALIMBA`, `ORGAN`, `RECORDER`, `UPRIGHT`; 120 KiB user bank space preserved).
- **14 Global Microtonal Scales (`GLO → SCALE`) & `OSC PITCH` Mod Destination:**
  - Added **`GLO → SCALE`** with 14 selectable microtonal & non-tempered tuning systems (`12-TET`, `19-EDO`, `24-EDO`, `31-EDO`, `BOHLEN-P`, `CARLOS A`, `HARMONIC`, `JUST`, `MAQAM`, `MEANTONE`, `PELOG`, `PYTHAG`, `SLENDRO`, `WERCK 3`) and selectable **`ROOT`** (`C..B`), saved per patch and applied uniformly to keyboard, MIDI, sequencers, arps, keytracking, and note-tracked FX.
  - Added **`OSC PITCH`** as the 44th modulation destination (`±24 ST` with symmetric fine-cent stops `±5c / ±12c / ±25c / ±50c / ±1 ST` around `0`) across `LFO`, `DRONE`, `COSTERIA`, and `STEP` P-Locks.
- **`LFO` Overhaul (`RANDOM`, Bipolar `DEPTH`, `400 Hz` Ceiling & Unified Slow-at-Noon Dual-Zone Rates):**
  - Added **`RANDOM`** (S&H → liquid glide via `ALGORITHM SMOOTH`, live trace) alongside `TRIANGLE` (`ALGORITHM MORPH` `SAW DN ↔ TRI ↔ SAW UP`) and `SQUARE` (`ALGORITHM PW` `5–95%`).
  - Unified `K1 RATE` across `TRIANGLE`, `SQUARE`, `RANDOM`, `WARBLY`, and `DRONE` onto a **slow-at-noon dual-zone `SYNC | FREE` knob** (`SYNC` `1/64..4 BAR` left of noon, free `0.02–400 Hz` audio-rate ceiling right of noon on `TRI`/`SQR`/`RND` and `8.0 s..15 ms` on `WARBLY`/`DRONE`).
  - Renamed & unified the 5 LFO trigger modes to **`FREE`**, **`1SHOT`**, **`1SHOT LG`**, **`TRIG`**, and **`TRIG LEG`** (fixing ASR legato and adding Wu AA envelope curves), and made **`K4 DEPTH`** bipolar (**`-100%..+100%`**) on `TRIANGLE`, `SQUARE`, and `RANDOM`.
- **120 KB Clouds-Spec FX1/FX2 Buffers, `TAPE DELAY` Page 2 & `PING PONG` Bipolar `TONE`:**
  - Expanded both FX1 and FX2 audio buffers to **120 KB** (matching Mutable Instruments Clouds spec; longer `BEADY` recording times up to `5.27 s` in `SCORCH` and `680 ms` free `PING PONG` delay).
  - Added **`TAPE DELAY` Page 2** (`FX`/`HOME` re-tap) with varispeed **`SPEED`** (`-24..+24 st`), stereo **`WIDTH`** (`0–100%`), and lossless **`FREEZE`**, plus calibrated **`0–125%` `FEEDBACK`** (`100%` = clean unity self-oscillation threshold).
  - Upgraded **`PING PONG`** `K4 TONE` to a bipolar **`LP` (`300 Hz–12 kHz`) | `OPEN` | `HP` (`80 Hz–4.5 kHz`)** filter.
  - Upgraded **`RAINS`** visuals with a seamless Tectonic Jigsaw + Seam Glow morph from Metal plates into the faceted Geode hull.
- **Filter, `GATE`, MIDI Clock, `GLO → PERF` & 18-Preset Factory Bank:**
  - Upgraded **`ENV → GATE`** to intuitive upward V/Oct cutoff modulation matching `ADSR` (auto-setting `AMT = +75%` and pulling wide-open cutoff down to `120 Hz` on entry from `0%`) and added **velocity-accelerated** stepping on `SEL` `K1 CUTOFF`.
  - Added external **MIDI Clock (`0xF8`, 24 ppqn)** when `GLO → CLOCK = MIDI`, **MIDI Continue (`0xFB`)**, **`OMNI`** MIDI channel, and moved **`GLO → PERF`** (labeled **`VIEW`** in the list) to a live telemetry strip right under the `GLO` list.
  - Migrated all 16 existing factory presets to match their v2.2.0 sound under the updated knob curves and expanded the **[Web Preset Manager (`/presets/`)](https://dr-saff.github.io/crescent/presets/)** Factory Bank to **18 presets** (adding **`17 HIVE RUSH`** and **`18 CLOUD LAMENT`**), plus an optional factory presets toggle in the Web Installer.

---

## `v2.2.0`

- **`SAP` Botanical Phase / Chorus Hybrid FX (`FX` / `HOME`):**
  - Added **`SAP`** to the dual-core stereo FX suite with 5 original botanical algorithms (`BURL` Hilbert SSB whirlpool with transient whip & cross-RM fold, `CONE` perceptual audio-rate all-pass FM, `LATEX` elastic self-PM/cross-FM through-zero flanger with analog tape/BBD warmth, `SLICE` starved-BBD Lorenz chaos swarm, and `WOUND` ghost-multiply resonant SVF phaser) and bespoke wireframe bark visuals.
- **Full `BEADY` (Beads) & `CLOUDY` Page 2 Upgrade + Two-Column Alphabetical FX Menu:**
  - Upgraded **`BEADY`** with full Mutable Instruments Beads-inspired features: 4 recording qualities (`COLD` 44.1 kHz 16-bit, `SCORCH` 22 kHz 8-bit µ-law cassette, `SUNNY` 33 kHz 12-bit, `TAPE` 22 kHz 16-bit warm soft-clip), bipolar reverse/forward grain `SIZE` morphing into pitched stereo **Delay Mode**, `NOTE`-seeded grain density, `SHAPE` grain envelopes, and **Page 2** (`FX`/`HOME` re-tap) with 4 bipolar attenurandomizers, `FEEDBACK`, and `FREEZE`.
  - Added **Page 2** to **`CLOUDY`** (`STEREO`, `HI-FI`/`LO-FI` quality, `SMEAR`, `GRAIN RND`, `FEEDBACK`, `FREEZE`).
  - Grouped the FX browser into an alphabetical **9-family two-column menu** with alphabetical secondary sub-mode columns (`BARK`, `BEADY`, `CLOUDY`, `DELAY`, `DRYADS`, `RINGY`, `SAP`) selectable inline via `ALGORITHM` while the `PRESET` list is open.
- **`BARK` 2-Page Timbre Super-Processor & 4-Mode Filter Drive (`EDIT`):**
  - Unified `DISTORT` and `RING MOD` into **`BARK`** — a 2-page series stereo processor pairing 7 distortion modes on Page 1 (including new **`DRYAD`** asymmetric triode + West-Coast wavefold + dynamic rail sag) with the full stereo Ring Modulator on Page 2 (`PRE`/`POST` routing, `FREE`/`TRACK`, wave morph, quadrature spread, transparent legacy patch compatibility).
  - Added 4 selectable filter drive characters on `EDIT → ALGORITHM`: **`DRYAD`** (default), **`FOLD`**, **`TUBE`**, and **`FUZZ`**.
- **UI Polish, Bug Fixes, DSP Optimization & 16-Preset Factory Bank:**
  - Moved `KA`/`KS` overlays to the `K1` slot (with instant `K1` snap-back), reflected active `STEP` P-Locks on target knobs, kept live notes sounding seamlessly across `HOME + SAVE` quick-restore & undo, added evocative `COUPLE` / `DRIVE` / `FILTER` labels on `DRYADS` & `TRYADS`, and renamed Costeria `K2` `GROW` → `GROWTH`.
  - Added SDF anti-aliased `K1` knobs and Wu anti-aliased strokes across `RAINS` (preserving the morphing faceted geode hull and back mushroom cluster) and `DRYADS`/`TRYADS`, plus `RemoteFM1Metadata.json` with the custom Obsidian Amber skin.
  - Optimized `BEADY`/`CLOUDY` granular, `BARK`, `SAP`, Cloudy Lo-Fi, and Filter Drive DSP loops for lower CPU and tighter Flash footprint.
  - Updated the built-in first-boot patch **`01 ORGANIC ARP`** and expanded the **[Web Preset Manager (`/presets/`)](https://dr-saff.github.io/crescent/presets/)** Factory Bank to **16 presets** (adding **`16 ABYSSAL TRYTON`**).

---

## `v2.0.0`

- **Four New Instruments on `SEL` (7 Instruments, 30 Engines Total):**
  - **`DRYADS` & `TRYADS` (Oscillator + Stereo FX):** Two and three coupled physical-modeling resonators driven into mutual feedback and asymmetric analogue overdrive (*wild and hard to tame, embrace their energy*) with in-loop tilt `FILTER`, 15-stop (`DRYADS`) / 17-stop (`TRYADS`) continuous cross-material `MORPH` (`WOOD`, `SKIN`, `METAL`, `REED`, `TWIN-T`), 11 triad voicings on `TRYADS`, vactrol-sag `CYCLE`, and fast 2D wireframe visuals. Available both as 3-voice oscillators on `SEL` and as stereo FX in `FX` / `HOME`.
  - **`RAINS`:** 4-voice stochastic multi-material droplet synthesizer (*shower drops on various materials — from cool drizzle to warm monsoon*) with `TONE`, `PITCH`, `SCATR`, `FLOW`, V-shaped `ENV` (`0%` long triangle swell ↔ `50%` click ↔ `100%` crisp full decay), and continuous 5-material `BODY` morph (`ICE`, `METAL`, `CRYSTAL`, `GLASS`, `WOOD`).
  - **`RIFTIA`:** 4-voice 16-partial additive synthesizer (*from the abyss to outer space*) featuring 18 exotic tuning systems (`12-TET`, `JUST`, `PYTHAG`, `MEANTN`, `PELOG`, `SLENDRO`, `OASIS`, `BOHLEN`, `CHLADNI`, `PRIME`, `GOLDEN`, and more), `CARVE` spectral comb peaks, and `TWIST` phase-warp → cross-FM → wavefold.
- **New Sequencers & Elektron-Style `STEP` Parameter Locks (`SEQ`):**
  - **`COSTERIA`:** 2D bacterial-colony cellular automaton sequencer (*life finds a way*) — up to 4 non-mixing coral-like colonies on a `44×28` Petri dish with `SHRINK`/`STAY`/`ROAM`/`GROW` zones, press-key selection with color-tinted dials, independent per-colony X/Y modulation across all 43 targets + microtonal pitch, and direct routing into active `ARP` modes (including `MARBLY`).
  - **`PARCH`:** Live unquantized tape-loop recorder (*the simplest stories are the best*) — records up to 8-note polyphonic phrases and live knob automation from any screen onto a `2–128` 1/16th-step scrolling parchment loop, with continuous playhead `ERASE N`/`ERASE P`/`CLEAR` toggles and preset persistence.
  - **`STEP` Parameter Locks, Probability & `A:B` Conditions:** Up to **6 simultaneous absolute P-Locks per step** (`K3 DEST` / `K4 LOCK` across all 43 destinations), hollow-yellow trigless **Lock Trigs** for sustain-in-place modulation, per-step **`PROB` / `COND`** on `ALGORITHM` (`0%–100%` probability on the first half of the knob, Elektron **`1:2`–`8:8`** cycle conditions above 50%), `OCT-`+`OCT+` per-step lock clear, and sparse TLV preset persistence.
- **High-Readability `LARGE UI` & Workflow Polish:**
  - **`GLO → LARGE UI`:** High-contrast "old eyes" mode replacing animations with a crisp 2×2 parameter grid, fullscreen giant turned-knob popups, 5-row large-font menus, enlarged `PERF`/`ABOUT`/`PRESETS` views, and zero animation overhead (persisted globally across reboots).
  - **Swapped `SAVE` Button Gestures:** Short tap `SAVE` opens `PRESETS` directly; long-press `SAVE` (`≥ 450 ms`) performs glitch-free Quick-Save. Added `SELECT TEMPLATE` default template patch support (`D` marker) and `K4 NEW` on empty slots.
  - **One-Button FX Freeze Re-Press:** Re-pressing `FX` (on FX1) or `HOME` (on FX2) while already on a freeze-capable FX screen toggles `FREEZE` / `CYCLE` (in addition to `OCT-`+`OCT+`).
  - **Ringy Unified `DAMP` Polarity & Modulator Consistency:** Unified `DAMP` across all 4 Ringy models (Osc + FX + viz) to Mutable Instruments Rings convention (`0%` damped → `100%` open), renamed `CUTOFF` → **`FLT CUT`**, aligned Drone `KA` = Length / `K3` = Bias / `K4` = Spread with `LFO → WARBLY`, updated `GLO → VOICES` label to **`POLY 2-4`**, and removed duplicate battery icon on `GLO`.
- **Web Tools, Resource Flash & Deep Performance Pass:**
  - Moved the 84 KiB factory sample bank (`factory_bank.crsb`) into the dedicated `FM1B_RES` resource region (`0xCB000..0xDFFFF`), reclaiming ~80 KiB of app Flash while leaving 184 KiB for user sample banks.
  - Added one-click **Live USB Diagnostics** to the **[Web Preset Manager (`/presets/`)](https://dr-saff.github.io/crescent/presets/)**, plus dev-channel browser emulation at [`/emu-dev/`](https://dr-saff.github.io/crescent/emu-dev/).
  - Completed a 10-generation hardware-verified CPU/SRAM/Flash optimization pass (`-17.5 KiB` SRAM, `-2.3 KiB` Flash, `-2%` to `-7%` real-silicon CPU across heaviest chains, `-1.8 KiB` Core-2 stack frame, and division-free `tanh`-matched soft limiting with `0` LATE xruns across the full hardware stress suite).

---

## `v1.1.0`

- **5-Mode LFO Triggers (`ASR`, `TRIANGLE`, `SQUARE`) & `TRI` → `TRIANGLE` Rename:**
  - Renamed LFO `TRI` to **`TRIANGLE`**.
  - Expanded LFO `MODE` (`ALGORITHM` on `ASR`, `K2` on `TRIANGLE` and `SQUARE`) to 5 modes: **`FREE`** (continuous loop), **`NOTE`** (one-shot on every note, resting at `0` — unipolar `0 → +1 → 0` on `ASR`, bipolar single cycle `0 → +1 → 0 → -1 → 0` on `TRIANGLE` and `+1 → -1 → 0` on `SQUARE`), **`NOTE LEG`** (one-shot respecting legato across overlapping held keys and Turing/Arp glides), **`FREE RST`** (continuous loop resetting phase on every note), and **`FREE LEG`** (continuous loop resetting phase except on legato notes).
  - MIDI CC 84 (`TRIANGLE`/`SQUARE`) and CC 86 (`ASR`) accept `0–4` directly (while remaining backward-compatible with `≥64` toggle scripts).
- **Mono & Unison Envelope Legato (`GLO → LEGATO`):**
  - Added **`LEGATO`** (`OFF`/`ON`, saved per-patch via `PTAG_ENV_LEGATO`, MIDI CC 68) to `GLO` (alphabetical, 10-row layout). When `ON`, overlapping notes in `MONO`, `UNISON x2`, and `UNISON x3` change/glide pitch without retriggering `ADSR` or `GATE` envelopes (`POLY x4` is unaffected).
- **Filter `5 Hz` Floor & Subtle Exponential V/Oct Filter Envelope Sweeps:**
  - Lowered the filter cutoff floor from `20 Hz` to **`5 Hz`** (`EDIT` `K1`, `lib/filter_multi.h`, MIDI CC 74) so closed low-pass patches fully close down.
  - Switched positive `ADSR` filter `ENV AMT` sweeps to musical exponential V/Oct (`11.5` octaves) and added fine `0.5%`/`1%` low-end stepping around `0%` with fractional `.5%` dial readout for subtle opening sweeps on closed bass patches.
- **Plaity Virtual Analog Sub-Semitone Detune & Centralized Modulation Bus:**
  - Added symmetric **`±5c`**, **`±12c`**, **`±25c`**, and **`±50c`** stops around `UNI` on `PLAITY VIRT AN` `K3 DETUNE` (solved from Plaits' detune curve with 100% preset & MIDI CC 23 compatibility).
  - Parameterized the shared `mod_t` bus (`MOD_SOURCES`, `mod_at()`, `mod_targets()`) over the single 43-target `LFODEST_*` / `LFODEST_ORDER` table for `LFO`, `DRONE`, and upcoming modulators.
- **Visual & Performance Fixes:**
  - Fixed polyphonic animation slowdown by converting `OSC_RINGS`, `RAINTREE`, and `EDIT` FFT animation steps to wall-clock `dt` and preventing idle `SEL` preview spin-redraws during poly playback.
  - Fixed Reverb `0%` send visuals occasionally advancing on wall-clock time; Reverb visuals now freeze cleanly when `mix = 0%` or silent.
- **Dual-Channel Release Infrastructure (`main` + `dev` / `install/` + `install-dev/`):**
  - Separated stable numbered releases (`main` → [`/install/`](https://dr-saff.github.io/crescent/install/)) from experimental development builds (`dev` → [`/install-dev/`](https://dr-saff.github.io/crescent/install-dev/) and [`/emu-dev/`](https://dr-saff.github.io/crescent/emu-dev/)) so neither channel overwrites the other on `gh-pages`.

---

## `v1.0.0`

- **First-Boot Default Patch & Built-In v1.0 Factory Bank:**
  - Blank FM-1 units (and the browser WASM emulator) now boot straight into **`ORGANIC ARP`** (`Ringy Modal` · `Vactrol Gate` · `Marbly 32-step` · `Beady` · `Reverb`), while keeping `00 INIT PATCH` clean and never overwriting custom saves or presets on firmware reinstall.
  - Added a built-in **v1.0 Factory Bank** (`01 ORGANIC ARP`, `02 AETHERIC CALLS`, `03 FUNGAL GROWTHS`) to the **[Web Preset Manager (`/presets/`)](https://dr-saff.github.io/crescent/presets/)** with live RAM audition, safe 1-click load into empty slots, and offline `.crescentbank.json` download.
- **Glitch-Free `CRP2` Preset Log, `SAVE` Cancel & Scoped Freeze:**
  - Replaced `CRP1` preset storage with a zero-erase append-only 512-byte `CRP2` log, `audio_ahead = true`, and paced flash writes (with transparent boot migration & silent boot GC) to eliminate audio blips when saving presets.
  - Added a `CANCEL` option on the `PRESET` Clear confirmation (turn `K4` left).
  - Removed the distracting blinking `SAVE` LED when a patch is dirty.
  - Scoped `OCT-` + `OCT+` Freeze toggling strictly to the currently displayed freeze-capable FX screen (`FX` or `HOME`), and limited the dual-octave LED highlight to that frozen FX screen so octave +/- indicators stay clear everywhere else.
- **2048-pt Cloudy Spectral + 3D Glass Plates & Mirrored Hybrid Delay / Modulator Knobs:**
  - Upgraded **Cloudy Spectral** to a 2048-pt 6-stage Core-2 pipelined FFT with the **3D Glass Plates** visualizer, bipolar `SLOT`/`WARP`/`BLUR`/`TEXTURE` knobs, and a clear empty-buffer UI state on load.
  - Standardized all 4 delay FX (`Cloudy Looping Delay`, `Beady`, `Ping Pong`, `Tape Delay`) on the mirrored hybrid sync/free `TIME` knob (short synced divisions near noon, free `ms` clockwise), plus Tape Delay `K4` `DRIVE` / `KA` `TONE`.
  - Upgraded `WARBLY` LFO and `DRONE` `K1` `RATE` to the hybrid sync/free knob down to `1/64`, expanded modulation routing to **43 destinations** (including LFO parameters `LFO K1–K4/KA` and `FX1 FRZ` / `FX2 FRZ`), and enabled `DRONE` to target LFO parameters.
- **Consistent Alphabetical Menus, Battery UI & Fast-Spin Encoder Guard:**
  - Sorted all menus alphabetically with `DISABLED` / `NONE` pinned at the top and consistent wrap-around.
  - Added battery status indicators: empty/charging/full icon left of the title bar, battery `%` in `GLO → PERF`, and battery gauge at `GLO` `K1`.
  - Upgraded GPIO scan to 10 kHz with hardware aliasing guard to eliminate fast-spin knob reversal, and fixed negative rounding in pitch/cent displays.
- **Sequencer, Arp, Filter, Ringy & Plaity Polish:**
  - `SEQ KEYS`: unified 3-mode Hold (`OFF`/`NOTE`/`CHORD`) with a 2-row 3-octave OP-1 keyboard view; `ARP` runs free continuously without resetting at 256 notes and adds 16 OP-1 rhythmic patterns.
  - `RAINTREE`: `ALGORITHM`-only tree selection, all trees raised above the knobs, root-distance `CENTRE`/`SPREAD` highlight & branch selection, and wind-whip strike animation.
  - `MARBLY` & `TURING`: 3D carousel/conveyor drum & Crisp Modern ivory/ebony 3D keybed on Marbly; subtle 3D tile depth on Turing and LFO screens.
  - `EDIT`: Filter resonance peak on the live curve now tracks key tracking and accent.
  - `RINGY`: Smoked Gold acoustic soundbox with felt damper cushions on `SYMPATH`/`STRING`, explicit `STRUCT` dispersion visuals on `STRING`, and inverted `DAMP` (`0%` open/no cushions → `100%` heavily damped/full cushions).
  - `PLAITY`: engine-specific parameter names, real units, named `K4` aux controls across all 24 engines, live spoken-word subtitles & `0/10..10/10` `NUM` numbering on `Speech`, auto-clocked BPM-synced `Chiptune` arp + 8 invaders, Crisp Modern 3-octave keybed on `Chord`, 16 star constellations on `Six-Op`, smoked-bronze `Hi-Hat` with static bell grooves & subtle rim blur, stationary whole-wireframe blur on `Modal`, fine 1px sand specks on `Grain`, sharpened 3D `Snare` & footless `Bass Drum`, and `Cloudy Granular` mote sizing & screen-overflow `TEXTURE`.
- **Web Installer Reliability:** Cache-busted `.fwsc` & resource fetches by build hash (`?v=<hash>`, `cache: "no-store"`) so rapid updates always install the fresh binary.

---

## `v0.9.0`

- **24 Custom Live Plaity Visuals + Ringy `SEL` Visual + `GLO → VISUALS` Toggle:**
  - Every single one of the 24 Plaity engines now has its own bespoke, parameter-reactive 30 fps live animation on `SEL` in Crescent's warm cream, Digitakt yellow, and soft-mint highlight palette (twin saw-mill carriage, triode filament waveform, mirror-tunnel waveshaper, S-bend sliding dual prisms, concave twin FM dishes, 3-tower cathedral organ & console, turned-brass hourglass ripples, occluded isometric wavetable & mountain terrain, hyperboloid twisted tension string curtain, Bird↔Kite↔Fish swarm, polar aurora curtains, singing bowl, morphing 3/4 kick/snare/hand-hammered hi-hats, cyber vocal trachea & voice arcs, mini-piano + airy spectrum, Crescent-logo pixel moon over rolling ocean surf, misty sunbeam particles, transforming 8-bit invader, and coaxial/binary/trefoil 6-op orreries).
  - **`RINGY` (`OSC_RINGS`)** now shares its live vibrating-strings / 3D planetary-rings visualizer directly on `SEL`.
  - Added **`GLO → VISUALS`** (`LIVE` / `WAVE`, persisted across reboots) so you can toggle back to the classic oscilloscope waveform preview at any time.
- **64-Slot OTA-Safe Preset Bank, Quick-Restore/Undo, Web Preset Manager & Live Performance Capture:**
  - Added a 64-slot Flash preset bank (`PLAT_XDATA1`, 100% preserved across OTA updates) with `00 INIT PATCH`, on-device browse/load/save/rename/clear (`PRESET` screen), power-loss-safe sector journaling, and Elektron-style Quick-Restore + Undo.
  - Added the browser **Web Preset Manager (`/presets/`)** over WebMIDI SysEx for inspecting, backing up, reordering, and exporting presets, plus **Performance Capture** (records full live state, panel gestures, MIDI, and optional lossless 44.1 kHz stereo USB audio into a `.crescent-perf.json` bundle) paired with **`tools/fm1_replay.py`** for deterministic emulator video/audio replay and bug reproduction.
- **Buchla 292 Vactrol `ENV → GATE` Mode:**
  - Added filter-agnostic `GATE` mode alongside `ADSR` (`PRESET` on `ENV`) with `RISE`, `FALL`, `HOLD`, `RING`, synced filter `AMT`, and a dual-curve luminescence visualizer.
- **LFO Tempo Sync, `FREE`/`TRIG`, Bipolar `FADE`, `WARBLY` Bias & `MARBLY` Note Length:**
  - Added tempo-synced divisions (`8 BAR` – `1/32`) on LFO `TRI` & `SQUARE`, `FREE`/`TRIG` phase reset, bipolar `-100%..+100%` `FADE` in/out, `WARBLY` Beta-distribution `BIAS` + live warble visualization, `MARBLY` `KA` note length, and unified `SEL` top-level instruments (`PLAITY` / `RINGY` / `SAMPLER`) on `PRESET` with sub-models on `ALGORITHM`.
- **Dual-FX Routing (`GLO → FX ROUTE`) & Global Knob Consistency:**
  - Added **`GLO → FX ROUTE`** (`SERIES`, `PARALLEL`, `FX2 WET`), per-slot `KA` `WIDTH`/`DIFFUSE` on Reverb & Ping Pong, and consistent musical units (`Hz`, `ms`, `st`, `dB`, `%`) across screens.
- **Ringy (Mutable Instruments Rings) — Voice Engine (`OSC_RINGS`) & Stereo FX (`FX_RINGS`):**
  - Ported the vendored MIT-licensed `rings` DSP (`resonator`, `string`, `fm_voice`, `resources`), branded **`RINGY`** in the UI for consistency with `PLAITY`, `CLOUDY`, `BEADY`, and `MARBLY`, with zero extra SRAM overhead by reusing the per-voice Plaits arena (3-voice poly cap) and the shared `fx_slot_t` union (exclusive to one FX slot, completing the **Plaity → Ringy → Cloudy** chain on FM-1).
  - Four selectable models via `SELECT`/`ALGORITHM` or MIDI CC 25 / CC 94 / CC 101: `MODAL`, `SYMPATH` (sympathetic strings / 6-string Bryan Noll chord bank in FX), `STRING` (dispersed curved-bridge string), and `FM VOICE`.
- **Gritty Tape Delay FX (`FX_TAPE_DELAY`) & Stereo Ring Modulator FX (`FX_RING_MOD`):**
  - Dual-head stereo tape delay reusing the 96 KiB FX buffer (`0 B` extra SRAM) with slewed `TIME` (`FREE`/`SYNC`), `0–110%` soft-saturating `FEEDBACK`, combined wow/flutter/hiss/dropout/HF-erosion `WEAR`, `TONE`, and a closed-loop reel-to-reel visual.
  - Audio-rate stereo ring modulator & vintage diode-bridge waveshaper with `FREE` (`1 Hz – 4 kHz`) and MIDI note-`TRACK` (`0.25×–4.0×`) modes, sine → triangle → diode-ring `WAVE`, `0–180°` quadrature `SPREAD`, `TONE`, and a dual polar sideband ring visualizer.
- **64-Step Sequencers & Generative Patterns (`STEP`, `TURING`, `MARBLY`, `DRONE`, `LFO`):**
  - Expanded `STEP`, `TURING` (64-bit shift register + sub-1% low-`PROB` taper), `MARBLY`, and `DRONE` from 16 to **64 steps** with paged views and backward-compatible `SAVE`.
- **Bipolar Filter Envelope Amount, Negative `COMB`/`NOTCH` Resonance & Fine Knob Tapers:**
  - `EDIT` `SELECT` (`filter_env_amt`, CC 77) and `COMB`/`NOTCH` `K2` (`filter_reso`, CC 71) are now bipolar `-100%..+100%` with centered dials; perceptual fine low-end knob stepping added on depth, mix, drive, deja vu, spread, and short `ENV` times.
- **Sampler Multi-Zone Fixes & Hosted Web Sample Bank Manager (`/sampler/`):**
  - Automatic instrument loop defaults on `OSC_SAMPLER` entry (stashing/restoring Plaity knobs), target-note keyzone picking during portamento, and hosted `CRSB` sample bank flashing at `/sampler/`.

---

## `v0.8.2` (Public Alpha)

- **Unique Firmware Identity (`FM-1_37`):** Switched package identity prefix from `FM-1_90` to collision-free `FM-1_37` (`FM-1_37000802`) for clean listing on **The Firmware Hub**.
- **Hub Metadata & RemoteFM1 Build:** Added `fmhub.json` (with `docs/img/crescent_logo.png` card art), synced `firmware.json`, and built the `.rfm1` package for RemoteFM1 iOS/macOS.
- **Privacy-Friendly Installer Analytics:** Added cookie-free GoatCounter pageview and install-completion tracking on the Web Installer, emulator, and manual pages.

---

## `v0.8.1`

- **`STEP` Sequencer Keyboard LEDs, `REC` Feedback & Independent Step Editing:**
  - Keyboard LEDs now display the held notes of the current sequencer step (or the edited step when `REC` is active).
  - `REC` button LED is completely off when recording is off and fully lit red when recording in `STEP` mode.
  - With `REC` off during playback, playing extra keys adds them temporarily to the active arpeggiator input without altering any sequencer step; returning to that step on the next loop plays only its stored notes.
  - With `REC` on, pressing unlit keys adds notes to the target step (and live arp input) and pressing lit keys removes them from both the step and the live arp input.
  - Turning `K1` pins and edits any step independently of the playhead even while `PLAY` is running, showing the white edit cursor alongside the green playhead.
- **Glitch-Free `SAVE` (Zero Audio Clicks, Zero LED/Screen Flicker):**
  - Replaced dual-sector-erase `SAVE` with an append-only 32-slot NOR save log across Crescent's existing save sectors (pre-erased at boot before audio starts, with transparent migration of existing `v0.8.0` saves and no-op skip on unchanged saves), eliminating runtime 4 KiB sector erases and `audio_silence()` dropouts.
  - Blanked multiplexed LED lines around flash transactions so no LED column flares while `TIMER5` is paused.
- **Web Installer `latest (unstable)` Slot:** Added a permanent, non-persisted `latest (unstable)` option in the Web Installer alongside numbered release history.
- **Hardware Stress-Test Verified:** Zero `LATE` blocks, zero dropped frames, 87% peak CPU across the full FM-1 hardware soak test (`tools/run_stress.sh`), and 19/19 host tests passing.

---

## `v0.8.0`

- **Dual Series Stereo FX (`FX` + `HOME`) & `NONE` Bypass:** Both `FX` (FX1) and `HOME` (FX2, defaulting to Cloudy Reverb) now host the full stereo FX suite (`NONE` zero-CPU bypass, `DISTORT`, `CLOUDY GRANULAR`, `CLOUDY STRETCH`, `CLOUDY LOOPING DELAY`, `CLOUDY SPECTRAL` [exclusive to one slot], `BEADY`, `PING PONG`, and `REVERB`) with per-slot `OCT-`+`OCT+` Freeze, `ALGORITHM` Pitch/Curve, and Core-2 offload for dual FX + Voice 3 + master 10 Hz stereo DC blocker.
- **Analogue Filter Overdrive & Screaming Self-Oscillation (`EDIT`):** Split `DRIVE` into bounded pre-filter warmth plus heavy post-filter asymmetric overdrive (Sub 37 / MS-20 / 303 topology) so high resonance screams directly into grit without choking; expanded self-oscillation headroom across `LP12`, `LP24`, `BP12`, `HP12`, `NOTCH`, and `COMB`; added electric green-to-white high-resonance glow on the filter curve.
- **Extended Distortion Drive (`DISTORT`):** Much wider exponential drive range across all 6 curves (`S-CURVE`, `HARD CLIP`, multi-fold `FOLDBACK`, `TRI CLIP`, `SHRED`, and deeper `BITCRUSH`).
- **Portamento / Glide (`ENV → ALGORITHM` / MIDI CC 5):** Smooth exponential glide (`OFF`, `5 ms – 1.5 s`) across Poly, Mono, and Unison voice modes.
- **USB Audio Polish & Build Telemetry:** Auto-mutes internal speaker while USB audio recording is streaming (2 s hold-off eliminates `uac.alt` speaker bursts; headphones unaffected); unified 8-hex `FM1B_BUILD` hash across `GLO → PERF` and Web Installer; added global `PEAK` CPU tracking and `tools/run_stress.sh`.
- **Sequencer, Arp & Workflow Refinements:**
  - `STEP` is now the default `SEQ` mode on boot; `GLO` remembers its cursor across screen switches.
  - First click on any closed `PRESET` / `SELECT` menu opens the fullscreen list highlighting the current item without changing selection (including a new fullscreen Sampler instrument list).
  - Single-note tap-to-release key hold; all arp clocks & idle visuals freeze cleanly when no notes are held.
  - Visual polish: Marbly empty marble sockets, 6 o'clock center-hub marble reload/mutation drops, and intake mouths on true white/black chromatic keys; auto-scaled `ARPEGGIATE` pitch display for basslines and leads.

---

## `v0.7.3`

- **USB Audio Recording (`usb_audio_in`):** Re-enabled 44.1 kHz stereo USB audio output from the FM-1 to the host computer (exposed as **`CRESCENT FM-1`**, at full scale independent of the `MASTER` speaker/headphone knob via `plat_usb_audio_full(1)`), allowing direct USB recording and zero-config automated audio capture in `tools/fm1_stress_test.py` (`usb_audio_out` remains off).

---

## `v0.7.2`

- **Visualizations:** Replaced Marbly's recessed keyboard layout with a crisp vertical column of uniform-width white/black chromatic tiles (eliminating orientation ambiguity, stray sub-boxes, and border overlap while keeping high-contrast dimmed white/black keys, yellow selected targets, and green impact highlights).

---

## `v0.7.1`

- **Features & Improvements:**
  - **4-Voice Polyphony + Dual-Core Optimization Pass:** Unified Plaits per-voice storage (`32 KiB → 18 KiB`, freeing ~35 KiB SRAM total even with 4 voices + tear-free `audio_aside` buffering) and optimized voices, envelopes, filters, single-pass Reverb, granular FX, 5 kHz panel scan, and 30 fps idle-gated UI redraws (`-13%` to `-37%` DSP CPU). Automatic 3-voice cap protects headroom on the heaviest physical-modelling/drum engines (`String`, `Modal`, `Bass Drum`, `Snare Drum`).
  - **Full MIDI Control API ([`MIDI.md`](crescent/docs/MIDI.md)):** MIDI CC control across Oscillator, Filter, Envelope, LFO, Master FX, Global Reverb, Arp/Generative/Drone, Sequencer, and Global settings, plus Program Change engine switching, channel filtering (`GLO → MIDI CH`), Real-Time Start/Stop, CC 64 Sustain/Hold, CC 120/123 Panic, and main-thread deferral for heavy engine/tree switches.
  - **Automated Hardware Stress-Test Suite (`tools/fm1_stress_test.py`):** Drives a connected FM-1 over USB MIDI across all 25 oscillators, all 7 FX, and heavy modulation loads, with optional WAV capture, dropout/click analysis, baseline comparison, and flash crash/stats inspection.
  - **Post-OTA Update Splash:** First boot immediately after an OTA update holds the Crescent splash (`FINISHING UPDATE / DO NOT UNPLUG`) across the bootloader handoff so the `HOME` screen never flashes prematurely.
- **Bug Fixes & UX Refinements:**
  - **`PLAY/STOP` & Smart Hold:** `PLAY/STOP` now stops the arpeggiator and releases all held/latched notes and voices. Pressing any new key from idle clears previously latched notes first and latches the new chord, while re-tapping a note during the initial hold still deselects it.

---

## `v0.7`

- **Features & Improvements:**
  - **Full-synth LFO & Drone modulation:** Added 21 new modulation destinations (35 total) covering Filter (Reso, Drive, Key Track, Env Amt), Envelope (Attack, Decay, Sustain, Release, Shape), Global Reverb (Mix, Decay, Lo/Hi Damp, Width), Arp/Drone (`K1`–`K4`, `SELECT`), and Step Sequencer (Length, Rate), with full-screen destination pickers.
  - **Step Sequencer:** Increased polyphony from 4 to **12 notes per step**.
  - **Visualizations:**
    - **Marbly:** Compact scrolling/zooming vertical piano roll on the right edge showing the targeted note range (`BIAS`/`SPREAD`) and lighting keys green on impact.
    - **Filter (`EDIT`):** Live 56-band log-frequency spectrum aligned 1:1 with a real-time filter response curve driven by `ENV` and `LFO`.
    - **Raintree:** Luminous drop highlights propagating along connected branches with linger decay.
    - **FX Screens:** Ping Pong `TONE` vertical shift, Cloudy Looping Delay `SIZE`/`TEXTURE` stick scaling, Cloudy Granular dry/wet color separation, Cloudy Stretch tape+bracket view, and borderless full-area visualizations.
    - **Oscillators:** Single-line alphabetical `PLAITY` menu, faster zero-crossing-synced waveforms, and static cached Sampler waveform.
  - **Hardware UX & Feedback:** Subtle keyboard LED flicker on notes played by the arpeggiators (distinguishing them from steady held keys), non-intrusive title-bar status notifications (`FREEZE ON/OFF`, `SAVED`, `PLAY`/`STOP`, `REC`), clean 2-state unsaved `SAVE` LED blink, and `HOME` Reverb `LO DAMP`/`HI DAMP` on `K2`/`K3`.
  - **Versioning & Installer:** Release version and build ID shown in `GLO → PERF`; Web Installer displays the firmware version before flashing and supports reverting to previous releases.
- **Bug Fixes:**
  - Synced all FX screen visualizations immediately with knob positions, live modulation, and mode switches (eliminating initial jump on first knob touch and the `TEXTURE = 75%` jump in Cloudy Looping Delay).
  - Fixed event-driven redraws on `TURING` and stepped screens to remove playhead lag and DMA beat jitter.
  - Fixed preserving knob positions when swapping oscillator, FX, or filter types, and allowed deselecting individual held notes while holding another key.
  - Cleared stale Raintree branch highlights on screen entry, hid unmapped `ALGORITHM` popup dials, dismissed open destination lists on page navigation, and fixed Sampler stuck redraw flag.
  - Opened default first-boot filter (18 kHz, no default LFO route), disabled unfinished USB audio in/out, and kept the update loader under `m-bootloader`'s size limit.

---

## `v0.1.0`

- Initial dual-core FM-1 firmware bring-up: 24 Plaity engines + Sampler, 6-mode filter, ADSR, 6-shape LFO, Arp / Turing / Raintree / Marbly / Drone, Distort / Cloudy (Granular, Stretch, Looping Delay, Spectral) / Beady / Ping Pong FX, Global Cloudy Reverb, and WebAssembly emulator / Web MIDI installer.
