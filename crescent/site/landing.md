# Crescent

Crescent is a **4-voice** generative polyphonic synthesizer & granular sampler firmware for the M-VAVE FM-1, by **Dr. Saff**. It packs 8
instruments / 31 oscillator engines (**Swarmz** 8-voice flocking saw→supersaw→additive/chaos, a **4-mode Granular Sampler** (`SCAN`/`CLOUD`/`HIT`/`CLASSIC`) with 9 CC0 acoustic instruments, 24 Plaity engines from Mutable Instruments Plaits, Ringy from Mutable Instruments
Rings, Rains stochastic material drops, Riftia 16-partial exotic-tuning additive, and Dryads & Tryads coupled overdriven
resonators), **14 microtonal scales**, a 6-mode self-oscillating 4-character overdrive filter, continuous-shape ADSR & upward Buchla-style
vactrol Gate with portamento, a 6-shape LFO (adding **Random**, bipolar depth, 400 Hz ceiling, and 44 modulation destinations including `OSC PITCH`), four sequencers
(**Costeria** bacterial colonies, **Parch** unquantized tape loop recorder, **Keys**, and a **64-step Parameter-Lock**
chord sequencer), generative arpeggiators (free-running Arp with 16 rhythmic patterns, 64-step Turing, Raintree, 64-step
Marbly, 64-step Drone), dual series/parallel Core-2 **120 KB** stereo FX slots (`FX` + `HOME` — Bark 2-page distortion + Ring Mod,
Beady 4-quality Beads granular & delay with Page 2 attenurandomizers, Cloudy Granular/Looping Delay/2048-pt
Spectral/Stretch, Ping Pong with bipolar LP/HP tone, Tape Delay with Page 2 varispeed/width/freeze & calibrated 0–125% feedback, Dryads & Tryads, Cloudy Reverb, Ringy, **Sap** 5-mode botanical phase/chorus
hybrid, and None bypass), USB MIDI Clock In + `OMNI` channel, a high-readability **Large UI** mode, a glitch-free 64-slot OTA-safe preset bank (18 factory presets), and 44.1 kHz
stereo USB audio recording.

![Crescent Home screen on the FM-1](manual/img/screen.png "Crescent on the FM-1's screen")

This is version {{VERSION}}. You install it at your own risk, and the installer can put M-VAVE's own firmware back.

- [Try it in the browser](emu/) (or test the [latest dev build](emu-dev/)). Play Crescent right here, with sound — runs the exact same code as the FM-1 (boots straight into `01 ORGANIC ARP`).
- [Install](install/) it from Chrome or Edge, with the FM-1 connected by USB.
- [Preset Manager](presets/). Browse, audition live, load the **Factory Bank**, rename, organize, record performances, run one-click **Live USB Diagnostics**, back up all 64 OTA-safe preset slots over Web MIDI, and share compact `CR1:` preset strings.
- [Sample Bank Manager](sampler/). Build, tune, loop, audition, and export custom `.CRSB` multi-sample banks (184 KiB user bank space + 84 KiB factory bank) right in your browser.
- The [Manual](manual/) covers every screen, encoder role, Large UI, FX Freeze, hardware notes, and rescue mode.
- [Download {{PKG}}](firmware/{{PKG}}) to flash from the command line: `python3 tools/fm1_install.py {{PKG}}`.
- The [Source](https://github.com/Dr-Saff/crescent) is MPL-2.0. Built on
  [fm1-base](https://github.com/charlesvestal/fm1-base) (Charles Vestal) and
  [felucca-bsp](https://github.com/hugelton/felucca-bsp) (Leo Kuroshita / Hügelton Instruments), with MIT-licensed
  DSP from [Mutable Instruments](https://github.com/pichenettes/eurorack) (Emilie Gillet).

M-VAVE and FM-1 are trademarks of their owners. Crescent is not affiliated with M-VAVE or Mutable Instruments.
