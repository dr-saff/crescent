# Crescent Public Alpha Launch Checklist (`dr-saff/crescent`)

Living checklist for the **`v0.8.1`** public alpha release of Crescent under **Dr. Saff**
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
- [x] **Hardware bring-up, soak test & `v0.8.1` Public Alpha Release**
  - Verified on physical FM-1 hardware (`tools/run_stress.sh`: **0 `LATE`, 0 dropped, 87% peak CPU**; 4-voice polyphony with 3-voice cap on heaviest engines, Core-2 offload for dual FX + Voice 3 + 10 Hz DC blocker, USB audio recording as `CRESCENT FM-1`, automatic speaker mute while USB streaming).
  - All 19 host tests pass (`alpha..voices`, including `step.txt` and `save.txt`); FM-1 firmware builds cleanly with zero warnings, single-precision FPU only, and ~27 KiB free SRAM.
  - Built and tagged **`v0.8.1`**, published `crescent-0.8.1.fwsc` + `firmware.json` to GitHub Releases and `gh-pages`.

---

## Remaining Public Launch Steps

- [ ] **Submit to FM-1 Firmware Hubs & announce**
  - [x] Collision-free identity confirmed (`id_prefix = "FM-1_37"`, passes The Firmware Hub checker across all 400 firmwares and reserved ranges) and `fmhub.json` + `firmware.json` ready at repo root.
  - [ ] Attach `crescent-0.8.2.fwsc` (and `crescent-0.8.2.rfm1`) directly to the `v0.8.2` GitHub Release from browser, finish verifying on `https://thefirmwarehub.com/submit/` (`"verify": "hub-f249f19f"` added to `fmhub.json`), and request RemoteFM1 listing on `Quixotic7/RemoteFM1FW`.
  - [ ] Announce on Elektronauts (`@dr_saff`) and YouTube (`@drsaff`).

---

## Known / Tabled Issues

- **Sampler multi-zone discontinuity & portamento keyzone selection** *(tabled for post-`0.8`)*:
  - Switching from Plaits to `OSC_SAMPLER` without changing instruments inherits Plaits's `osc_k[0..3]` (e.g. default `L.START 55% > L.END 30%`, collapsing to a 32-frame loop that jumps pitch at zone boundaries until an instrument change reloads defaults); also `osc_sampler_note_on()` selects the keyzone from `pitch_cur` rather than `pitch_target` during portamento.

---

## Post-Alpha / Future Tasks

- [ ] **Curated factory sampler bank** — replace/expand the 6 procedural factory instruments in `crescent/sampler_bank.h` with a curated collection of original / CC0 / license-safe recordings.
- [ ] **Bipolar filter envelope amount** — allow negative filter envelope depth (`-100%..+100%`) on `EDIT` `SELECT` for inverted/ducking filter sweeps.
- [ ] **Negative resonance for Comb & Notch filters** — allow negative resonance on `COMB` (inverted feedback for odd-harmonic/hollow clarinet tones) and `NOTCH` filters.
- [ ] **Audio-rate modulation ("Audio-Rate LFO")** — use live audio tapped from the oscillator or filter as an audio-rate modulation source (filter FM, cross-mod, metallic/ring-mod textures).
- [ ] **Port of Mutable Instruments Rings (Voice + FX)** — vendored `rings` DSP (MIT) for modal, sympathetic-strings, and modulated-string resonator synthesis **and** as an FX slot processor fed by the synth audio path (completing the Plaits → Rings → Clouds chain).
- [ ] **Gritty Tape Delay FX** — tape-style delay algorithm with wow/flutter, saturation, filtering, and gritty tape degradation/wear.
- [ ] **Ring Modulator FX** — audio-rate ring-mod effect for FX1/FX2 with controllable carrier frequency, wave/grit, and wet/dry mix.
- [ ] **Unconventional Chorus / Phaser FX** — brainstorm non-cheesy modulation FX (e.g. BBD/tape-warble random-drift ensemble, barber-pole/Shepard endless phaser, envelope/pitch-tracked resonator phaser, or chaotic/asymmetric through-zero flanger).
- [ ] **Turing Machine up to 64 steps & grid layout polish** — expand `TURING` shift register length from 16 up to 64 steps (`uint64_t` register) and scale down the Turing grid slightly so it clears the top title and has breathing room above the bottom knobs.
- [ ] **Fine low-end sensitivity for `TURING` `PROB` & knob taper audit** — add a non-linear taper with sub-1% resolution (e.g. `0.1%`, `0.2%`, `0.5%`) at the low end of `TURING` `PROB` for slowly evolving melodies, and audit other controls that would benefit from finer low-end resolution (e.g. LFO/mod depth, jitter, drift/mutation, short envelope times, reverb/delay mix).
- [ ] **Unquantized Tape Sequencer (`SEQ`)** — free-running real-time note/chord loop recorder (unquantized timing like an OP-1/magnetic tape loop, with overdub and loop-length/varispeed potential).
- [ ] **RemoteFM1 (`.rfm1`) iOS build** — test and attach `tools/build.py crescent --rfm1` packages for RemoteFM1 iOS.
- [ ] **Hosted Web Sample Bank Manager** — publish `web/sampler/` on `gh-pages` so users can build and upload custom CRSB sample banks directly from the browser.
- [ ] **Multi-slot preset bank** — flash storage for saving, naming, and recalling multiple user patches.
- [ ] **`v1.0` launch & showcase video** — scripted musical performances from curated presets rendered frame-locked via `crescent_host` (audio + pixel-sharp 240×240 screen visualizations) and composited with titles/callouts (`Pillow` + `ffmpeg`).
- [x] **Live `STEP` sequencer editing while running** — edit cursor steps via `K1` independently of the playhead while transport plays, alongside `REC` live recording & LED feedback (`f7cea7f`), plus glitch-free append-only NOR `SAVE` (`40fc30f`).
