/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 the Crescent project */
/* Shared types across Crescent's app-local modules (voice.c, seq.c, arp.c, fx.c, screen.c, app.c). Not meant
 * for reuse outside this app (unlike lib/ headers) -- that's why it lives here, not in lib/. */
#pragma once
#include <stdint.h>
#include <stddef.h>
#include "osc_sampler.h"
#include "filter_multi.h"
#include "envelope_adsr.h"
#include "turing_machine.h"
#include "marbles_seq.h"
#include "clouds_reverb.h"
#include "plaits_voice.h"
#include "rings_dsp.h"

#define POLY 4 /* 4 voices (restored from 3 after unifying Plaits per-voice storage from 32 KiB -> 18 KiB;
    voice_max_poly() caps the heaviest physical-modelling/dual-circuit engines to 3 voices on Core 1) */
#define ARP_MAX_HELD 27 /* matches NKEYS (27): held/latched pitch pool capacity, decoupled from POLY voice count */
#define NOTE_NONE (-1)
#define NSTEPS 64

/* ------------------------------------------------------------------- screens --- */
enum { SCR_HOME, SCR_SEQ, SCR_ARP, SCR_SEL, SCR_ENV, SCR_EDIT, SCR_LFO, SCR_FX, SCR_GLO, SCR_PRESET, N_SCREEN };

enum { SEQ_KEYS, SEQ_STEP, SEQ_TAPE, SEQ_COSTERIA, N_SEQMODE };
enum { HOLD_OFF, HOLD_NOTE, HOLD_CHORD, N_HOLDMODE };
enum { FDRV_DRYAD, FDRV_FOLD, FDRV_TUBE, FDRV_FUZZ, N_FDRV };
enum { ARP_DISABLED, ARP_ARPEGGIATE, ARP_TURING, ARP_RAINTREE, ARP_MARBLES, ARP_DRONE, N_ARPMODE };
/* RAINTREE: docs/raintree_midi_arpeggiator_specification.md, adapted to drive this engine's own voices directly
 * (not real MIDI/MPE -- see docs/ALPHA.md for exactly what changed). ALGORITHM both picks and (re)grows one of
 * six starter topologies; K1-4 are Speed, Centre, Spread, Bend, exactly as the doc's section 2. */
enum { RT_BROAD_OAK, RT_TALL_CONIFER, RT_WEEPING_WILLOW, RT_DESERT_SCRUB, RT_LIGHTNING_CORAL, RT_ASYMMETRIC_BONSAI,
       N_RT_TOPOLOGY };
#define RT_MAX_BRANCHES 160  /* the doc's K_max (was 64: too few for a crown that reads as the tree it is named after) */
#define RT_MAX_ACTIVE POLY    /* this engine's real polyphony; at most this many Raintree notes at once */
enum { ARPDIR_UP, ARPDIR_DOWN, ARPDIR_ASPLAYED, ARPDIR_RANDOM, N_ARPDIR };
#define N_ARPSUBDIV 4                      /* 1/4, 1/8, 1/16, 1/8T: arp.c's SUBDIV_TICKS */
#define N_ARPPAT 16                        /* OP-1 style rhythmic gate patterns for ARP_ARPEGGIATE */

/* SEL: PRESET cycles engines: 24 Plaity (Mutable Instruments Plaits) engines (lib/plaits_voice.h),
 * OSC_SAMPLER (lib/osc_sampler.h), and OSC_RINGS (Mutable Instruments Rings, lib/rings_dsp.h). */
enum { OSC_PLAITS_VIRTUAL_ANALOG, OSC_PLAITS_WAVESHAPING, OSC_PLAITS_FM,
       OSC_PLAITS_GRAIN, OSC_PLAITS_WAVETABLE, OSC_PLAITS_STRING,
       OSC_PLAITS_SWARM, OSC_PLAITS_MODAL, OSC_PLAITS_ADDITIVE,
       OSC_PLAITS_CHORD, OSC_PLAITS_NOISE, OSC_PLAITS_PARTICLE,
       OSC_PLAITS_BASS_DRUM, OSC_PLAITS_SNARE_DRUM, OSC_PLAITS_HI_HAT,
       OSC_PLAITS_SPEECH, OSC_PLAITS_VIRTUAL_ANALOG_VCF, OSC_PLAITS_PHASE_DISTORTION,
       OSC_PLAITS_WAVE_TERRAIN, OSC_PLAITS_STRING_MACHINE, OSC_PLAITS_CHIPTUNE,
       OSC_PLAITS_SIX_OP_1, OSC_PLAITS_SIX_OP_2, OSC_PLAITS_SIX_OP_3,
       OSC_SAMPLER, OSC_RINGS, OSC_RIFTIA,
       OSC_BODY_RAIN, OSC_PHYSICS_RAIN,
       OSC_DRYAD, OSC_TRYAD, OSC_SWARMZ,
       N_OSC };
#define OSC_RAINS OSC_BODY_RAIN
static inline int osc_is_plaits(int algo) { return algo >= OSC_PLAITS_VIRTUAL_ANALOG && algo <= OSC_PLAITS_SIX_OP_3; }
static inline int osc_to_plaits_engine(int algo) { return algo - OSC_PLAITS_VIRTUAL_ANALOG; }
static inline int osc_is_rains(int algo) { return algo == OSC_BODY_RAIN || algo == OSC_PHYSICS_RAIN; }
enum { RAINS_BODY_ICE, RAINS_BODY_METAL, RAINS_BODY_CRYSTAL, RAINS_BODY_GLASS, RAINS_BODY_WOOD, N_RAINS_BODY };
enum { RAINS_MODE_DRIZZLE, RAINS_MODE_CASCADE, RAINS_MODE_SHAKER, RAINS_MODE_GUSTS, RAINS_MODE_SWARM, N_RAINS_MODE };

/* LFO_ASR: a free-running, self-looping ASR envelope used as an LFO shape (K1-4 remap to Attack/Sustain/
 * Release/Slope while it's selected; see docs/ALPHA.md). */
/* TURING and MARBLES: the arps' generators as stepped modulation, one step per LFO_DIV of the tempo. MARBLES took
 * RANDOM's place: with DEJA VU fully right and SPREAD at 50% it is a plain sample & hold. */
enum { LFO_TRIANGLE, LFO_SQUARE, LFO_TURING, LFO_MARBLES, LFO_ASR, LFO_STEPS, LFO_RANDOM, N_LFOSHAPE };
/* LFO trigger / reset modes for ASR, TRIANGLE, and SQUARE (stored in patch.lfo_trig, backward-compatible with 0/1):
 * FREE: continuous loop, never resets; NOTE: one-shot on every note; NOTE_LEG: one-shot respecting legato;
 * FREE_RST: continuous loop, resets phase on every note; FREE_LEG: continuous loop, resets except on legato. */
enum { LFOMODE_FREE, LFOMODE_NOTE, LFOMODE_NOTE_LEG, LFOMODE_FREE_RST, LFOMODE_FREE_LEG, N_LFOMODE };
#define LFO_STEPS_MAX 16
enum { LFODIV_16TH, LFODIV_8TH, LFODIV_4TH, LFODIV_HALF, LFODIV_1BAR, LFODIV_2BAR, LFODIV_4BAR, N_LFODIV };
/* LFO TRI / SQUARE tempo-synced rate divisions (slow -> fast so K1 clockwise always speeds up, matching Hz). */
enum { LFOSYNC_8BAR, LFOSYNC_4BAR, LFOSYNC_2BAR, LFOSYNC_1BAR, LFOSYNC_HALF_D, LFOSYNC_HALF,
       LFOSYNC_4TH_D, LFOSYNC_4TH, LFOSYNC_8TH_D, LFOSYNC_4TH_T, LFOSYNC_8TH, LFOSYNC_16TH_D,
       LFOSYNC_8TH_T, LFOSYNC_16TH, LFOSYNC_16TH_T, LFOSYNC_32ND, N_LFOSYNC };
/* LFODEST_ALGO (the spec's "ALGORITHM" destination) is reinterpreted as filter cutoff: modulating which
 * oscillator algorithm is selected isn't a continuous, modulatable thing. LFODEST_SELECT (the spec's "SELECT")
 * is a genuine no-op, same as SEL's own SELECT this alpha. See docs/ALPHA.md. */
enum { LFODEST_NONE, LFODEST_CUTOFF,
       LFODEST_OSCK1, LFODEST_OSCK2, LFODEST_OSCK3, LFODEST_OSCK4, LFODEST_OSCKS, LFODEST_OSCKA,
       LFODEST_FXK1, LFODEST_FXK2, LFODEST_FXK3, LFODEST_FXK4, LFODEST_FXKS, LFODEST_FXKA,
       LFODEST_FLT_RESO, LFODEST_FLT_DRIVE, LFODEST_FLT_KEY, LFODEST_FLT_ENV,
       LFODEST_ENV_ATK, LFODEST_ENV_DCY, LFODEST_ENV_SUS, LFODEST_ENV_REL, LFODEST_ENV_SHP,
       LFODEST_REV_MIX, LFODEST_REV_DCY, LFODEST_REV_LO, LFODEST_REV_HI, LFODEST_REV_WID,
       LFODEST_ARPK1, LFODEST_ARPK2, LFODEST_ARPK3, LFODEST_ARPK4, LFODEST_ARPKS,
       LFODEST_SEQ_LEN, LFODEST_SEQ_RATE, LFODEST_FX2_KA,
       LFODEST_LFOK1, LFODEST_LFOK2, LFODEST_LFOK3, LFODEST_LFOK4, LFODEST_LFOKA,
       LFODEST_FX1_FRZ, LFODEST_FX2_FRZ, LFODEST_PITCH,
       N_LFODEST };
enum { FX_DISTORT, FX_GRAIN_CLOUD, FX_CLOUDY_STRETCH, FX_CLOUDY_LOOP, FX_CLOUDY_SPECTRAL,
       FX_GRAIN_BEADS, FX_PINGPONG, FX_REVERB, FX_NONE, FX_TAPE_DELAY, FX_RING_MOD, FX_RINGS, FX_DRYAD, FX_TRYAD, FX_SAP, N_FX }; /* Dual generic FX slots: FX1 (FX) -> FX2 (HOME),
    both able to run all effects or bypass (FX_NONE); Cloudy Spectral and Rings restricted to at most one slot. */
/* FX_DISTORT ("BARK") modes, picked by ALGORITHM; S-CURVE first so older saved patches (0) keep tanh saturation. */
enum { DIST_SCURVE, DIST_HARD, DIST_FOLD, DIST_TRI, DIST_SHRED, DIST_CRUSH, DIST_DRYAD, N_DIST };
/* BARK Page 2 Ring Modulator modes (stored in fx_bark_p2[4] bit 0; RM_FREE=0, RM_TRACK=1). */
enum { RM_FREE, RM_TRACK, N_RM_MODE };
/* FX_SAP modes (unconventional stereo phase/chorus hybrids), picked by ALGORITHM (reuses fx_dist_type / fx2_dist_type). */
enum { SAP_LATEX, SAP_WOUND, SAP_CONE, SAP_SLICE, SAP_BURL, N_SAP_MODE };
/* FX_GRAIN_BEADS quality/media models, picked via Option C inline PRESET+ALGO sub-mode (reuses fx_dist_type / fx2_dist_type). */
enum { BEADY_QUAL_COLD, BEADY_QUAL_SUNNY, BEADY_QUAL_TAPE, BEADY_QUAL_SCORCH, N_BEADY_QUAL };
/* EXTERNAL: MIDI clock (0xF8, 24 ppqn: app.c sync_poll); SYNC n: analog pulses on the TRS jack (app.c sync_poll), 1, 2, 4 or 24 a
 * quarter note (a pulse a 1/4, a 1/8 as Pocket Operators and Volcas, a 1/16, DIN sync's 24) */
enum { CLOCK_INTERNAL, CLOCK_EXTERNAL, CLOCK_SYNC4, CLOCK_SYNC8, CLOCK_SYNC16, CLOCK_SYNC24, N_CLOCKSRC };
/* GLO VOICES. POLY first: 0 is what an older saved patch has in this byte (the struct's tail padding). MONO and
 * UNISON play every note on 1/2/3 detuned voices together, last-note priority, returning to a note still held. */
enum { VMODE_POLY, VMODE_MONO, VMODE_UNI2, VMODE_UNI3, N_VMODE };
/* GLO SCALE: microtonal & non-tempered scales (0 = 12-TET default, remaining strictly alphabetical). */
enum { SCALE_12TET, SCALE_19EDO, SCALE_24EDO, SCALE_31EDO, SCALE_BOHLEN_P, SCALE_CARLOS_A,
       SCALE_HARMONIC, SCALE_JUST, SCALE_MAQAM, SCALE_MEANTONE, SCALE_PELOG, SCALE_PYTHAG,
       SCALE_SLENDRO, SCALE_WERCK3, N_SCALE };
/* ENV modes (PRESET on ENV): ADSR (0 = default for older saved patches) or GATE (Buchla 292-style
 * filter-agnostic vactrol gate driving both VCA and whichever filter type is selected on EDIT). */
enum { ENVMODE_ADSR, ENVMODE_GATE, N_ENVMODE };
/* GLO FX ROUTE: SERIES (0 = FX1 -> FX2, default), PARALLEL (FX1 + FX2 from dry), FX2 WET (FX2 on FX1 wet only). */
enum { FXROUTE_SERIES, FXROUTE_PARALLEL, FXROUTE_FX2_WET, N_FXROUTE };

/* ---------------------------------------------------------------------- voice --- */
typedef struct {
    int8_t note;              /* NOTE_NONE if free */
    uint8_t gate_on;           /* held (osc/filter run; envelope may still be releasing after this clears) */
    int16_t base_bend_c;       /* non-Costeria note-on bend in cents (e.g. Raintree branch bend; fits alignment pad) */
    uint32_t age;              /* plat_ms() at note-on, for oldest-steal */
    float vel;                 /* 0..1: scales the voice's output (TURING's ACCENT, RAINTREE's branch thickness) */
    float accent;              /* 0..1: TURING's accent on this note: opens the filter and drives it (voice.c) */
    float kt_mul, kt_amt;      /* cached keytrack (2^(kt*(note-60)/12) - 1) so fm_exp2f skips unchanged notes */
    float pitch_cur, pitch_target; /* portamento glide state in fractional MIDI semitones (-1 = unset) */
    int8_t kt_note;
    uint8_t filter_div;        /* per-voice render counters/flags so voice_render_range() is 100% Core-2 reentrant */
    uint8_t osc_was_mod;
    uint8_t env_was_mod;
    uint8_t sampler_mod_div;
    uint8_t gate_stage;        /* ENVMODE_GATE: 0 = idle, 1 = strike/rise, 2 = hold/ring-out */
    uint8_t pitch_was_mod;     /* 1 while LFODEST_PITCH modulation is shifting pitch off pitch_cur (fits alignment pad) */
    float gate_vca, gate_flt;  /* ENVMODE_GATE: dual-cell vactrol VCA & filter brightness (0..1) */
    osc_sampler_t sampler;
    uint8_t *eng;                      /* slice of voice_arena (24,192 / 16,128 / 12,096 B) or NULL if voice capped */
    float plaits_block[PLAITS_RENDER_BLOCK];
    uint32_t plaits_block_pos;         /* next unread sample in plaits_block */
    volatile uint8_t engine_busy;      /* 1 while voice_set_algo rebuilds its Plaits engine: the render plays silence */
    filter_multi_t filter;
    int16_t comb_mem[FILTER_COMB_LEN]; /* the filter's COMB delay line (filter.comb_buf points here) */
    envelope_adsr_t env;
} voice_t;

typedef union {
    uint8_t bytes[VOICE_ARENA_BYTES];
    double align_d;
    int64_t align_i;
    void (*align_fn)(void);
} voice_arena_t;
extern voice_arena_t voice_arena;

/* ------------------------------------------------------------------ sequencer --- */
#define STEP_NOTES 12          /* a step holds up to a 12-note chord: the arp's input, as keys held would be */
#define PLOCK_PER_STEP 6       /* up to 6 simultaneous absolute parameter locks per step */
#define PLOCK_VAL_MAX  200u    /* 0..200 -> normalized 0.000..1.000 (0.5% knob precision) */
typedef struct {
    uint8_t dest;              /* LFODEST_* (LFODEST_NONE = unused slot) */
    uint8_t val;               /* 0..PLOCK_VAL_MAX (normalized absolute knob position) */
} plock_t;
#define STEP_COND_BASE  101u   /* 101..135: Elektron A:B trig conditions (B=2..8, A=1..B -> 35 ratios) */
#define STEP_COND_COUNT 35u
#define STEP_PROB_MAX   (STEP_COND_BASE + STEP_COND_COUNT - 1u) /* 135 (8:8) */
static inline void step_cond_ab(uint8_t prob, uint8_t *out_a, uint8_t *out_b)
{
    uint8_t idx = (uint8_t)(prob - STEP_COND_BASE);
    uint8_t b = 2u;
    while (idx >= b && b < 8u) { idx = (uint8_t)(idx - b); b++; }
    *out_a = (uint8_t)(idx + 1u);
    *out_b = b;
}
typedef struct {
    int8_t notes[STEP_NOTES];  /* NOTE_NONE: unused slots; all NOTE_NONE: no note trig */
    plock_t locks[PLOCK_PER_STEP]; /* independent per-step absolute parameter locks */
    uint8_t prob;              /* 0..100 % probability (100 = always fires), 101..135 = Elektron A:B (1:2..8:8) */
} step_t;
/* STEP's K2 RATE: how long each step lasts, in quarter notes (seq.c SEQ_RATE_QN): 1/16 .. 8 bars */
enum { SEQRATE_16, SEQRATE_8, SEQRATE_4, SEQRATE_2, SEQRATE_1BAR, SEQRATE_2BAR, SEQRATE_4BAR, SEQRATE_8BAR, N_SEQRATE };

/* TAPE: live unquantized loop recorder (notes + parameter automation) sharing seq_t's 1.6 KiB
 * step buffer via union -> 0 B extra global SRAM. */
#define TAPE_MAX_EV       240u  /* 240 * 6 B = 1,440 B */
#define TAPE_MAX_POLY     8u    /* max simultaneous notes on PARCH; recording past 8 erases oldest overlapping notes */
#define TAPE_MIN_LEN      2u    /* 2..128 1/16th steps (default 16 = 1 bar, up to 8 bars) */
#define TAPE_MAX_LEN      128u
#define TAPE_TICKS_PER_16 512u  /* absolute musical ticks per 1/16 step (128 * 512 = 65536 exact) */
#define TAPE_FLAG_FRESH   0x80u /* recorded during active erase session: immune to erase head until erase/REC stops */
#define TAPE_FLAG_LIVE    0x40u /* just recorded at playhead: skip immediate re-trigger until playhead passes it */
#define TAPE_FLAG_UI_MSK  0x3Fu /* bits 0..5: recent trigger UI highlight countdown */
enum { TAPE_EV_NONE = 0, TAPE_EV_NOTE_ON = 1, TAPE_EV_NOTE_OFF = 2, TAPE_EV_PARAM = 3 };
typedef struct {
    uint16_t pos;              /* absolute musical tick (512 ticks = 1/16 step, 0..65535 = 0..128 steps) */
    uint8_t  type;             /* TAPE_EV_* */
    uint8_t  a;                /* MIDI note (0..127) or LFODEST_* */
    uint8_t  b;                /* velocity (0..127) or normalized plock val (0..PLOCK_VAL_MAX) */
    uint8_t  flags;            /* bits 0..5: UI trigger highlight; bit 6: TAPE_FLAG_LIVE; bit 7: TAPE_FLAG_FRESH */
} tape_ev_t;
typedef struct {
    tape_ev_t ev[TAPE_MAX_EV];          /* 1,440 B */
    uint16_t  param_smooth[N_LFODEST];  /* 86 B: Q8.8 smoothed value (0..51200) for zipper-free playback */
    uint8_t   param_val[N_LFODEST];     /* 43 B: 0xFF = unautomated, 0..200 = target automated value */
    uint32_t  param_mask[2];            /* 8 B: bitmask of active automated destinations (O(1) skip) */
    uint16_t  n_ev;                     /* active event count (0..TAPE_MAX_EV) */
    uint16_t  pos_u16;                  /* current playhead phase 0..65535 */
    uint16_t  prev_u16;                 /* previous tick playhead phase 0..65535 */
    uint16_t  last_rec_pos;             /* last recorded param pos for sweep thinning */
    uint8_t   len_16;                   /* loop length in 1/16th steps (2..128, default 16) */
    uint8_t   param_dirty;              /* 1 when TAPE playback/erase changed param_val[] */
    uint8_t   last_rec_dest;            /* last recorded param dest for sweep thinning */
    uint8_t   erase_n_on;               /* 1 = continuous playhead note erase toggle ON */
    uint8_t   erase_p_on;               /* 1 = continuous playhead param erase toggle ON */
} tape_state_t;
typedef char tape_fits_steps_union_[(sizeof(tape_state_t) <= sizeof(step_t) * NSTEPS) ? 1 : -1];

/* COSTERIA: 2D bacterial-colony cellular automaton sequencer (Eden dendritic growth + perimeter lysis +
 * Brownian chemotaxis) sharing seq_t's 1.6 KiB step buffer via union -> 0 B extra global SRAM.
 * Cell byte layout: bits 0..2 = owner (0=empty, 1..4=blob_id+1),
 * bits 3..5 = parent_dir (0..7 neighbor offset pointing child -> parent for branching veins),
 * bits 6..7 = age (0=newborn bud, 1=young, 2=mature, 3=old core). */
#define CS_W 44
#define CS_H 28
#define CS_CELLS (CS_W * CS_H)
#define CS_MAX_BLOB_CELLS 180

typedef struct {
    int8_t note;               /* NOTE_NONE if slot is free */
    uint8_t dest_x;            /* SELECT: this blob's X-axis LFODEST_* (default LFODEST_OSCK1) */
    uint8_t dest_y;            /* ALGORITHM: this blob's Y-axis target (LFODEST_NONE = PITCH, else LFODEST_*) */
    uint8_t seed_x, seed_y;    /* initial seeded grid coordinates (anchor for 0-cent pitch at seed_y) */
    uint8_t samp_x, samp_y;    /* grid coords of most recently sampled live cell */
    uint8_t min_x, max_x;      /* tight X bounding box of owned cells for O(blob) CA/UI scans */
    uint8_t min_y, max_y;      /* tight Y bounding box of owned cells for O(blob) CA/UI scans */
    uint8_t burst_rem;         /* remaining quick samples in a bacterial tumble burst (0..2) */
    uint16_t n_cells;          /* live cell count owned by this blob */
    float drift_ang;           /* Brownian chemotaxis heading angle (radians) */
    float cur_x, cur_y;        /* slewed normalized position (0..1) */
    float tgt_x, tgt_y;        /* latest sampled sub-cell normalized position (0..1) */
    float samp_flash;          /* 0..1 visual sample pulse decay */
    float act_acc;             /* fractional growth/shrink/roam step accumulator */
    /* Per-blob K1-K4 (seeded from seq.cs_* defaults; editing knobs affects only the selected blob) */
    float rate, grow, slew, depth;
    /* Per-blob organic Cox/Poisson run-and-tumble timing */
    float sample_wait_s;       /* seconds left until this blob's next spatial sample */
    float metab;               /* slow metabolic breathing multiplier (0.45..1.75) */
} costeria_blob_t;

typedef struct {
    uint8_t grid[CS_CELLS];    /* 1,232 B: 44x28 2D Petri dish */
    costeria_blob_t blobs[POLY]; /* up to POLY independent non-mixing colonies */
    uint32_t rng;
    int8_t sel_slot;           /* currently selected living blob slot (0..POLY-1), or -1 if none */
    uint8_t init_done;
    uint8_t last_vmode;
    uint8_t tick_rr;           /* round-robin blob cursor for bounded per-block CA mutation budget */
    uint8_t vis_dirty;         /* 1 when cells or reticle moved; avoids idle LCD redraws */
} costeria_work_t;
typedef char costeria_fits_steps_union_[(sizeof(costeria_work_t) <= sizeof(step_t) * NSTEPS) ? 1 : -1];

typedef struct {
    uint8_t mode;                      /* SEQ_* (default SEQ_KEYS) */
    uint8_t store_kind;                /* 0 = steps[] valid, 1 = tape valid, 2 = costeria valid */
    uint8_t hold_mode;                 /* KEYS: HOLD_OFF / HOLD_NOTE / HOLD_CHORD (default HOLD_NOTE) */
    uint32_t held_keys_phys;           /* physical keys currently down (plat_keys bitmask) */
    int8_t phys_notes[ARP_MAX_HELD];   /* physically down panel + MIDI notes (NOTE_NONE: unused) */
    uint8_t phys_n;
    int8_t chord_notes[ARP_MAX_HELD];  /* latched/held note pool (NOTE_NONE: unused) */
    int8_t chord_release_note;         /* HOLD_CHORD: lone tap on the single held note releases it on key-up */

    uint8_t length;            /* STEP: 2..64 */
    uint8_t edit_step;         /* STEP: K1's selected step for editing, 0..length-1 */
    uint8_t edit_pinned;       /* STEP: 1 when K1 pinned edit_step independently of playhead while running */
    uint8_t playhead;          /* STEP: which step is current while playing */
    uint8_t running;           /* STEP/TAPE: PLAY/STOP */
    uint8_t recording;         /* STEP/TAPE: REC toggled on (REC LED bright red) */
    int8_t playing[STEP_NOTES]; /* STEP/TAPE: the notes currently sounding from playback (NOTE_NONE: none) */
    uint8_t rate;              /* STEP: SEQRATE_*, each step's length */
    uint8_t lock_dest;         /* STEP K3: selected LFODEST_* for viewing/editing locks */
    uint8_t active_n;          /* STEP: number of currently latched active P-Locks (0..PLOCK_PER_STEP) */
    uint8_t step_fired;        /* STEP/TAPE: 1 when playhead fired a param/step change on latest tick */
    uint16_t step_cycle;       /* STEP: pattern cycle counter mod 840 (LCM 2..8) for A:B trig conditions */
    uint32_t rng;              /* STEP: xorshift32 RNG for per-step trig probability */
    plock_t active_locks[PLOCK_PER_STEP]; /* STEP: currently active latched absolute P-Locks */
    float clock_phase;         /* 0..1 of one step (STEP) or full loop (TAPE), sample-accurate */

    /* COSTERIA settings (per-slot mod destinations saved with patch; K1-K4 defaults are session-only) */
    uint8_t cs_slot_dx[POLY];  /* SELECT: per-slot X-axis LFODEST_* (default LFODEST_OSCK1; saved with patch) */
    uint8_t cs_slot_dy[POLY];  /* ALGORITHM: per-slot Y-axis target (LFODEST_NONE = PITCH; saved with patch) */
    float cs_rate;             /* K1 RATE: 0..1 biological tick & sample speed */
    float cs_grow;             /* K2 GROWTH: 4-zone command (0..0.30 SHRINK, 0.30..0.45 STAY, 0.45..0.65 ROAM, 0.65..1 GROW) */
    float cs_slew;             /* K3 SLEW: 0..1 pitch & modulation glide smoothing */
    float cs_depth;            /* K4 DEPTH: 0..1 modulation depth */

    union {
        step_t steps[NSTEPS];
        tape_state_t tape;
        costeria_work_t cs;
    };
} seq_t;

/* -------------------------------------------------------------------------- arp --- */
/* One grown branch segment (the doc's section 3): position/shape attributes already normalized to
 * [-1,1]x[0,1]/[0,1] as grown, so drawing and the pitch/bend mapping can both read them directly. */
#define RT_NO_PARENT 0xFFu
typedef struct {
    int16_t x0, y0, x1, y1;    /* endpoints Q13 (scale 8192, range [-4,4), ~0.00012 prec) */
    uint16_t y_pos;            /* geodesic branch distance from root Q12 (scale 4096, range [0,16)) */
    uint8_t thickness;         /* 0..255, pipe-model, normalized so the thickest trunk segment is 255 */
    uint8_t excitation;        /* 0..255, set to 255 when a note fires on this branch, decays every UI frame:
                                * the visualization's "vibrate" (app.c), not read for anything musical */
} rt_branch_t;
#define RT_Q13_INV (1.0f / 8192.0f)
#define RT_Q12_INV (1.0f / 4096.0f)
static inline float rt_branch_x0(const rt_branch_t *b)    { return (float)b->x0 * RT_Q13_INV; }
static inline float rt_branch_y0(const rt_branch_t *b)    { return (float)b->y0 * RT_Q13_INV; }
static inline float rt_branch_x1(const rt_branch_t *b)    { return (float)b->x1 * RT_Q13_INV; }
static inline float rt_branch_y1(const rt_branch_t *b)    { return (float)b->y1 * RT_Q13_INV; }
static inline float rt_branch_ypos(const rt_branch_t *b)  { return (float)b->y_pos * RT_Q12_INV; }
static inline float rt_branch_thick(const rt_branch_t *b) { return (float)b->thickness * (1.0f / 255.0f); }
static inline float rt_branch_xpos(const rt_branch_t *b)  { return (float)((int32_t)b->x0 + (int32_t)b->x1) * (0.5f * RT_Q13_INV); }
static inline float rt_branch_len(const rt_branch_t *b)   { return 0.28f + 0.72f * rt_branch_thick(b); }

typedef struct {
    uint8_t branch;            /* RT_MAX_ACTIVE slots: which branch is sounding this note */
    int8_t note;               /* NOTE_NONE: the slot is free */
    uint32_t release_at_ms;    /* plat_ms() deadline for this note's own gate length */
} rt_active_t;

typedef struct {
    uint8_t mode;              /* ARP_* (default ARP_MARBLES) */
    uint8_t direction;         /* ARPDIR_* */
    uint8_t subdiv;            /* index into arp.c's SUBDIV_TICKS, 0..N_ARPSUBDIV-1 */
    uint8_t octaves;           /* 1..4 */
    float gate_len;            /* 0..1 of the subdivision */
    uint8_t pattern;           /* SELECT in ARP_ARPEGGIATE: OP-1 style rhythmic pattern (0..N_ARPPAT-1) */
    uint8_t pat_step;          /* ARP_ARPEGGIATE: current rhythmic pattern step (0..pat_len-1) */

    uint8_t tm_length;         /* TURING: 1..64 */
    uint8_t tm_pos;            /* TURING: clocks so far, mod length: draws the register's bits where they stay put
                                * and the read head moving through them (app.c draw_turing_grid) */
    uint8_t tm_range;          /* TURING K4: the held notes over 1..4 octaves (the module's SCALE) */
    float tm_accent;           /* TURING K2: accent depth; which notes are accented comes from the register */
    float tm_legato;           /* TURING K3: share of notes tied into the next (glide, no retrigger) */
    uint8_t tm_tie;            /* TURING: the sounding note is tied: it holds until the next note glides from it */
    tm_t tm;

    marbles_t mb;              /* MARBLES: mono generative Cluster-gate + Beta-pitch sequencer */

    rt_branch_t rt_branches[RT_MAX_BRANCHES]; /* right after mb, so 4-aligned: arp.c's grow scratch (floats) overlays
                                * it, and a misaligned float store faults on the FM-1 (arp.c checks the offset) */
    uint8_t rt_topology;       /* RAINTREE: RT_*; also regrows the tree when ALGORITHM changes it */
    uint8_t rt_n_branches;
    uint8_t rt_branch_parent[RT_MAX_BRANCHES]; /* parent branch index (RT_NO_PARENT at root), for highlight propagation */
    float rt_speed, rt_centre, rt_spread, rt_bend; /* RAINTREE's K1-4, each 0..1 */
    float rt_next_event_s;     /* seconds left until the stochastic timer's next event (arp.c) */
    uint32_t rt_rng;
    uint8_t rt_n_live;         /* RAINTREE: branches grown so far (app.c animates 0..rt_n_branches); rain falls on these */
    int8_t rt_note_lo, rt_note_hi; /* RAINTREE: the lowest/highest note since the host tests' rt_range_reset */
    rt_active_t rt_active[RT_MAX_ACTIVE];
    int16_t rt_cursor;         /* RAINTREE: last struck branch index for topology-aware climbs/cascades/bolts */
    uint8_t rt_burst_rem;      /* RAINTREE: remaining strikes in a cascade/burst/grace phrase */
    uint8_t rt_dir;            /* RAINTREE: per-topology traversal phase/side flag */
    float rt_ylo, rt_yhi;      /* RAINTREE: cached min/max branch y_pos computed once at grow-time */

    int8_t held[ARP_MAX_HELD]; /* active pitch pool from SEQ/MIDI (NOTE_NONE: unused slots) */
    uint8_t held_n;
    uint8_t step_idx;          /* ARP: position in the up/down/as-played sequence */
    int8_t sounding_note;      /* the one mono note arp.c currently has on toward the voice engine, NOTE_NONE if none */

    float clock_phase;         /* 0..1 of one subdivision tick, sample-accurate (arp.c) */
    uint8_t gate_open;         /* 1 between a tick's note-on and its gate_len-scheduled note-off */

    /* DRONE: the held notes, sustained (1, or up to POLY in POLY x4), and a second MARBLES-style modulator (app.c) */
    int8_t dr_notes[POLY];     /* sounding (NOTE_NONE: none) */
    uint8_t dr_div;            /* legacy K1 RATE: LFODIV_* */
    uint8_t dr_length;         /* ALGORITHM LENGTH: 1..64 */
    uint8_t dr_dest;           /* SELECT DEST: LFODEST_*, the LFO's own list */
    uint8_t dr_rate;           /* hybrid K1 RATE: 1..101 -> 0.00..1.00 (<0.495 SYNC 4BAR..1/64, >=0.495 FREE 15ms..8s; 0=legacy dr_div) */
    float dr_dejavu;           /* K2 DEJA VU */
    float dr_bias;             /* K3 BIAS: 0..1 (0.5 = 0% neutral) */
    float dr_depth;            /* K4 SPREAD (matches LFO WARBLY) */
} arp_t;

/* Central modulation bus: all modulators (LFO, DRONE / COSTERIA X, COSTERIA Y) target the single
 * shared LFODEST_* table (N_LFODEST = 43, ordered by LFODEST_ORDER). voice.c, fx.c, arp.c, seq.c, and UI
 * read mod_at() uniformly; adding another modulator only increments MOD_SOURCES. */
#define MOD_SOURCES 3
typedef struct {
    uint8_t dest[MOD_SOURCES];
    float v[MOD_SOURCES];
} mod_t;
float mod_at(const mod_t *m, uint8_t dest);
int   mod_targets(const mod_t *m, uint8_t dest);
float cr_exp2f(float x);
float cr_log2f(float x);
float cr_sinf(float x);
float cr_cosf(float x);
float cr_tanhf(float x);
float cr_powf(float a, float b);

/* ------------------------------------------------------------------------- fx --- */
/* Two full generic stereo FX slots in series: slot[0] = FX (FX1), slot[1] = HOME (FX2).
 * Each slot owns a 96,000 B (48,000 16-bit samples = 1.09 s mono, 0.54 s stereo Ping Pong) workspace
 * unioned with clouds_reverb_t (~32 KiB) so both slots can run any of the 8 FX algorithms with nearly
 * zero extra SRAM compared to the old 155 KiB grain_buf + 32 KiB reverb split (192 KiB vs 191.5 KiB). */
#define FX_GRAIN_BUF_LEN 60000 /* 120,000 B per slot (~117.2 KiB, matches original Clouds 118,784 B audio buffer on both slots) */
#define FX_N_GRAINS 8
#define FX_DIFF_LEN (113 + 162 + 241 + 399) /* CLOUD TEXTURE's diffuser, its four allpasses (fx.c) */
#define FX_CLOUD_RING_LEN (FX_GRAIN_BUF_LEN - FX_DIFF_LEN) /* 59,085 samples (1.340 s); last 915 samples hold diff_buf */
typedef struct {
    float pos;        /* fractional read position into ring buffer, in buffer samples */
    float pitch;      /* signed playback rate (>0 forward, <0 reverse, scaled to buffer rate) */
    float age;        /* 44.1 kHz samples rendered so far, 0..len */
    float len;        /* grain length in 44.1 kHz samples */
    float env_ph;     /* Beads GrainEnvelope stage phase (0..1) */
    float env_inc[3]; /* attack, sustain, release phase increments */
    float smooth;     /* Beads GrainEnvelope smoothness (0..1) */
    float pan_l;      /* stereo L amplitude */
    float pan_r;      /* stereo R amplitude */
    uint8_t stage;    /* 0=atk, 1=sus, 2=rel, 3=done */
    uint8_t rev;      /* 1 = reverse grain */
    uint8_t pad_[2];
} fx_grain_t;

#define FX_GRAIN_RING_LEN 58080 /* 116,160 B: 1.317 s @ 44.1k 16b, 1.756 s @ 33k 12b, 2.634 s @ 22k 16b, 5.268 s @ 22k 8b u-law */

typedef struct {
    int16_t buf[FX_GRAIN_RING_LEN]; /* 116,160 B: 16-bit ring OR 116,160-byte 8-bit u-law ring */
    int16_t diff_buf[FX_DIFF_LEN];  /* 1,830 B: 4-allpass diffuser */
    fx_grain_t grains[FX_N_GRAINS]; /* 384 B: 8 stereo-panned grains with Beads GrainEnvelope */
    uint16_t diff_pos[4];
    uint32_t write_pos;             /* write cursor in active ring samples (0..buf_cap-1) */
    uint32_t buf_cap;               /* active ring length in samples (58080 or 116160 for 8-bit u-law) */
    uint32_t last_note_seq;         /* last seen fx_state_t.note_seed_seq for NOTE grain seeding */
    float next_spawn;
    float gain;
    float fb_l, fb_r;               /* stereo feedback state */
    float dc_x[2], dc_y[2];         /* feedback DC blocker */
    float lp_fb[2];                 /* per-media feedback LPF */
    float aa_in, aa_out[2];         /* 22 kHz anti-alias / reconstruction 1-pole filters */
    float lim_env;                  /* smooth feedback/output limiter envelope */
    float delay_xfade;              /* 0 = granular, 1 = delay mode (smooth Beads transition) */
    float bd_back[2];               /* 2 crossfaded pitched delay read heads (in buffer samples) */
    float bd_head_ph;               /* pitch-shifter dual-head crossfade phase (0..1) */
    float bd_tap_ph;                /* delay tap envelope phase (0..1) */
    float bd_wow_ph, bd_flut_ph;    /* Scorched Cassette wow & flutter LFO phases (0..1) */
    float rw_phase[4];              /* slow random-walk modulators (CCW attenurandomizers) */
    float rw_from[4], rw_to[4];
    float tone_lp[2];               /* Delay-mode bandwidth/tone filter */
    uint8_t half_phase;             /* 2:1 decimation toggle for 22.05 kHz Tape/Scorched/Lo-Fi */
    uint8_t sunny_phase;            /* 3:4 decimation counter for Sunny 12-bit (~33.075 kHz) */
    uint8_t active_qual;            /* active media/quality mode to detect mode switches cleanly */
    uint8_t pad_;
} fx_grain_mem_t;
typedef char fx_grain_mem_fits_[(sizeof(fx_grain_mem_t) <= sizeof(int16_t) * FX_GRAIN_BUF_LEN) ? 1 : -1];

typedef struct {
    union {
        int16_t grain_buf[FX_GRAIN_BUF_LEN]; /* 96,000 B: PingPong/TapeDelay OR Cloudy Stretch/Loop/Spectral/Rings/Sap */
        fx_grain_mem_t grain;                /* ~94.6 KiB: shared upgraded Beady & Cloudy Granular stereo engine */
        clouds_reverb_t reverb;              /* ~32 KiB: Cloudy Reverb delay lines when algo == FX_REVERB */
        double align_d;
    } mem;
    uint32_t grain_write;              /* FX_TAPE_DELAY write index into mem.grain_buf */
    uint32_t grain_rng;
    float env_in;                      /* live input amplitude envelope (for FX screen visualizations) */
    float env_wet;                     /* live FX output/tail envelope (for FX screen visualizations) */
    uint32_t grain_spawn_count;        /* monotonic grain spawn counter (CLOUDS/BEADS UI sync) */
    uint8_t last_grain;                /* index 0..FX_N_GRAINS-1 of the most recently spawned grain */
    float dist_hp1[2], dist_hp2[2], dist_lp[2]; /* FX_DISTORT ("BARK"): stereo 2-pole pre-HPF / 1-pole post-LPF states */
    float crush_phase[2], crush_hold[2];        /* DIST_CRUSH: stereo decimation accumulator + held sample */
    float bark_sag[2];                          /* DIST_DRYAD: stereo envelope-tracked dynamic rail sag */
    float rv_lc[2];                    /* FX_REVERB's LO DAMP: the tail's one-pole low-pass, L and R (subtracted) */
    float pp_back, pp_lp[2];           /* FX_PINGPONG: the slewed delay time (samples), the loop's TONE, L and R */
    uint32_t pp_write;                 /* FX_PINGPONG: the write index into each half of grain_buf (L, then R) */
    float td_back, td_wow_ph, td_flut_ph; /* FX_TAPE_DELAY: slewed time (samples), wow/flutter LFO phases (0..1) */
    float td_lp, td_hp, td_hiss_lp, td_drop_env; /* FX_TAPE_DELAY: loop LPF/HPF, tape hiss LPF, dropout envelope */
    float rm_phase, rm_lp[2];          /* FX_RING_MOD: carrier phase (0..1), stereo post-tone 1-pole LPF */
    uint8_t last_algo;                 /* the algorithm last run: a change re-initializes mem */
} fx_slot_t;

#define FX_ROUTE_CHUNK 64u
typedef struct {
    fx_slot_t slot[2];                 /* slot[0] = FX (FX1), slot[1] = HOME (FX2) */
    float route_dry[FX_ROUTE_CHUNK];   /* FXROUTE_PARALLEL / FX2_WET mono dry scratch (sub-blocked in 64-sample chunks) */
    float route_l[FX_ROUTE_CHUNK], route_r[FX_ROUTE_CHUNK]; /* FXROUTE_PARALLEL FX2 stereo wet scratch */
    float dc_x[2], dc_y[2];            /* 10 Hz stereo master DC blocker (runs on Core 2 after FX2) */
    float rm_track_hz;                 /* last played MIDI note frequency (Hz) for FX_RING_MOD TRACK mode */
    float rm_track_note;               /* last played MIDI note number (default 60.0f) for FX_RINGS tuning */
    volatile uint32_t note_seed_seq;   /* incremented on note-on for Beady/Cloudy NOTE-seeded grains */
} fx_state_t;

/* ---------------------------------------------------------------------- patch --- */
/* Everything SAVE persists. Sequencer/arp working state is not persisted this alpha (see docs/ALPHA.md). */
typedef struct {
    uint32_t magic;
    uint8_t osc_algo;                 /* OSC_* */
    uint8_t sampler_inst;             /* OSC_SAMPLER SELECT: instrument index in bank */
    uint8_t sampler_mode;             /* OSC_SAMPLER ALGO: SAMPLER_MODE_* (CLASSIC/SCAN/CLOUD/HIT) */
    float osc_k[4];                   /* 0..1, meaning depends on osc_algo (see screen.c's OSC_LABELS) */
    float osc_aux_mix;                /* 0..1, SEL's SELECT, Plaits engines only: how much of Engine::Render()'s
                                        * second ("aux") output blends into the voice, 0 = out only. Inert for
                                        * the three stand-in oscillators (Bass/Harm/SawX) -- deliberately left
                                        * unwired there; see docs/ALPHA.md */

    float env_a, env_d, env_s, env_r; /* seconds, seconds, 0..1, seconds */
    float env_shape;                  /* 0..1, SELECT on ENV: continuous exponential<->linear<->logarithmic
                                        * shaping (lib/envelope_adsr.h's envelope_adsr_shape), not a discrete
                                        * choice; 0.5 = linear */
    float filter_cutoff_hz, filter_reso, filter_env_amt, filter_keytrack;
    float filter_drive;               /* 0..1, EDIT's K3: pre-filter overdrive (tanh soft clip); 0 = exact
                                        * passthrough, no DSP cost or behavior change for existing patches */

    uint8_t lfo_shape, lfo_dest;
    float lfo_rate_hz, lfo_depth;
    float lfo_asr_attack, lfo_asr_sustain, lfo_asr_release; /* seconds: LFO_ASR's K1-3 (SUS: the hold at the top) */
    float lfo_asr_slope;                                    /* 0..1: LFO_ASR's K4, envelope_adsr_shape's shape01 */
    uint8_t lfo_div;                  /* LFODIV_*: TURING/MARBLES step length, locked to the tempo */
    uint8_t lfo_tm_length;            /* TURING SELECT: 1..16 */
    uint8_t lfo_mb_length;            /* MARBLES SELECT: 1..16 */
    float lfo_tm_prob;                /* TURING K1 (its K2 SCALE is lfo_depth) */
    float lfo_mb_dejavu;               /* MARBLES K2 */
    float reverb_send;                 /* FX2 (HOME) SELECT = MIX (historically HOME Reverb mix; kept in place for saved patches) */

    uint8_t fx_algo;
    uint8_t fx_dist_type;             /* DIST_* (FX_DISTORT ALGORITHM); fits in padding before fx_k so saved patches load as S-CURVE (0) */
    int8_t fx_pitch;                  /* -24..+24 st (ALGORITHM on Cloudy/Beady FX); fits in padding (0 = unison) */
    uint8_t fx_freeze;                /* 0/1 (OCT- + OCT+ chord on Cloudy/Beady FX); fits in padding (0 = live) */
    float fx_k[4];
    float fx_mix;                     /* 0..1, FX's SELECT: dry/wet, uniform across all algorithms */

    float tempo_bpm;
    uint8_t clock_source;             /* CLOCK_* */
    uint8_t midi_channel;             /* 0..15, 16: OMNI */
    uint8_t voice_mode;               /* VMODE_* (GLO VOICES) */
    uint8_t filter_type;              /* FILTER_* (EDIT ALGORITHM); fits in tail padding so saved patches still load as LP 12 (0) */
    /* added 2026-11-27: a patch saved before (PATCH_SIZE_V1 bytes) loads, these set to their defaults */
    int8_t lfo_st_val[LFO_STEPS_MAX]; /* LFO STEPS: each step's level, -100..100 % */
    uint8_t lfo_st_length;            /* LFO STEPS: 1..16 */
    /* added 2026-12-04: FX2 (HOME) K1..K4 (originally HOME Reverb: K1=rev_decay, K2=rev_lo_damp, K3=rev_hi_damp, K4=rev_width).
     * Patches saved before (PATCH_SIZE_V2 bytes) load with default reverb settings. */
    float rev_decay, rev_hi_damp, rev_lo_damp, rev_width;
    /* added 2026-12-05: FX2 (HOME) generic FX slot algorithm & secondary params.
     * Patches saved before (PATCH_SIZE_V3 bytes) load with fx2_algo = FX_REVERB. */
    uint8_t fx2_algo;                 /* FX_* (default FX_REVERB) */
    uint8_t fx2_dist_type;            /* DIST_* (when fx2_algo == FX_DISTORT) */
    int8_t fx2_pitch;                 /* -24..+24 st (when fx2_algo is Cloudy/Beady) */
    uint8_t fx2_freeze;               /* 0/1 (OCT- + OCT+ freeze on HOME) */
    /* added 2026-12-05: ENV ALGORITHM (KA) portamento / glide amount (0 = OFF .. 1 = ~1.5 s).
     * Patches saved before (PATCH_SIZE_V4 bytes) load with portamento = 0.0f. */
    float portamento;
    /* added 2026-12-05: OSC_RINGS resonator model (RINGS_MODEL_*).
     * Patches saved before (PATCH_SIZE_V5 bytes) load with rings_model = RINGS_MODEL_MODAL (0). */
    uint8_t rings_model;
    /* added 2026-12-06: ENV mode (ADSR / GATE) and vactrol GATE controls (RISE/FALL/HOLD/RING).
     * Patches saved before (PATCH_SIZE_V6 bytes) load as ENVMODE_ADSR (0) with default GATE params. */
    uint8_t env_mode;
    float gate_rise, gate_fall, gate_hold, gate_ring;
    /* added 2026-12-06: LFO WARBLY (LFO_MARBLES) Beta-distribution BIAS (0..1, default 0.5).
     * Patches saved before (PATCH_SIZE_V7 bytes) load with lfo_mb_bias = 0.5f. */
    float lfo_mb_bias;
    /* added 2026-12-06: LFO trigger mode (LFOMODE_*, 0..4) and bipolar FADE (-1=fade out..0=off..+1=fade in).
     * Patches saved before (PATCH_SIZE_V8 bytes) load with lfo_trig = 0, lfo_fade = 0.0f. */
    uint8_t lfo_trig;
    float lfo_fade;
    /* added 2026-12-06: GLO FX ROUTE (SERIES/PARALLEL/FX2 WET), per-slot KA WIDTH (0..1, Reverb & Ping Pong),
     * and LFO TRI/SQUARE tempo-sync mode (lfo_sync 0=HZ/1=SYNC, lfo_sync_div LFOSYNC_*).
     * Patches saved before (PATCH_SIZE_V9 bytes) load with SERIES, width 0.5f, lfo_sync 0, lfo_sync_div 1/4. */
    uint8_t fx_route;
    float fx_width, fx2_width;
    uint8_t lfo_sync, lfo_sync_div;
    /* added 2026-12-06: GLO VISUALS (0 = LIVE animated Plaity/Ringy visuals on SEL, 1 = WAVE oscilloscope). */
    uint8_t sel_viz;
    /* Warbly (LFO_MARBLES) hybrid K1 RATE: 1..101 -> 0.00..1.00 (<0.495 SYNC 4BAR..1/64, >=0.495 FREE 15ms..8s;
     * 0 = legacy lfo_div). Fits in existing tail padding so sizeof(patch_t) is unchanged. */
    uint8_t lfo_mb_rate;
    /* GLO LEGATO: 0 = OFF (always retrigger envelope), 1 = ON (respect legato in MONO/UNI2/UNI3; not POLY).
     * Also fits in existing tail padding so sizeof(patch_t) is unchanged. */
    uint8_t env_legato;
    /* Default/template preset slot loaded by PRESETS K4 NEW on empty slots (0 = 00 INIT PATCH, 1..64 = user slot).
     * Fits in existing tail padding alongside riftia_twist. */
    uint8_t default_preset_slot;
    /* OSC_RIFTIA ALGORITHM (KA) TWIST: 0..100 (0%..100% 4ms EnOsc-inspired Phase-Warp -> Cross-FM -> Fold). */
    uint8_t riftia_twist;
    /* OSC_BODY_RAIN ALGORITHM (KA) BODY (0..4) & OSC_PHYSICS_RAIN ALGORITHM (KA) MODE (0..4). */
    uint8_t rains_body;
    uint8_t rains_mode;
    /* OSC_DRYAD / OSC_TRYAD ALGORITHM (KA) MORPH (0..100). Both fit in tail padding (0 B growth). */
    uint8_t dryad_morph;
    uint8_t tryad_morph;
    /* GLO LARGE UI: 0 = OFF (standard UI), 1 = ON (high-contrast Large UI + zero animations).
     * Fits in existing tail padding (0 B sizeof(patch_t) growth). */
    uint8_t large_ui;
    /* FX Page 2 parameters (BEADY 4 attenurandomizers + feedback; CLOUDY stereo/quality/smear/grain_rnd + feedback).
     * Older saved patches (< PATCH_SIZE_V11) initialize these cleanly to defaults. */
    int8_t  fx_bd_rnd[4];             /* FX1 BEADY P2 K1..K4: TIME/SIZE/PITCH/SHAPE attenurandomizers (-100..+100) */
    int8_t  fx2_bd_rnd[4];            /* FX2 BEADY P2 K1..K4 (-100..+100) */
    uint8_t fx_bd_fb, fx2_bd_fb;      /* BEADY P2 KS FEEDBACK (0..100, default 30) */
    uint8_t fx_cl_p2[4];              /* FX1 CLOUDY P2 K1..K4: STEREO(0..100), QUALITY(0/1), SMEAR(0..100), RND(0..100) */
    uint8_t fx2_cl_p2[4];             /* FX2 CLOUDY P2 K1..K4 */
    uint8_t fx_cl_fb, fx2_cl_fb;      /* CLOUDY P2 KS FEEDBACK (0..100, Granular/Spectral; default 0) */
    uint8_t filter_drive_type;        /* FDRV_* (EDIT ALGORITHM / KA: DRYAD, FOLD, TUBE, FUZZ; default 0 = DRYAD) */
    /* BARK (FX_DISTORT) Page 2 Ring Modulator:
     * [0]=rm_freq (0..100), [1]=rm_wave (0..100), [2]=rm_spread (0..100), [3]=rm_mix (0..100, 0=OFF),
     * [4]=flags (bit 0 = RM_TRACK 0:FREE/1:TRACK, bit 1 = RM_POST 0:PRE/1:POST). */
    uint8_t fx_bark_p2[5];
    uint8_t fx2_bark_p2[5];
    /* TAPE DELAY Page 2 WIDTH: 0 = default 100% stereo, 1..101 = 0..100% (0 = exact mono).
     * SPEED uses fx_pitch / fx2_pitch (-24..+24 st); FREEZE uses fx_freeze / fx2_freeze. */
    uint8_t fx_td_width, fx2_td_width;
    /* OSC_SWARMZ ALGORITHM (KA) MOD: 0..100 (0%..100% Chain FM -> Ring Mod -> Feedback Chaos). */
    uint8_t swarmz_mod;
    /* GLO SCALE (per-patch): microtonal / non-tempered scale (SCALE_*, 0 = 12-TET) and root (0..11 = C..B). */
    uint8_t scale;
    uint8_t scale_root;
    /* LFO_RANDOM K2 SMOOTH / glide amount: 0..100% (0 = crisp S&H, 100 = liquid random drift). */
    uint8_t lfo_rand_smooth;
    /* LFO TRIANGLE/SQUARE/RANDOM KA MORPH (0..1, default 0.5: tri<->saw / square PW / rand bias)
     * and hybrid dual-zone K1 RATE (0..1: <0.495 SYNC 4BAR..1/64, >=0.495 FREE 20Hz..0.02Hz; high rates at noon). */
    float lfo_morph;
    float lfo_rate_hyb;
} patch_t;
#define PATCH_SIZE_V1 ((__builtin_offsetof(patch_t, filter_type) + 1u + 3u) & ~3u)
#define PATCH_SIZE_V2 ((__builtin_offsetof(patch_t, lfo_st_length) + 1u + 3u) & ~3u)
#define PATCH_SIZE_V3 ((__builtin_offsetof(patch_t, rev_width) + sizeof(float) + 3u) & ~3u)
#define PATCH_SIZE_V4 ((__builtin_offsetof(patch_t, fx2_freeze) + 1u + 3u) & ~3u)
#define PATCH_SIZE_V5 ((__builtin_offsetof(patch_t, portamento) + sizeof(float) + 3u) & ~3u)
#define PATCH_SIZE_V6 ((__builtin_offsetof(patch_t, rings_model) + 1u + 3u) & ~3u)
#define PATCH_SIZE_V7 ((__builtin_offsetof(patch_t, gate_ring) + sizeof(float) + 3u) & ~3u)
#define PATCH_SIZE_V8 ((__builtin_offsetof(patch_t, lfo_mb_bias) + sizeof(float) + 3u) & ~3u)
#define PATCH_SIZE_V9 ((__builtin_offsetof(patch_t, lfo_fade) + sizeof(float) + 3u) & ~3u)
#define PATCH_SIZE_V10 ((__builtin_offsetof(patch_t, lfo_sync_div) + 1u + 3u) & ~3u)
#define PATCH_SIZE_V11 ((__builtin_offsetof(patch_t, large_ui) + 1u + 3u) & ~3u)
#define PATCH_SIZE_V12 ((__builtin_offsetof(patch_t, filter_drive_type) + 1u + 3u) & ~3u)
#define PATCH_SIZE_V13 ((__builtin_offsetof(patch_t, fx2_bark_p2) + 5u + 3u) & ~3u)
#define PATCH_SIZE_V14 ((__builtin_offsetof(patch_t, swarmz_mod) + 1u + 3u) & ~3u)

#define PATCH_MAGIC 0x43524331u       /* "CRC1" */
