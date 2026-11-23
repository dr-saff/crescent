# Raintree: Space-Colonization MIDI Arpeggiator Specification

**Raintree** is an organic, stochastic MIDI arpeggiator inspired by Dillon Bastan’s *Tree Tone* (from the *Inspired by Nature* Max for Live pack). Whereas *Tree Tone* maps a procedural tree structure onto a bank of audio resonators excited by noise, **Raintree** strips away the audio DSP layer and uses the tree’s branch geometry to drive unquantized rhythmic triggering, note selection from held MIDI input, and microtonal pitch deviation.

---

## 1. Core Concept & Signal Flow

1. **MIDI Input (Pitch Pool):** Raintree listens to incoming MIDI Note On/Off messages (e.g., from a keyboard or MIDI clip). The currently held/active notes form an ordered pitch pool $P = [p_0, p_1, \dots, p_{M-1}]$ sorted from lowest to highest MIDI note number.
2. **Tree Graph (Structural Engine):** A Space Colonization algorithm generates a static or regeneratable tree consisting of $K$ branch segments. Each branch stores normalized geometric attributes derived from its position and pipe-model thickness.
3. **Stochastic Clock (Event Scheduler):** Instead of locking to host MIDI clock subdivisions, an unquantized stochastic timer triggers individual branch events based on the **Speed** control.
4. **Pitch, Dispersion & Bend Mapping:** When an event fires, a branch is selected and mapped onto the active pitch pool $P$ using **Centre** and **Spread**, with **Bend** applying out-of-temperament pitch deviation via MIDI Pitch Bend or MPE.

---

## 2. User Controls (5 Core Parameters)

| Control | Range | Behavior & Mathematical Mapping |
| :--- | :--- | :--- |
| **1. Speed** | `0.1 Hz – 30 Hz` (or `0.0 – 1.0` normalized) | Controls the mean event rate $\lambda$ of a **non-clock-synced stochastic timer** (e.g., Poisson inter-onset intervals $\Delta t = -\ln(U) / \lambda$, where $U \in (0, 1]$). Higher values produce dense showers of notes; lower values produce sparse, raindrop-like intervals. |
| **2. Centre** | `0.0 – 1.0` | Selects the focal anchor index $c = \text{round}(\text{Centre} \times (M - 1))$ within the currently held input note pool $P$. |
| **3. Spread** | `0.0 – 1.0` | Controls pitch dispersion around **Centre**. At `0.0`, only the exact **Centre** note plays. As **Spread** increases, branches pull notes further away from $c$ across $P$ (extending into $\pm 1\text{–}2$ octave transpositions of $P$ at high spread values). |
| **4. Bend** | `0.0 – 1.0` (scaled to e.g. `±50` or `±100` cents) | Applies small out-of-temperament pitch deviations per triggered note. Thicker trunk/primary branches stay close to 12-TET (`0` bend), while thinner outer twigs deviate further from standard tuning. |
| **5. Tree Generation** | Preset Selector + `Seed / Grow` Trigger | Selects one of the starter tree topologies (or randomizes parameters) and runs the Space Colonization simulation to generate a new branch graph. |

---

## 3. Mapping Branch Geometry to MIDI Output

Once a tree is generated, compute and normalize four attributes in $[0.0, 1.0]$ for every branch segment $b_i$ ($i \in \{0, \dots, K-1\}$):

* **`y_pos`**: Normalized vertical height of the branch midpoint ($0.0 = \text{base/root}$, $1.0 = \text{crown tip}$).
* **`x_pos`**: Normalized signed horizontal offset from the trunk axis ($-1.0 = \text{far left}$, $0.0 = \text{center}$, $+1.0 = \text{far right}$).
* **`length`**: Segment length (or normalized path distance from root to tip).
* **`thickness`**: Calculated bottom-up from tips to root using the botanical pipe model:
  $$r_{\text{parent}}^n = \sum r_{\text{child}}^n \quad (n \approx 2.2)$$
  Normalized so the thickest trunk segment is $1.0$ and terminal twigs approach $0.0$.

### Event Trigger Resolution
When the stochastic **Speed** timer fires:
1. **Branch Selection:** Pick a branch $b_i$ (uniformly, or weighted by `thickness` / `length` so structural branches fire slightly more reliably than tiny twigs).
2. **Note Selection (`Centre` + `Spread`):**
   * Map the branch's vertical position (`y_pos`) into a signed offset around `0.5`: $\delta_y = 2 \cdot (\text{y\_pos} - 0.5) \in [-1, 1]$.
   * Compute target note offset from **Centre** $c$:
     $$\text{offset} = \text{round}\big(\delta_y \cdot \text{Spread} \cdot R_{\max}\big)$$
     where $R_{\max}$ is the maximum step span (e.g., $2M$ to allow octave wrapping across the held chord).
   * Resolve index $k = c + \text{offset}$. Wrap index modulo $M$ and shift octaves by $\lfloor k / M \rfloor \times 12$ semitones.
3. **Microtonal Deviation (`Bend`):**
   * Compute pitch deviation proportional to branch thinness and lateral asymmetry:
     $$\Delta f_{\text{cents}} = \text{Bend} \cdot (1.0 - \text{thickness}) \cdot \text{x\_pos} \cdot \text{MaxBendCents}$$
   * Output via **MPE per-note Pitch Bend** (preferred so overlapping notes retain independent micro-tunings) or standard 14-bit channel Pitch Bend prior to `Note On`.
4. **Secondary Expression (Optional / Automatic):**
   * **Velocity:** Derived from `thickness` (e.g., `45 + round(thickness * 75)`), giving structural branches stronger accents.
   * **Gate Length:** Derived from `length` and inversely from **Speed** (longer branches sustain longer; short twigs play staccato).
   * **MIDI Pan (CC 10):** Mapped from `x_pos` (`64 + round(x_pos * 50)`).

---

## 4. Space Colonization Algorithm & Starter Tree Topologies

### Algorithm Overview (Runions et al., 2007)
1. **Seed Crown Envelope:** Scatter $N$ random **attraction points** inside a 2D bounding shape (the crown envelope).
2. **Initialize Root:** Place a root node at `(0, 0)` and grow an initial trunk upward until at least one attraction point enters the **influence radius** ($d_i$).
3. **Iterative Growth Loop:**
   * Associate each remaining attraction point with its single nearest tree node within distance $d_i$.
   * For every tree node that has at least one associated attraction point, compute the average normalized direction vector $\hat{v}$ toward those points, add a **gravity/tropism bias** vector $\vec{g}$, normalize, and spawn a new child branch segment of step length $D$.
   * Remove any attraction points that are now within the **kill distance** ($d_k$) of any tree node.
   * Repeat until no attraction points remain within $d_i$ or a maximum branch count $K_{\max}$ (e.g., `64`) is reached.
4. **Compute Thickness:** Traverse backward from terminal nodes to the root to accumulate branch radii.

### 6 Starter Tree Topologies

All spatial parameters below assume a normalized canvas where width $\in [-1.0, 1.0]$ and height $\in [0.0, 1.0]$.

| Topology Preset | Crown Envelope Shape | Attraction Points ($N$) | Influence Radius ($d_i$) | Kill Distance ($d_k$) | Step Length ($D$) | Gravity / Tropism Bias ($\vec{g}$) | Musical Character in Raintree |
| :--- | :--- | :---: | :---: | :---: | :---: | :---: | :--- |
| **1. Broad Oak** | Wide ellipse centered at `(0, 0.65)`, radii `(0.85, 0.35)` | `150` | `0.25` | `0.06` | `0.030` | `(0.0, 0.0)` | Balanced canopy; **Spread** distributes notes evenly across the held chord and octaves. |
| **2. Tall Conifer** | Narrow vertical cone from `y=0.15` to `y=0.98`, base radius `0.40` tapering to `0.05` | `100` | `0.18` | `0.04` | `0.025` | `(0.0, +0.30)` | Strong vertical stratification; moving **Centre** sweeps cleanly from bass to treble notes. |
| **3. Weeping Willow** | Dome centered at `(0, 0.72)` with low hanging skirt down to `y=0.20`, radius `0.85` | `180` | `0.22` | `0.04` | `0.040` | `(0.0, -0.45)` | Long drooping terminal twigs; creates cascading downward figures and longer sustained gates. |
| **4. Desert Scrub** | Low horizontal band `x ∈ [-0.9, 0.9]`, `y ∈ [0.15, 0.45]` | `55` | `0.35` | `0.09` | `0.025` | `(±0.15, -0.05)` | Sparse, wide branching; produces spacious rhythms and wide harmonic intervals. |
| **5. Lightning / Coral** | Tall rectangle `x ∈ [-0.45, 0.45]`, `y ∈ [0.10, 0.95]` | `45` | `0.50` | `0.10` | `0.050` | `(0.0, +0.10)` | Angular, jagged segments with high lateral jitter; yields erratic leaps and pronounced **Bend** variance. |
| **6. Asymmetric Bonsai** | Offset ellipse centered at `(0.35, 0.55)`, radii `(0.55, 0.30)` | `75` | `0.28` | `0.07` | `0.030` | `(+0.35, +0.05)` | Skewed center of mass; biases note selection and microtonal bend asymmetrically. |

---

## 5. Implementation Notes & Edge Cases

* **Empty Input Pool ($M = 0$):** When no keys are held, pause MIDI Note Out (or optionally latch the last held chord if a `Hold` toggle is added later).
* **Single Note Held ($M = 1$):** **Centre** locks to that pitch; **Spread** still functions by octaving the single note upward/downward when $\text{Spread} > 0.5$.
* **Voice Management / Note-Off:** Track active sounding MIDI notes in a voice table. If the same MIDI note is retriggered while still active, send a clean `Note Off` immediately before the new `Note On` to prevent stuck notes on hardware/software synths.
* **Pitch Bend Range:** Default synth pitch bend ranges are often `±2` semitones (`200` cents). Scaling **Bend** to a max of `±50` cents (`±2048` in 14-bit signed pitch bend units `[-8192, +8191]`) guarantees subtle microtonal detuning without accidentally jumping a full semitone.

---

## 6. Reference Sources

1. **Dillon Bastan — *Tree Tone User Manual* (Inspired by Nature Pack):**
   * URL: `https://dillonbastan.com/inspiredbynature_manuals/Tree%20Tone%20User%20Manual.pdf`
   * Key takeaway: Confirms the use of the **Space Colonization** growth simulation, 1-to-1 mapping between generated branches and voices, and the mapping of branch length/thickness to physical/musical response.
2. **Ableton — *Inspired by Nature* Pack Overview:**
   * URL: `https://www.ableton.com/en/packs/inspired-by-nature/`
   * Key takeaway: High-level design overview of Dillon Bastan's six nature-inspired Max for Live devices (*Tree Tone*, *Emit*, *Bouncy Notes*, *Vector Grain*, *Vector Delay*, *Vector Map*).
3. **Runions, A., Lane, B., & Prusinkiewicz, P. (2007) — *Modeling Trees with a Space Colonization Algorithm*:**
   * Published in: *Eurographics Workshop on Natural Phenomena (NPH 2007)*.
   * URL: `https://algorithmicbotany.org/papers/colonization.egwnp2007.html`
   * Key takeaway: The foundational computer graphics paper defining attraction points, influence radius ($d_i$), kill distance ($d_k$), branch step size ($D$), tropism/gravity vectors, and pipe-model branch thickness calculation.