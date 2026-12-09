# Future Firmware Concept: Single Organic System / DNA-Mix Synth

Preliminary concept note for a **completely new FM-1 firmware** (separate from Crescent's OP-1/Elektron modal architecture), built on `fm1-base` / `felucca-bsp`.

---

## Core Vision

Instead of separating the synthesizer into discrete components and modal screens (`OSC`, `FILTER`, `ENV`, `SEQ`, `LFO`, `FX`), the entire instrument and UI present as **one unified, living organic system**:

- **Components as DNA:** Sound-making, filtering, sequencing, and shaping traits are treated as **DNA strands** dropped into the mix, altering the *entire organism* as a whole.
- **No untangling:** Once traits are mixed, they fuse — there is no separate oscillator page or filter page to dissect independently.
- **Emergent, mutating controls:** Each DNA combination produces its own bespoke set of performance controls on the FM-1's knobs (`K1`–`K4`, `SELECT`, `ALGORITHM`). A different combination yields a different control set, and **mutating** a combination mutates the controls, couplings, and organism behavior together.
- **Unified organic UI:** The 240×240 display renders the living organism itself (reflecting its active genome, mutations, and live energy) rather than traditional oscilloscope/ADSR/filter-curve panes.

---

## Candidate Architectural Approaches

### Option A — Pre-Computed Combinatorial Matrix (Curated & Predictable)
Start with a small, bounded gene pool (e.g., a handful of oscillator, filter/resonator, envelope, and sequencer genes) and **pre-compute** how their combinations behave:

- An offline build/design tool (or curated table) maps each valid DNA combination to a concrete DSP patch topology, macro-control layout (`K1`–`K4` multi-parameter curves & labels), and visual phenotype.
- **Pros:**
  - Deterministic FM-1 CPU and SRAM budgets (zero runtime graph-compilation cost).
  - Every reachable organism can be tuned/validated for musicality and stability (no silent duds or runaway feedback).
  - Clean, intentional control names and tactile knob scaling per combination.
- **Cons:**
  - Combinatorial growth if the DNA pool expands (though limiting active strands to 2–3 simultaneous genes keeps the table compact).
  - Less open-ended surprise during mutation compared to a runtime-emergent engine.

### Option B — Dynamic Runtime-Emergent Organism (True Genetic Synthesis)
Represent the organism as a compact **runtime genome** (gene vector + routing/feedback matrix + knob-to-gene coupling weights) that synthesizes both the audio graph and the control surface dynamically:

- Dropping a DNA strand or triggering a **mutation** perturbs the internal DSP graph/couplings *and* mutates which internal axes each physical knob drives (with procedural/trait-derived labels or purely organic visual feedback).
- **Pros:**
  - Effectively unbounded variety, continuous mutation, and potential breeding/crossover between organisms.
  - Tiny serialization footprint (a whole organism is just a short DNA seed/genome string).
- **Cons (FM-1 Resource Challenges):**
  - Harder to guarantee real-time CPU headroom on AC7911B without a strict fixed-cost evaluation budget.
  - Needs built-in safety rails (per-node soft-limiting, DC blocking, energy normalization) so wild mutations stay playable rather than silent or exploding.
  - Making mutated controls feel legible and responsive on 4 knobs without traditional labels requires careful UX/visual design.

### Option C — Hybrid "Fixed-Budget Super-Organism" (Possible Sweet Spot)
Run a fixed-CPU DSP chassis of lightweight primitive organs (exciters, oscillators, coupled filters/resonators, short delay/feedback cells, organic clock/sequencer) whose **wiring weights, cross-modulations, and knob coupling matrices** are derived dynamically from dropped DNA strands — anchored by pre-curated DNA archetypes so mutations always evolve from rich musical territory.

---

## Open Questions for Future Exploration

1. **Interaction model for dropping DNA & mutating:** How do FM-1's panel buttons (`HOME`, `SEQ`, `ARP`, `SEL`, `ENV`, `EDIT`, `LFO`, `FX`, `GLO`, `REC`, `PLAY`, `SAVE`) map when screens no longer exist — e.g., dedicated DNA-drop slots, mutate/breed buttons, freeze/lock-a-gene, history/undo lineage?
2. **Control legibility:** Should mutated controls have generated/symbolic names, purely visual/organic feedback on the 240×240 screen (seeing which part of the organism reacts as you turn a knob), or both?
3. **Starting gene pool size:** What minimal set of DNA strands (e.g., 3–4 each of tonal, resonant/filter, temporal/sequencer, and wild/modulation genes) makes the smallest compelling prototype?
4. **Relationship to Crescent:** Keep completely separate as a sibling `fm1-base` firmware sharing only platform/DSP building blocks?
