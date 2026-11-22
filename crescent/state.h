/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 the Crescent project */
/* Shared types across Crescent's app-local modules (voice.c, seq.c, arp.c, fx.c, screen.c, app.c). Not meant
 * for reuse outside this app (unlike lib/ headers) -- that's why it lives here, not in lib/. */
#pragma once
#include <stdint.h>
#include <stddef.h>
#include "osc_bass.h"
#include "osc_harm.h"
#include "osc_sawx.h"
#include "filter_lp12.h"
#include "envelope_adsr.h"
#include "turing_machine.h"
#include "reverb_plate.h"
#include "plaits_voice.h"

#define POLY 4
#define NOTE_NONE (-1)
#define NSTEPS 16

/* ------------------------------------------------------------------- screens --- */
enum { SCR_HOME, SCR_SEQ, SCR_ARP, SCR_SEL, SCR_ENV, SCR_EDIT, SCR_LFO, SCR_FX, SCR_GLO, N_SCREEN };

enum { SEQ_KEYS, SEQ_STEP, N_SEQMODE };
enum { ARP_DISABLED, ARP_ARPEGGIATE, ARP_TURING, N_ARPMODE };
enum { ARPDIR_UP, ARPDIR_DOWN, ARPDIR_ASPLAYED, ARPDIR_RANDOM, N_ARPDIR };
#define N_ARPSUBDIV 4                      /* 1/4, 1/8, 1/16, 1/8T: arp.c's SUBDIV_TICKS */

/* SEL: ALGORITHM cycles nine engines: three original oscillators (osc_bass/osc_harm/osc_sawx, lib/osc_*.h) and
 * six real Mutable Instruments Plaits engines (lib/plaits_voice.h, PLAITS_*, wired in alongside the stand-ins,
 * not instead of them). K1-4 map to whichever is selected: the three stand-ins' own existing setters, or
 * Plaits' timbre/morph/harmonics (K1-3; K4 unused) for a PLAITS_* slot. See docs/ALPHA.md. */
enum { OSC_BASS, OSC_HARM, OSC_SAWX,
       OSC_PLAITS_VIRTUAL_ANALOG, OSC_PLAITS_WAVESHAPING, OSC_PLAITS_FM,
       OSC_PLAITS_GRAIN, OSC_PLAITS_WAVETABLE, OSC_PLAITS_STRING,
       N_OSC };
static inline int osc_is_plaits(int algo) { return algo >= OSC_PLAITS_VIRTUAL_ANALOG; }
static inline int osc_to_plaits_engine(int algo) { return algo - OSC_PLAITS_VIRTUAL_ANALOG; }

enum { LFO_TRIANGLE, LFO_SQUARE, LFO_RANDOM, N_LFOSHAPE };
/* LFODEST_ALGO (the spec's "ALGORITHM" destination) is reinterpreted as filter cutoff: modulating which
 * oscillator algorithm is selected isn't a continuous, modulatable thing. LFODEST_SELECT (the spec's "SELECT")
 * is a genuine no-op, same as SEL's own SELECT this alpha. See docs/ALPHA.md. */
enum { LFODEST_NONE, LFODEST_CUTOFF, LFODEST_OSCK1, LFODEST_OSCK2, LFODEST_OSCK3, LFODEST_OSCK4, N_LFODEST };
enum { FX_CLIP, FX_DELAY, FX_REVERB, N_FX };
enum { CLOCK_INTERNAL, CLOCK_EXTERNAL, N_CLOCKSRC };

/* ---------------------------------------------------------------------- voice --- */
typedef struct {
    int8_t note;              /* NOTE_NONE if free */
    uint8_t gate_on;           /* held (osc/filter run; envelope may still be releasing after this clears) */
    uint32_t age;              /* plat_ms() at note-on, for oldest-steal */
    osc_bass_t bass;
    osc_harm_t harm;
    osc_sawx_t sawx;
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
    filter_lp12_t filter;
    envelope_adsr_t env;
} voice_t;

/* ------------------------------------------------------------------ sequencer --- */
typedef struct {
    int8_t note;               /* NOTE_NONE: empty step */
} step_t;

typedef struct {
    uint8_t mode;              /* SEQ_* */
    uint8_t chord_hold;        /* KEYS: KNOB4 -- accumulate a chord until every key is released */
    uint32_t held_keys_phys;   /* physical keys currently down (plat_keys bitmask), for the chord-hold release rule */
    int8_t chord_notes[POLY];  /* KEYS + chord_hold: the notes currently sounding as a held chord (NOTE_NONE: unused) */

    uint8_t length;            /* STEP: 2..16 */
    uint8_t edit_step;         /* STEP: SELECT's current step, 0..length-1 */
    uint8_t playhead;          /* STEP: which step is current while playing */
    uint8_t running;           /* STEP: PLAY/STOP */
    uint8_t recording;         /* STEP: REC toggled on */
    int8_t playing_note;       /* STEP: the note currently sounding from the playhead, NOTE_NONE if none */
    float clock_phase;         /* 0..1 of one 1/16-note step, sample-accurate (seq.c) */
    step_t steps[NSTEPS];
} seq_t;

/* -------------------------------------------------------------------------- arp --- */
typedef struct {
    uint8_t mode;              /* ARP_* */
    uint8_t direction;         /* ARPDIR_* */
    uint8_t subdiv;            /* index into arp.c's SUBDIV_TICKS, 0..N_ARPSUBDIV-1 */
    uint8_t octaves;           /* 1..4 */
    float gate_len;            /* 0..1 of the subdivision */
    uint8_t hold;              /* K4: latch the held set after release */

    uint8_t tm_length;         /* TURING: 1..16 */
    tm_t tm;

    int8_t held[POLY];         /* the note-in set from SEQ, as last changed (NOTE_NONE: unused slots) */
    uint8_t held_n;
    uint8_t step_idx;          /* ARP: position in the up/down/as-played sequence */
    int8_t sounding_note;      /* the one note arp.c currently has on toward the voice engine, NOTE_NONE if none */

    float clock_phase;         /* 0..1 of one subdivision tick, sample-accurate (arp.c) */
    uint8_t gate_open;         /* 1 between a tick's note-on and its gate_len-scheduled note-off */
} arp_t;

/* ------------------------------------------------------------------------- fx --- */
typedef struct {
    float delay_buf[2][44100]; /* 1 s max at 44.1 kHz, stereo */
    uint32_t delay_pos, delay_len;
    float delay_lp[2];
    reverb_plate_t reverb;
} fx_state_t;

/* ---------------------------------------------------------------------- patch --- */
/* Everything SAVE persists. Sequencer/arp working state is not persisted this alpha (see docs/ALPHA.md). */
typedef struct {
    uint32_t magic;
    uint8_t osc_algo;                 /* OSC_* */
    float osc_k[4];                   /* 0..1, meaning depends on osc_algo (see screen.c's OSC_LABELS) */

    float env_a, env_d, env_s, env_r; /* seconds, seconds, 0..1, seconds */
    float filter_cutoff_hz, filter_reso, filter_env_amt, filter_keytrack;

    uint8_t lfo_shape, lfo_dest;
    float lfo_rate_hz, lfo_depth;

    uint8_t fx_algo;
    float fx_k[4];

    float tempo_bpm;
    uint8_t clock_source;             /* CLOCK_* */
    uint8_t midi_channel;             /* 0..15 */
} patch_t;

#define PATCH_MAGIC 0x43524331u       /* "CRC1" */
