# Crescent

Crescent is an OP-1-style modal polyphonic synthesizer firmware for the M-VAVE FM-1, by **Dr. Saff**. It packs 26
oscillator engines (24 Plaity engines from Mutable Instruments Plaits with bespoke 3D live visuals, Ringy from Mutable
Instruments Rings, and a flash multi-sampler), a 6-mode self-oscillating filter with pre+post analogue overdrive,
bipolar envelope modulation, and negative Comb/Notch resonance, continuous-shape ADSR & Buchla-style vactrol Gate with
portamento, a 5-shape LFO (43 modulation destinations including FX Freeze), generative arpeggiators (free-running Arp
with 16 rhythmic patterns, 64-step Turing, Raintree, 64-step Marbly, 64-step Drone), a 64-step polyphonic sequencer,
dual series/parallel stereo FX slots on the second core (`FX` + `HOME` — Beady, Cloudy Granular/Stretch/Looping
Delay/2048-pt Spectral, Distort, Ping Pong, Cloudy Reverb, Ring Mod, Ringy, Tape Delay, and None bypass), a glitch-free
64-slot OTA-safe preset bank, and 44.1 kHz stereo USB audio recording.

![Crescent Home screen on the FM-1](manual/img/screen.png "Crescent on the FM-1's screen")

This is version {{VERSION}}. You install it at your own risk, and the installer can put M-VAVE's own firmware back.

- [Try it in the browser](emu/) (or test the [latest dev build](emu-dev/)). Play Crescent right here, with sound — runs the exact same code as the FM-1 (boots straight into `01 ORGANIC ARP`).
- [Install](install/) it from Chrome or Edge, with the FM-1 connected by USB.
- [Preset Manager](presets/). Browse, audition live, load the **Factory Bank** (`ORGANIC ARP`, `AETHERIC CALLS`, `FUNGAL GROWTHS`, `CHTHONIC BASS`, `SPECTRANCE`, `SHIMMERY WAVES`, `WAVERING SHIMS`), rename, organize, record performances, back up all 64 OTA-safe preset slots over Web MIDI, and share compact `CR1:` preset strings.
- [Sample Bank Manager](sampler/). Build, tune, loop, audition, and export custom `.CRSB` multi-sample banks (268 KiB) right in your browser.
- The [Manual](manual/) covers every screen, encoder role, the `OCT-` + `OCT+` Freeze combo, hardware notes, and rescue mode.
- [Download {{PKG}}](firmware/{{PKG}}) to flash from the command line: `python3 tools/fm1_install.py {{PKG}}`.
- The [Source](https://github.com/Dr-Saff/crescent) is MPL-2.0. Built on
  [fm1-base](https://github.com/charlesvestal/fm1-base) (Charles Vestal) and
  [felucca-bsp](https://github.com/hugelton/felucca-bsp) (Leo Kuroshita / Hügelton Instruments), with MIT-licensed
  DSP from [Mutable Instruments](https://github.com/pichenettes/eurorack) (Emilie Gillet).

M-VAVE and FM-1 are trademarks of their owners. Crescent is not affiliated with M-VAVE or Mutable Instruments.
