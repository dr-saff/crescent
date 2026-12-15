# Crescent Release Checklist (`dr-saff/crescent`)

Living release checklist for Crescent under **Dr. Saff** (`https://github.com/dr-saff/crescent`),
browser emulator & Web MIDI installer on GitHub Pages, and listing on FM-1 firmware hubs.

---

## `v2.0.0` Release Gate (`dev` → `main`)

### 1. Branch & Feature Scope
- [x] **Graduate `v2.0` features to `main` while excluding `FX_SAP`** (`db045f7`):
  - **Included in `v2.0.0`:** Riftia, Dryads & Tryads (osc + FX), Rains, **Costeria**, Parch, STEP P-Locks / Lock Trigs / `PROB` & Elektron `A:B` conditions, GLO Large UI, `SAVE` tap/hold swap, Ringy unified DAMP polarity, FX/HOME freeze re-press, modulator consistency (`FLT CUT`, Drone KA/K3/K4), Live USB Diagnostic, and the 10-gen CPU/SRAM/Flash optimizations.
  - **Kept on `dev` only:** `FX_SAP` (`lib/fx_sap.h`, `crescent/sap_viz.h`, UI/MIDI/stress hooks). Verified enum/TLV compatibility (`FX_SAP = 14` appended after `FX_TRYAD = 13`; zero shift of existing `FX_*` IDs).
- [x] **Rebase `dev` cleanly onto `main`** after cutting `main` so `FX_SAP` continues cleanly on top of `v2.0.0`.

### 2. Factory Content & Media
- [x] **Update factory presets** with the 15-preset v2.0 bank (`01`–`15`, showcasing Rains, Riftia, Dryads/Tryads, and Costeria; verified zero `FX_SAP` references) in `web/presets/index.html` and `MANUAL.md`.
- [x] Confirm `crescent/factory_bank.crsb` (factory samples in `FM1B_RES`) stays as-is for `v2.0.0`.
- [x] **Regenerate showcase screenshots** (`docs/img/*.png` & `crescent/docs/img/*.png`) from the `v2.0.0` host build (`rains.png`, `riftia.png`, `dryads.png`, `tryads.png`, `costeria.png`, `parch.png`, `step_plock.png`, `large_ui.png`).
- [x] **Promo video** — final 62s 16:9 trailer uploaded (`https://youtu.be/WcQivcxC-RQ`) and embedded in `README.md` (above 1.0 video) and `fmhub.json`.

### 3. Docs, Metadata & Web Tools
- [x] **Update user-facing documentation** (omitting `FX_SAP` from `v2.0.0` copy; consistent **Costeria** naming everywhere):
  - `README.md`, `CHANGELOG.md` (`v2.0.0`)
  - `crescent/docs/MANUAL.md`, `crescent/docs/MIDI.md`, `crescent/site/landing.md`
  - `docs/RELEASE_CHECKLIST.md`, `docs/FUTURE_TASKS.md`, `CLAUDE.md`
- [x] **Sync package & Firmware Hub metadata:**
  - `crescent/fm1.toml`, `firmware.json`, and `fmhub.json` synced for `v2.0.0` (`FM-1_37020000`).
- [x] **Verify Web Preset Manager (`/presets/`)** on `main` (v2.0 preset decode/display, Live USB Diagnostic, zero `FX_SAP` labels on stable).

### 4. Verification Gate (Before Tagging)
- [x] **Test parameter locks & `A:B` conditions in `STEP SEQ`** on hardware. *(Queued for next release in `docs/FUTURE_TASKS.md`: move `KA`/`KS` parameter overlays from top-left to `K1` position so `STEP SEQ` probability/condition stays readable over active yellow step cells.)*
- [x] **Manual hardware testing** on `dev` (`1042E089`, identical DSP without `FX_SAP`).
- [x] **All 35/35 host tests passing** (`crescent/tests/*.txt` on `main` without `FX_SAP`) + all FM-1 binary invariants (`.ram_text`, no 64-bit mul, no soft-double, Flash/SRAM budgets).
- [x] **Final HIL hardware pass** (`all` suite = 68 scenarios + 3× `PRESET 14` CR1 checks on `1042E089` → **`all_clean: true`**, `0` LATE xruns, `0` crashes, worst CPU `82%`).

### 5. Tag, Publish & Announce
- [x] **Tag `v2.0.0` on `main`** and create GitHub Release with `crescent-2.0.0.fwsc` and `crescent-2.0.0.rfm1`.
- [x] **Publish stable GitHub Pages** (`sh tools/publish_site.sh crescent 2.0.0` from `main`) updating `/`, `/install/` (defaulting to `v2.0.0`), `/emu/`, `/manual/`, `/presets/`, and `/sampler/` while preserving `/install-dev/` and `/emu-dev/`.
- [x] **Post-publish smoke test:** verified `v2.0.0` (`FM-1_37020000`) live on GitHub Pages (`/install/`, `/emu/`), The Firmware Hub, YouTube (`https://youtu.be/WcQivcxC-RQ`), and Elektronauts.

---

## Completed (`v0.8.2` & `v1.0.0` History)

- [x] **Repo hygiene & privacy audit**
  - Audited tracked source files and design/bring-up docs (`CLAUDE.md`, `docs/ALPHA.md`, `docs/HARDWARE_BRINGUP.md`, `docs/UI_REDESIGN.md`, `docs/RELEASE_CHECKLIST.md`, `crescent/docs/*`, `README.md`, `CHANGELOG.md`) — zero personal names, emails, or local paths.
  - Keeping all design & hardware bring-up docs in the repository as public learning resources.
  - Unused reference submodules removed; only `bsp` (`felucca-bsp`, MPL-2.0) and `third_party/vendor/mutable-instruments` (MIT) remain.
- [x] **Open-source credits, licensing & Firmware Hub metadata**
  - Full attributions in `CREDITS.md` and `LICENSING.md` (MPL-2.0 app/platform + MIT vendored Mutable Instruments Plaits/Clouds DSP).
  - Schema-valid `firmware.json` synced with `crescent/fm1.toml`, plus 240×240 showcase screenshots in `docs/img/` and `crescent/docs/img/`.
- [x] **Public documentation refreshed**
  - Updated `README.md`, `crescent/docs/MANUAL.md`, `crescent/docs/MIDI.md`, `crescent/site/landing.md`, `crescent/fm1.toml`, `firmware.json`, and `CLAUDE.md` to cover dual series FX (`FX1` + `FX2` with `NONE` bypass), split pre+post analogue filter overdrive & self-oscillation, extended distortion drive, `ENV` portamento, `STEP` sequencer LED/REC/independent editing, glitch-free append-only `SAVE`, first-click list peek, Marbly/Arp visual updates, and 44.1 kHz stereo USB audio recording.
- [x] **Live GitHub Pages site, WASM emulator & Web MIDI installer**
  - `https://dr-saff.github.io/crescent/`, `/emu/`, `/install/` (with version picker + build hash + permanent non-persisted `latest (unstable)` slot), and `/manual/` live via `tools/publish_site.sh`.
- [x] **Hardware bring-up, soak test & `v0.8.2` Public Alpha Release**
  - Verified on physical FM-1 hardware (`tools/run_stress.sh`: **0 `LATE`, 0 dropped, 87% peak CPU**; 4-voice polyphony with 3-voice cap on heaviest engines, Core-2 offload for dual FX + Voice 3 + 10 Hz DC blocker, USB audio recording as `CRESCENT FM-1`, automatic speaker mute while USB streaming).
  - All 19 host tests pass (`alpha..voices`, including `step.txt` and `save.txt`); FM-1 firmware builds cleanly with zero warnings, single-precision FPU only, and ~27 KiB free SRAM.
  - Built and tagged **`v0.8.2`** (`FM-1_37000802`, build `03B28F74`), attached `crescent-0.8.2.fwsc` + `crescent-0.8.2.rfm1` to GitHub Releases, published `gh-pages` (with cookie-free GoatCounter analytics), verified `fmhub.json`, and went **live on The Firmware Hub**.

---

## Pre-`v1.0` Release Gate

- [x] **Update all documentation** (`README.md`, `crescent/docs/MANUAL.md`, `crescent/docs/MIDI.md`, `crescent/site/landing.md`, `CHANGELOG.md`, `crescent/fm1.toml`, `firmware.json`, `CLAUDE.md`, `docs/RELEASE_CHECKLIST.md`, `docs/FUTURE_TASKS.md`) to reflect all final `v1.0.0` features, alphabetical menus, wrap-around behavior, visuals, glitch-free `CRP2` preset system, `ORGANIC ARP` default, v1.0 Factory Bank, and controls.
- [x] **Recreate all screenshots with the freshest visuals** (`docs/img/*.png` and `crescent/docs/img/*.png`: `screen`, `beady`, `cloudy_granular`, `cloudy_spectral` 3D Glass Plates, `marbly` Crisp Modern keybed, `plaity_particle`, `raintree`, `ringy_modal`, `turing`) from the final `v1.0.0` host build before tagging.

---

## Remaining Public Launch Steps

- [ ] **RemoteFM1 listing & community announcements**
  - [x] Live on The Firmware Hub (`FM-1_37010000`, `"verify": "hub-f249f19f"` in `fmhub.json`, `.fwsc` & `.rfm1` attached to `v1.0.0`).
  - [ ] Test `crescent-1.0.0.rfm1` on RemoteFM1 iOS/macOS and request listing on `Quixotic7/RemoteFM1FW`.
  - [ ] Announce `v1.0.0` on Elektronauts (`@dr_saff`) and YouTube (`@drsaff`).

---

## Known / Tabled Issues

- **Power-on speaker clicks (Expected hardware behavior — won't fix):** Two brief clicks are heard on startup: (1) immediately when the power switch energises the Class-D speaker amp, and (2) ~0.4–0.5 s later when `audio_init()` (`device/main_fm1.c` → `fm1_audio_init_checked()` in `bsp/boards/fm1/fm1_audio.h`) starts `MCLK`/`BCLK`/`LRCK` after the ~320 ms LCD reset, waking the external I2S DAC and charging its analog output bias (VCOM). Crescent's DMA buffer is exact digital zero throughout boot, and FM-1 has no MCU-controlled speaker-amp mute/shutdown GPIO (`PC6` is strictly the I2S data line per `bsp/docs/BOARD_IO.md`). Documented in `crescent/docs/MANUAL.md` as expected and not meant to be remediated.

---

## Post-Alpha / Future Tasks

> **Agent Handoff:** Full technical specs, file/symbol pointers, SRAM/FPU/save-compatibility invariants, and verification commands live in **[`docs/FUTURE_TASKS.md`](FUTURE_TASKS.md)**.
> All 11 former **`[READY]`** items have been completed on `main` (see Completed Post-Alpha Work below). Tasks marked **`[NEEDS INPUT]`** require discussing the open questions in `docs/FUTURE_TASKS.md` first.

### Needs User Input Before Starting (`[NEEDS INPUT]`)

- [ ] **`[NEEDS INPUT]` Audio-rate modulation ("Audio-Rate LFO")** — needs architecture decision (global audio tap vs per-voice route, destinations, voice-cap tradeoff).
- [ ] **`[NEEDS INPUT]` Unconventional Chorus / Phaser FX** — needs brainstorming & direction pick (BBD/tape-drift ensemble, barber-pole endless phaser, pitch/envelope resonator phaser, through-zero asymmetric flanger).
- [ ] **`[NEEDS INPUT]` Unquantized Tape Sequencer (`SEQ`)** — needs UX/workflow alignment (screen placement, live `REC`/overdub/clear/loop-length flow, varispeed/reverse).
- [ ] **`[NEEDS INPUT]` Curated factory sampler bank** — needs user-curated original / CC0 / license-safe recordings to replace/expand `crescent/factory_bank.crsb`.
- [ ] **`[NEEDS INPUT]` RemoteFM1 (`.rfm1`) iOS verification & listing** — requires physical iOS testing of `crescent-1.0.0.rfm1` and listing on `Quixotic7/RemoteFM1FW`.
- [ ] **`[NEEDS INPUT]` Plaity Modal `MALLET` (`K4` / `AUX`) audibility tweak** — boost/shape or crossfade the 1–3 ms Plaits Modal mallet impulse so it stays audible even with non-zero `ENV ATTACK`.
- [ ] **`[NEEDS INPUT]` Default / template patch on creating a new patch (`SAVE` / `GLO`)** — option on empty slots in `SAVE` to start fresh from a configurable default/template patch; needs UX decision on where to specify the template (`SAVE` vs `GLO`).

### Completed Post-Alpha & Post-v1.0 Work

- [x] **Filter `5 Hz` floor & subtle V/Oct `ENV AMT` sweep** — lowered cutoff floor to `5 Hz` (`LP 12`/`LP 24` close cleanly on bass), switched positive ADSR envelope modulation to 11.5-octave V/Oct exponential sweep, added fine `0.5%`/`1%` low-end `ENV AMT` stepping with `.5%` readout.
- [x] **Reverb `0%` send visual freeze fix** — replaced raw wall-clock `now_ms` in `draw_fx_reverb()` with accumulated `rev_t[slot]` gated on `mix > 0%` and live audio, eliminating periodic redraw jumps at `0%` send.
- [x] **Polyphonic animation slowdown fix** — converted `OSC_RINGS`, `RAINTREE`, and `EDIT` FFT animations/decays to wall-clock `dt_s`, raised visualizer `dt` clamps to `0.25s`, and stopped `sel_preview` from spinning redraws while polyphonic voices are busy in Live mode.

- [x] **Live `STEP` sequencer editing while running** — edit cursor steps via `K1` independently of the playhead while transport plays, alongside `REC` live recording & LED feedback (`f7cea7f`), plus glitch-free append-only NOR `SAVE` (`40fc30f`).
- [x] **Sampler multi-zone & portamento keyzone bugfix** — loads instrument defaults on `OSC_SAMPLER` entry, stashes/restores Plaity knobs, and picks keyzone from target note during portamento (`114eeb0`).
- [x] **Bipolar filter envelope amount (`-100%..+100%`) & negative `COMB`/`NOTCH` resonance** — inverted/ducking filter sweeps on `EDIT` `SELECT` / MIDI CC 77, negative `COMB`/`NOTCH` feedback on `K2` / MIDI CC 71 with centered bipolar dials and accurate live curves (`dd561bb`).
- [x] **Turing Machine 64 steps, scaled-down adaptive grid & sub-1% low-`PROB` sensitivity** — 64-bit shift register (`ARP_SAVED_V2`, zero 64-bit mul), padded `4×4`/`8×4`/`8×8` grid, symmetric `0.1%` low-`PROB` taper (`667b992`).
- [x] **Marbles (Marbly) & DRONE up to 64 steps** — `MARBLES_MAX_LEN = 64` with auto-following 16-step pages and 64-bar `DRONE` / `LFO` `MARBLES` views (`1fe3ba7`).
- [x] **Step Sequencer (`STEP`) up to 64 steps** — `NSTEPS = 64` with stacked `1..4` rows of 16 cells (`1706566`).
- [x] **Knob taper & low-end sensitivity audit** — perceptual fine low-end stepping on LFO/DRONE depth, Marbly `SPREAD`/`DEJA VU`, FX1/FX2 `MIX`, `DISTORT` `DRIVE`, and short `ENV` times (`038277e`).
- [x] **Gritty Tape Delay FX (`FX_TAPE_DELAY`)** — `FREE`/`SYNC`, slewed pitch-warble `TIME`, `0–110%` soft-saturating `FEEDBACK`, wow/flutter/wear erosion, reel-to-reel visual, `0 B` extra SRAM (`514d509`).
- [x] **Ring Modulator FX (`FX_RING_MOD`)** — `FREE`/`TRACK`, sine→tri→diode-bridge `WAVE`, `0–180°` stereo quadrature `SPREAD`, sideband ring visual (`375ca4a`).
- [x] **Port of Mutable Instruments Rings (Voice + FX)** — `OSC_RINGS` (3-voice cap) + `FX_RINGS` (exclusive to one slot, Plaits → Rings → Clouds) reusing existing voice/FX storage (`+4 B` total SRAM) with `MODAL`/`SYMPATH`/`STRING`/`FM VOICE` (`11f5e9f`).
- [x] **Hosted Web Sample Bank Manager (`/sampler/`)** — `web/sampler/` bundled into `tools/make_site.py` with GoatCounter analytics and landing-page link (`1415be4`).
