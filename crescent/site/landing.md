# Crescent

Crescent is an OP-1-style modal polyphonic synthesizer firmware for the M-VAVE FM-1, by **Dr. Saff**. It packs 25
oscillator engines (24 Plaity engines from Mutable Instruments Plaits and a flash multi-sampler), a
6-mode filter, continuous-shape ADSR, 6-shape LFO, generative arpeggiators (Arp, Turing, Raintree, Marbly, Drone),
a 16-step polyphonic sequencer, dual-core stereo master FX (Distort, Cloudy Granular, Cloudy Stretch, Cloudy
Looping Delay, Cloudy Spectral, Beady, and Ping Pong delay), and a dedicated global Cloudy Reverb on `HOME`.

![Crescent Home Reverb screen on the FM-1](manual/img/screen.png "Crescent on the FM-1's screen")

This is version {{VERSION}}. You install it at your own risk, and the installer can put M-VAVE's own firmware back.

- [Try it in the browser](emu/). Play Crescent right here, with sound — runs the exact same code as the FM-1.
- [Install](install/) it from Chrome or Edge, with the FM-1 connected by USB.
- The [Manual](manual/) covers every screen, encoder role, the `OCT-` + `OCT+` Freeze combo, and rescue mode.
- [Download {{PKG}}](firmware/{{PKG}}) to flash from the command line: `python3 tools/fm1_install.py {{PKG}}`.
- The [Source](https://github.com/Dr-Saff/crescent) is MPL-2.0. Built on
  [fm1-base](https://github.com/charlesvestal/fm1-base) (Charles Vestal) and
  [felucca-bsp](https://github.com/hugelton/felucca-bsp) (Leo Kuroshita / Hügelton Instruments), with MIT-licensed
  DSP from [Mutable Instruments](https://github.com/pichenettes/eurorack) (Emilie Gillet).

M-VAVE and FM-1 are trademarks of their owners. Crescent is not affiliated with M-VAVE or Mutable Instruments.
