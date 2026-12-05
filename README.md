# Crescent

**An OP-1-style modal polyphonic synthesizer firmware for the M-VAVE FM-1**, by **Dr. Saff**.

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
- **[User Manual](crescent/docs/MANUAL.md)** — controls, screen map, and rescue mode.
- **[MIDI Reference](crescent/docs/MIDI.md)** — full CC, Program Change, and Transport API.

---

## Features

- **25 Oscillator Engines (`SEL`):**
  - All 24 **Plaity** engines (homage to **Mutable Instruments Plaits**, running vendored Plaits v1.2 DSP — including the orange-bank DX7 6-op FM, Chiptune, Wave Terrain, String Machine, Phase Distortion, and VA VCF engines, with `K4 = AUX` mix)
  - Flash-backed polyphonic **Sampler** (factory bank built in; upload custom multi-sample banks via `web/sampler/`)
- **6-Mode Filter (`EDIT`):** LP 12, LP 24 ladder, BP 12, HP 12, Notch, and Comb, with pre-filter overdrive (`DRIVE`), envelope amount (`SELECT`), and key tracking.
- **Continuous-Shape ADSR (`ENV`):** Smooth exponential → linear → logarithmic envelope shaping (`SELECT`).
- **6-Shape LFO (`LFO`):** Triangle, Square, **Turing** (homage to **Music Thing Modular Turing Machine**), **Marbly** (homage to **Mutable Instruments Marbles**), looping **ASR**, and 16-step **Steps**, modulating controls across Oscillator, Filter, Envelope, Master FX, Global Reverb, Arp/Drone, and Step Sequencer.
- **Generative Sequencers & Arpeggiators (`SEQ` / `ARP`):**
  - `SEQ`: Live **Keys** (with chord hold) and 16-step polyphonic **Step** sequencer (`SELECT = LENGTH`, `K1 = STEP`, `K2 = RATE`, up to 12 notes per step).
  - `ARP`: **Arp**, **Turing** (homage to **Music Thing Modular Turing Machine** — mutating shift-register sequencer), **Raintree** (inspired by the **Runions et al. 2007** space-colonization tree-growth algorithm), **Marbly** (homage to **Mutable Instruments Marbles** — Deja Vu clusters + Beta pitch shaper), and **Drone** (latched chord + dedicated Marbly modulator). Switching Arp modes keeps your held notes; `PLAY/STOP` stops the arp and releases all notes.
- **Dual-Core Stereo Master FX (`FX`) + Full Global Cloudy Reverb (`HOME`):**
  - **`HOME` — Global Cloudy Reverb** (homage to **Mutable Instruments Clouds**): Runs after every master FX with full controls (`SELECT` Mix, `K1` Decay, `K2` Lo Damp, `K3` Hi Damp, `K4` Width) and live acoustic-ring visualization.
  - **Distort** (homage to **Dreadbox Typhon / Sinevibes** — 6 modes on `ALGORITHM`: S-Curve, Hard Clip, Foldback, Tri Clip, Shred, Bitcrush)
  - **Cloudy** modes (homage to **Mutable Instruments Clouds**, with vendored Clouds DSP powering Stretch, Looping Delay, and Spectral):
    - **Cloudy Granular** — 8-grain overlap-add texture granulator + diffuser
    - **Cloudy Stretch** — WSOLA pitch-shifter / time-stretcher with cross-correlation splice alignment
    - **Cloudy Looping Delay** — tape/pitch-shifted delay that freezes into a crossfaded micro-looper
    - **Cloudy Spectral** — 22.05 kHz 1024-pt pipelined STFT spectral freeze, frequency warp, and quantization
  - **Beady** (homage to **Mutable Instruments Beads**) — pitched granular delay & tape delay mode
  - **Ping Pong** — tempo-synced stereo ping-pong delay
- **Controls without shift layers:**
  - `PRESET` picks each screen's mode/engine from a full-height list; the active page button stays lit and `SAVE` pulses slowly whenever the patch has unsaved edits.
  - `K1`–`K4` are always-visible performance dials.
  - `SELECT` sets routing/mix/length consistently across screens; `ALGORITHM` sets secondary character (Distort curve, **Pitch -24..+24 st** on all Cloudy modes & Beady, LFO Steps cursor).
  - **`OCT-` + `OCT+` pressed together** toggles **FX Freeze** without shifting octave.
- **USB MIDI**, 4-voice Poly (3-voice cap on heaviest engines) / Mono / Unison x2 / Unison x3, live performance monitor (`GLO → PERF`), and dual-core audio rendering (voices on Core 1, master FX + global Reverb on Core 2).

---

## Releases

### `v0.7.2` (Current)

- **Visualizations:** Replaced Marbly's recessed keyboard layout with a crisp vertical column of uniform-width white/black chromatic tiles (eliminating orientation ambiguity, stray sub-boxes, and border overlap while keeping high-contrast dimmed white/black keys, yellow selected targets, and green impact highlights).

### `v0.7.1`

- **Features & Improvements:**
  - **4-Voice Polyphony + Dual-Core Optimization Pass:** Unified Plaits per-voice storage (`32 KiB → 18 KiB`, freeing ~35 KiB SRAM total even with 4 voices + tear-free `audio_aside` buffering) and optimized voices, envelopes, filters, single-pass Reverb, granular FX, 5 kHz panel scan, and 30 fps idle-gated UI redraws (`-13%` to `-37%` DSP CPU). Automatic 3-voice cap protects headroom on the heaviest physical-modelling/drum engines (`String`, `Modal`, `Bass Drum`, `Snare Drum`).
  - **Full MIDI Control API ([`MIDI.md`](crescent/docs/MIDI.md)):** MIDI CC control across Oscillator, Filter, Envelope, LFO, Master FX, Global Reverb, Arp/Generative/Drone, Sequencer, and Global settings, plus Program Change engine switching, channel filtering (`GLO → MIDI CH`), Real-Time Start/Stop, CC 64 Sustain/Hold, CC 120/123 Panic, and main-thread deferral for heavy engine/tree switches.
  - **Automated Hardware Stress-Test Suite (`tools/fm1_stress_test.py`):** Drives a connected FM-1 over USB MIDI across all 25 oscillators, all 7 FX, and heavy modulation loads, with optional WAV capture, dropout/click analysis, baseline comparison, and flash crash/stats inspection.
  - **Post-OTA Update Splash:** First boot immediately after an OTA update holds the Crescent splash (`FINISHING UPDATE / DO NOT UNPLUG`) across the bootloader handoff so the `HOME` screen never flashes prematurely.
- **Bug Fixes & UX Refinements:**
  - **`PLAY/STOP` & Smart Hold:** `PLAY/STOP` now stops the arpeggiator and releases all held/latched notes and voices. Pressing any new key from idle clears previously latched notes first and latches the new chord, while re-tapping a note during the initial hold still deselects it.

### `v0.7`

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

### `v0.1.0`

- Initial dual-core FM-1 firmware bring-up: 24 Plaity engines + Sampler, 6-mode filter, ADSR, 6-shape LFO, Arp / Turing / Raintree / Marbly / Drone, Distort / Cloudy (Granular, Stretch, Looping Delay, Spectral) / Beady / Ping Pong FX, Global Cloudy Reverb, and WebAssembly emulator / Web MIDI installer.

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
- **[Mutable Instruments Eurorack](https://github.com/pichenettes/eurorack)** by **Emilie Gillet** (MIT) — vendored unmodified `plaits`, `clouds`, and `stmlib` DSP powering **Plaity** (24 engines) and **Cloudy** (Reverb, Stretch, Looping Delay, Spectral), plus inspiration for **Cloudy Granular**, **Beady**, and **Marbly**.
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
