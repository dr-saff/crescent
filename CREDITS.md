# Credits

- **Leo Kuroshita** ([@kurogedelic](https://github.com/kurogedelic), [Hügelton Instruments](https://hugelton.com)):
  Felucca, the firmware this base grew from, and felucca-bsp, which it is built on. Much of fm1-base is his code,
  used under MPL-2.0 with his permission ([hugelton/felucca-bsp#4](https://github.com/hugelton/felucca-bsp/issues/4)).
- **Charles Vestal** ([@charlesvestal](https://github.com/charlesvestal)): fm1-base, and the platform layer of the
  FM-1 firmwares it comes from (X0X, FoMni-1, CTL-1 and the others).
- **keremimo** ([@keremimo](https://github.com/keremimo)): the MIDI clock and transport sync in felucca-bsp's
  `usb.c` ([hugelton/felucca-bsp#3](https://github.com/hugelton/felucca-bsp/pull/3)); from
  [Melodee](https://github.com/keremimo/melodee) (Kerem Kilic, Ellic Studio), the boot's LZMA-packed load images
  (`device/boot_lzma.h`, `tools/boot_pack.py`), and the designs fm1-base's resource region (`device/res.c`,
  `tools/fm1_resources.py`, the installer's step) and pooled store (`device/storage.c` APP_STORE_POOL) follow, with
  permission.
- **Henri David** (hdavid): the own Bluetooth stack in `bt/` and felucca-bsp's radio
  drivers, from [Optimist](https://github.com/w0ts/optimist): BLE MIDI, pairing, the central role, and Bluetooth
  audio (BR/EDR, Secure Simple Pairing, A2DP), written from the Bluetooth specifications and measurements of the
  FM-1's radio. Offered under GPL-3.0-only or MPL-2.0 ([w0ts/optimist#55](https://github.com/w0ts/optimist/issues/55)),
  used here under MPL-2.0.
- JieLi's AC79 SDK (Zhuhai Jieli Technology, Apache-2.0): the radio's calibration that felucca-bsp's
  `chip/fm1_rf_cal.h` rewrites in C, and the radio's start-up tables (`chip/ble_rf_tables_v15.h`, as M-VAVE's stock
  firmware runs them).
- Android's Bluetooth stack (AOSP, Broadcom): the SBC encoder that Bluetooth audio sends (Apache-2.0).
- **Kenneth MacKay**: micro-ecc, the elliptic-curve keys of Bluetooth pairing (BSD-2-Clause).
- **Chris Farrell** ([@seajaysec](https://github.com/seajaysec)): from [fm-static](https://github.com/seajaysec/fm-static),
  the web installer's finding of an FM-1 under any port name, M-VAVE's Open firmware's identities, the package
  checksum check and the return check after resuming an update, used under MPL-2.0 with his permission
  ([seajaysec/fm-static#1](https://github.com/seajaysec/fm-static/issues/1#issuecomment-6410795859)).
- The idea of running FM-1 firmware in the browser: [Groove OS](https://www.groove-os.com/) by Peter Gombos (no
  code from it).
- **Emilie Gillet / Mutable Instruments** (MIT):
  - All 24 **Plaits v1.2** synthesis engines (16 classic + 8 orange-bank engines, unmodified from
    `third_party/vendor/mutable-instruments/plaits` + `stmlib`), branded **Plaity** in Crescent's UI via
    `crescent/plaits_wrap.cc` / `lib/plaits_voice.h`.
  - **Clouds** DSP (unmodified from `third_party/vendor/mutable-instruments/clouds` + `stmlib`): its reverb
    (`crescent/clouds_reverb_wrap.cc` / `lib/clouds_reverb.h`) and the core DSP behind **Cloudy Stretch**,
    **Cloudy Looping Delay**, and **Cloudy Spectral** (`crescent/cloudy_wrap.cc` / `lib/cloudy_fx.h`, tailored for
    the FM-1's SRAM and second-core budget).
  - **Rings** DSP (unmodified from `third_party/vendor/mutable-instruments/rings` + `stmlib`): its Modal
    Resonator, Karplus-Strong Sympathetic & Modulated String, Plucker, and Resonant FM Voice powering both
    Crescent's **Rings** synth voice engine (`OSC_RINGS`) and **Rings** stereo FX slot (`FX_RINGS`) via
    `crescent/rings_wrap.cc` / `lib/rings_dsp.h`, placement-new'd into existing voice and FX workspaces with
    zero extra SRAM.
  - Inspiration for Crescent's original C99 homages **Cloudy Granular** (Clouds texture granulator), **Beady**
    (Beads granular/delay), and **Marbly** (Marbles Deja Vu clusters/Beta pitch sequencer, `lib/marbles_seq.h`).
- **Tom Whitwell / Music Thing Modular**: inspiration for Crescent's original C99 **Turing** shift-register
  sequencer and LFO (`lib/turing_machine.h`).
- **Dreadbox & Sinevibes**: inspiration for the 6-mode distortion & bitcrush FX (`FX_DISTORT` in `crescent/fx.c`,
  in the spirit of the Typhon FX1 suite; original C99 implementation).
- **eatyourgreensstudio-dotcom (KARMA)**: the placement-new / `stmlib::BufferAllocator` / per-voice-engine
  technique `crescent/plaits_wrap.cc` uses to run the Plaity engines without malloc, after
  `firmware/mi/plx.cc`'s pattern on the same JieLi pi32v2 toolchain family -- read, not copied; see LICENSING.md.
- **Runions, Lane & Prusinkiewicz** ("Modeling Trees with a Space Colonization Algorithm", 2007): the growth
  algorithm ARP's **Raintree** mode uses to grow its six topologies (`crescent/arp.c`'s `arp_raintree_grow`),
  implemented from the published algorithm's description, not from any of their code.
- **Vadim Zavalishin** (*The Art of VA Filter Design*) / **Andrew Simper** (Cytomic): TPT state-variable and
  zero-delay-feedback ladder filter topologies used in `lib/filter_multi.h`.
- Fonts: **Barlow** by The Barlow Project Authors and **Terminus** by Dimitar Toshkov Zhekov (both SIL OFL 1.1).
