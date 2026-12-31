# Crescent MIDI Implementation

Crescent responds to **USB MIDI** and **TRS MIDI** (3.5 mm Type-A) on the channel selected in **`GLO → MIDI CH`** (`CH 1–16` or `OMNI` = every channel, default **Channel 1**).

System Real-Time messages (`0xF8` Clock, `0xFA` Start, `0xFB` Continue, `0xFC` Stop) are channel-independent.

---

## Notes, Program Change & Transport

| Message | Bytes (Hex) | Behavior |
| --- | --- | --- |
| **Note On** | `9n kk vv` (`vv > 0`) | Triggers note `kk` (`0–127`) through the active `ARP` / voice engine |
| **Note Off** | `8n kk vv` or `9n kk 00` | Releases note `kk` |
| **Program Change** | `Cn pp` | Selects Oscillator Engine `0–31` (same index table as **CC 20**) |
| **MIDI Start** | `FA` | Starts Step / Parch Sequencer if `SEQ` is in `STEP` or `PARCH` mode |
| **MIDI Continue** | `FB` | Resumes the Step / Parch Sequencer from where it stopped |
| **MIDI Clock** | `F8` | 24 per quarter note. With **`GLO → CLOCK`** = `MIDI`, Crescent follows the sender's tempo (measured, eased in; holds the last tempo when the clock stops) |
| **MIDI Stop** | `FC` | Stops Sequencer & Arp and releases all held/latched notes and voices |

> Heavy operations (**Oscillator Engine switch**, **Sampler instrument load / Ringy model switch**, and **Raintree tree regrow**) are safely deferred from the audio ISR to the main control thread so real-time audio never glitches.

---

## Control Change (CC) Reference

Continuous parameters map `0–127` linearly to `0–100%` unless noted as **log**, **bipolar**, or **discrete**.

### Oscillator (`EDIT`)

| CC | Parameter | Mapping |
| --- | --- | --- |
| **20** | Oscillator Engine (`PRESET`) | `0–31` (see [Engine Index Table](#oscillator-engine-indices-program-change--cc-20)) |
| **21** | Osc `K1` (`TIMBRE` / Ringy `STRUCT` / Sampler `START`/`SPEED`/`POS` / Rains `TONE` / Riftia `CENTR` / Dryads & Tryads `COUPLE` / Swarmz `SHAPE`) | `0–127` → `0–100%` |
| **22** | Osc `K2` (`MORPH` / Ringy `BRIGHT` / Sampler `L.START`/`SIZE`/`DECAY` / Rains `PITCH` / Riftia `SHAPE` / Dryads & Tryads `DRIVE` / Swarmz `SPREAD`) | `0–127` → `0–100%` |
| **23** | Osc `K3` (`HARM` / Ringy `DAMP` / Sampler `L.LEN`/`DENS`/`RATE` / Rains `SCATR` / Riftia `TUNING` / Dryads & Tryads `RATIO` / Swarmz `TUNING`) | `0–127` → `0–100%` |
| **24** | Osc `K4` (`AUX MIX` / Ringy `POS` / Sampler `XFADE`/`CHAOS`/`SPRAY`/`RAND` / Rains `FLOW` / Riftia `DETUNE` / Dryads & Tryads `FILTER` / Swarmz `XMOD`) | `0–127` → `0–100%` |
| **25** | Sampler Instrument / Ringy Model (`SELECT` / `ALGORITHM`) | **Sampler:** `0–N-1` (clamped to active sample bank; `0–8` on the 9-instrument factory bank) · **Ringy:** `0` Modal, `1` Sympath, `2` String, `3` FM Voice |

### Filter (`SEL`)

| CC | Parameter | Mapping |
| --- | --- | --- |
| **74** | Cutoff (`K1`) | `0–127` → **log** `5 Hz – 18,000 Hz` |
| **71** | Resonance (`K2`) | **NOTCH / COMB:** **bipolar** `-100%..+100%` (`0` = `-100%`, `64` = `0%`, `127` = `+100%`) · **LP / BP / HP:** `0–127` → `0–100%` |
| **76** | Drive (`K3`) | `0–127` → `0–100%` |
| **77** | Env Amount (`SELECT`) | **bipolar** `-100%..+100%` (`0` = `-100%`, `64` = `0%`, `127` = `+100%`) |
| **78** | Key Track (`K4`) | `0–127` → `0–100%` |
| **79** | Filter Type (`PRESET`) | `0` LP 12, `1` LP 24, `2` BP 12, `3` HP 12, `4` Notch, `5` Comb *(switching away from Notch/Comb takes `|Reso|`)* |

### Envelope (`ENV`)

| CC | Parameter | Mapping |
| --- | --- | --- |
| **114** | Envelope Mode (`PRESET`) | `0` ADSR, `1` GATE *(vactrol gate with upward V/Oct cutoff modulation; auto-sets CC 77 to `+75%` and pulls cutoff `> 15 kHz` down to `120 Hz` if entering GATE at `0%`)* |
| **73** | Attack / Gate Rise (`K1`) | **ADSR:** log `1 ms – 4.0 s` · **GATE:** log `1 ms – 1.0 s` |
| **75** | Decay / Gate Fall (`K2`) | **ADSR:** log `1 ms – 4.0 s` · **GATE:** log `15 ms – 4.0 s` |
| **70** | Sustain / Gate Hold (`K3`) | `0–127` → `0–100%` |
| **72** | Release / Gate Ring (`K4`) | **ADSR:** log `1 ms – 4.0 s` · **GATE:** `0–100%` vactrol tail/ring |
| **80** | ADSR Curve Shape (`SELECT`) | `0–127` → Exp (`0`) ↔ Linear (`64`) ↔ Log (`127`) *(in GATE mode, `SELECT` edits CC 77 `AMT`)* |
| **5** | Portamento Time (`ALGORITHM` / `KA`) | `0` OFF, `1–127` → **exp** `~5 ms – 1.5 s` glide *(both ADSR and GATE)* |

### LFO (`LFO`)

| CC | Parameter | Mapping |
| --- | --- | --- |
| **1** | Depth (`K4`, Mod Wheel) | `0–127` → `0–100%` *(panel `K4` is bipolar `-100%..+100%` on Triangle/Square/Random)* |
| **81** | Shape (`PRESET`) | `0` Triangle, `1` Square, `2` Warbly *(legacy Turing)*, `3` Warbly, `4` ASR, `5` Steps, `6` Random |
| **82** | Destination (`SELECT`) | `0–43` (see [Modulation Destination Indices](#modulation-destination-indices-cc-82--cc-105-drone)) |
| **83** | `K1` (Context) | **Triangle/Square/Random:** slow-at-noon dual-zone Rate (`0–62` SYNC `1/64..4 BAR`, `63–127` free `0.02–400 Hz`) · **Warbly:** slow-at-noon dual-zone (`0–62` SYNC `1/64..4 BAR`, `63–127` free `8.0 s..15 ms`) · **Steps:** Rate Div `0–6` · **ASR:** Attack `1 ms – 4 s` |
| **84** | `K2` (Context) | **Triangle/Square/Random:** Mode (`0` Free, `1` 1Shot, `2` 1Shot Lg, `3` Trig, `4` Trig Leg; `≥64` = 1Shot) · **Warbly:** Deja Vu `0–100%` · **ASR:** Sustain `0–4 s` · **Steps:** Step Value (`0` = `-100%`, `64` = `0%`, `127` = `+100%`) |
| **85** | `K3` / `ALGORITHM` (`WARBLY`/`STEPS` Length) | **Triangle/Square/Random:** Bipolar Fade (`0` = `-100%`, `64` = `OFF`, `127` = `+100%`) · **Warbly:** Length `1–64` (`ALGORITHM`) · **Steps:** Length `1–16` (`ALGORITHM`) · **ASR:** Release `1 ms – 4 s` |
| **86** | `ALGORITHM` / `K3` (Context) | **Triangle:** Morph `0–127` (`SAW DN ↔ TRI ↔ SAW UP`) · **Square:** Pulse Width `0–127` (`5%–95%`) · **Random:** Smooth `0–127` (`0–100%`) · **Warbly:** Bias (`K3`, `0–127`, `64` = neutral) · **ASR:** Mode (`0` Free, `1` 1Shot, `2` 1Shot Lg, `3` Trig, `4` Trig Leg; `≥64` = 1Shot) · **Steps:** Active edit step `0–15` |

*Rate Divisions (`0–6`, `STEPS` only): `0` = 1/16, `1` = 1/8, `2` = 1/4, `3` = 1/2, `4` = 1 Bar, `5` = 2 Bar, `6` = 4 Bar.*

### FX1 (`FX`)

| CC | Parameter | Mapping |
| --- | --- | --- |
| **87** | FX1 Algorithm (`PRESET`) | `0` Bark (Distort), `1` Cloudy Granular, `2` Cloudy Stretch, `3` Cloudy Looping Delay, `4` Cloudy Spectral, `5` Beady, `6` Ping Pong, `7` Reverb, `8` None *(zero-CPU bypass)*, `9` Tape Delay, `10` Ring Mod *(auto-migrates to Bark Page 2)*, `11` Ringy, `12` Dryads, `13` Tryads, `14` Sap *(clears Freeze; `4` Cloudy Spectral and `11` Ringy are each exclusive to one slot)* |
| **88** | FX1 Mix (`SELECT`) | `0–127` → `0–100%` |
| **89** | FX1 `K1` | `0–127` → `0–100%` |
| **90** | FX1 `K2` | `0–127` → `0–100%` *(Tape Delay Feedback: `0–125%`, `100%` = unity threshold)* |
| **92** | FX1 `K3` | `0–127` → `0–100%` |
| **93** | FX1 `K4` | `0–127` → `0–100%` *(Ping Pong Tone: `<61` LP, `61–66` OPEN, `>66` HP)* |
| **94** | FX1 `ALGORITHM` | **Bark:** Curve (`0` S-Curve, `1` Hard Clip, `2` Foldback, `3` Tri Clip, `4` Shred, `5` Bitcrush, `6` Dryad) · **Reverb/Ping Pong:** Width `0–127` (`MONO–WIDE`) · **Tape Delay:** Tone `0–127` (`LP–WARM–HP`) · **Ringy:** `0` Modal, `1` Sympath, `2` String, `3` FM Voice · **Dryads/Tryads:** Morph `0–127` (15/17 cross-material path) · **Cloudy/Beady:** Pitch `-24..+24 st` (`64` = `0 st`, `40` = `-24 st`, `88` = `+24 st`) · **Sap:** `0` Latex, `1` Wound, `2` Cone, `3` Slice, `4` Burl |
| **95** | FX1 Freeze / Cycle (`FX` re-press / `OCT-`+`OCT+`) | `0–63` OFF, `64–127` ON *(includes Tape Delay lossless Freeze)* |

### FX2 (`HOME`, series/parallel after FX1; defaults to Reverb)

| CC | Parameter | Mapping |
| --- | --- | --- |
| **100** | FX2 Algorithm (`PRESET`) | `0–14` (same table as **CC 87**, default `7` = Reverb; clears Freeze) |
| **91** | FX2 Mix (`SELECT`) | `0–127` → `0–100%` (standard Reverb Send CC; `0` bypasses Reverb/Bark) |
| **96** | FX2 `K1` (Reverb Decay) | `0–127` → `0–100%` |
| **97** | FX2 `K2` (Reverb Lo Damp) | `0–127` → `0–100%` |
| **98** | FX2 `K3` (Reverb Hi Damp) | `0–127` → `0–100%` |
| **99** | FX2 `K4` (Reverb Diffuse) | `0–127` → `0–100%` |
| **101** | FX2 `ALGORITHM` | **Bark:** Curve `0–6` · **Reverb/Ping Pong:** Width `0–127` · **Tape Delay:** Tone `0–127` (`LP–WARM–HP`) · **Ringy:** `0–3` Model · **Dryads/Tryads:** Morph `0–127` · **Cloudy/Beady:** Pitch `-24..+24 st` (`64` = `0 st`) · **Sap:** `0–4` |
| **113** | FX2 Freeze / Cycle (`HOME` re-press / `OCT-`+`OCT+`) | `0–63` OFF, `64–127` ON |

### Arpeggiator, Generative, Drone (`ARP`) & Costeria (`SEQ`)

| CC | Parameter | Mapping |
| --- | --- | --- |
| **102** | Arp Mode (`PRESET`) | `0` Disabled, `1` Arp, `2` Turing, `3` Raintree, `4` Marbly, `5` Drone |
| **103** | Arp `K1` / Costeria `K1` | **Costeria (`SEQ`):** selected colony Rate `0–100%` · **Arp:** Subdiv (`0` 1/4, `1` 1/8, `2` 1/16, `3` 1/8T) · **Turing:** Prob · **Raintree:** Speed · **Marbly:** Gates · **Drone:** slow-at-noon dual-zone Rate (`1/64..4 BAR` / `8.0 s..15 ms`) |
| **104** | Arp `K2` / Costeria `K2` | **Costeria (`SEQ`):** selected colony Growth `0–100%` · **Arp:** Octaves (`1–4`) · **Turing:** Accent · **Raintree:** Centre · **Marbly:** Deja Vu · **Drone:** Deja Vu |
| **105** | Arp `K3` / Drone `SELECT` / Costeria `SELECT` | **Costeria (`SEQ`):** selected colony X Target (`0–43`) · **Arp:** Gate Len · **Turing:** Legato · **Raintree:** Spread · **Marbly:** Bias · **Drone (`SELECT`):** Destination (`0–43`, including `OSC PITCH`, LFO parameters & `FX1/2 FRZ`) |
| **106** | Arp `K4` / Costeria `K4` | **Costeria (`SEQ`):** selected colony Depth `0–100%` · **Arp:** Direction (`0` Up, `1` Down, `2` As Played, `3` Random) · **Turing:** Range (`1–4`) · **Raintree:** Bend · **Marbly:** Spread · **Drone:** Spread |
| **107** | Arp `SELECT` / `ALGORITHM` / Costeria `ALGORITHM` | **Costeria (`SEQ`):** selected colony Y Target (`0–43`; `0` = microtonal `PITCH`) · **Arp (`SELECT`):** Rhythmic Pattern (`0–15`: `STRAIGHT`, `GALLOP`, `OFFBEAT`, `TRESILLO`, `SYNCOP`, `DOTTED`, `PULSE 3`, `CLAVE`, `BOSSA`, `SKIP`, `DOUBLE`, `TRIPLET`, `STUTTER`, `EUCLID 5`, `EUCLID 7`, `EUCLID 11`) · **Turing/Marbly (`SELECT`) & Drone (`ALGORITHM`):** Length (`1–64`) · **Raintree (`ALGORITHM`):** Topology (`0` Broad Oak, `1` Tall Conifer, `2` Weeping Willow, `3` Desert Scrub, `4` Lightning Coral, `5` Asymmetric Bonsai — triggers regrow) |
| **116** | Costeria `K3` (`SLEW`) / Drone `K3` (`BIAS`) | When `SEQ` = `COSTERIA`: selected colony Slew `0–127` (`0–100%`). Otherwise when `ARP` = `DRONE`: Bias `0–127` (`0` = `-100%`, `64` = `0%` neutral, `127` = `+100%`) |

### Sequencer (`SEQ`) & Global (`GLO`)

| CC | Parameter | Mapping |
| --- | --- | --- |
| **108** | Seq Mode (`PRESET`) | `0` Keys *(default)*, `1` Step, `2` Parch *(tape loop)*, `3` Costeria *(bacterial colonies)* |
| **109** | Seq Length (`SELECT`) | `2–64` steps |
| **110** | Seq Rate (`K2`) | `0` 1/16, `1` 1/8, `2` 1/4, `3` 1/2, `4` 1 Bar, `5` 2 Bar, `6` 4 Bar, `7` 8 Bar |
| **111** | Tempo (`GLO`) | `0–127` → `40–294 BPM` (`40 + 2 × value`; e.g., `40` = `120 BPM`) |
| **112** | Voice Mode (`GLO`) | `0` Poly 2-4, `1` Mono, `2` Unison x2, `3` Unison x3 |
| **115** | FX Route (`GLO`) | `0` Series (`FX1 → FX2`), `1` Parallel (`FX1 + FX2`), `2` FX2 Wet |
| **64** | Sustain / Hold (`SEQ KEYS`) | `0–42` `OFF` (momentary), `43–84` `NOTE` (tap to toggle notes, *default*), `85–127` `CHORD` (smart chord hold) |
| **68** | Legato (`GLO LEGATO`) | `0–63` `OFF` (always retrigger envelope), `64–127` `ON` (respect legato in `MONO`/`UNISON` modes, not `POLY 2-4`) |
| **120** | All Sound Off (Panic) | Any value — silences all voices and clears held/latched notes |
| **123** | All Notes Off (Panic) | Any value — silences all voices and clears held/latched notes |

---

## Index Tables

### Oscillator Engine Indices (Program Change & CC 20)

| Index | Engine | Max Poly | Index | Engine | Max Poly |
| ---: | --- | :---: | ---: | --- | :---: |
| `0` | Plaity Virtual Analog | 4 | `16` | Plaity Virtual Analog VCF | 4 |
| `1` | Plaity Waveshaping | 4 | `17` | Plaity Phase Distortion | 4 |
| `2` | Plaity FM | 4 | `18` | Plaity Wave Terrain | 4 |
| `3` | Plaity Grain | 4 | `19` | Plaity String Machine | 3 |
| `4` | Plaity Wavetable | 4 | `20` | Plaity Chiptune | 4 |
| `5` | Plaity String | 3 | `21` | Plaity Six-Op 1 | 3 |
| `6` | Plaity Swarm | 4 | `22` | Plaity Six-Op 2 | 3 |
| `7` | Plaity Modal | 3 | `23` | Plaity Six-Op 3 | 3 |
| `8` | Plaity Additive | 3 | `24` | Sampler | 4 |
| `9` | Plaity Chord | 4 | `25` | Ringy | 3 |
| `10` | Plaity Noise | 4 | `26` | Riftia | 4 |
| `11` | Plaity Particle | 2 | `27` | Rains *(legacy alias `28` → Rains)* | 4 |
| `12` | Plaity Bass Drum | 3 | `29` | Dryads | 3 |
| `13` | Plaity Snare Drum | 3 | `30` | Tryads | 3 |
| `14` | Plaity Hi-Hat | 4 | `31` | Swarmz | 4 |
| `15` | Plaity Speech | 3 | | | |

### Modulation Destination Indices (CC 82 & CC 105 Drone)

| Index | Dest | Index | Dest | Index | Dest | Index | Dest |
| ---: | --- | ---: | --- | ---: | --- | ---: | --- |
| `0` | None | `11` | FX1 K4 | `22` | Env Shape | `33` | Seq Length |
| `1` | `FLT CUT` (Filter Cutoff) | `12` | FX1 Mix (`KS`) | `23` | FX2 Mix (`KS`) | `34` | Seq Rate |
| `2` | Osc K1 | `13` | FX1 Algo (`KA`) | `24` | FX2 K1 (Decay) | `35` | FX2 Algo (`KA`) |
| `3` | Osc K2 | `14` | Filter Reso | `25` | FX2 K2 (Lo Damp) | `36` | LFO K1 |
| `4` | Osc K3 | `15` | Filter Drive | `26` | FX2 K3 (Hi Damp) | `37` | LFO K2 |
| `5` | Osc K4 | `16` | Filter Keytrack | `27` | FX2 K4 (Diffuse) | `38` | LFO K3 |
| `6` | Osc Select (`KS`) | `17` | Filter Env Amt | `28` | Arp K1 | `39` | LFO K4 |
| `7` | Osc Algo (`KA`) | `18` | Env Attack | `29` | Arp K2 | `40` | LFO Algo (`KA`) |
| `8` | FX1 K1 | `19` | Env Decay | `30` | Arp K3 | `41` | FX1 Freeze (`≥0` on) |
| `9` | FX1 K2 | `20` | Env Sustain | `31` | Arp K4 | `42` | FX2 Freeze (`≥0` on) |
| `10` | FX1 K3 | `21` | Env Release | `32` | Arp Select (`KS`) | `43` | `OSC PITCH` (Fine Cents / `±24 ST`) |

---

## Automated Hardware Stress Testing

With an FM-1 connected over USB, you can run automated MIDI parameter sweeps, stress-test every oscillator and FX combination, capture audio (via USB audio or an audio interface), detect dropouts/clipping, compare against baseline recordings, and inspect crash/debug stats using:

```sh
python3 tools/fm1_stress_test.py --help
```
