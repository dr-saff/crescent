# Beyond Crescent 1.0: "Saffisms" — Oscillator & Instrument Research

Living design and preliminary research notebook for **"Saffisms"** — a proposed post-1.0 family of original oscillators, resonators, and hybrid sound-design ideas for **Crescent** (`dr-saff/crescent`).

On the `SEL` screen, these would live under a fourth top-level instrument category alongside `PLAITY`, `RINGY`, and `SAMPLER` (`OSCFAM_SAFFISMS` on `PRESET`, with individual engines selected via `ALGORITHM`).

> **Scope note:** Not every Saffism idea will necessarily end up as a standalone oscillator. During preliminary research for each idea, we evaluate whether it:
> 1. Is **feasible** within FM-1's SRAM, Flash, and dual-core single-precision FPU budgets;
> 2. Can already be **achieved with existing Crescent engines/FX/arps** (and where existing engines fall short);
> 3. Fits best as a **`SEL` oscillator**, an **`FX` processor** (Core 2, stereo), a **Voice + FX pair** (like `RINGY`), an **`ARP` generator**, or a **multi-stage combo**.

---

## Hardware & Architecture Reference (Quick Constraints)

- **MCU / DSP:** AC7911B dual-core 32-bit, single-precision FPU only (zero `double`, zero 64-bit mul beside load).
- **Zero-extra-SRAM reuse patterns already proven in Crescent:**
  - **Voice (`SEL`):** Each of the 4 `voice_t` structs owns `plaits_storage` (`PLAITS_VOICE_BYTES = 18,432 B`), reused via placement-new / re-init on engine switch (as done for `OSC_RINGS`, capped at 3 voices via `voice_max_poly()`).
  - **FX (`FX1` / `FX2` on Core 2):** Each `fx_slot_t` owns `mem.grain_buf` (`96,000 B`), reused across granular, tape delay, Cloudy, and `FX_RINGS`.
- **Voice bus vs. FX bus stereo asymmetry (important!):**
  - `voice_render_range()` (`crescent/voice.c`) sums all voices through mono per-voice `filter_multi_t` and `envelope_adsr_t` into a **mono** `fx_dry` buffer (`crescent/app.c`).
  - **True stereo** currently starts inside Core 2's `fx_process_block()` (`crescent/fx.c`). Any Saffism that needs native stereo panning/spread must either (a) realize stereo in a companion `FX` slot (like `FX_RINGS`), or (b) motivate a Beyond-1.0 stereo voice-bus upgrade.
- **Control surface per screen:** 4 always-visible performance dials (`K1`–`K4`) + hidden `SELECT` (`KS`) and `ALGORITHM` (`KA`), with LFO modulation support.
- **Backward compatibility:** Append new `OSC_*` enums after `OSC_RINGS` before `N_OSC` (and new `FX_*` after `FX_RINGS` before `N_FX`); append any new `patch_t` fields with a new `PATCH_SIZE_V*` version and TLV tags in `crescent/preset.h`.

---

## Idea #1: `RAINS` — Hybrid Rainstick / Micro-Percussion / Bell Swarm

### Concept
A hybrid **swarm, noise, and harmonic / resonant / lightweight physical model** of many small colliding voices:

- **Atonal extreme (Rainstick):** A cascading stream of dry, noisy, atonal micro-clicks and woody/pebble impulses tumbling down a rainstick.
- **Tonal extreme (Jingle Bells / Bell Tree / Frame Shakers):** As individual drop release and tonality increase, the clicks blossom into jingle bells, sleigh bells, sistrum, ghungroo, or large frames of tiny bells and micro-cymbals shaken together.
- **Per-drop heterogeneity:** Different simultaneous drops can sit at different points on the atonal ↔ tonal and short ↔ long continuum (e.g., dry rainstick clicks mixed concurrently with ringing micro-bells).
- **Spatial & dynamic life:** Stereo spread and dynamic distribution (steady drizzle vs. gravity cascades vs. shaken bursts).
- **Voice + FX duality:** Like Mutable Instruments Rings (`OSC_RINGS` + `FX_RINGS`), `RAINS` could also operate as a stereo **FX** where incoming audio shakes/excites or feeds the micro-voice cloud.

### Proposed Controls
- **Tonality** of the raindrops (atonal noise clicks → woody pings → metallic/harmonic tiny bells & micro-cymbals)
- **Release** of the raindrops (1–3 ms ticks → medium rattles → long shimmering jingle tails)
- **Spread** of tonality & release (uniform drops → wide per-drop variation so tonal and atonal drops coexist at once, plus micro-pitch scatter)
- **Dynamic distribution** (arrival/burst profile & velocity variance: sparse trickle → rainstick gravity cascades → shaken-frame bursts)
- **Stereo spread** (mono center → wide per-drop L/R placement and stereo sweep/tilt)

### Preliminary Research

#### 1. Overlap with Existing Crescent Engines (and Gaps)
| Existing feature | What it already does | Why it doesn't cover `RAINS` |
| --- | --- | --- |
| **`PLAITY PARTICLE`** | Poisson dust impulses into 3 resonant bandpass filters + diffuser | Only 3 filters/voice; uniform Q across all particles (no per-drop tonality/release spread); bandpass pings lack multi-partial bell sparkle; no rainstick cascade / shake dynamics; mono on voice bus |
| **`PLAITY SWARM`** | 8 detuned saw/sine voices | Continuous pitched swarm, not discrete stochastic clicks/impacts |
| **`PLAITY MODAL` / `RINGY`** | Rich modal resonator bank (`FX_RINGS` is stereo) | Models a single struck resonator body rather than dozens of independent tiny micro-voices with independent triggers, decays, tonality, and pan positions |
| **`ARP → RAINTREE`** | Stochastic branching cascades (`WEEPING WILLOW`, `LIGHTNING`, etc.) | Drives Crescent's 3–4 macro synth voices (`POLY = 4`), not a dense micro-cloud of 16–32+ simultaneous tiny impacts |

**Takeaway:** Existing engines cannot convincingly morph from an atonal rainstick to a heterogeneous stereo frame of shaken jingle bells. A dedicated `RAINS` DSP engine is well-justified.

#### 2. DSP & Hardware Feasibility on FM-1
- **RAM:** **0 B extra static SRAM** in both placements — fits easily inside `voice_t.plaits_storage` (`18,432 B`) for `OSC_RAINS` and inside `fx_slot_t.mem.grain_buf` (`96,000 B`) for `FX_RAINS`.
- **CPU (Lightweight Micro-Voice Model):**
  - Model each active drop as a **coupled-form / magic-circle damped sinusoid pair** (1–2 inharmonic partials, e.g., bell ratio ~`2.41×` or `2.76×`) plus a **1–3 ms high-passed noise/impulse transient** (click exciter).
  - Per-sample cost per active drop: ~8–14 FLOPs (no trig or `exp` per sample — rotation & decay coefficients computed once at drop spawn).
  - A pool of **16–24 active drops** costs roughly the same CPU as a single `PLAITY MODAL` or `RINGY` voice — very comfortable on Core 1 (3-voice cap or shared-pool cloud) or Core 2 (FX slot).
  - **Per-drop Tonality & Spread:** On each drop spawn, draw `t_i = clamp(tonality + rand * spread)` and `r_i = clamp(release + rand * spread)`. Low `t_i` gives mostly short filtered click + heavily damped body; high `t_i` shifts energy into the 2-partial resonant bell/cymbal modes with `r_i`-scaled decay.
  - **Dynamic Distribution:** Modulate the stochastic Poisson spawn rate and drop velocity with a low-frequency cascade/shake generator (steady trickle → gravity-tilting surges → clustered shake bursts triggered on note-on or envelope).
- **Stereo Spread (Key Architectural Decision):**
  - Because `voice_render_range()` and `filter_multi_t` are **mono**, native per-drop stereo panning is **free in `FX_RAINS`** (Core 2 already outputs stereo L/R), whereas `OSC_RAINS` would output mono unless either:
    1. `OSC_RAINS` focuses on Tonality / Release / Spread / Dynamics + Pitch/Harmony (mono into Crescent's filter & drive, pairing naturally with stereo FX), while **`FX_RAINS`** delivers full per-drop stereo spread & tilt; **or**
    2. Crescent adds a lightweight **stereo voice bus** option beyond 1.0 (adds stereo `fx_dry` scratch RAM and changes `fx_process_block()` input from mono to stereo).
- **Polyphony vs. Shared Cloud:**
  - Rather than running 4×16 = 64 independent drops across 4 voices, `OSC_RAINS` could either cap at 3 voices × 8 drops (= 24 max) **or** use a single shared 24–32 drop pool whose spawned drops sample pitches from all currently held chord notes (giving denser, more organic rainstick/bell clouds at lower CPU).

#### 3. Candidate Control Mapping (Crescent `K1`–`K4` + `SELECT`)
- `K1`: **`TONAL`** — Atonal click/noise ↔ resonant bell/micro-cymbal tonality
- `K2`: **`REL`** — Micro-drop release time (1 ms dry tick → long shimmering jingle tail)
- `K3`: **`SPREAD`** — Per-drop tonality/release/pitch heterogeneity (simultaneous dry clicks + tonal bells)
- `K4`: **`FLOW`** (or **`DYN`**) — Density & dynamic distribution (sparse drizzle → rainstick cascade → shaken bursts)
- `SELECT` (`KS`):
  - On `FX_RAINS`: **`MIX`** (consistent with all FX), with **`ALGORITHM`** (`KA`) picking **`WIDTH` / stereo mode** (or exciter mode: `SHAKE` envelope-triggered vs. `RESONATE` audio-fed vs. `TILT` stereo rainstick sweep).
  - On `OSC_RAINS`: **`SCALE` / `HARM`** (harmonic vs. inharmonic bell ratios, or stereo spread if stereo voice bus is introduced).

#### 4. Open Questions for Future Design Alignment
1. **Start with `OSC_RAINS`, `FX_RAINS`, or both (like `RINGY`)?** Starting with `FX_RAINS` unlocks true per-drop stereo spread immediately with zero voice-bus changes; starting with `OSC_RAINS` makes it directly playable from keys/arps/Raintree through Crescent's filter & vactrol gate.
2. **Pitch behavior for `OSC_RAINS`:** Should drops track the played MIDI note tightly (pitched bell tree / chromatic chimes), loosely scatter around it, or morph from unpitched/wide scatter at low Tonality to scale/chord-locked bells at high Tonality?
3. **FX excitation model for `FX_RAINS`:** Should incoming audio (a) act as an amplitude/transient "shaker" triggering internal clicks & bells, (b) physically excite the micro-resonators directly (audio-through-micro-bells), or (c) crossfade/switch between both?
4. **Stereo voice bus:** Worth investigating a Beyond-1.0 stereo voice bus for `SAFFISMS` (and panning voices/unison), or keep the synth voice bus mono and put stereo width in FX?

---

## Idea #2: `COSTER'S DREAM` — Vegetal Growth / Cellular Automata Sequencer-Arp

### Concept
**Coster's Dream** is an **organic sequencer / arpeggiator** driven by the **continuous growth of vegetal bodies** (mycelium, lichen, creeping vines, moss, slime mold, briars) — potentially powered by **cellular automata** (or lightweight morphogenetic / excitable-media rules).

- **Character:** **Dissonant and wild by nature** — unapologetically feral, non-diatonic / microtonal, prone to clashing polyphonic clusters, tangled blooms, crowding, die-back, and runaway bursts rather than polite melodic arpeggios.
- **Likely placement:** An **`ARP` screen** mode (alongside `ARP`, `TURING`, `RAINTREE`, `MARBLY`, `DRONE`) — a prime example of a Saffism that belongs in the sequencer/arp layer rather than (or in addition to) `SEL`.

### Preliminary Research

#### 1. Overlap with Existing Crescent Engines (and Gaps)
| Existing feature | What it already does | Why it doesn't cover this idea |
| --- | --- | --- |
| **`ARP → RAINTREE`** | Grows a space-colonization branching tree (`rt_branches[160]`) and strikes branches with optional microtonal `BEND` | Tree geometry is **static** once grown; strikes stay largely anchored to held chord pitches and polite tree traversals rather than living, mutating, dissonant overgrowth |
| **`ARP → TURING` / `MARBLY`** | 1D mutating shift register & Deja Vu Beta-distribution wheel | 1D, monophonic, rhythmically grid-bound, and diatonic to the held note pool |

**Takeaway:** Clearly distinct from `RAINTREE` — where `RAINTREE` is a static tree struck by rain, this is a **living, continuously mutating vegetal organism** whose frontier growth, collisions, and decay directly generate wild, dissonant polyphony.

#### 2. Hardware & DSP Feasibility on FM-1
- **SRAM:** Very cheap. A 2D cellular grid (e.g. `16×16` to `32×24` cells at 1 byte/cell = `256–768 B`, or bit-packed `<128 B`) fits easily in `arp_t` — or can even **union** with `rt_branches[160]` (~5.8 KiB) if mutually exclusive `ARP` workspaces are shared (**0 B extra static SRAM**).
- **CPU:** Stepping a 256–768 cell CA / excitable-medium rule once per musical subdivision or organic tick takes only microseconds on Core 1 (negligible audio CPU).
- **Existing voice hooks:** `voice_note_on_bend(voices, note, cents, vel, now_ms)` already supports arbitrary per-note **microtonal cents**, velocity, and `voice_set_accent()` across up to `POLY = 4` simultaneous voices — ready-made for wild, clashing microtonal clusters.
- **Candidate growth algorithms:**
  - **Excitable / 3-state CA (Brian's Brain, Greenberg-Hastings, cyclic CA):** Never stalls statically; produces spiraling, colliding wave fronts where cell births/collisions trigger notes and local density drives microtonal clash & accent.
  - **Nutrient-depleting vegetal / fungal growth (mycelium / lichen / vine tips):** Held keys drop "spores" or nutrients; tendrils fork, crowd, choke, and rot back, naturally producing boom-and-bust phrases and wild tangled chords.
- **Visuals (240×240 TFT):** Strong match for Crescent's minimal palette — living pixel-crisp cellular blooms / creeping tendrils spreading across the screen, with active sporing frontier cells flashing mint/yellow as they fire notes.

#### 3. Rough Candidate Controls (TBD)
- `ALGORITHM`: Growth species / CA rule set (e.g. *Mycelium*, *Lichen*, *Briar*, *Slime Mold*, *Overgrowth*)
- `K1`: **GROWTH / RATE** (generation speed / sprawl tempo)
- `K2`: **WILD / CLASH** (held-note pull → chromatic/microtonal drift & dissonant interval spread)
- `K3`: **MUTATE / SPORE** (spontaneous sprouting, branching aggression, rule chaos)
- `K4`: **ROT / LIFESPAN** (cell decay, gate length, staccato thorns vs. tangled sustained clusters)
- `SELECT`: **RESEED / OCTAVES** (or colony density / pitch field span)

#### 4. Open Questions for Future Design Alignment
1. **Pitch anchoring vs. wildness:** How much should held keys constrain pitch (e.g. spores centered on held notes that mutate outward into minor-2nds/tritones/microtones) vs. letting the organism roam completely free?
2. **Lifecycle:** Self-sustaining excitable waves that evolve forever while notes are held, or boom-and-bust bloom/rot cycles that re-spore on fresh keypresses?
3. **Pure `ARP` or also a modulator:** Should colony biomass / frontier energy also double as a wild organic modulation source (like `DRONE` or an `LFO` shape)?

---

## Future Saffisms (Placeholder)

*(Add additional ideas below as they emerge, using the same structure: Concept, Proposed Controls, Overlap with Existing Engines, DSP/Hardware Feasibility, and Open Questions.)*

