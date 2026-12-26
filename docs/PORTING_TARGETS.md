# Crescent — Target Hardware Porting Evaluations

Notes evaluating candidate hardware targets for running subsets of Crescent's DSP (oscillators, overdriven filters,
effects) and generative sequencers (`Marbly`, `Turing`).

---

## 1. Elektron Digitakt 1 (OG)

**Verdict: Surprisingly feasible** for **Marbly + Turing + overdriven filters + 1–2 heavy Crescent synth/FX tracks**
(or ~3–6 lighter synth tracks) alongside regular sample tracks, via community binary-patching SDKs (`elekloader` /
`Modwerk`).

### Hardware
- **CPU:** Single **NXP ColdFire MCF54415** (~200–250 MHz, ColdFire V4 core, ISA_C + EMAC + hardware divide,
  **no FPU**). Unlike Digitakt II (which adds a dedicated floating-point SHARC+ DSP), Digitakt 1 has **no separate DSP
  chip** — one core runs all 8 audio tracks, 8 MIDI tracks, sequencer, OLED UI, Overbridge, send delay/reverb, and
  master compressor at 48 kHz.
- **RAM:** DDR RAM (64 MB class) — sample and granular/delay buffer sizes are not a bottleneck.
- **Audio:** 48 kHz; per-track `SRC` slots are **mono** (stereo only after pan, send FX, and master bus).

### Modding Ecosystem & Safety
- **[elekloader](https://github.com/elekloader/elekloader)** (and **Modwerk**) patch a user-supplied stock OS `.syx`
  (1.53 / 1.54) locally and flash via Elektron Transfer. The bootloader is untouched, so holding `FUNC` at power-on and
  re-sending stock OS always recovers the unit.
- `elekloader` provides an alpha **C machine SDK** (`m68k-elf-gcc`) for Digitakt 1 hooking into the `SRC` page (giving
  Elektron's sequencer, p-locks, LFOs, amp envelope, and send FX for free), plus `seq-events-dt1` for sequencer hooks
  and `digineighbor` for track-to-track audio routing.

### Feasibility by Component

| Component | Feasibility | Notes |
|---|---|---|
| **Generative Sequencers (`Marbly`, `Turing`)** | **Very High** | Step/clock-rate only (~0 % CPU, a few hundred bytes RAM). `elekloader`'s `seq-events-dt1` intercepts ticks/trigs and can drive both the 8 audio tracks and 8 MIDI tracks locked to DT1's clock/swing. Main caveat: per-pattern persistence requires hooking pattern save/load or keeping global/RAM state (or recording into stock patterns). |
| **Overdriven Filters** | **Very High** | Fixed-point ZDF/SVF or ladder + `tanh`/asymmetric drive is very cheap with ColdFire's EMAC. Trivial inside a custom `SRC` machine; medium effort to hook DT1's stock filter page for all tracks. |
| **Crescent Oscillators** (`Dryads`, `Tryads`, FM/VA/Plaits-style) | **High** | Natural fit for `elekloader`'s `SRC` machine SDK. Must be integer/fixed-point (no FPU); fixed-point `Dryads`/`Tryads` already exist in [`kastle-crescent/dsp/coupled.hpp`](https://github.com/dr-saff/kastle-crescent). Expect **1–2 heavy** physical-modelling tracks (with `FAST AUDIO` enabled) or **~3–6 lighter** synth tracks concurrently. |
| **Crescent Effects** (`Beady`, `Cloudy`, `Ringy`, `Bark`, `Sap`, `Tape Delay`) | **Medium–High** | Pure-integer Q15/Q23 ports already exist in `kastle-crescent/dsp/`. Catch is **routing & mono**: track `SRC` slots are mono (usable via a Neighbor/input track), while keeping stereo requires hooking the master/send FX bus (deeper OS patching). |

*(Note: **Digitakt II** adds a dedicated floating-point **SHARC+ DSP**, where Crescent's original float C code would run
closer to native with much higher polyphony, though DT2 DSP modding via `elekloader` / `digikit` is earlier and more
experimental than DT1.)*

---

## 2. M5Stack Cardputer-Adv

**Verdict: Very feasible for DSP & sequencers (float C runs natively!), with two real hardware limitations: mono
built-in audio output and no physical knobs.**

### Hardware
- **SoC:** **ESP32-S3FN8** (Stamp-S3A) — Dual-core Xtensa LX7 @ **240 MHz** with **hardware single-precision FPU** and
  DSP/SIMD extensions, **8 MB Flash**, **512 KB internal SRAM** (~300–350 KB usable heap after FreeRTOS/IDF/display
  overhead), **no PSRAM**, **microSD** slot.
- **Audio (the #1 limitation):**
  - Onboard **Everest Semi ES8311** codec (1× ADC + **1× mono DAC**) + NS4150B 1 W speaker + MEMS mic + **3.5 mm
    headphone jack**.
  - **Mono output confirmed:** because the ES8311 only has a single DAC, the 3.5 mm jack outputs **mono** (same signal
    on both ears) — no true stereo out of the box.
  - **No line-in jack:** only the built-in MEMS microphone via ES8311 ADC (also note: ESP-IDF ≥ 5.5.1 has a known
    regression breaking ES8311 mic capture; ESP-IDF 5.4.2 works).
  - **Stereo workarounds:**
    1. **External I2S stereo DAC** (e.g. PCM5102A / UDA1334A) wired to the rear 14-pin `EXT 2.54-14P` header using
       ESP32-S3's completely free second I2S peripheral (`I2S_NUM_0`; onboard ES8311 uses `I2S_NUM_1` on
       GPIO41/42/43/46).
    2. **USB Audio Class (UAC)** over USB-C OTG for stereo digital audio to a phone or computer.
- **Controls & Display (the #2 limitation):**
  - **No knobs or encoders:** 56-key QWERTY micro-keyboard (`TCA8418` I2C) + `G0` button + **BMI270 6-axis IMU**
    (great for tilt/shake X-Y modulation!).
  - **1.14" 240×135 IPS TFT (`ST7789V2`):** sharp colour screen — plenty of resolution for Crescent's UI and even
    stripped-down visuals.
  - **Expansion & MIDI:** Native **USB-C OTG** (USB-MIDI), **BLE-MIDI**, **HY2.0-4P Grove** port (easy to plug in an
    I2C rotary encoder or 8-encoder unit), and `EXT 2.54-14P` header.
- **SDK:** Completely open (**ESP-IDF / PlatformIO / Arduino / M5Unified**), zero binary patching, trivial flashing via
  USB-C or M5Launcher from microSD.

### Feasibility by Component

| Component | Feasibility | Notes |
|---|---|---|
| **Crescent Float DSP (Oscillators, Overdriven Filters, FX)** | **Very High** | Hardware single-precision FPU @ 240 MHz dual-core means Crescent's original float C (`lib/*.h`, `crescent/fx.c`, `osc_dryad.h`, `osc_tryad.h`, `fx_sap.h`, `clouds_reverb.h`) compiles and runs **directly as-is** with no fixed-point rewrite. Pin Core 1 to audio DSP and Core 0 to UI/keyboard/sequencer/MIDI. |
| **RAM Budget (no PSRAM)** | **Good (with discipline)** | ~300–350 KB usable internal SRAM is comparable to FM-1 — fits oscillators + overdriven filter + 1–2 FX slots (64–96 KB granular/delay buffer + 32 KB reverb + ~42 KB Sap) easily **as long as Wi-Fi is kept off** (Wi-Fi consumes ~80–120 KB SRAM; use USB-MIDI or light BLE-MIDI instead). |
| **Generative Sequencers (`Marbly`, `Turing`)** | **Excellent** | Ideal form factor: QWERTY keyboard + 240×135 colour screen + USB/BLE-MIDI + microSD makes Cardputer-Adv a killer pocket generative sequencer / MIDI brain even if you never use its audio output. |
| **Mono Output Impact** | **Real trade-off** | Fine for monophonic synths, overdriven filters, Bark, Ringy, Dryads/Tryads, and sequencers; flattens stereo width on `Beady`, `Cloudy`, `Sap`, `Ping Pong`, and `Reverb` unless paired with an external `I2S_NUM_0` stereo DAC or USB Audio. |
| **Live Tweaking Ergonomics** | **Weak without accessories** | Typing/arrowing parameters on tiny QWERTY keys is slow compared to knobs. Best mitigated by **BMI270 IMU tilt modulation**, a **Grove I2C encoder unit**, or an external **USB/BLE MIDI knob controller**. |

---

## 3. Quick Comparison

| Target | CPU / FPU | Usable RAM | Audio I/O | UI / Controls | SDK | Best Role for Crescent |
|---|---|---|---|---|---|---|
| **FM-1** *(reference)* | Dual Cortex-M4F (FPU) | ~512 KB | Stereo out, no line-in | Knobs + keys + 128×64 OLED | Open C | Full Crescent groovebox/synth |
| **Kastle 2** *(shipped)* | Dual Cortex-M0+ 176 MHz (**no FPU**) | 240 KB | Stereo in/out + CV patchbay | 7 pots + 2 btns + 3 LEDs | Open C++23 (MIT) | Dedicated stereo FX processor |
| **Digitakt 1** | Single ColdFire MCF54415 (**no FPU**) | 64 MB DDR | Stereo in/out (mono `SRC`) | 8 encoders + Elektron seq + OLED | Binary patch (`elekloader`) | `Marbly`/`Turing` + overdriven filters + 1–2 fixed-point Crescent tracks |
| **Cardputer-Adv** | Dual Xtensa LX7 240 MHz (**FPU**) | ~300–350 KB (no PSRAM) | **Mono** 3.5 mm/spk + mic (stereo via ext I2S / USB) | 56-key QWERTY + IMU + 240×135 IPS | Open ESP-IDF | Pocket float-DSP synth + `Marbly`/`Turing` MIDI brain (mono or ext DAC) |
