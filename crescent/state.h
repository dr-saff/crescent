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

#define POLY 4 /* 4 voices (restored from 3 after unifying Plaits per-voice storage from 32 KiB -> 18 KiB;
    voice_max_poly() caps the heaviest physical-modelling/dual-circuit engines to 3 voices on Core 1) */
#define ARP_MAX_HELD 27 /* matches NKEYS (27): held/latched pitch pool capacity, decoupled from POLY voice count */
#define NOTE_NONE (-1)
#define NSTEPS 16

/* ------------------------------------------------------------------- screens --- */
enum { SCR_HOME, SCR_SEQ, SCR_ARP, SCR_SEL, SCR_ENV, SCR_EDIT, SCR_LFO, SCR_FX, SCR_GLO, N_SCREEN };

enum { SEQ_KEYS, SEQ_STEP, N_SEQMODE };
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

/* SEL: PRESET cycles engines: 24 Plaity (Mutable Instruments Plaits) engines (lib/plaits_voice.h)
 * and OSC_SAMPLER (lib/osc_sampler.h). */
enum { OSC_PLAITS_VIRTUAL_ANALOG, OSC_PLAITS_WAVESHAPING, OSC_PLAITS_FM,
       OSC_PLAITS_GRAIN, OSC_PLAITS_WAVETABLE, OSC_PLAITS_STRING,
       OSC_PLAITS_SWARM, OSC_PLAITS_MODAL, OSC_PLAITS_ADDITIVE,
       OSC_PLAITS_CHORD, OSC_PLAITS_NOISE, OSC_PLAITS_PARTICLE,
       OSC_PLAITS_BASS_DRUM, OSC_PLAITS_SNARE_DRUM, OSC_PLAITS_HI_HAT,
       OSC_PLAITS_SPEECH, OSC_PLAITS_VIRTUAL_ANALOG_VCF, OSC_PLAITS_PHASE_DISTORTION,
       OSC_PLAITS_WAVE_TERRAIN, OSC_PLAITS_STRING_MACHINE, OSC_PLAITS_CHIPTUNE,
       OSC_PLAITS_SIX_OP_1, OSC_PLAITS_SIX_OP_2, OSC_PLAITS_SIX_OP_3,
       OSC_SAMPLER,
       N_OSC };
static inline int osc_is_plaits(int algo) { return algo >= OSC_PLAITS_VIRTUAL_ANALOG && algo <= OSC_PLAITS_SIX_OP_3; }
static inline int osc_to_plaits_engine(int algo) { return algo - OSC_PLAITS_VIRTUAL_ANALOG; }

/* LFO_ASR: a free-running, self-looping ASR envelope used as an LFO shape (K1-4 remap to Attack/Sustain/
 * Release/Slope while it's selected; see docs/ALPHA.md). */
/* TURING and MARBLES: the arps' generators as stepped modulation, one step per LFO_DIV of the tempo. MARBLES took
 * RANDOM's place: with DEJA VU fully right and SPREAD at 50% it is a plain sample & hold. */
enum { LFO_TRIANGLE, LFO_SQUARE, LFO_TURING, LFO_MARBLES, LFO_ASR, LFO_STEPS, N_LFOSHAPE };
#define LFO_STEPS_MAX 16
enum { LFODIV_16TH, LFODIV_8TH, LFODIV_4TH, LFODIV_HALF, LFODIV_1BAR, LFODIV_2BAR, LFODIV_4BAR, N_LFODIV };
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
       LFODEST_SEQ_LEN, LFODEST_SEQ_RATE,
       N_LFODEST };
enum { FX_DISTORT, FX_GRAIN_CLOUD, FX_CLOUDY_STRETCH, FX_CLOUDY_LOOP, FX_CLOUDY_SPECTRAL,
       FX_GRAIN_BEADS, FX_PINGPONG, N_FX }; /* Global Cloudy Reverb lives on HOME (runs after every FX).
    FX_DELAY dropped for RAM (docs/HARDWARE_BRINGUP.md Phase 2). */
/* FX_DISTORT modes (inspired by Dreadbox Typhon / Sinevibes FX1), picked by ALGORITHM; S-CURVE first so older
 * saved patches (0 in the alignment-padding slot) keep their exact tanh saturation. */
enum { DIST_SCURVE, DIST_HARD, DIST_FOLD, DIST_TRI, DIST_SHRED, DIST_CRUSH, N_DIST };
/* EXTERNAL: MIDI clock (not followed yet); SYNC n: analog pulses on the TRS jack (app.c sync_poll), 1, 2, 4 or 24 a
 * quarter note (a pulse a 1/4, a 1/8 as Pocket Operators and Volcas, a 1/16, DIN sync's 24) */
enum { CLOCK_INTERNAL, CLOCK_EXTERNAL, CLOCK_SYNC4, CLOCK_SYNC8, CLOCK_SYNC16, CLOCK_SYNC24, N_CLOCKSRC };
/* GLO VOICES. POLY first: 0 is what an older saved patch has in this byte (the struct's tail padding). MONO and
 * UNISON play every note on 1/2/3 detuned voices together, last-note priority, returning to a note still held. */
enum { VMODE_POLY, VMODE_MONO, VMODE_UNI2, VMODE_UNI3, N_VMODE };

/* ---------------------------------------------------------------------- voice --- */
typedef struct {
    int8_t note;              /* NOTE_NONE if free */
    uint8_t gate_on;           /* held (osc/filter run; envelope may still be releasing after this clears) */
    uint32_t age;              /* plat_ms() at note-on, for oldest-steal */
    float vel;                 /* 0..1: scales the voice's output (TURING's ACCENT, RAINTREE's branch thickness) */
    float accent;              /* 0..1: TURING's accent on this note: opens the filter and drives it (voice.c) */
    float kt_mul, kt_amt;      /* cached keytrack (2^(kt*(note-60)/12) - 1) so fm_exp2f skips unchanged notes */
    int8_t kt_note;
    osc_sampler_t sampler;
    /* a union with max_align_t, not a GNU `__attribute__((aligned))` on the array itself: that attribute's
     * propagation to the *enclosing* struct's own alignment turned out to disagree between this file's two
     * translation units (voice.c's own compile vs. app.c's, folded into host/plat_host.c's unity build) --
     * 16-byte aligned in one, 4-byte in the other -- making sizeof(voice_t) itself differ by 8 bytes between
     * them and silently corrupting adjacent memory (voice_apply_env_times writing voices[3].env over the start
     * of `patch`). max_align_t is a plain C type, not an attribute, so every translation unit agrees on it. */
    union {
        uint8_t bytes[PLAITS_VOICE_BYTES];
        double align_d;    /* -std=c99: no max_align_t (C11); double/int64_t/a function pointer cover every
                             * alignment stmlib/Plaits' pointers and floats actually need on this host. */
        int64_t align_i;
        void (*align_fn)(void);
    } plaits_storage;
    float plaits_block[PLAITS_RENDER_BLOCK];
    uint32_t plaits_block_pos;         /* next unread sample in plaits_block */
    volatile uint8_t engine_busy;      /* 1 while voice_set_algo rebuilds its Plaits engine: the render plays silence */
    filter_multi_t filter;
    int16_t comb_mem[FILTER_COMB_LEN]; /* the filter's COMB delay line (filter.comb_buf points here) */
    envelope_adsr_t env;
} voice_t;

/* ------------------------------------------------------------------ sequencer --- */
#define STEP_NOTES 12          /* a step holds up to a 12-note chord: the arp's input, as keys held would be */
typedef struct {
    int8_t notes[STEP_NOTES];  /* NOTE_NONE: unused slots; all NOTE_NONE: an empty step */
} step_t;
/* STEP's K2 RATE: how long each step lasts, in quarter notes (seq.c SEQ_RATE_QN): 1/16 .. 8 bars */
enum { SEQRATE_16, SEQRATE_8, SEQRATE_4, SEQRATE_2, SEQRATE_1BAR, SEQRATE_2BAR, SEQRATE_4BAR, SEQRATE_8BAR, N_SEQRATE };

typedef struct {
    uint8_t mode;                      /* SEQ_* */
    uint8_t chord_hold;                /* KEYS: KNOB4 -- smart latch a chord until a fresh press after release */
    int8_t chord_repress;              /* KEYS + chord_hold: highlighted note held alone from idle (clears if released alone) */
    uint32_t held_keys_phys;           /* physical keys currently down (plat_keys bitmask), for smart latch */
    int8_t chord_notes[ARP_MAX_HELD];  /* KEYS + chord_hold: latched chord notes (NOTE_NONE: unused) */

    uint8_t length;            /* STEP: 2..16 */
    uint8_t edit_step;         /* STEP: SELECT's current step, 0..length-1 */
    uint8_t playhead;          /* STEP: which step is current while playing */
    uint8_t running;           /* STEP: PLAY/STOP */
    uint8_t recording;         /* STEP: REC toggled on */
    int8_t playing[STEP_NOTES]; /* STEP: the notes sounding from the playhead's step (NOTE_NONE: none) */
    uint8_t rate;              /* STEP: SEQRATE_*, each step's length */
    float clock_phase;         /* 0..1 of one step, sample-accurate (seq.c) */
    step_t steps[NSTEPS];
} seq_t;

/* -------------------------------------------------------------------------- arp --- */
/* One grown branch segment (the doc's section 3): position/shape attributes already normalized to
 * [-1,1]x[0,1]/[0,1] as grown, so drawing and the pitch/bend mapping can both read them directly. */
typedef struct {
    float x0, y0, x1, y1;      /* endpoints, tree space: x in [-1,1], y in [0,1] (0 = root, 1 = crown tip) */
    float thickness;           /* 0..1, pipe-model, normalized so the thickest trunk segment is 1.0 */
    float y_pos, x_pos;        /* the doc's y_pos/x_pos: the midpoint, same normalization as x0/y0 above */
    float length;              /* 0..1, normalized to the longest segment grown this tree */
    float excitation;          /* 0..1, set to 1 when a note fires on this branch, decays every UI frame:
                                 * the visualization's "vibrate" (app.c), not read for anything musical */
} rt_branch_t;

typedef struct {
    uint8_t branch;            /* RT_MAX_ACTIVE slots: which branch is sounding this note */
    int8_t note;               /* NOTE_NONE: the slot is free */
    uint32_t release_at_ms;    /* plat_ms() deadline for this note's own gate length */
} rt_active_t;

typedef struct {
    uint8_t mode;              /* ARP_* */
    uint8_t direction;         /* ARPDIR_* */
    uint8_t subdiv;            /* index into arp.c's SUBDIV_TICKS, 0..N_ARPSUBDIV-1 */
    uint8_t octaves;           /* 1..4 */
    float gate_len;            /* 0..1 of the subdivision */
    uint8_t hold;              /* SELECT in ARP_ARPEGGIATE: smart-latch held set after release (default ON) */

    uint8_t tm_length;         /* TURING: 1..16 */
    uint8_t tm_pos;            /* TURING: clocks so far, mod length: draws the register's bits where they stay put
                                * and the read head moving through them (app.c draw_turing_grid) */
    uint8_t tm_range;          /* TURING K2: the held notes over 1..4 octaves (the module's SCALE) */
    float tm_accent;           /* TURING K3: accent depth; which notes are accented comes from the register */
    float tm_legato;           /* TURING K4: share of notes tied into the next (glide, no retrigger) */
    uint8_t tm_tie;            /* TURING: the sounding note is tied: it holds until the next note glides from it */
    tm_t tm;

    marbles_t mb;              /* MARBLES: mono generative Cluster-gate + Beta-pitch sequencer */

    uint8_t rt_topology;       /* RAINTREE: RT_*; also regrows the tree when ALGORITHM changes it */
    uint8_t rt_n_branches;
    rt_branch_t rt_branches[RT_MAX_BRANCHES];
    int16_t rt_branch_parent[RT_MAX_BRANCHES]; /* parent branch index (-1 at root), for highlight propagation */
    float rt_speed, rt_centre, rt_spread, rt_bend; /* RAINTREE's K1-4, each 0..1 */
    float rt_next_event_s;     /* seconds left until the stochastic timer's next event (arp.c) */
    uint32_t rt_rng;
    uint8_t rt_n_live;         /* RAINTREE: branches grown so far (app.c animates 0..rt_n_branches); rain falls on these */
    int8_t rt_note_lo, rt_note_hi; /* RAINTREE: the lowest/highest note since the host tests' rt_range_reset */
    rt_active_t rt_active[RT_MAX_ACTIVE];

    int8_t held[ARP_MAX_HELD]; /* active/latched pitch pool from SEQ/MIDI (NOTE_NONE: unused slots) */
    uint8_t held_n;
    int8_t phys[ARP_MAX_HELD]; /* currently down input notes (physical + MIDI + STEP), for smart-hold reset */
    uint8_t phys_n;
    int8_t hold_repress;       /* highlighted note pressed alone from idle (keeps chord open while held; collapses if released alone) */
    uint8_t step_idx;          /* ARP: position in the up/down/as-played sequence */
    int8_t sounding_note;      /* the one mono note arp.c currently has on toward the voice engine, NOTE_NONE if none */

    float clock_phase;         /* 0..1 of one subdivision tick, sample-accurate (arp.c) */
    uint8_t gate_open;         /* 1 between a tick's note-on and its gate_len-scheduled note-off */

    /* DRONE: the held notes, sustained (1, or up to POLY in POLY x4), and a second MARBLES-style modulator (app.c) */
    int8_t dr_notes[POLY];     /* sounding (NOTE_NONE: none) */
    uint8_t dr_div;            /* K1 RATE: LFODIV_* */
    uint8_t dr_length;         /* K3 LENGTH: 1..16 */
    uint8_t dr_dest;           /* SELECT: LFODEST_*, the LFO's own list */
    float dr_dejavu;           /* K2 DEJA VU */
    float dr_depth;            /* K4 DEPTH (its SPREAD too, as the LFO's MARBLES) */
} arp_t;

/* A sample's modulation: up to two sources (the LFO, the DRONE's modulator), each with its destination
 * (LFODEST_*) and its value, depth in; voice.c and the FX add the sum of those aimed at a knob */
typedef struct {
    uint8_t dest[2];
    float v[2];
} mod_t;
static inline float mod_at(const mod_t *m, uint8_t dest)
{
    return (m->dest[0] == dest ? m->v[0] : 0.0f) + (m->dest[1] == dest ? m->v[1] : 0.0f);
}

/* ------------------------------------------------------------------------- fx --- */
/* FX_GRAIN_CLOUD and FX_GRAIN_BEADS (crescent/fx.c): both read a shared circular capture buffer through a
 * small pool of overlap-add grains, in the spirit of Mutable Instruments' Clouds (a frozen-buffer "texture"
 * granulator) and Beads (a pitched granular delay) -- technique informed by reading
 * third_party/vendor/mutable-instruments/{clouds,beads}/dsp/grain.h, not copied: an original, much simpler
 * plain-C implementation (no LUT envelopes, no interpolated buffer class). One buffer and one grain pool is
 * shared between both FX modes (they differ only in how fx.c maps K1-4 to grain position/pitch/density) rather
 * than doubling the memory footprint for two near-identical engines. FX_GRAIN_BUF_LEN (0.9 s mono at 44.1
 * kHz, ~155 KB) is deliberately shorter than Clouds' typical buffer: this is a bounded alpha on embedded RAM,
 * and 0.9 s is still enough for both a visible "freeze" texture and a felt delay time. Trimmed from an even
 * 1.0 s (was 44100) to close the last 7,184 bytes of a real device link's SRAM overflow -- the user's call,
 * not a mechanical default; see docs/HARDWARE_BRINGUP.md Phase 2. */
#define FX_GRAIN_BUF_LEN 79380 /* 1.8 s since the ring went 16-bit (was 0.9 s of floats): the same 155 KB */
#define FX_N_GRAINS 8
#define FX_DIFF_LEN (113 + 162 + 241 + 399) /* CLOUD TEXTURE's diffuser, its four allpasses (fx.c) */
typedef struct {
    float pos;      /* fractional read position into grain_buf, in samples */
    float pitch;    /* playback rate (1.0 = unison) */
    float age;      /* samples rendered so far, 0..len */
    float len;      /* grain length in samples */
    float wc, ws;   /* the Hann window's phasor (cos, sin of 2 pi age/len), rotated a step a sample: no cosine call */
    float rc, rs;   /* that step's rotation, cos and sin of 2 pi / len, set once at the spawn */
} fx_grain_t;

typedef struct {
    clouds_reverb_t reverb; /* Mutable Instruments Clouds' own reverb (lib/clouds_reverb.h), shared by FX_REVERB
        and K4's always-on send: never two passes at once (fx_process skips the send when FX_REVERB runs, folding
        K4 into that pass's time instead -- fx.c's fx_reverb). 32 KiB; replaced reverb_plate_t (~54 KiB), which
        sounded sparse and metallic on the first real device. */

    int16_t grain_buf[FX_GRAIN_BUF_LEN]; /* mono capture ring, shared by FX_GRAIN_CLOUD and FX_GRAIN_BEADS; 16-bit */
    uint32_t grain_write;
    fx_grain_t grains[FX_N_GRAINS];
    float grain_next_spawn;            /* samples until the next grain is spawned */
    uint32_t grain_rng;
    float grain_fb;                    /* FX_GRAIN_BEADS only: last wet sample, fed back into the capture ring */
    float bd_back;                     /* FX_GRAIN_BEADS' delay mode: the tap's distance, slewed toward TIME */
    float grain_gain;                  /* the grains' output level, eased toward 1/sqrt(their overlap) */
    int16_t diff_buf[FX_DIFF_LEN];     /* CLOUD TEXTURE's diffuser: four allpasses end to end, 16-bit */
    uint16_t diff_pos[4];
    float env_in;                      /* live input amplitude envelope (for FX screen visualizations) */
    float env_wet;                     /* live FX output/tail envelope (for FX screen visualizations) */
    uint32_t grain_spawn_count;        /* monotonic grain spawn counter (CLOUDS/BEADS UI sync) */
    uint8_t last_grain;                /* index 0..FX_N_GRAINS-1 of the most recently spawned grain */
    float dist_hp1, dist_hp2, dist_lp; /* FX_DISTORT: 2-pole pre-HPF / 1-pole post-LPF states */
    float crush_phase, crush_hold;     /* DIST_CRUSH: sample-rate decimation accumulator + held sample */
    float rv_lc[2];                    /* FX_REVERB's LO DAMP: the tail's one-pole low-pass, L and R (subtracted) */
    float pp_back, pp_lp[2];           /* FX_PINGPONG: the slewed delay time (samples), the loop's TONE, L and R */
    uint32_t pp_write;                 /* FX_PINGPONG: the write index into each half of grain_buf (L, then R) */
    uint8_t last_algo;                 /* the algorithm last run: a change clears the shared ring */
} fx_state_t;

/* ---------------------------------------------------------------------- patch --- */
/* Everything SAVE persists. Sequencer/arp working state is not persisted this alpha (see docs/ALPHA.md). */
typedef struct {
    uint32_t magic;
    uint8_t osc_algo;                 /* OSC_* */
    uint8_t sampler_inst;             /* OSC_SAMPLER SELECT: instrument index in bank (fits in alignment padding) */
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
    float reverb_send;                 /* GLO REVERB: the Clouds reverb after every FX (was FX K4). In the slot of the
                                        * old lfo_mb_spread, so saved patches still load */

    uint8_t fx_algo;
    uint8_t fx_dist_type;             /* DIST_* (FX_DISTORT ALGORITHM); fits in padding before fx_k so saved patches load as S-CURVE (0) */
    int8_t fx_pitch;                  /* -24..+24 st (ALGORITHM on Cloudy/Beady FX); fits in padding (0 = unison) */
    uint8_t fx_freeze;                /* 0/1 (OCT- + OCT+ chord on Cloudy/Beady FX); fits in padding (0 = live) */
    float fx_k[4];
    float fx_mix;                     /* 0..1, FX's SELECT: dry/wet, now uniform across all 5 algorithms
                                        * (replaces each algorithm's own fx_k[3]) */

    float tempo_bpm;
    uint8_t clock_source;             /* CLOCK_* */
    uint8_t midi_channel;             /* 0..15 */
    uint8_t voice_mode;               /* VMODE_* (GLO VOICES) */
    uint8_t filter_type;              /* FILTER_* (EDIT ALGORITHM); fits in tail padding so saved patches still load as LP 12 (0) */
    /* added 2026-11-27: a patch saved before (PATCH_SIZE_V1 bytes) loads, these set to their defaults */
    int8_t lfo_st_val[LFO_STEPS_MAX]; /* LFO STEPS: each step's level, -100..100 % */
    uint8_t lfo_st_length;            /* LFO STEPS: 1..16 */
    /* added 2026-12-04: HOME global Cloudy Reverb controls (K1-K4; reverb_send is HOME SELECT = MIX).
     * Patches saved before (PATCH_SIZE_V2 bytes) load with default reverb settings. */
    float rev_decay, rev_hi_damp, rev_lo_damp, rev_width;
} patch_t;
#define PATCH_SIZE_V1 ((__builtin_offsetof(patch_t, filter_type) + 1u + 3u) & ~3u)
#define PATCH_SIZE_V2 ((__builtin_offsetof(patch_t, lfo_st_length) + 1u + 3u) & ~3u)

#define PATCH_MAGIC 0x43524331u       /* "CRC1" */
