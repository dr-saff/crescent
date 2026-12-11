<p align="center">
  <img src="docs/img/crescent_logo.png" width="180" alt="Crescent" style="image-rendering: pixelated;" />
</p>

# Crescent

**Crescent** is a custom polyphonic synth firmware for the M-VAVE FM-1 built around a simple UI inspired by the OP-1 and Elektron boxes — one page per function, four knobs, no shift layer, no menu dive, and minimalistic live visuals. For sound it leans on Mutable Instruments Plaits (all 24 engines), Mutable Instruments Rings (**Ringy**), and a flash sampler, a self-oscillating filter with overdrive, and two stereo FX slots running Clouds, Ringy, Beads, Tape Delay, Ping Pong, Ring Mod, and Typhon-style distortion. On the sequencing side you get a 64-step chord sequencer feeding some slightly weird generative arps — a 64-step Turing Machine, a 64-step Marbles-style probability wheel, a Drone mode, and Raintree, which grows branching trees that rain down notes. By **Dr. Saff**.

<!-- Replace https://youtube.com/@drsaff with your exact https://youtu.be/VIDEO_ID once uploaded -->
<p align="center">
  <a href="https://youtube.com/@drsaff" title="Watch the Crescent Trailer on YouTube">
    <img src="docs/img/trailer_thumb.png" width="660" alt="Watch the Crescent 1.0 Trailer on YouTube (0:55)" />
  </a>
</p>

<p align="center">
  <img src="docs/img/screen.png" width="210" alt="Cloudy Reverb FX" style="image-rendering: pixelated;" />
  <img src="docs/img/beady.png" width="210" alt="Beady granular delay FX" style="image-rendering: pixelated;" />
  <img src="docs/img/raintree.png" width="210" alt="Raintree generative arpeggiator" style="image-rendering: pixelated;" />
  <br />
  <img src="docs/img/marbly.png" width="210" alt="Marbly Deja Vu sequencer" style="image-rendering: pixelated;" />
  <img src="docs/img/ringy_modal.png" width="210" alt="Ringy Modal resonator" style="image-rendering: pixelated;" />
  <img src="docs/img/plaity_particle.png" width="210" alt="Plaity Particle oscillator" style="image-rendering: pixelated;" />
</p>

- **[Try Crescent in your browser](https://dr-saff.github.io/crescent/emu/)** — runs the real firmware compiled to WebAssembly, with audio (boots straight into `01 ORGANIC ARP`).
- **[Install on your FM-1](https://dr-saff.github.io/crescent/install/)** — one-click Web MIDI installer (Chrome / Edge over USB; can also restore stock firmware).
- **[Preset Manager](https://dr-saff.github.io/crescent/presets/)** — manage all 64 OTA-safe preset slots over live Web MIDI, load the **Factory Bank** (`ORGANIC ARP`, `AETHERIC CALLS`, `FUNGAL GROWTHS`, `CHTHONIC BASS`, `SPECTRANCE`, `SHIMMERY WAVES`, `WAVERING SHIMS`), audition live, record performances, back up banks, and share compact `CR1:` preset strings.
- **[Sample Bank Manager](https://dr-saff.github.io/crescent/sampler/)** — build and flash custom `CRSB` multi-sample banks over Web MIDI.
- **[User Manual](crescent/docs/MANUAL.md)** — controls, screen map, hardware notes, and rescue mode.
- **[MIDI Reference](crescent/docs/MIDI.md)** — full CC, Program Change, and Transport API.

---

## Features

- **3 Instruments / 26 Oscillator Engines (`SEL`):** `PRESET` picks **`PLAITY`**, **`RINGY`**, or **`SAMPLER`**; `ALGORITHM` selects the model, engine, or sample inside each (with 24 bespoke 3D/parameter-reactive live visuals + `GLO → VISUALS` `LIVE`/`WAVE` toggle):
  - All 24 **Plaity** engines (homage to **Mutable Instruments Plaits**, running vendored Plaits v1.2 DSP — with engine-specific parameter names, real units, named `K4` aux controls, DX7 patch names on Six-Op 1/2/3, live spoken-word subtitles on Speech, and auto-clocked BPM-synced Chiptune arp)
  - **Ringy** physical-modeling resonator synth (homage to **Mutable Instruments Rings**, running vendored Rings DSP: `MODAL`, `SYMPATH`, `STRING`, and `FM VOICE` via `ALGORITHM`/`SELECT`; 3-voice cap; Smoked Gold soundbox & intuitive `DAMP` on `STRING`/`SYMPATH`)
  - Flash-backed polyphonic **Sampler** (factory bank built in + browser **[Sample Bank Manager](https://dr-saff.github.io/crescent/sampler/)**; `ALGORITHM`/`SELECT` picks instrument alphabetically; `K1`–`K4` set Start, Loop Start, Loop End, Crossfade)
- **6-Mode Resonant Filter (`EDIT`):** LP 12, LP 24 ladder, BP 12, HP 12, Notch, and Comb, with **self-oscillating resonance** (electric curve glow & live key-tracked resonance peak, plus **bipolar `-100%..+100%` resonance** on `COMB` and `NOTCH`), **split pre+post analogue overdrive** (`DRIVE`), **bipolar envelope amount** (`SELECT`, `-100%..+100%`), and key tracking.
- **Continuous-Shape ADSR, Vactrol Gate & Portamento (`ENV`):** `PRESET` switches between **`ADSR`** (exponential → linear → logarithmic `SELECT` shaping, 1 ms low-end resolution) and **`GATE`** (Buchla 292-inspired, filter-agnostic vactrol gate with `RISE`, `FALL`, `HOLD`, `RING`, dual VCA + filter live curve, and `SELECT` `AMT` synced with `EDIT`'s filter amount); `ALGORITHM` keeps poly/mono/unison **Portamento / Glide** (`5 ms – 1.5 s`) in both modes.
- **5-Shape LFO (`LFO`):** Triangle & Square (tempo-synced `8 BAR`–`1/32` or free `Hz`, `FREE`/`TRIG` note-sync, bipolar `FADE` In/Out), **Warbly** (1–64 steps, hybrid sync/free rate down to `1/64`, Bias + Spread), **ASR** (`FREE` looping or `TRIG` one-shot envelope), and 16-step **Steps**, modulating **43 destinations** (alphabetical with `NONE` on top) across Oscillator, Filter, Envelope, LFO, FX1 (incl. `FX1 FRZ`), FX2 (incl. `FX2 FRZ`), Arp/Drone, and Step Sequencer.
- **Generative Sequencers & Arpeggiators (`SEQ` / `ARP`):**
  - `SEQ`: Live **Keys** (3-mode Hold `OFF`/`NOTE`/`CHORD` + 2-row 3-octave OP-1 keyboard display) and **64-step** polyphonic **Step** sequencer (stacked 1–4 rows of 16 cells, `SELECT = LENGTH`, `K1 = STEP`, `K2 = RATE`, up to 12 notes per step, independent editing while playing).
  - `ARP`: **Arp** (free-running with 16 OP-1 rhythmic patterns & auto-scaled pitch display), **Turing** (64-step mutating shift-register with 3D bevelled `4×4`/`8×4`/`8×8` grid & sub-1% `PROB` taper), **Raintree** (space-colonization branching tree with root-distance `CENTRE`/`SPREAD` highlight & wind-whip strikes; `ALGORITHM` picks topology), **Marbly** (64-step 3D Deja Vu carousel/conveyor belt, `ALGORITHM` `SYNC`/`1–64` polyrhythmic note loop, & Crisp Modern ivory/ebony 3D keybed), and **Drone** (latched chord + dedicated 64-step hybrid-rate Warbly modulator targeting any of the 43 destinations including LFO parameters).
- **Dual-Core Series / Parallel Stereo FX (`FX` = FX1, `HOME` = FX2, `GLO → FX ROUTE`):**
  - Both **`FX`** and **`HOME`** host the full 12-algorithm stereo FX suite (alphabetical with **`NONE`** bypass on top; **`HOME`** defaults to **Cloudy Reverb**):
    - **None** — zero-CPU clean bypass
    - **Beady** (homage to **Mutable Instruments Beads**) — pitched granular delay & tape delay with mirrored hybrid sync/free `TIME`
    - **Cloudy Granular** — 8-grain overlap-add texture granulator + diffuser
    - **Cloudy Looping Delay** — mirrored hybrid sync/free pitch-shifted delay freezing into a crossfaded micro-looper
    - **Cloudy Spectral** — 22.05 kHz **2048-pt** 6-stage Core-2 pipelined STFT phase vocoder with **3D Glass Plates** visualizer *(exclusive to one slot)*
    - **Cloudy Stretch** — WSOLA pitch-shifter / time-stretcher with cross-correlation splice alignment
    - **Distort** (homage to **Dreadbox Typhon / Sinevibes**) — 6 high-drive modes on `ALGORITHM` (S-Curve, Hard Clip, Foldback, Tri Clip, Shred, Bitcrush)
    - **Ping Pong** — mirrored hybrid sync/free stereo ping-pong delay
    - **Reverb** — lush stereo Cloudy Reverb (`DECAY`, `LO DAMP`, `HI DAMP`, `DIFFUSE`, `WIDTH`)
    - **Ring Mod** — audio-rate stereo ring modulator & vintage diode-bridge waveshaper (`FREE`/`TRACK`, `WAVE`, quadrature `SPREAD`, `TONE`)
    - **Ringy** — vendored **Mutable Instruments Rings** stereo resonator FX (`MODAL`, `SYMPATH` 6-string chord bank, `STRING`, `FM VOICE`; exclusive to one slot — enabling **Plaity → Ringy → Cloudy**)
    - **Tape Delay** — gritty dual-head reel-to-reel tape delay (mirrored hybrid sync/free `TIME`, `0–110%` self-oscillating `FEEDBACK`, `WEAR`, `DRIVE`, `TONE`)
- **Controls without shift layers:**
  - All menus are sorted alphabetically with `DISABLED` / `NONE` pinned at the top; `PRESET` (and list-backed `SELECT` menus) open on the **first click without changing selection**, then step cleanly.
  - `K1`–`K4` are always-visible performance dials with real musical units and perceptual low-end tapers; `SELECT` and `ALGORITHM` appear top-left while turned.
  - **`OCT-` + `OCT+` pressed together** toggles **FX Freeze** strictly for the active FX screen (`FX` or `HOME`) when its effect supports freeze, and highlights both octave LEDs only while viewing that frozen FX screen so octave +/- stays readable everywhere else.
  - **Glitch-free `CRP2` 64-slot Preset Bank & Quick-Save/Restore:** Short-tap `SAVE` writes silently without audio clicks; hold `SAVE` opens `PRESETS` (`00 INIT PATCH` + `01..64` with `K4` `CANCEL` on Clear); `HOME + SAVE` Quick-Restores (2nd press Undoes). Fresh units boot straight into **`ORGANIC ARP`** without ever overwriting custom presets on reinstall.
- **Battery, Telemetry, USB MIDI & 44.1 kHz Stereo USB Audio (`CRESCENT FM-1`):** Title-bar battery indicator (low / charging / full), `PERF` & `GLO` battery load %, 10 kHz encoder scan, full MIDI CC/PC/Transport control, automatic speaker mute while recording over USB (headphones unaffected), 4-voice Poly (3-voice cap on heaviest engines) / Mono / Unison x2 / Unison x3, and dual-core audio rendering with `audio_aside` + `audio_ahead`.

---

## Latest Release: `v1.1.0`

- **5-Mode LFO Triggers & Mono/Unison Legato (`v1.1.0`, `FM-1_37010100`):** Expanded `LFO` `MODE` on `ASR`, `TRIANGLE` (renamed from `TRI`), and `SQUARE` to `FREE`, `NOTE`, `NOTE LEG`, `FREE RST`, and `FREE LEG` (bipolar single-cycle one-shot on `TRIANGLE`/`SQUARE`, legato-aware across overlapping keys & Turing/Arp glides), and added **`GLO → LEGATO`** (`OFF`/`ON`, MIDI CC 68) for Mono & Unison envelope legato.
- **Filter Precision, VA Sub-Semitone Detune & Visual Fixes:** Lowered filter floor to `5 Hz` with subtle exponential V/Oct `ENV AMT` sweeps (`0.5%`/`1%` stepping around `0%`), added `±5c`/`±12c`/`±25c`/`±50c` sub-semitone stops on `PLAITY VIRT AN` `K3 DETUNE`, parameterized the central 43-target modulation bus (`MOD_SOURCES`), and fixed polyphonic animation slowdown & Reverb `0%` send visual freeze.
- **Stable vs Dev Channels:** Stable numbered releases live on `main` and default on the [Web Installer](https://dr-saff.github.io/crescent/install/); experimental features under active development live on the `dev` branch via the [Dev Web Installer](https://dr-saff.github.io/crescent/install-dev/).

See **[CHANGELOG.md](CHANGELOG.md)** for the full release history (`v1.1.0`, `v1.0.0`, `v0.9.0`, `v0.8.2`, `v0.8.1`, `v0.8.0`, `v0.7.3`, `v0.7.2`, `v0.7.1`, `v0.7`, `v0.1.0`).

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
