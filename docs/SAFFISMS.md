# Beyond Crescent 1.0: "Saffisms" — Oscillator & Instrument Research

Living design and preliminary research notebook for **"Saffisms"** — a proposed post-1.0 family of original oscillators, resonators, and hybrid sound-design ideas for **Crescent** (`dr-saff/crescent`).

On the `SEL` screen, these would live under a fourth top-level instrument category alongside `PLAITY`, `RINGY`, and `SAMPLER` (`OSCFAM_SAFFISMS` on `PRESET`, with individual engines selected via `ALGORITHM`).

> **Scope note:** Not every Saffism idea will necessarily end up as a standalone oscillator. During preliminary research for each idea, we evaluate whether it:
> 1. Is **feasible** within FM-1's SRAM, Flash, and dual-core single-precision FPU budgets;
> 2. Can already be **achieved with existing Crescent engines/FX/arps** (and where existing engines fall short);
> 3. Fits best as a **`SEL` oscillator**, an **`FX` processor** (Core 2, stereo), a **Voice + FX pair** (like `RINGY`), an **`ARP` generator**, or a **multi-stage combo**.

---

## Upcoming `dev` Features — One-Line Pitches

Canonical copy for release notes, landing page, manual intros, and launch videos when these `dev` features graduate to stable:

- **Dryads and Tryads:** Overdrive two and three resonators with feedback. Wild and hard to tame, embrace their energy.
- **Coster's Thing:** Sequence via the growth and evolution of bacterial colonies. Life finds a way.
- **Rains:** Shower drops on various materials. From cool drizzle to warm monsoon.
- **Riftia:** Explore additive madness and exotic tuning systems. From the abyss to outer space.
- **Parch:** Record notes and automation with a classic tape workflow. The simplest stories are the best.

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
- **Visual style direction (preferred going forward):** Pure-black (`#000000`) solid-occlusion wireframe — **no colored fills or textures**, minimal color palette, with 3D depth, relief, and interior detail expressed strictly through **softer/darker wire shades** (reference: `RAINS` 5-material circular 3D scenes).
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

#### 3. Candidate Control Mapping (All 6 Knobs: `K1`–`K4` + `SELECT` + free `ALGORITHM`)
Because `RAINS` can live as its own top-level oscillator on `SEL` (like `RINGY`/`SAMPLER`), **`ALGORITHM` (`KA`) is also free**, giving **6 full controls**:
- `K1`: **`TONAL`** — Atonal click/noise ↔ resonant bell/micro-cymbal tonality
- `K2`: **`REL`** — Micro-drop release time (1 ms dry tick → long shimmering jingle tail)
- `K3`: **`SPREAD`** — Per-drop tonality/release/pitch heterogeneity (simultaneous dry clicks + tonal bells)
- `K4`: **`FLOW`** (or **`DENSITY`** if `KA` handles dynamics) — Drop arrival density & cascade/shake energy
- `SELECT` (`KS`):
  - On `OSC_RAINS`: **`WIDTH`** (stereo spread, if stereo voice bus is added) or **`PITCH` / `SCATTER`** (tight MIDI tracking ↔ wide pitch scatter).
  - On `FX_RAINS`: **`MIX`** (consistent with all FX).
- `ALGORITHM` (`KA`) — **Extra 6th knob candidates:**
  1. **`PHYSICS` / `MODE` *(decouples density from motion!)*:** `DRIZZLE` (steady Poisson) · `RAINSTICK` (gravity tilt cascade) · `SHAKER` (rhythmic/envelope frame bursts) · `GUSTS` (swelling wind-chime waves) · `SWARM` (dense sustained cloud) — lets `K4` stay a pure, clean **`DENSITY`** knob!
  2. **`MATERIAL` / `BODY`:** Switches the micro-resonator partial table & transient character (`WOOD/PEBBLE` · `JINGLE BELL` · `MICRO-CYMBAL` · `GLASS CHIME` · `GAMELAN/XENO`) or pitch quantization (`ATONAL` / `CHORD` / `PENTATONIC` / `BELLS`).
  3. On `FX_RAINS`: **`WIDTH` / Exciter mode** (`SHAKE` envelope-triggered vs. `RESONATE` audio-fed vs. `TILT` stereo rainstick sweep).

#### 4. Visual Sketches Explored (`240×154` OLED)
- **Tilted Rainstick / Bell Tube:** Angled translucent cylinder with internal baffle pins; dry pebble ticks vs. blooming mint/gold bell halos, rocking in shaken bursts.
- **Shaken Bell Frame / Sistrum Rack:** 21 hanging pendants across a brass frame (active amber bar = stereo `WIDTH`) morphing per-drop between dry matte seed beads and ringing micro-bells with vertical sustain tails.
- **Dark Pond Ripples & Splashes:** Perspective water plane (X = stereo pan, depth = pitch scatter) contrasting tiny crisp dry splash crowns with slow overlapping concentric bell rings.
- **Open Cascade / Cymbal Canopy:** Minimalist airborne shower of rain needles (`×` dry click sparks) igniting hovering diamond micro-chime stars with glowing vertical trails.

#### 5. Open Questions for Future Design Alignment
1. **Start with `OSC_RAINS`, `FX_RAINS`, or both (like `RINGY`)?** Starting with `FX_RAINS` unlocks true per-drop stereo spread immediately with zero voice-bus changes; starting with `OSC_RAINS` makes it directly playable from keys/arps/Raintree through Crescent's filter & vactrol gate.
2. **Pitch behavior for `OSC_RAINS`:** Should drops track the played MIDI note tightly (pitched bell tree / chromatic chimes), loosely scatter around it, or morph from unpitched/wide scatter at low Tonality to scale/chord-locked bells at high Tonality?
3. **FX excitation model for `FX_RAINS`:** Should incoming audio (a) act as an amplitude/transient "shaker" triggering internal clicks & bells, (b) physically excite the micro-resonators directly (audio-through-micro-bells), or (c) crossfade/switch between both?
4. **Stereo voice bus:** Worth investigating a Beyond-1.0 stereo voice bus for `SAFFISMS` (and panning voices/unison), or keep the synth voice bus mono and put stereo width in FX?

---

## Idea #2: `COSTER'S THING` — Vegetal Growth / Cellular Automata Sequencer-Arp

### Concept
**Coster's Thing** is an **organic sequencer / arpeggiator** driven by the **continuous growth of vegetal bodies** (mycelium, lichen, creeping vines, moss, slime mold, briars) — potentially powered by **cellular automata** (or lightweight morphogenetic / excitable-media rules).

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

## Idea #3: `RIFTIA` — Dissonant / Non-Western Additive Oscillator

### Concept
**`RIFTIA`** is an **additive synthesizer** whose partials are tuned to **dissonant, non-Western, and inharmonic temperament intervals** rather than the standard Western harmonic series ($1, 2, 3, 4\dots$).

- **Core character:** Uncanny, metallic, wooden, vocal-brass, gong-like, glassy, and microtonally alive — morphing across mostly **non-consonant** partial ratio systems (with only the occasional brief consonant sweet spot as the exception).
- **Sound-palette inspiration — 4ms Ensemble Oscillator:** Like the 4ms Ensemble Oscillator's 16-oscillator core, pure sine additive alone can feel polite; adding lightweight **EnOsc-inspired `TWIST`** waveshaping across the 16 partials (asymmetric **Phase-Warp** → **Wavefold** → adjacent-partial **Cross-FM / Feedback**) transforms the non-Western partial cluster from pure glass/organ into lush brassy choirs, woody reeds, liquid metal, and snarling alien bells — all at ~2–3 extra FLOPs/partial and **0 B extra SRAM**.
- **Coarse spectral shaping:** Controls stay close to `PLAITY ADDITIVE` (controlling the number and coarse distribution of partials: centroid, shape/tilt, and bump/cluster structure — mirroring EnOsc's *Warp* spectral windowing).
- **Relative tuning morph:** A dedicated knob morphs continuously across a curated bank of non-Western & inharmonic partial ratio sets.
- **Divergent per-partial detune:** Shifts every partial in a **different direction** (bipolar per-partial offset / organic cross-drift), breaking octave fusion into shimmering *ombak* beating or chaotic opposing pitch shears.
- **Placement:** Top-level **`SEL` oscillator** (alongside `PLAITY`, `RINGY`, `SAMPLER`, freeing `ALGORITHM` for `TWIST`!) — pairs naturally with Crescent's self-oscillating filter, Buchla vactrol `GATE`, `RINGY`, and `CLOUDY` FX.

### Preliminary Research

#### 1. Overlap with Existing Crescent Engines (and Gaps)
| Existing feature | What it already does | Why it doesn't cover this idea |
| --- | --- | --- |
| **`PLAITY ADDITIVE`** | 24 integer harmonics + 8 organ drawbars via Chebyshev recurrence | Strictly locked to integer multiples ($1f_0, 2f_0, 3f_0\dots$); cannot express non-Western intervals, non-octave scales, stretched/compressed spectra, or divergent per-partial detune |
| **`PLAITY MODAL` / `RINGY`** | Exciter-driven inharmonic resonator banks | Percussion/struck resonator response rather than a continuous playable additive oscillator with direct spectral centroid/tilt/bump shaping and controllable temperament tables |
| **`PLAITY FM` / `SIX-OP`** | Inharmonic sidebands via FM ratios | Sideband distribution is rigidly coupled to Bessel functions of carrier/modulator index rather than direct additive partial shaping + divergent detune |

**Takeaway:** A genuinely distinct voice that no existing Plaity/Ringy engine can replicate.

#### 2. DSP & Hardware Feasibility on FM-1
- **Key DSP Constraint vs. `PLAITY ADDITIVE`:** Plaits' `AdditiveEngine` gets 32 harmonics cheaply via Chebyshev recurrence ($\cos(n\theta) = 2\cos\theta\cos((n-1)\theta) - \cos((n-2)\theta)$), which **only works for exact integer harmonics**. Arbitrary non-Western ratios and per-partial divergent detune require **independent phase accumulators** (`uint32_t ph[N]`).
- **Fast & Alias-Free on AC7911B FPU:**
  - `N = 16` independent partials per voice (or `20` partials with a 3-voice poly cap like `RINGY`/`MODAL`), each running a `uint32_t` phase accumulator into a shared 256-entry `float` sine LUT (`1 KiB` Flash, `0 B` SRAM) with linear interpolation + smooth Nyquist rolloff above `0.42 * sr`.
  - Skip silent partials (`amp < 0.002f` or above Nyquist) so focused/high-tilt patches use even less CPU.
  - **SRAM:** ~`300–500 B` per voice — fits effortlessly inside `voice_t.plaits_storage` (`18,432 B`) for **0 B extra static SRAM**.
- **Curated Morphable Tuning Anchors (`TUNING` 0% → 100%, mostly dissonant with one rare consonant oasis):**
  1. `0%` — **Compressed Gourd** ($r_k = (k+1)^{0.76}$: dark, claustrophobic, hollow wood/drum)
  2. `15%` — **Pelog Shadow** (asymmetric Javanese Pelog-inspired ratios: eerie tight clashes & wide gaps)
  3. `30%` — **Slendro Gong** (equidistant 5-tone stretched-octave metallophone shimmer)
  4. `42%` — **Consonant Oasis** *(the rare exception)* — narrow pass through pure harmonic / Just ratios
  5. `56%` — **Bohlen-Pierce** ($3^{k/13}$ tritave non-octave ratios: alien woody clarinet/bell)
  6. `70%` — **Chladni Plate / Bars** (physical circular plate & free-bar modes: `1, 1.59, 2.14, 2.30, 2.65, 2.92…`)
  7. `85%` — **Septimal / Prime Clang** (dense prime & 7/11/13-limit metallic clashes)
  8. `100%` — **Golden Spiral ($\phi$)** (irrational $\phi$-spaced cloud with zero common multiples)
- **Divergent Per-Partial Detune (`DRIFT` / `DETUNE`):**
  - Each partial `k` has a deterministic signed direction vector `dir[k] ∈ [-1, +1]` (alternating + golden-angle-scrambled magnitudes so neighboring partials always shear apart in opposite directions!).
  - Frequency: `f_k = f0 * ratio_k * 2^(detune_amt * dir[k] * max_cents / 1200)`.
  - Optional bipolar mode: negative = frozen opposing detune; positive = slow organic cross-drift (each partial subtly wandering along its own LFO phase like gamelan *ombak*).

#### 3. Control Layout (**6 Knobs: Option 2 + 4ms EnOsc–Inspired `ALGORITHM = TWIST`**)
- `K1` **`CENTR`** — Spectral center / formant focus across the 16 partials
- `K2` **`SHAPE`** — Continuous tilt / bandwidth / partial count sweep (broad 16-partial choir ↔ narrow spire)
- `K3` **`TUNING`** — Continuous non-Western & inharmonic partial ratio morph
- `K4` **`DETUNE`** — Divergent per-partial detune (opposing shifts / *ombak* shimmer → wild pitch shear)
- `SELECT` (`KS`) **`BUMPS`** — 1..6 spectral comb clusters (matches `PLAITY ADDITIVE` muscle memory)
- `ALGORITHM` (`KA`) **`TWIST`** *(4ms Ensemble Oscillator–inspired!)* — Morphs (or selects flavors) across pure glass sines (`0%`) → asymmetric **Phase-Warp** (reedy/vocal warmth, ~2 FLOPs/partial) → **Wavefold** (brassy harmonics via shared sine LUT) → adjacent-partial **Cross-FM / Feedback** (`lut(ph[i] + fm * prev[i-1])`, liquid metal / alien bells, ~2 FLOPs/partial, 0 B extra SRAM).

#### 4. Visual Direction (**Chosen: Dark 3D Calcite Tumor-Chimneys — Seamless Merged Amorphous Lobes**)
Solid pitch-black 3D-occluded silhouettes with directional chiaroscuro rim-lighting (bright ivory/amber lit rim vs. dark shadowed rim), **no grids, waves, or flashy body animations** — pure brooding organic form with crooks, bulges, and fused deformities:
- **True log-frequency X spacing** (`x_k ∝ log2(ratio_k * detune_k)`), **height = partial amplitude**, **opposing lean/crook = `K4 DETUNE`**.
- **Seamless merged amorphous lobes:** Rather than separate pasted circles, asymmetrical bulging lumps / melted-wax burls are sculpted directly into the continuous tube silhouette with tapered fillets and subtle open skin-fold creases.
- **Refinements being compared:** (A) Fused Calcite Lobes, (B) heavier drooping Melted-Wax Burls, (C) Eroded/notched jagged crater rims, and (D) `KA TWIST`–reactive lobe deformation & crater rim heat (ivory → amber → mint).

#### 5. Remaining Open Questions for Future Implementation
1. **`KA TWIST` feel:** Single continuous morph (`0%` Sine → `33%` Phase-Warp → `66%` Wavefold → `100%` Cross-FM) vs. stepped EnOsc-style Twist algorithm selector?
2. **Crater rim style:** Smooth lopsided ovals (A/B/D) vs. jagged notched mineral rims (C), and should `KA TWIST` subtly sculpt lobe lumpiness & rim glow (D)?
3. **Partial count vs. polyphony:** `16` partials × `4` voices vs. `16` partials × `3` voices with heavier per-partial Cross-FM + wavefold?

---

## Idea #4 — `DRYADS`: Coupled Dual Physical Resonators (and Future `TRYADS` 3-Resonator Evolution)

### 1. Concept & Inspirations
**`DRYADS`** (plural — with a planned 3-resonator sibling **`TRYADS`**) pairs **two heterogeneous physical-modeling resonators (`Body A` ↔ `Body B`)** across a nonlinear analog coupling bridge with **strong mutual feedback**, **3-stage asymmetric analog saturation & West-Coast wavefolding**, **in-loop tilt filtering**, and a **2-pole CdS vactrol optocoupler governor** that pushes supercritical feedback into autonomous rhythmic/chaotic breathing cycles.

- **Hardware & Literature Lineage:** Inspired by Meng Qi *Wing Pinger / 2.0* (coupled self-oscillating Twin-T resonators with cross-FM), Rob Hordijk *TwinPeak / Benjolin*, Ciat-Lonbarde *Plumbutter / Cocoquantus*, Make Noise *Strega* (vactrol-sagged delay/filter feedback), SOMA *Lyra-8*, and nonlinear waveguide / self-oscillating feedback literature (McIntyre & Smith, Sanfilippo & Valle, Di Scipio, Mudd).
- **Dual-Mode Architecture:** Implemented from day one as both a playable top-level **`SEL` oscillator (`OSC_DRYAD`, 3-voice poly)** and a true-stereo **`FX1`/`FX2` processor (`FX_DRYAD`, Body A leaning L, Body B leaning R)** that tracks played MIDI notes.

### 2. Continuous 15-Stop Cross-Material Morph (`KA MORPH`: `0% -> 100%`)
A single unified DSP graph (`lib/osc_dryad.h`, `~8.4 KiB` per instance, **0 B extra global SRAM** via `voice_t.plaits_storage` and `fx_slot_t.mem`) gives **Body A** and **Body B** independent material weight vectors (`wA[5]` and `wB[5]`) across 5 core physical materials (`WOOD`, `SKIN`, `METAL`, `REED`, `TWIN-T`), traversing **all 15 unique material pairings** (5 pure pairs + all 10 cross-material hybrids) along a smooth single-step path where only one Dryad morphs at a time:
- `WOOD` → `WOO-SKI` → `SKIN` → `SKI-MET` → `METAL` → `MET-REE` → `REED` → `REE-TWN` → `TWIN-T` → `WOO-TWN` → `WOO-MET` → `TWN-MET` → `TWN-SKI` → `REE-SKI` → `REE-WOO`.
- Closed-bore `REED` crossfades a half-length inverted tap against the full-length tap (eliminating the `0`-gain null during morph transitions), and both waveguides include an in-loop 1-pole DC blocker so asymmetric drive and bow sustain never DC-lock.

### 3. Controls
- **`K1 COUPLE`:** Calibrated full-range mutual feedback (`0..32%` decoupled excited bodies with amplitude-regulated bow/reed sustain in OSC mode & crisp resonant decay in FX mode → `32..74%` wide coupled-feedback sweet spot → `74..100%` supercritical chaos, cross-FM multiphonics & thermal self-ignition).
- **`K2 DRIVE`:** 3-stage analog saturation — asymmetric tube/wavefold in the coupling bridge, unity-normalized in-resonator overdrive + rail-sag pitch pull, and a post-resonator triode + West-Coast wavefolder coloring stage (dramatically audible across the entire `COUPLE` range, including `COUPLE = 0%`).
- **`K3 RATIO`:** Body B / Body A pitch ratio (`0.50×` / `-12 st` → `1.00×` unison → `1.50×` / `+7 st` at noon → `4.00×` / `+24 st`).
- **`K4 FILTER`:** In-loop LP/HP tilt shaper (`0%` dark woody rumble → `50%` open midband → `100%` high screaming Larsen overtones).
- **`KS`:**
  - `OSC_DRYAD` **`CYCLE` (`0..100%`):** Continuous spectrum from steady sustained/coupled resonance (`0..15%`) → organic breathing swells → deep 2-pole CdS vactrol-sag autonomous pulsing cycles (`60..100%`).
  - `FX_DRYAD` **`MIX` (`0..100%`):** Standard dry/wet mix; **`OCT- + OCT+`** toggles autonomous **`CYCLE`** mode (`FX1 FRZ` / `FX2 FRZ` LFO-modulatable).
- **`KA MORPH` (`0..100%`):** Continuous 15-stop cross-material pairing (`WOOD` through `REE-WOO`), morphing Body A and Body B independently in both DSP and visuals.

### 4. Visuals (`V1C`, Shipped)
Warhammer-Battle-inspired living-timber **Dryads** (`W1` Sapling-Fury on left = Body A, `W2` Branchwraith Aspect on right = Body B) locked in `±66°` high-angle 3/4 eye contact, rendered strictly in the standing **pure-black `#000000` solid-occlusion wireframe + softer darker relief-wire** aesthetic (zero colored fills or textures, zero idle breathing). Each Dryad independently reflects its own material (`matA` vs `matB`), shifts expression (`NEUTRAL → FROWNING → SHOUTING`) with a central Star-Corona burst at high `COUPLE`/`DRIVE`, and sits inside a 3D painter-split circular magic wave driven by `CYCLE` and `FILTER`.

### 5. Future Evolution: `TRYADS`
A planned **3-resonator** coupled network (`Body A ↔ Body B ↔ Body C` with triangular/ring feedback topology and 3-way pitch ratios) building directly on the `DRYADS` engine.

---

## Future Saffisms (Placeholder)

*(Add additional ideas below as they emerge, using the same structure: Concept, Proposed Controls, Overlap with Existing Engines, DSP/Hardware Feasibility, and Open Questions.)*



