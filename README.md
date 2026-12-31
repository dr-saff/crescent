<p align="center">
  <img src="docs/img/crescent_logo.png" width="180" alt="Crescent" style="image-rendering: pixelated;" />
</p>

# Crescent

**Crescent** is a custom polyphonic synth firmware for the M-VAVE FM-1 built around a simple UI inspired by the OP-1 and Elektron boxes — one page per function, four knobs, no shift layer, no menu dive, minimalistic live visuals, and a high-readability **Large UI** mode. By **Dr. Saff**.

- **Original instruments & FX:** **Swarmz** (8-oscillator Saw→Supersaw→Additive swarm across 18 Riftia tunings with FM→RM→Chaos & Migrating Flock visuals), **Riftia** (16-partial additive madness across 18 exotic tuning systems), **Dryads & Tryads** (two and three coupled resonators driven into mutual feedback and analogue overdrive, available as both oscillators and stereo FX), **Rains** (stochastic 5-material droplet synthesizer with tectonic geode morph), **Sap** (5-mode botanical phase/chorus hybrid FX), and **Bark** (2-page distortion + Ring Mod super-timbre processor).
- **Original sequencers & arps:** **Costeria** (living bacterial colonies evolving on a Petri dish), **Raintree** (branching trees that rain down notes), and **Parch** (unquantized note & automation tape loop recorder).
- **Classic synth engines, granular sampler, filter & FX:** **Mutable Instruments Plaits** (all 24 engines), **Mutable Instruments Rings** (**Ringy**, voice + FX), a 4-mode **Granular & Multi-Sampler** (`CLASSIC` / `SCAN` / `CLOUD` / `HIT` with 9 CC0 factory samples), a 6-mode self-oscillating 4-character overdrive filter, 14 global **microtonal scales**, and two dual-core stereo FX slots with **120 KB** Clouds-spec buffers running **Clouds** (with Page 2 controls), **Beads** (**Beady** with 4 quality modes, reverse grains, Delay Mode, `NOTE` seeding, and Page 2 attenurandomizers), **Tape Delay** (with Page 2 varispeed `SPEED`, `WIDTH`, lossless `FREEZE`, and calibrated `0–125%` feedback), and **Ping Pong** (with bipolar LP/OPEN/HP `TONE`).
- **Classic sequencers & generative arps:** a **64-step Parameter-Lock** chord sequencer (with Elektron-style `A:B` trig conditions), a 64-step **Turing Machine**, a 64-step **Marbles**-style probability wheel (**Marbly**), and a **Drone** mode.

<p align="center">
  <a href="https://youtu.be/Nj_DXsI5r6w" title="Watch the Crescent 3.0 Trailer on YouTube">
    <img src="docs/img/trailer_v3_thumb.png" width="660" alt="Watch the Crescent 3.0 Trailer on YouTube (0:48)" />
  </a>
</p>

<p align="center">
  <a href="https://youtu.be/WcQivcxC-RQ" title="Watch the Crescent 2.0 Trailer on YouTube">
    <img src="docs/img/trailer_v2_thumb.png" width="660" alt="Watch the Crescent 2.0 Trailer on YouTube (1:02)" />
  </a>
</p>

<p align="center">
  <a href="https://youtu.be/NVEfMg1-6N4" title="Watch the Crescent 1.0 Trailer on YouTube">
    <img src="docs/img/trailer_thumb.png" width="660" alt="Watch the Crescent 1.0 Trailer on YouTube (0:55)" />
  </a>
</p>

<p align="center">
  <img src="docs/img/riftia.png" width="210" alt="Riftia additive exotic-tuning oscillator" style="image-rendering: pixelated;" />
  <img src="docs/img/costeria.png" width="210" alt="Costeria bacterial colony sequencer" style="image-rendering: pixelated;" />
  <img src="docs/img/tryads.png" width="210" alt="Tryads triple coupled resonator" style="image-rendering: pixelated;" />
  <br />
  <img src="docs/img/screen.png" width="210" alt="Cloudy Reverb FX" style="image-rendering: pixelated;" />
  <img src="docs/img/beady.png" width="210" alt="Beady granular delay FX" style="image-rendering: pixelated;" />
  <img src="docs/img/raintree.png" width="210" alt="Raintree generative arpeggiator" style="image-rendering: pixelated;" />
  <br />
  <img src="docs/img/marbly.png" width="210" alt="Marbly Deja Vu sequencer" style="image-rendering: pixelated;" />
  <img src="docs/img/ringy_modal.png" width="210" alt="Ringy Modal resonator" style="image-rendering: pixelated;" />
  <img src="docs/img/plaity_particle.png" width="210" alt="Plaity Particle oscillator" style="image-rendering: pixelated;" />
</p>

- **[Try Crescent in your browser](https://dr-saff.github.io/crescent/emu/)** (or test the **[latest dev build](https://dr-saff.github.io/crescent/emu-dev/)**) — runs the real firmware compiled to WebAssembly, with audio (boots straight into `01 ORGANIC ARP`).
- **[Install on your FM-1](https://dr-saff.github.io/crescent/install/)** — one-click Web MIDI installer (Chrome / Edge over USB; can also restore stock firmware).
- **[Preset Manager](https://dr-saff.github.io/crescent/presets/)** — manage all 64 OTA-safe preset slots over live Web MIDI, load the **18-preset Factory Bank**, audition live, record performances, run one-click **Live USB Diagnostics**, back up banks, and share compact `CR1:` preset strings.
- **[Sample Bank Manager](https://dr-saff.github.io/crescent/sampler/)** — build and flash custom `CRSB` multi-sample banks over Web MIDI.
- **[User Manual](crescent/docs/MANUAL.md)** — controls, screen map, hardware notes, and rescue mode.
- **[MIDI Reference](crescent/docs/MIDI.md)** — full CC, Program Change, and Transport API.

---

## Features

- **8 Instruments / 31 Oscillator Engines (`EDIT` — unified with Flare 3.0; 4-voice polyphony across most engines):** `PRESET` picks **`DRYADS`**, **`PLAITY`**, **`RAINS`**, **`RIFTIA`**, **`RINGY`**, **`SAMPLER`**, **`SWARMZ`**, or **`TRYADS`**; `ALGORITHM` selects the sub-engine, model, sampler mode, material morph, twist, or mod inside each (with bespoke live wireframe visuals + `GLO → VISUALS` `LIVE`/`WAVE` toggle):
  - **Swarmz:** 4-voice, 8-oscillator morphing **Saw → Supersaw → Additive** swarm across all 18 Riftia tuning worlds (`SHAPE`, `SPREAD`, `TUNING`, `XMOD`, `TILT`, and Chain FM → Ring Mod → Feedback Chaos `MOD`) with a **Migrating Flock** wireframe visualizer.
  - **Riftia:** Explore 16-partial additive madness and 18 exotic tuning systems (`12-TET`, `JUST`, `PELOG`, `SLENDRO`, `BOHLEN`, `CHLADNI`, `PRIME`, `GOLDEN`, and more) with `CARVE` spectral comb peaks and `TWIST` phase-warp/cross-FM/wavefold (*from the abyss to outer space*; up to 4 voices).
  - **Dryads & Tryads:** Overdrive two and three coupled physical-modeling resonators with mutual feedback, asymmetric analogue saturation, in-loop tilt filter, continuous cross-material `MORPH` (`WOOD`/`SKIN`/`METAL`/`REED`/`TWIN-T`), and vactrol-sag `CYCLE` (*wild and hard to tame, embrace their energy*; 3-voice cap).
  - **Rains:** Shower drops on various materials — from cool drizzle to warm monsoon (`TONE`, `PITCH`, `SCATR`, `FLOW`, V-shaped `ENV`, continuous 5-material `BODY` morph across `ICE`, `METAL`, `CRYSTAL`, `GLASS`, and `WOOD` with tectonic jigsaw geode morph; up to 4 voices).
  - All 24 **Plaity** engines (homage to **Mutable Instruments Plaits**, running vendored Plaits v1.2 DSP — with engine-specific parameter names, real units, named `K4` aux controls, DX7 patch names on Six-Op 1/2/3, live spoken-word subtitles on Speech, and auto-clocked BPM-synced Chiptune arp).
  - **Ringy:** Physical-modeling resonator synth (homage to **Mutable Instruments Rings**, running vendored Rings DSP: `MODAL`, `SYMPATH`, `STRING`, and `FM VOICE` via `ALGORITHM`/`SELECT`; 3-voice cap; unified MI Rings `DAMP` polarity `0%` damped → `100%` open across all four models).
  - **Sampler (Classic + Granular):** Flash-backed 4-voice multi-sample & **granular** oscillator with **4 playback modes** (`CLASSIC` `START`/`L.START`/`L.LEN`/`XFADE`, `SCAN` `±4.0X` scrub/freeze, `CLOUD` ambient scatter, and `HIT` percussive synced/free bursts), 24 KiB SRAM instrument cache, live grain-bar visuals, and a **143 KiB 9-instrument CC0 factory bank** (`AMEN`, `BRASS`, `E.PIANO`, `GLASS`, `HARP`, `KALIMBA`, `ORGAN`, `RECORDER`, `UPRIGHT`) + browser **[Sample Bank Manager](https://dr-saff.github.io/crescent/sampler/)** (120 KiB user bank space).
- **6-Mode Resonant Filter (`SEL` — unified with Flare 3.0):** LP 12, LP 24 ladder, BP 12, HP 12, Notch, and Comb, with **velocity-accelerated `CUTOFF`**, **self-oscillating resonance** (`5 Hz` cutoff floor, electric curve glow & live key-tracked resonance peak, plus **bipolar `-100%..+100%` resonance** on `COMB` and `NOTCH`), **4 overdrive characters on `ALGORITHM`** (**`DRYAD`**, **`FOLD`**, **`TUBE`**, **`FUZZ`**), **bipolar exponential V/Oct envelope amount** (`SELECT`, `-100%..+100%`), and key tracking.
- **Continuous-Shape ADSR, Vactrol Gate & Portamento (`ENV`):** `PRESET` switches between **`ADSR`** (exponential → linear → logarithmic `SELECT` shaping, 1 ms low-end resolution) and **`GATE`** (Buchla 292-inspired, filter-agnostic vactrol gate with `RISE`, `FALL`, `HOLD`, `RING`, intuitive upward V/Oct cutoff modulation matching `ADSR`, dual VCA + filter live curve, and `SELECT` `AMT` synced with `SEL`'s filter amount); `ALGORITHM` keeps poly/mono/unison **Portamento / Glide** (`5 ms – 1.5 s`) in both modes.
- **6-Shape LFO (`LFO`):** **Triangle** (`MORPH` `SAW DN ↔ TRI ↔ SAW UP`), **Square** (`PW`), and **Random** (`SMOOTH` S&H → liquid glide) sharing a unified **slow-at-noon dual-zone `SYNC | FREE` rate knob** (`1/64..4 BAR` left, `0.02–400 Hz` audio-rate ceiling right), 5 unified trigger modes (**`FREE`**, **`1SHOT`**, **`1SHOT LG`**, **`TRIG`**, **`TRIG LEG`**), bipolar `FADE`, and **bipolar `-100%..+100%` `K4 DEPTH`**; plus **Warbly** (1–64 steps, slow-at-noon dual-zone rate, Bias + Spread), **ASR** (same 5 trigger modes), and 16-step **Steps**, modulating **44 destinations** (alphabetical with `NONE` on top, including **`OSC PITCH`** with fine-cent stops around `0`, `FLT CUT`, Oscillator, Filter, Envelope, LFO, FX1/FX2 incl. `FX1/2 FRZ`, Arp/Drone, and Step Sequencer).
- **14 Global Microtonal Scales (`GLO → SCALE`):** System-wide non-tempered & microtonal tunings (`12-TET`, `19-EDO`, `24-EDO`, `31-EDO`, `BOHLEN-P`, `CARLOS A`, `HARMONIC`, `JUST`, `MAQAM`, `MEANTONE`, `PELOG`, `PYTHAG`, `SLENDRO`, `WERCK 3`) with selectable `ROOT` (`C..B`), saved per patch and applied uniformly across keys, MIDI, sequencers, arps, keytracking, and note-tracked FX.
- **Sequencers & Generative Arpeggiators (`SEQ` / `ARP`):**
  - `SEQ`:
    - **Costeria:** Sequence via the growth and evolution of up to 4 living bacterial colonies on a `44×28` Petri dish (*life finds a way*) — independent per-colony X/Y modulation across all 44 targets + continuous microtonal pitch, `SHRINK`/`STAY`/`ROAM`/`GROW` zones, and seamless integration into active `ARP` modes.
    - **Keys:** Unified 3-mode Hold (`OFF`/`NOTE`/`CHORD`) + 2-row 3-octave OP-1 keyboard display.
    - **Parch:** Record notes (up to 8-voice poly) and live knob automation from any screen with a classic unquantized tape-loop workflow (`2–128` 1/16th steps, live continuous `ERASE N`/`ERASE P`/`CLEAR`, punch-overdub, preset persistence; *the simplest stories are the best*).
    - **Step:** **64-step** polyphonic chord & Elektron-style **Parameter-Lock** sequencer (stacked 1–4 rows of 16 cells, up to 6 absolute P-Locks per step, hollow-yellow trigless **Lock Trigs** for sustain, per-step `PROB` `0–100%` + Elektron `1:2`–`8:8` trig conditions on `ALGORITHM`, independent editing while playing).
  - `ARP`: **Arp** (free-running with 16 OP-1 rhythmic patterns & auto-scaled pitch display), **Turing** (64-step mutating shift-register with 3D bevelled `4×4`/`8×4`/`8×8` grid & sub-1% `PROB` taper), **Raintree** (space-colonization branching tree with root-distance `CENTRE`/`SPREAD` highlight & wind-whip strikes; `ALGORITHM` picks topology), **Marbly** (64-step 3D Deja Vu carousel/conveyor belt, `ALGORITHM` `SYNC`/`1–64` polyrhythmic note loop, & Crisp Modern ivory/ebony 3D keybed), and **Drone** (latched chord + dedicated 64-step slow-at-noon dual-zone Warbly modulator matching `LFO → WARBLY` across all 44 destinations).
- **Dual-Core Series / Parallel Stereo FX (`FX` = FX1, `HOME` = FX2, `GLO → FX ROUTE`):**
  - Both **`FX`** and **`HOME`** share a grouped two-column alphabetical **9-family** stereo FX menu (with alphabetical sub-modes on the right, **`NONE`** pinned at the top, **`HOME`** defaulting to **Cloudy Reverb**, and full **120 KB** Clouds-spec buffers on both slots):
    - **None** — zero-CPU clean bypass
    - **Bark** — 2-page stereo timbre processor combining 7 distortion/crush modes on Page 1 (`BITCRUSH`, `DRYAD` asymmetric triode + West-Coast wavefold + rail sag, `FOLDBACK`, `HARD CLIP`, `S-CURVE`, `SHRED`, `TRI CLIP`) in series with a full stereo Ring Modulator on Page 2 (`FREE`/`TRACK`, `SINE`/`TRI`/`DIODE`, quadrature `SPREAD`, `PRE`/`POST` order)
    - **Beady** (expanded homage to **Mutable Instruments Beads**) — 4 recording qualities (`COLD` 44.1 kHz 16-bit `1.32 s`, `SCORCH` 22 kHz 8-bit µ-law cassette `5.27 s`, `SUNNY` 33 kHz 12-bit `1.76 s`, `TAPE` 22 kHz 16-bit `2.63 s`), bipolar reverse/forward grain `SIZE` morphing into pitched stereo **Delay Mode**, `NOTE`-seeded density, `SHAPE` envelopes, and **Page 2** (`FX`/`HOME` re-tap) with 4 bipolar attenurandomizers, `FEEDBACK`, and `FREEZE`
    - **Cloudy** — all 4 Mutable Instruments Clouds engines (`GRANULAR`, `LOOP DLY` micro-looper, 2048-pt 6-stage Core-2 `SPECTRAL` phase vocoder with 3D Glass Plates visualizer, and WSOLA `STRETCH`) plus **Page 2** (`STEREO`, `HI-FI`/`LO-FI`, `SMEAR`, `GRAIN RND`, `FEEDBACK`, `FREEZE`)
    - **Delay** — mirrored hybrid sync/free stereo **`PING PONG`** (`10–680 ms`, bipolar `LP / OPEN / HP` `TONE`) and 2-page gritty dual-head **`TAPE`** delay (calibrated `0–125%` `FEEDBACK` with `100%` unity threshold, `WEAR`, `DRIVE`, `TONE`, plus **Page 2** varispeed `SPEED`, stereo `WIDTH`, and lossless `FREEZE`)
    - **Dryads** — stereo coupled **`DUO`** (Dryads) and **`TRIO`** (Tryads) feedback resonators with overdrive, cross-material `MORPH`, and `CYCLE` freeze
    - **Reverb** — lush stereo Cloudy Reverb (`DECAY`, `LO DAMP`, `HI DAMP`, `DIFFUSE`, `WIDTH`)
    - **Ringy** — vendored **Mutable Instruments Rings** stereo resonator FX (`FM VOICE`, `MODAL`, `STRING`, `SYMPATH` 6-string chord bank; exclusive to one slot — enabling **Plaity → Ringy → Cloudy**)
    - **Sap** — 5-mode botanical phase/chorus hybrid FX with wireframe bark visuals (`BURL` Hilbert SSB whirlpool, `CONE` audio-rate all-pass FM, `LATEX` elastic through-zero flanger, `SLICE` starved-BBD Lorenz chaos swarm, and `WOUND` ghost-multiply resonant phaser)
- **High-Readability `LARGE UI` & Controls Without Shift Layers:**
  - **`GLO → LARGE UI`:** High-contrast "old eyes" mode replacing animations with a crisp 2×2 parameter grid, fullscreen giant turned-knob popups, 5-row large-font menus, and enlarged `PERF`/`ABOUT`/`PRESETS` views (persisted globally across reboots).
  - All menus (including FX secondary sub-mode columns) are sorted alphabetically with `DISABLED` / `NONE` pinned at the top; `PRESET` (and list-backed `SELECT`/`K3` menus) open on the **first click without changing selection**, then step cleanly.
  - `K1`–`K4` are always-visible SDF anti-aliased performance dials with real musical units and perceptual low-end tapers; `SELECT` and `ALGORITHM` appear in the `K1` slot while turned (with instant `K1` snap-back).
  - **Page 2 & Instant FX Freeze / Cycle:** Re-press **`FX`** (on FX1) or **`HOME`** (on FX2) to flip Page 1 ↔ Page 2 on `BARK`, `BEADY`, `CLOUDY`, and `TAPE DELAY` (or toggle `CYCLE` on `DRYADS`), or press **`OCT-` + `OCT+` together** to toggle Freeze/Cycle directly without shifting octave.
  - **Glitch-free `CRP2` 64-slot Preset Bank & Quick-Save/Restore:** Short-tap `SAVE` opens `PRESETS` (`00 INIT PATCH` + `01..64` with `SELECT TEMPLATE` default patch and `K4` `NEW`/`CLEAR`/`CANCEL`); hold `SAVE` (`≥ 450 ms`) Quick-Saves silently without audio clicks; `HOME + SAVE` Quick-Restores without interrupting held notes (2nd press Undoes). Fresh units boot straight into **`ORGANIC ARP`** without ever overwriting custom presets on reinstall.
- **Battery, Telemetry, MIDI Clock & 44.1 kHz Stereo USB Audio (`CRESCENT FM-1`):** Title-bar battery indicator (low / charging / full), live **`GLO → PERF`** (`VIEW`) bottom strip, external **MIDI Clock (`0xF8`, 24 ppqn)**, **MIDI Continue (`0xFB`)**, **`OMNI`** channel, 10 kHz encoder scan, full MIDI CC/PC/Transport control, automatic speaker mute while recording over USB (headphones unaffected), adaptive **`POLY 2-4`** / Mono / Unison x2 / Unison x3 voice allocation, and dual-core audio rendering with `audio_aside` + `audio_ahead`.

---

## Release Status

- **Current Stable Release: `v3.0.0`:** Adds **`SWARMZ`** (8-oscillator Saw→Supersaw→Additive swarm with Riftia tunings, FM→RM→Chaos & Migrating Flock visuals), **Granular Sampler** (`SCAN` / `CLOUD` / `HIT` modes + **9 CC0 factory samples** including `AMEN`, `UPRIGHT`, and `BRASS`), **14 global microtonal `GLO SCALE` tunings**, **LFO `RANDOM`**, bipolar `K4 DEPTH`, `400 Hz` free ceiling, `OSC PITCH` mod destination, unified slow-at-noon dual-zone rates & trigger modes (`FREE`/`1SHOT`/`1SHOT LG`/`TRIG`/`TRIG LEG`), **120 KB** Clouds-spec FX1/FX2 buffers, **`TAPE DELAY` Page 2** (`SPEED`, `WIDTH`, lossless `FREEZE`) + calibrated `0–125%` feedback, **`PING PONG` bipolar `TONE`**, **`RAINS` tectonic geode morph**, intuitive upward **`GATE`** modulation & velocity-accelerated **`CUTOFF`**, **MIDI Clock (`0xF8`) + Continue + `OMNI`**, Flare 3.0 UI unification (Oscillator on `EDIT`, Filter on `SEL`), and an **18-preset Factory Bank** (`17 HIVE RUSH`, `18 CLOUD LAMENT`). Stable numbered releases live on `main` and default on the [Web Installer](https://dr-saff.github.io/crescent/install/) and [Browser Emulator](https://dr-saff.github.io/crescent/emu/).
- **Development Channel (`dev`):** Experimental pre-release features live on `dev` and can be previewed in the [Dev Emulator](https://dr-saff.github.io/crescent/emu-dev/) or flashed via the [Dev Web Installer](https://dr-saff.github.io/crescent/install-dev/).

See **[CHANGELOG.md](CHANGELOG.md)** for the full release history (`v3.0.0`, `v2.2.0`, `v2.0.0`, `v1.1.0`, `v1.0.0`, `v0.9.0`, `v0.8.2`, `v0.8.1`, `v0.8.0`, `v0.7.3`, `v0.7.2`, `v0.7.1`, `v0.7`, `v0.1.0`).

---

## Building & Installing from Source

Crescent builds on [`fm1-base`](docs/FM1_BASE.md). After fetching submodules (`git clone --recursive`) and setting up the JieLi toolchain and AC79 SDK (see [docs/FM1_BASE.md](docs/FM1_BASE.md)):

```sh
# Build native host simulator (no JieLi toolchain required)
python3 tools/build.py crescent --host

# Build FM-1 firmware package (crescent/build/crescent.fwsc)
python3 tools/build.py crescent

# Flash over USB
python3 tools/fm1_install.py crescent/build/crescent.fwsc --yes
```

> **Rescue mode:** If anything ever goes wrong after flashing, hold **OCT-** while powering on the FM-1 to enter update-only mode and re-flash.

---

## Open-Source Credits & Licenses

Crescent's app code is licensed under **MPL-2.0** ([LICENSE](LICENSE)). It stands on the shoulders of these open-source projects (full details in [CREDITS.md](CREDITS.md) and [LICENSING.md](LICENSING.md)):

- **[fm1-base](https://github.com/charlesvestal/fm1-base)** by **Charles Vestal** (MPL-2.0) — platform layer, host simulator, WebAssembly emulator, Web MIDI installer, and Firmware Hub tooling.
- **[felucca-bsp](https://github.com/hugelton/felucca-bsp)** by **Leo Kuroshita / Hügelton Instruments** (MPL-2.0) — hardware BSP grown from Felucca.
- **[Melodee](https://github.com/keremimo/melodee)** by **Kerem Kilic (`keremimo`)** (MPL-2.0 with permission) — second-core (`fm1_cpu1`), LZMA boot packing, and USB MIDI clock/transport.
- **[Mutable Instruments Eurorack](https://github.com/pichenettes/eurorack)** by **Emilie Gillet** (MIT) — vendored unmodified `plaits`, `rings`, `clouds`, and `stmlib` DSP powering **Plaity** (24 engines), **Ringy** (Voice + FX), and **Cloudy** (Reverb, Stretch, Looping Delay, Spectral), plus inspiration for **Cloudy Granular**, **Beady**, and **Marbly**.
- **[KARMA](https://github.com/eatyourgreensstudio-dotcom/karma-fm1)** (`eatyourgreensstudio-dotcom`) — placement-new / `stmlib::BufferAllocator` pattern for running `plaits` without `malloc` on `pi32v2` (pattern read for reference, independently implemented).
- **Tom Whitwell / Music Thing Modular** — inspiration for the Turing shift-register sequencer.
- **Dreadbox / Sinevibes** — inspiration for the 6-mode Distort FX.
- **Runions, Lane & Prusinkiewicz (2007)** — Space Colonization tree-growth algorithm behind Raintree.
- **Fonts:** Barlow Semi Condensed & Terminus (SIL OFL 1.1).

---

## Contact

- **Elektronauts:** [@dr_saff](https://www.elektronauts.com/u/dr_saff)
- **YouTube:** [@drsaff](https://youtube.com/@drsaff)

*M-VAVE and FM-1 are trademarks of their respective owners. Crescent is an independent open-source project and is not affiliated with M-VAVE or Mutable Instruments.*
