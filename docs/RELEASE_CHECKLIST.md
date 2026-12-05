# Crescent Public Alpha Launch Checklist (`dr-saff/crescent`)

Living checklist for the **`v0.8.2`** public alpha release of Crescent under **Dr. Saff**
(`https://github.com/dr-saff/crescent`), browser emulator & Web MIDI installer on GitHub Pages,
and listing on FM-1 firmware hubs.

---

## Completed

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

## Remaining Public Launch Steps

- [ ] **RemoteFM1 listing & community announcements**
  - [x] Live on The Firmware Hub (`FM-1_37000802`, `"verify": "hub-f249f19f"` in `fmhub.json`, `.fwsc` & `.rfm1` attached to `v0.8.2`).
  - [ ] Test `crescent-0.8.2.rfm1` on RemoteFM1 iOS/macOS and request listing on `Quixotic7/RemoteFM1FW`.
  - [ ] Announce on Elektronauts (`@dr_saff`) and YouTube (`@drsaff`).

---

## Known / Tabled Issues

- **[READY] Sampler multi-zone discontinuity & portamento keyzone selection** *(full spec in [`docs/FUTURE_TASKS.md`](FUTURE_TASKS.md))*:
  - Switching from Plaits to `OSC_SAMPLER` without changing instruments inherits Plaits's `osc_k[0..3]` (e.g. default `L.START 55% > L.END 30%`, collapsing to a 32-frame loop that jumps pitch at zone boundaries until an instrument change reloads defaults); also `osc_sampler_note_on()` selects the keyzone from `pitch_cur` rather than `pitch_target` during portamento.

---

## Post-Alpha / Future Tasks

> **Agent Handoff:** Full technical specs, file/symbol pointers, SRAM/FPU/save-compatibility invariants, and verification commands live in **[`docs/FUTURE_TASKS.md`](FUTURE_TASKS.md)**.
> Tasks marked **`[READY]`** can be picked up straight away without user input; tasks marked **`[NEEDS INPUT]`** require discussing the open questions in `docs/FUTURE_TASKS.md` first.

### Ready to Start Now (`[READY]` — No User Input Needed)

- [ ] **`[READY]` Bipolar filter envelope amount** — allow negative filter envelope depth (`-100%..+100%`) on `EDIT` `SELECT` for inverted/ducking filter sweeps.
- [ ] **`[READY]` Negative resonance for Comb & Notch filters** — allow negative resonance on `COMB` (inverted feedback for odd-harmonic/hollow clarinet tones) and `NOTCH` filters.
- [ ] **`[READY]` Turing Machine up to 64 steps, scaled-down grid & sub-1% low-`PROB` sensitivity** — expand `TURING` shift register to 64 steps (`uint64_t` without 64-bit mul), scale down `draw_turing_grid()` to clear the title and bottom knobs, and add a non-linear taper with sub-1% steps (`0.1%`, `0.2%`, `0.5%`, …) at low `PROB` for slowly evolving loops.
- [ ] **`[READY]` Marbles (Marbly) & DRONE up to 64 steps** — expand `MARBLES_MAX_LEN` from `16` to `64` (~2.0 KiB SRAM, zero save breakage) with auto-following 16-step pages in `draw_marbles()` and 64-bar `DRONE` / `LFO` `MARBLES` renderers.
- [ ] **`[READY]` Step Sequencer (`STEP`) up to 64 steps** — expand `NSTEPS` from `16` to `64` (+192 B SRAM, zero save breakage) with stacked multi-row 16-step grid rendering (`1..4` rows) in `draw_seq_step()`.
- [ ] **`[READY]` Knob taper & low-end sensitivity audit** — audit other controls (LFO/DRONE depth, Marbles `DEJA VU`/`SPREAD`, short envelopes, FX mix, gentle `DISTORT` drive) for finer low-end resolution while keeping saved patch values backward-compatible.
- [ ] **`[READY]` Gritty Tape Delay FX** — tape-style delay (`FX_TAPE_DELAY`, reusing `fx_slot_t.u.grain_buf`) with slewed pitch-warble time, soft-saturating feedback, wow/flutter/wear erosion, and reel-to-reel visual.
- [ ] **`[READY]` Ring Modulator FX** — audio-rate stereo ring-mod effect (`FX_RING_MOD`) with log carrier frequency (optional key-tracking), continuous sine→diode-grit wave morph, stereo quadrature spread, and Lissajous/ring visual.
- [ ] **`[READY]` Port of Mutable Instruments Rings (Voice + FX)** — wrap vendored MIT `rings` DSP (`third_party/vendor/mutable-instruments/rings/`) for modal/sympathetic/modulated-string synthesis **and** as an `FX_RINGS` slot processor (Plaits → Rings → Clouds).
- [ ] **`[READY]` Hosted Web Sample Bank Manager** — publish `web/sampler/` to `gh-pages` (`/sampler/`) with GoatCounter and landing-page link so users can build and flash `CRSB` sample banks in the browser.
- [ ] **`[READY]` Sampler multi-zone & portamento keyzone bugfix** — see Known / Tabled Issues above and `docs/FUTURE_TASKS.md`.

### Needs User Input Before Starting (`[NEEDS INPUT]`)

- [ ] **`[NEEDS INPUT]` Audio-rate modulation ("Audio-Rate LFO")** — needs architecture decision (global audio tap vs per-voice route, destinations, voice-cap tradeoff).
- [ ] **`[NEEDS INPUT]` Unconventional Chorus / Phaser FX** — needs brainstorming & direction pick (BBD/tape-drift ensemble, barber-pole endless phaser, pitch/envelope resonator phaser, through-zero asymmetric flanger).
- [ ] **`[NEEDS INPUT]` Unquantized Tape Sequencer (`SEQ`)** — needs UX/workflow alignment (screen placement, live `REC`/overdub/clear/loop-length flow, varispeed/reverse).
- [ ] **`[NEEDS INPUT]` Curated factory sampler bank** — needs user-curated original / CC0 / license-safe recordings to replace/expand `crescent/sampler_bank.h`.
- [ ] **`[NEEDS INPUT]` Multi-slot preset bank** — needs UX decision for slot browsing/naming/saving alongside 1-button `SAVE` and flash sector allocation.
- [ ] **`[NEEDS INPUT]` `v1.0` launch & showcase video** — needs musical direction, preset selection, and script approval.
- [ ] **`[NEEDS INPUT]` RemoteFM1 (`.rfm1`) iOS verification & listing** — requires physical iOS testing of `crescent-0.8.2.rfm1` and listing on `Quixotic7/RemoteFM1FW`.

### Completed Post-Alpha Work

- [x] **Live `STEP` sequencer editing while running** — edit cursor steps via `K1` independently of the playhead while transport plays, alongside `REC` live recording & LED feedback (`f7cea7f`), plus glitch-free append-only NOR `SAVE` (`40fc30f`).
