# Crescent User Manual

Crescent is a modal polyphonic synthesizer firmware for the M-VAVE FM-1. Each panel button opens one dedicated
screen with live visualizations and four always-visible performance dials (`K1`–`K4`).

![Crescent Home screen](img/screen.png)

## Navigation & Core Controls

| Control | Role |
| --- | --- |
| **Screen buttons** (`HOME`, `SEQ`, `ARP`, `SEL`, `ENV`, `EDIT`, `LFO`, `FX`, `GLO`) | Switch screens (the active screen's button stays lit bright) |
| **`PRESET`** | Pick the active screen's mode or engine from a full-height menu (first click opens the menu without changing selection) |
| **`K1`–`K4`** | Main performance knobs for the current screen |
| **`SELECT`** | Hidden secondary dial (routing, mix, length, envelope shape, or list menu) — appears top-left while turning |
| **`ALGORITHM`** | Hidden character dial (ENV Portamento, Ringy Voice model, Distort mode, Reverb/Ping Pong Width, Tape Delay Tone, Ring Mod Free/Track, Ringy FX model, Cloudy/Beady Pitch `-24..+24 st`, LFO Steps length) — appears top-left while turning |
| **`OCT-` / `OCT+`** (single tap) | Shift keyboard octave (`-3..+3`, acts on release; visual feedback on the keys) |
| **`OCT-` + `OCT+` together** | Toggle **FX Freeze** on the active FX slot (`FX` or `HOME`) without changing octave (lights both OCT LEDs while frozen) |
| **`PLAY`** | Stops the arpeggiator and releases all held/latched notes & voices (toggles transport in `STEP` mode) |
| **`REC`** | Toggle step recording in `STEP` mode (LED off when off, full red when recording) |
| **`SAVE`** (short tap) | Glitch-free **Quick-Save** Working Patch + globals to flash (pulses slowly whenever the patch has unsaved edits) |
| **`HOME` + `SAVE`** | **Quick-Restore** from last Quick-Save / loaded preset without leaving your current screen; a **2nd `HOME` + `SAVE`** toggles **Undo Reload** |
| **`SAVE`** (hold `≥ 450 ms`) | Open the **`PRESETS`** screen (64 OTA-safe user slots + `00 INIT PATCH`) |

---

## Screens

### HOME — FX2 (Series Stereo FX Slot, Defaults to Cloudy Reverb)
Full second stereo FX slot running in series after `FX` (FX1), defaulting to **Cloudy Reverb** (`SELECT` Mix, `K1` Decay, `K2` Lo Damp, `K3` Hi Damp, `K4` Width). Turn `PRESET` to pick any algorithm from the full 12-mode FX suite — including **`NONE`** for zero-CPU bypass, **Tape Delay**, **Ring Mod**, and **Ringy** — with `ALGORITHM` for sub-modes / Pitch (`-24..+24 st`) and `OCT-` + `OCT+` for Freeze. *(Cloudy Spectral and Ringy FX can run in either `FX` or `HOME`, one slot at a time — enabling classic **Plaity → Ringy → Cloudy** chains.)*

### SEL — Oscillators (3 Instruments, 26 Engines)
![Plaity Particle oscillator](img/plaity_particle.png)
![Ringy Modal resonator](img/ringy_modal.png)

`PRESET` picks the top-level instrument (**`PLAITY`**, **`RINGY`**, or **`SAMPLER`**); `ALGORITHM` (`KA`) selects the model, engine, or sample inside each instrument (remembering your last Plaity engine when switching between instruments):

- **`PLAITY` (24 engines via `ALGORITHM`):** `ADDITIVE`, `BASS DR`, `CHIPTUNE`, `CHORD`, `FM`, `GRAIN`, `HI-HAT`,
  `MODAL`, `NOISE`, `PARTICLE`, `PH DIST`, `SIX-OP 1`, `SIX-OP 2`, `SIX-OP 3`, `SNARE`, `SPEECH`, `STR MCH`, `STRING`,
  `SWARM`, `TERRAIN`, `VA VCF`, `VIRT AN`, `WAVSHP`, `WAVTBL`. `K1`–`K3` control Timbre, Morph, Harmonics; `K4` blends
  the engine's `AUX` output.
- **`RINGY`:** Physical-modeling resonator synth powered by Mutable Instruments Rings (`ALGORITHM` or `SELECT` picks
  `MODAL`, `SYMPATH`, `STRING`, or `FM VOICE`; `K1`–`K4` control Structure, Brightness, Damping, and Position;
  automatically capped to 3 voices to preserve DSP headroom).
- **`SAMPLER`:** Flash-backed multi-sample oscillator (`ALGORITHM` or `SELECT` opens the fullscreen instrument list;
  `K1`–`K4` set Start, Loop Start, Loop End, Crossfade). Switching into `SAMPLER` automatically loads the active
  instrument's loop defaults while preserving your Plaity knob positions for when you switch back, and portamento
  selects keyzones from the target note. Build and flash custom `CRSB` sample banks from your browser using the
  **[Web Sample Bank Manager](https://dr-saff.github.io/crescent/sampler/)**.

### ENV — Amplifier/Filter Envelope, Vactrol Gate & Portamento
`PRESET` switches between **`ADSR`** and **`GATE`**:
- **`ADSR`:** `K1`–`K4` set Attack, Decay, Sustain, Release (with fine 1 ms low-end stepping below 20 ms); `SELECT` continuously morphs curve shape from exponential through linear to logarithmic.
- **`GATE`:** Buchla 292-inspired, filter-agnostic vactrol gate driving both the VCA and whichever filter is selected on `EDIT` (`LP 12`, `LP 24`, `BP 12`, `HP 12`, `NOTCH`, or `COMB`). `K1` `RISE` (`1 ms – 1.0 s`), `K2` `FALL` (`15 ms – 4.0 s`), `K3` `HOLD` (`0%` pure percussive strike/ping → `100%` sustained gate), `K4` `RING` (nonlinear two-stage luminescent CdS tail & subtle organic filter knock). `SELECT` sets bipolar **`AMT` (`-100%..+100%`)** synced directly with `EDIT`'s `AMT` (auto-defaults to `+75%` when switching from `ADSR` at `0%`), pulling the cutoff closed toward rest for positive `AMT` (so it works immediately even at `18 kHz`) and ducking downward on strike for negative `AMT`.
- **`ALGORITHM` (`KA`):** Sets **Portamento / Glide** time (`OFF`, `5 ms – 1.5 s`) across both `ADSR` and `GATE` in Poly, Mono, and Unison modes.

### EDIT — 6-Mode Resonant Filter & Analogue Overdrive
`PRESET` picks `LP 12`, `LP 24`, `BP 12`, `HP 12`, `NOTCH`, or `COMB`. `K1` Cutoff, `K2` Resonance (pushes into
screaming self-oscillation at high settings, lighting the filter curve electric green; **bipolar `-100%..+100%`** on
`COMB` for hollow odd-harmonic clarinet resonances and on `NOTCH` for inverted resonant formant peaks), `K3` Drive
(split pre+post analogue overdrive so screaming resonance feeds directly into asymmetric grit), `K4` Key Tracking;
`SELECT` sets **bipolar Filter Envelope Amount (`-100%..+100%`)** for both upward and inverted/ducking filter sweeps.

### LFO — 5-Shape Modulator
`PRESET` picks **`TRI`**, **`SQUARE`**, **`WARBLY`**, **`ASR`**, or **`STEPS`**. `SELECT` picks destination (35 destinations across Oscillator, Filter, Envelope, FX1, FX2, Arp/Drone, and Step Sequencer); `K4` sets Depth (or `SPREAD` on `WARBLY`, with fine 0.5% low-end stepping below 6%):
- **`TRI` / `SQUARE`:** `ALGORITHM` switches **`HZ`** (free rate `0.02–20.0 Hz`) vs **`SYNC`** (tempo-locked musical divisions from `8 BAR` down to `1/32`, clockwise always faster); `K1` Rate (`Hz` or tempo division), `K2` **`MODE`** (`FREE` continuous vs `TRIG` phase-reset on note attack), `K3` bipolar **`FADE`** (`OFF` at center, `+10 ms – +4.0 s` Fade In on note attack, `-10 ms – -4.0 s` Fade Out on note attack), `K4` Depth.
- **`WARBLY`:** 1–64 step Deja Vu random/looping modulator (`K1` Rate, `K2` Deja Vu, `K3` **Bias**, `K4` **Spread** using Marbles' Beta distribution curves, `ALGORITHM` Length `1–64`).
- **`ASR`:** Attack / Sustain / Release envelope modulator (`K1` Attack, `K2` Sustain, `K3` Release, `K4` Depth; `ALGORITHM` switches **`FREE`** bipolar loop vs **`TRIG`** unipolar one-shot envelope on note attack).
- **`STEPS`:** 1–16 step bipolar sequence (`K1` Rate, `K2` Value, `K3` edit Step, `ALGORITHM` Length `1–16`).

### ARP — Generative Arpeggiators & Drone
![Raintree arpeggiator](img/raintree.png)
![Turing arpeggiator](img/turing.png)
![Marbly arpeggiator](img/marbly.png)

Switching between active Arp modes preserves your currently held/latched notes; `SELECT` consistently controls `LENGTH` across every pattern mode (`TURING`, `MARBLY`, `DRONE`, and `SEQ STEP`, all up to **64 steps**). When no notes are held, clocks and visuals freeze cleanly; tapping a lone held key releases it to stop playing without stopping the sequencer.

- **`ARP`:** Classic arpeggiator with auto-scaled pitch display (`K1` Subdiv, `K2` Octaves, `K3` Gate, `K4` Direction, `SELECT` Hold).
- **`TURING`:** 64-step mutating shift-register sequencer with an adaptive `4×4` / `8×4` / `8×8` bit grid (`SELECT` Length `1–64`, `K1` Prob with sub-1% sensitivity down to `0.1%` near `LOCK` and `x2 LOCK`, `K2` Accent, `K3` Legato, `K4` Range).
- **`RAINTREE`:** Space-colonization branching tree arpeggiator (`K1` Speed, `K2` Centre, `K3` Spread, `K4` Bend, `ALGORITHM` Topology).
- **`MARBLY`:** 64-step Deja Vu cluster gates + Beta pitch shaper with a single continuous marble wheel that stretches into a conveyor belt for lengths `17–64` & chromatic intake display (`SELECT` Gate Length `1–64`, `ALGORITHM` Note Length — **`SYNC`** at `0` resets notes with gates every loop, or **`1–64`** for independent polyrhythmic note loops — `K1` Gates, `K2` Deja Vu with fine 1% resolution around the `LOCK` notch, `K3` Bias, `K4` Spread with fine low-end taper).
- **`DRONE`:** Latches the latest held note/chord (up to 4 notes in Poly, 3 on capped engines) and runs a second 64-step Warbly/Marbly modulator (`SELECT` Length `1–64`, `K1` Rate, `K2` Deja Vu, `K3` Dest, `K4` Depth with fine low-end taper).

### SEQ — Step Sequencer & Keys
Defaults to **`STEP`** (**64-step** polyphonic chord sequencer with stacked 1–4 rows of 16 steps: `SELECT` Length `2–64`, `K1` Step cursor, `K2` Rate, `REC` step record, `PLAY` transport). The keyboard LEDs display the held notes of the current step. With **`REC` off** (`REC` LED off), playing keys adds them temporarily to the active arpeggiator input without modifying any step. With **`REC` on** (`REC` LED full red), pressing unlit keys adds notes to the target step and pressing lit keys removes them from both the step and the active arpeggiator input; turn `K1` to edit a different step independently even while `PLAY` is running. `PRESET` switches between `STEP` and `KEYS` (`SELECT` or `K4` Chord Hold with single-key tap-to-release).

### FX — FX1 (Dual-Core Stereo Master Effects)
![Cloudy Granular FX](img/cloudy_granular.png)
![Cloudy Spectral FX](img/cloudy_spectral.png)
![Beady FX](img/beady.png)

Both `FX` (FX1) and `HOME` (FX2) share the same 12-algorithm stereo FX library (scrollable list). `SELECT` is `MIX` on every FX (with fine 0.5% stepping below 6%), and `K4` holds `TONE` / `TEXTURE` across `DISTORT`, `BITCRUSH`, `PING PONG`, `RING MOD`, and all 4 **Cloudy** modes (`DIFFUSE` on `REVERB`, `DRIVE` on `TAPE DELAY`). All 4 delay FX (**`CLOUDY LOOPING DELAY`**, **`BEADY`**, **`PING PONG`**, **`TAPE DELAY`**) share a unified **hybrid `K1 TIME` knob**: before noon (`< 50%`) snaps to tempo-synced musical subdivisions (`1/32`–`1/2`), and at/after noon (`≥ 50%`) sweeps smooth free delay time (`ms`/`s`). On all 4 **Cloudy** modes and **Beady**, `ALGORITHM` controls **`PITCH` (`-24..+24 st`)** and pressing **`OCT-` + `OCT+` together** toggles **`FREEZE`**.

- **`NONE`:** Clean zero-CPU bypass.
- **`DISTORT`:** 6 extended-drive modes on `ALGORITHM` (`S-CURVE`, `HARD CLIP`, multi-fold `FOLDBACK`, `TRI CLIP`, `SHRED`, `BITCRUSH`), with `K1` `DRIVE` (`0–+39 dB`, fine low-end stepping), `K2` `LEVEL`, `K3` `BITS` (`BITCRUSH` only), and `K4` bipolar `TONE` (`LP / FLAT / HP`).
- **`CLOUDY GRANULAR`:** 8-grain overlap-add texture granulator (`POSITION`, `SIZE`, `DENSITY`, `TEXTURE` `RECT/TRAP/SOFT/HANN` + diffuser past 75%).
- **`CLOUDY STRETCH`:** WSOLA pitch-shifter / time-stretcher (`POSITION`, `SIZE`, `FEEDBACK`, `TEXTURE`).
- **`CLOUDY LOOPING DELAY`:** Variable-speed tape & pitch-shifted delay (`TIME` hybrid `1/32–1/2` sync / `15–855 ms` free, `SIZE`, `FEEDBACK`, `TEXTURE`); when frozen, turns into a seamless crossfaded micro-looper (`START`, `LENGTH`, `PITCH`).
- **`CLOUDY SPECTRAL`:** 22.05 kHz 1024-pt pipelined STFT phase vocoder (`POSITION` across 6 spectral textures, `WARP`, `DENSITY`, `TEXTURE` bin quantization/filtering; exclusive to one FX slot).
- **`BEADY`:** Granular delay (`TIME` hybrid `1/32–1/2` sync / `10 ms–1.08 s` free, `SIZE`, `DENSITY`, `FEEDBACK`; turn `SIZE` fully clockwise for pure tape delay).
- **`PING PONG`:** Stereo ping-pong delay (`K1` `TIME` hybrid `1/32–1/2` sync / `10–544 ms` free, `K2` `FEEDBACK`, `K4` `TONE` `LP Hz / OPEN`, `ALGORITHM` `WIDTH` `MONO–WIDE`).
- **`TAPE DELAY`:** Gritty reel-to-reel stereo tape delay (`K1` `TIME` hybrid `1/32–1/2` sync / `25–1000 ms` free, smoothly slewed for tape pitch-warble; `K2` `FEEDBACK` `0–110%` with asymmetric magnetic saturation/crunch & self-oscillation; `K3` `WEAR` combining wow/flutter, stereo oxide hiss, crackle, dropouts & feedback grit; `K4` `DRIVE` `0–+22 dB` magnetic preamp & bias overdrive; `ALGORITHM` `TONE` `LP / WARM / HP`).
- **`REVERB`:** Stereo Cloudy Reverb (`K1` `DECAY` `0.4s–INF`, `K2` `LO DAMP` `OFF / HP Hz`, `K3` `HI DAMP` `OPEN / LP Hz`, `K4` `DIFFUSE` `SPARSE / ROOM / HALL / CLOUD`, `ALGORITHM` `WIDTH` `MONO / STEREO / WIDE`).
- **`RING MOD`:** Audio-rate stereo ring modulator & vintage diode-bridge waveshaper (`FREQ`/`RATIO`, `WAVE` `SINE / TRI / DIODE`, `SPREAD` `MONO / 0–180 DEG` stereo quadrature phase offset, `TONE` `LP Hz / OPEN`; `ALGORITHM` switches `FREE` `1 Hz – 4 kHz` vs MIDI note-`TRACK` `0.25×–4.0×` ratio).
- **`RINGY`:** Stereo Mutable Instruments Rings resonator processor (`STRUCT`, `BRIGHT`, `DAMP`, `TUNE` `-24..+24 st` around the last played MIDI note with a `0 st` noon detent; `ALGORITHM` selects `MODAL`, `SYMPATH` 6-string Bryan Noll chord bank, `STRING` stereo dispersed strings, or `FM VOICE`; exclusive to one FX slot).

### GLO — Global Settings & Performance Monitor
`PRESET` moves the cursor (remembered across screen switches); `SELECT` or `K4` edits `TEMPO`, `VOICES` (`POLY x4`, `MONO`, `UNISON x2`, `UNISON x3`), **`FX ROUTE`** (`SERIES` `FX1 → FX2`, `PARALLEL` `FX1 + FX2` from dry without dry doubling, `FX2 WET` where `FX2` processes only `FX1`'s wet signal while dry bypasses `FX2`), `CLOCK`, `MIDI CH`, `PANIC` (silences all voices & clears latched notes), `PERF` (live dual-core CPU, Peak, Late blocks, Voices/FX split, build hash — turn `SELECT`/`K4` to reset Peak), and `ABOUT`.

### PRESETS — 64-Slot Preset Bank, Quick-Save / Restore & Web Manager
Hold **`SAVE`** (`≥ 450 ms`) from any screen to open the **`PRESETS`** browser (`00 INIT PATCH` + 64 OTA-safe user slots stored in flash outside the firmware update region, using a forward-compatible TLV format that survives firmware updates):
- **What presets store:** All synth parameters (`SEL`, `ENV`/`GATE`, `EDIT`, `LFO`, `FX1`, `FX2`, `FX ROUTE`, `VOICES`) and `ARP` settings. **`TEMPO`, `CLOCK`, `MIDI CH`, and the `SEQ` pattern stay untouched** when loading a preset.
- **Direct knob controls:**
  - `PRESET` or `K1` (`SLOT`): scroll `00 INIT PATCH` and `01..64`.
  - `ALGORITHM`: jump in banks of 8 (`01, 09, 17…`).
  - `K2` (`LOAD`): turn **right** to load the highlighted slot live (keyboard stays active for auditioning); turn **left** to revert to the patch you had before opening `PRESETS`.
  - `SAVE` tap: store the current Working Patch to the highlighted slot (stores immediately to an empty slot as `PRESET NN`, or prompts `OVERWRITE NN? SAVE` for 3 s if occupied, keeping the existing custom name).
  - `K3` (`RENAME`): inline 14-character renamer (`K1` cursor `1..14`, `K2` character `A–Z 0–9 - + / space`, `K3` backspace, `K4` trim to end, `SAVE` commits, any page button cancels).
  - `K4` (`CLEAR`): arms `CLEAR NN? SAVE` to erase the highlighted slot.
- **Quick-Save & Quick-Restore (Elektron-style):** Short-tap `SAVE` on any other screen for a glitch-free Working Patch save (0 sector erases); press **`HOME` + `SAVE`** to reload from the last Quick-Save or loaded preset without leaving your current screen, and press **`HOME` + `SAVE`** a second time to **Undo Reload**.
- **Web Preset Manager & `CR1:` Share Strings:** Open the **[Web Preset Manager](https://dr-saff.github.io/crescent/presets/)** in Chrome or Edge to browse, rename, drag-to-swap, audition live, export/import `.crescent.json` presets & full 64-slot `.crescentbank.json` backups over live USB-MIDI, and copy/paste compact **`CR1:`** clipboard strings (name-free, CRC-16 verified) for sharing on forums and chat.

---

## USB Audio & MIDI Control

- **USB Audio Recording:** Connect over USB to record 44.1 kHz stereo audio directly from **`CRESCENT FM-1`** at full scale (independent of the `MASTER` volume knob). The internal speaker mutes automatically while USB audio is actively streaming; headphones remain live.
- **MIDI Control:** Full external control of notes, parameters, oscillator engines, and transport over USB MIDI and TRS MIDI. See the **[MIDI Reference](MIDI.md)** for the complete CC, Program Change, and Transport tables.

---

## Hardware Notes

- **Power-On Speaker Clicks (Expected):** Hearing two brief clicks through the internal speaker when switching the FM-1 on — one immediately at the power switch and a second a fraction of a second later — is normal FM-1 hardware behavior and is not meant to be remediated. The first click is the speaker amplifier powering up on the supply rail, and the second is the external I2S DAC waking from power-down and biasing its analog output when I2S clocks start (Crescent streams pure digital silence throughout boot, and the FM-1 board has no software-controlled speaker-amp mute pin).

---

## Rescue Mode

If an update ever fails or locks up, **hold `OCT-` while switching the FM-1 on** to boot into update-only mode,
then re-flash from the web installer or `tools/fm1_install.py`.
