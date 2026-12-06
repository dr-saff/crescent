<p align="center">
  <img src="docs/img/crescent_logo.png" width="180" alt="Crescent" style="image-rendering: pixelated;" />
</p>

# Crescent

**Crescent** is a custom polyphonic synth firmware for the M-VAVE FM-1 built around a simple UI inspired by the OP-1 and Elektron boxes — one page per function, four knobs, no shift layer, no menu dive, and minimalistic live visuals. For sound it leans on Mutable Instruments Plaits (all 24 engines), Mutable Instruments Rings (**Ringy**), and a flash sampler, a self-oscillating filter with overdrive, and two stereo FX slots running Clouds, Ringy, Beads, Tape Delay, Ping Pong, Ring Mod, and Typhon-style distortion. On the sequencing side you get a 64-step chord sequencer feeding some slightly weird generative arps — a 64-step Turing Machine, a 64-step Marbles-style probability wheel, a Drone mode, and Raintree, which grows branching trees that rain down notes. By **Dr. Saff**.

<p align="center">
  <img src="docs/img/screen.png" width="180" alt="Crescent Home screen" style="image-rendering: pixelated;" />
  <img src="docs/img/plaity.png" width="180" alt="Plaity Swarm oscillator" style="image-rendering: pixelated;" />
  <img src="docs/img/raintree.png" width="180" alt="Raintree generative arpeggiator" style="image-rendering: pixelated;" />
  <img src="docs/img/turing.png" width="180" alt="Turing shift-register arpeggiator" style="image-rendering: pixelated;" />
  <br />
  <img src="docs/img/marbly.png" width="180" alt="Marbly Deja Vu sequencer" style="image-rendering: pixelated;" />
  <img src="docs/img/cloudy_granular.png" width="180" alt="Cloudy Granular FX" style="image-rendering: pixelated;" />
  <img src="docs/img/cloudy_spectral.png" width="180" alt="Cloudy Spectral FX" style="image-rendering: pixelated;" />
  <img src="docs/img/beady.png" width="180" alt="Beady granular delay FX" style="image-rendering: pixelated;" />
</p>

- **[Try Crescent in your browser](https://dr-saff.github.io/crescent/emu/)** — runs the real firmware compiled to WebAssembly, with audio.
- **[Install on your FM-1](https://dr-saff.github.io/crescent/install/)** — one-click Web MIDI installer (Chrome / Edge over USB; can also restore stock firmware).
- **[Preset Manager](https://dr-saff.github.io/crescent/presets/)** — manage all 64 OTA-safe preset slots over live Web MIDI, audition live, back up banks, and share compact `CR1:` preset strings.
- **[Sample Bank Manager](https://dr-saff.github.io/crescent/sampler/)** — build and flash custom `CRSB` multi-sample banks over Web MIDI.
- **[User Manual](crescent/docs/MANUAL.md)** — controls, screen map, and rescue mode.
- **[MIDI Reference](crescent/docs/MIDI.md)** — full CC, Program Change, and Transport API.

---

## Features

- **3 Instruments / 26 Oscillator Engines (`SEL`):** `PRESET` picks **`PLAITY`**, **`RINGY`**, or **`SAMPLER`**; `ALGORITHM` selects the model, engine, or sample inside each:
  - All 24 **Plaity** engines (homage to **Mutable Instruments Plaits**, running vendored Plaits v1.2 DSP — including the orange-bank DX7 6-op FM, Chiptune, Wave Terrain, String Machine, Phase Distortion, and VA VCF engines, with `K4 = AUX` mix)
  - **Ringy** physical-modeling resonator synth (homage to **Mutable Instruments Rings**, running vendored Rings DSP: `MODAL`, `SYMPATH`, `STRING`, and `FM VOICE` via `ALGORITHM`/`SELECT`; 3-voice cap)
  - Flash-backed polyphonic **Sampler** (factory bank built in + browser **[Sample Bank Manager](https://dr-saff.github.io/crescent/sampler/)**; `ALGORITHM`/`SELECT` picks instrument from a fullscreen list; `K1`–`K4` set Start, Loop Start, Loop End, Crossfade)
- **6-Mode Resonant Filter (`EDIT`):** LP 12, LP 24 ladder, BP 12, HP 12, Notch, and Comb, with **self-oscillating resonance** (electric curve glow at high `RES`, plus **bipolar `-100%..+100%` resonance** on `COMB` and `NOTCH`), **split pre+post analogue overdrive** (`DRIVE` — warm pre-filter harmonics plus heavy post-filter asymmetric overdrive that screaming resonance feeds straight into), **bipolar envelope amount** (`SELECT`, `-100%..+100%`), and key tracking.
- **Continuous-Shape ADSR, Vactrol Gate & Portamento (`ENV`):** `PRESET` switches between **`ADSR`** (exponential → linear → logarithmic `SELECT` shaping, 1 ms low-end resolution) and **`GATE`** (Buchla 292-inspired, filter-agnostic vactrol gate with `RISE`, `FALL`, `HOLD`, `RING`, dual VCA + filter live curve, and `SELECT` `AMT` synced with `EDIT`'s filter amount); `ALGORITHM` keeps poly/mono/unison **Portamento / Glide** (`5 ms – 1.5 s`) in both modes.
- **5-Shape LFO (`LFO`):** Triangle & Square (with `FREE`/`TRIG` note-sync + single-knob bipolar `FADE` In/Out), **Warbly** (1–64 steps, Bias + Spread, animated warble playhead), **ASR** (`FREE` looping or `TRIG` one-shot envelope), and 16-step **Steps**, modulating 35 destinations across Oscillator, Filter, Envelope, FX1, FX2, Arp/Drone, and Step Sequencer.
- **Generative Sequencers & Arpeggiators (`SEQ` / `ARP`):**
  - `SEQ`: Defaults to **64-step** polyphonic **Step** sequencer (stacked 1–4 rows of 16 cells, `SELECT = LENGTH`, `K1 = STEP`, `K2 = RATE`, up to 12 notes per step) plus live **Keys** (with chord hold).
  - `ARP`: **Arp** (auto-scaled pitch display), **Turing** (64-step mutating shift-register sequencer with adaptive `4×4`/`8×4`/`8×8` grid & sub-1% `PROB` sensitivity), **Raintree** (inspired by the **Runions et al. 2007** space-colonization tree-growth algorithm), **Marbly** (64-step Deja Vu wheel morphing into a single continuous conveyor belt past 16 steps, `ALGORITHM` `SYNC` or independent `1–64` polyrhythmic note loop, & chromatic intake column), and **Drone** (latched chord + dedicated 64-step Warbly/Marbly modulator). All clocks and visuals freeze cleanly when idle; tapping a lone held key releases it; `PLAY/STOP` stops the arp and releases all notes.
- **Dual-Core Series Stereo FX (`FX` = FX1 → `HOME` = FX2):**
  - Both **`FX`** and **`HOME`** host the full 12-algorithm stereo FX suite (with **`HOME`** defaulting to **Cloudy Reverb**):
    - **None** — zero-CPU clean bypass
    - **Distort** (homage to **Dreadbox Typhon / Sinevibes** — 6 high-drive modes on `ALGORITHM`: S-Curve, Hard Clip, multi-fold Foldback, Tri Clip, Shred, Bitcrush)
    - **Cloudy** modes (homage to **Mutable Instruments Clouds**, with vendored Clouds DSP powering Reverb, Stretch, Looping Delay, and Spectral):
      - **Cloudy Granular** — 8-grain overlap-add texture granulator + diffuser
      - **Cloudy Stretch** — WSOLA pitch-shifter / time-stretcher with cross-correlation splice alignment
      - **Cloudy Looping Delay** — tape/pitch-shifted delay that freezes into a crossfaded micro-looper
      - **Cloudy Spectral** — 22.05 kHz 1024-pt pipelined STFT spectral freeze, frequency warp, and quantization *(exclusive to one slot at a time)*
      - **Cloudy Reverb** — lush stereo hall/plate reverb (`DECAY`, `LO DAMP`, `HI DAMP`, `WIDTH`)
    - **Beady** (homage to **Mutable Instruments Beads**) — pitched granular delay & tape delay mode
    - **Ping Pong** — tempo-synced stereo ping-pong delay
    - **Tape Delay** — gritty dual-head reel-to-reel tape delay (`FREE`/`SYNC`, slewed pitch-warble `TIME`, `0–110%` self-oscillating `FEEDBACK`, wow/flutter/hiss/erosion `WEAR`, `TONE`)
    - **Ring Mod** — audio-rate stereo ring modulator & vintage diode-bridge waveshaper (`FREE`/`TRACK`, sine → tri → diode `WAVE`, stereo quadrature `SPREAD`, `TONE`)
    - **Ringy** — vendored **Mutable Instruments Rings** stereo resonator FX (`MODAL`, `SYMPATH` 6-string chord bank, `STRING`, `FM VOICE`; exclusive to one slot — enabling **Plaity → Ringy → Cloudy**)
- **Controls without shift layers:**
  - `PRESET` (and list-backed `SELECT` menus) open a full-height list on the **first click without changing the current selection**, then step on subsequent clicks; the active page button stays lit and `SAVE` pulses slowly whenever the patch has unsaved edits.
  - `K1`–`K4` are always-visible performance dials with fine perceptual low-end tapers on depth, mix, drive, `PROB`, `DEJA VU`, and short envelope times.
  - `SELECT` sets routing/mix/length consistently across screens; `ALGORITHM` sets sub-engine/character everywhere (SEL Plaity engine / Ringy model / Sampler instrument, ENV Portamento, MARBLY `SYNC`/`1–64` Note Length, Distort curve, Tape Delay Free/Sync, Ring Mod Free/Track, **Pitch -24..+24 st** on all Cloudy modes & Beady, LFO Warbly/Steps length & ASR `FREE`/`TRIG`).
  - **`OCT-` + `OCT+` pressed together** toggles **FX Freeze** (on the active FX slot when on `FX` or `HOME`) without shifting octave.
- **USB MIDI & 44.1 kHz Stereo USB Audio Recording (`CRESCENT FM-1`):** Full MIDI CC/PC/Transport control, automatic speaker mute while recording over USB (headphones unaffected), 4-voice Poly (3-voice cap on heaviest engines) / Mono / Unison x2 / Unison x3, live performance monitor (`GLO → PERF`), and dual-core audio rendering (Voices 0–2 on Core 1; FX1 + FX2 + offloaded Voice 3 + 10 Hz DC blocker on Core 2).

---

## Latest Release: `v0.8.2` (Public Alpha)

- **Firmware Hub Ready (`FM-1_37`):** Collision-free `FM-1_37` package identity, `fmhub.json` + `firmware.json` metadata with Crescent moon card art, RemoteFM1 `.rfm1` build, and cookie-free Web Installer analytics.
- **`STEP` Sequencer Keyboard Display, `REC` LED & Independent Step Editing:** Keyboard displays the current step's held notes; `REC` off adds live keys to the arp input without modifying steps (`REC` LED off); `REC` on (`REC` LED full red) adds/removes notes from both step and arp; turn `K1` to edit any step independently even while `PLAY` is running.
- **Glitch-Free `SAVE` & Dual Core-2 Stereo FX:** Append-only 32-slot NOR save log + LED line blanking eliminates audio clicks and LED flicker when saving; full stereo FX suite + `NONE` bypass on both Core-2 slots, screaming filter self-oscillation into asymmetric overdrive, 6-curve `DISTORT`, exponential `ENV` portamento (`CC 5`), 44.1 kHz stereo USB audio recording, and verified hardware soak test (0 `LATE`, 0 dropped, 87% peak CPU).

See **[CHANGELOG.md](CHANGELOG.md)** for the full release history (`Unreleased`, `v0.8.2`, `v0.8.1`, `v0.8.0`, `v0.7.3`, `v0.7.2`, `v0.7.1`, `v0.7`, `v0.1.0`).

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
