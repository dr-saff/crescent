# Crescent Marbly Sequencer — Design Decisions

This document records the design decisions, tradeoffs, and revisit candidates for Crescent's **MARBLY** sub-mode (`ARP_MARBLES`, an FM-1 homage inspired by Mutable Instruments Marbles) and the accompanying keyboard smart-hold fixes.

---

## 1. Scope & Reduction from Eurorack Marbles

Mutable Instruments Marbles has 3 gate outputs (`t1/t2/t3`), 3 X CV outputs (`X1/X2/X3`), a Y smooth random output, 7 knobs, and 7 mode buttons. Crescent's `ARP` screen has **5 encoders** (`SELECT`, `K1`–`K4`; `PRESET` picks the ARP sub-mode) plus a **240×240 LCD**.

- **Single mono gate + pitch output**: Dropped `t2/t3`, `X2/X3`, and the entire `Y` generator. `MARBLY` (`ARP_MARBLES`) is strictly **monophonic** — each new trigger sends `voice_note_off` for `arp.sounding_note` before `voice_note_on` for the next note.
- **No external CV processing, slew/lag (`STEPS`), or scale recording**: Pitch quantization always uses the **held/latched keyboard notes** directly, matching `TURING` and `ARP`.
- **Freestanding C99 reimplementation (`lib/marbles_seq.h`)**: Informed by reading `third_party/vendor/mutable-instruments/marbles/random/{random_sequence,distributions}.h`, implemented cleanly in pure C99 using `fastmath.h` with zero lookup tables and minimal RAM/stack footprint.

---

## 2. Control Mapping

| Control | Parameter | Range / Default | Behavior |
|---|---|---|---|
| `PRESET` | ARP Sub-mode | `DISABLED / ARP / TURING / RAINTREE / MARBLY / DRONE` | Selects `MARBLY` (5th slot) |
| `SELECT` | `LENGTH` | `1..16` (default `8`) | Active loop length for both `gate_seq` and `note_seq` |
| `K1` | `GATES` | `0%..100%` (default `50%`) | Metric-locked Clusters density + granularity (reshape only) |
| `K2` | `DEJA VU` | `0%..100%` (default `50%` = `LOCK`) | `0%..46%` mutate ← `46%..54%` locked notch → `54%..100%` shuffle |
| `K3` | `SPREAD` | `0%..100%` (default `50%`) | Beta distribution shape + vertical/octave span up to `±2` oct (reshape only) |
| `K4` | `BIAS` | `0%..100%` (default `50%`) | Distribution skew / transposition from `-2` oct to `+2` oct (reshape only) |

### Key Decisions Made Here
- **No "wiggle to reseed" on `K1`, `K3`, `K4`**: Initially considered reseeding on knob movement so everything stayed locked at rest. Rejected in favor of dedicating `K2` to `DEJA VU`, so `K1`, `K3`, and `K4` are strictly **non-destructive reshapers** — you can lock a riff and sweep rhythmic density (`K1`), spread (`K3`), and register/transposition (`K4`) live without destroying the sequence.
- **Alternatives considered for `K2` (revisit candidates)**:
  - Decoupling gate granularity (`K1`) from gate density (`K2`) — would allow sparse 16th syncopation and dense slow pulses, at the cost of losing `DEJA VU` evolution/shuffling.
  - `JITTER` (Marbles timing swing/humanization/drunk clock) — not currently exposed.
  - `GATE LENGTH` — currently derived automatically from `K1` and subdivision count (`~1.6` steps coarse legato down to `0.65` steps for single hits, `0.55 / subdiv` for bursts).

---

## 3. Gate Algorithm (`K1` — Metric-Locked Clusters)

Evaluated Marbles' three primary `t`-section models for a single gate output:
1. **Complementary Bernoulli (Coin Toss)**: Only varies probability on a fixed grid — no coarse-to-fine granularity gradient.
2. **Drum / Grids-style Markov (`DRUMS`)**: Tuned for two alternating percussion channels; awkward as a single melodic gate stream.
3. **Random Ratio Divider/Multiplier (`CLUSTERS`)**: Best match for coarse/sparse ↔ fine/dense, *except* unquantized divisions (`/3`, `/4`) cause a `length`-step loop's total bar duration to drift.

**Chosen design (`marbles_step_subdiv` in `lib/marbles_seq.h`)**:
- Fixed **1/8-note base step** (`0.5 * 60 / tempo_bpm * 44100` samples), keeping `LENGTH = 1..16` rhythmically anchored to global tempo and visualizable on a fixed step grid.
- Each step stores one uniform `g ∈ [0, 1)` in `gate_seq.loop[16]`. A second uncorrelated uniform `g_sub` is hashed deterministically from `g` for subdivision selection (no extra buffer storage).
- **Metric tiers** produce genuine coarse-to-fine progression as `K1` rises:
  - **Step 0 (downbeat anchor)**: `p = 0.75..0.98` so `K1 = 0%` stays sparsely alive on short loops rather than going silent.
  - **Tier 0 (`step % 4 == 0`, half-note beats)**: active from `K1 = 0%` (`p = 0.38 → 0.97`).
  - **Tier 1 (`step % 2 == 0`, quarter-note beats)**: fades in from `K1 = 12% → 47%`.
  - **Tier 2 (odd 8th-note offbeats)**: fades in from `K1 = 30% → 65%`.
- **Cluster subdivisions (`×2`, `×3`, `×4`)** ramp in monotonically when a step fires:
  - `×2` (16th doubles) from `K1 = 46%`, `×3` (triplets) from `K1 = 64%`, `×4` (32nd bursts) from `K1 = 76%`.
- **Monotonicity**: For any fixed `g`, turning `K1` up strictly adds hits and subdivisions (`0 → 1 → 2 → 3 → 4`) without scrambling the underlying locked groove.

---

## 4. Deja Vu & Polymetric Note Stepping (`K2`)

- **Two `marbles_rseq_t` loops** (`gate_seq` and `note_seq`), both 16-slot circular buffers sharing `length` and `deja_vu`.
- **The metric position is its own counter (`marbles_t.beat`)**, +1 every base step. Deja Vu moves `gate_seq`'s playback
  index (a mutation resets it to `length - 1`, a shuffle jumps it), so feeding that index to the metric tiers broke them:
  at `DEJA VU = 0%` every step mutated, the index sat on `length - 1` (an offbeat for even lengths) and Marbles went
  silent below `GATES = 30%`. Deja Vu now changes which gate values play, never where the beat is. The screen draws, per
  beat, the gate value last played there (`viz_g`), as it already did for the notes (`viz_u`).
- **Virtual locked notch**: `deja_vu ∈ [0.455, 0.545]` (46%..54% with a rounding margin: two detents each side of centre) snaps mutation/shuffle probability `p = 0` and displays `LOCK` under `K2` (~4 encoder detents wide at `0.02` step).
  - Below `0.46`: quadratic mutation probability `p = ((0.46 - dv) / 0.46)^2`; writes a fresh uniform to `loop[write_head]`, advances `write_head`, sets `step = length - 1`.
  - Above `0.54`: quadratic shuffle probability `p = ((dv - 0.54) / 0.46)^2`; jumps `step` randomly within `0..length - 1`.
- **Polymetric note advance**: `note_seq` advances **on every fired gate/sub-pulse**, not every clock step. When the number of fired gates `G` per `length`-step cycle does not divide `length`, the melody shifts phase across the rhythm on each repetition (classic Marbles behavior).
  - *Revisit candidate*: If strictly static bar-locked melodies are ever preferred over polymetric drift, either advance `note_seq` per clock step or reset `note_seq.step` when `gate_seq.step == 0`.

---

## 5. Pitch Shaping & Keyboard Pitch Pool (`K3` Spread, `K4` Bias)

- **Closed-form Beta-like inverse CDF (`marbles_shape`)**: Replaces Marbles' ~60 KiB precomputed inverse-CDF tables with a symmetric analytical curve using `fm_exp2f` and `fm_powf`:
  - Splits `u` at `m = 1 - bias` so probability mass above `bias` equals `bias` (giving exact `Bernoulli(bias)` bimodal extremes at `spread = 1.0`).
  - Exponent `k = 2^((0.5 - spread) * 6.0)` smoothly morphs unimodal bell (`spread < 0.5`) → uniform (`spread = 0.5`) → bimodal U-shape (`spread > 0.5`).
  - Maximum excursion around `bias` is enveloped linearly by `spread` (`s_fade = spread`), so `spread = 0%` collapses to `bias`, `spread = 50%` spans the middle half (`±1` octave), and `spread = 100%` reaches the full `±2` octave extremes.
- **Expanded keyboard pitch pool (`marbles_pick_note`)**:
  - Repeats all held keyboard notes across `[-2, -1, 0, +1, +2]` octaves into a 128-bit MIDI bitset (`uint32_t bits[4]`, 16 bytes of stack), restricted to `[12, 115]` (with `[0, 127]` fallback).
  - Automatically deduplicates overlapping octaves (e.g., holding C4 + C5 won't double-weight C5) and guarantees strict ascending pitch order strictly within the played pitch classes. Even a single held key yields a 5-octave pitch pool.

---

## 6. Screen Visualization (`draw_marbles` in `crescent/app.c`)

- **Minimalist "tiny marbles" plot** — no step boxes or sidebars; `GATES`, `DEJA VU`, `SPREAD`, `BIAS`, and `LENGTH` are read directly from the constellation:
  - **5×5 3D-shaded spheres**: Rounded 5×5 dot with a top-left `CR_WHITE` specular pixel and a bottom-right shadow rim (`CR_YELLOW_DIM` for idle marbles, `CR_GREEN_DIM` for the `CR_GREEN` active playhead marble).
  - **Tight length-proportional X axis**: Fixed `12 px` per step centered around `x = 120`, with a matching `C_LINE` center horizon. Short loops stay compact in the center; only `LENGTH = 16` uses the full horizontal span (`x = 24..216`). Cluster sub-pulses divide their step slot horizontally.
  - **Spread-proportional, keyboard-invariant Y axis**: Plotted directly from `marbles_shape(viz_u[s][sub], spread, bias)` rather than absolute MIDI pitch — marbles never jump when keyboard notes change, group tightly near center/bias at low spread, and only reach the top/bottom edges at `SPREAD = 100%`.
  - **Calm sweep updates (`viz_u[16][4]`)**: Each marble keeps its displayed `u` static until the green playhead fires that `(step, sub)` slot. When `G` divides `length`, marbles remain 100% static; when polymetric, only the single active marble shifts as the playhead passes it (avoiding whole-row jumps at step 0).

---

## 7. Smart Hold & Keyboard Note-Holding Bug Fixes

Fixed three interacting bugs that previously capped held chords at 3 notes (and sometimes left only 1–2 usable slots):

1. **Decoupled pitch pool from voice polyphony**: Replaced `POLY` (`3`) with `ARP_MAX_HELD` (`27`, matching `NKEYS`) on both `arp_t.held[]` and `seq_t.chord_notes[]`.
2. **Separated physical/input note state from latched pool**: Added `arp_t.phys[ARP_MAX_HELD]` and `phys_n` alongside `held[]`/`held_n`. Smart hold is now **ON by default** for `ARP`, `TURING`, and `MARBLES` (toggleable via `SELECT` in `ARP` and `K4` in `TURING`, always active in `MARBLES`, momentary in `RAINTREE`). Overlapping presses accumulate up to 27 notes and stay latched on release; the first press after `phys_n == 0` cleanly replaces the latched set. Works identically for both physical keys and MIDI input.
3. **Fixed stale `phys_keys` in `app.c` & `seq.c`**: `input()` now processes falling key edges before rising edges using an incrementally updated `live_keys` bitmask (instead of passing stale previous-frame `ui_keys`), and `seq_key_event` cleanly replaces latched `chord_notes[]` on a fresh press after all keys were up (and releases them on `chord_hold` toggle-off or panic).
4. **Bonus fix**: Moved `TURING`'s `PROB` dial in `draw_arp_screen` from column `1` to column `0` to match `EN_K1`.
