/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 the Crescent project */
/* A standard four-stage (attack/decay/sustain/release) envelope generator. Each stage runs on a normalized
 * progress `t` (0..1, a fixed per-sample increment set by that stage's duration) reshaped by a single
 * continuous `shape01` parameter -- 0 is snappy/exponential-feeling, 0.5 is linear, 1 is slow-starting/
 * logarithmic-feeling, a continuous sweep rather than a 2-way or N-way choice. One instance drives both the
 * amp (VCA) and, scaled by an external "env amount", the filter cutoff -- the caller reads
 * envelope_adsr_process() once a sample and applies it wherever it likes. Original implementation of a
 * standard technique. */
#pragma once
#include "fastmath.h"

enum { ENV_IDLE, ENV_ATTACK, ENV_DECAY, ENV_SUSTAIN, ENV_RELEASE };

typedef struct {
    float attack_inc, decay_inc, release_inc; /* per-sample delta to `t`: 1/(duration_s * sample_rate) */
    float sustain_level;       /* 0..1 */
    float shape01;              /* SELECT on ENV: 0 = exponential/snappy, 0.5 = linear, 1 = logarithmic */
    float t;                    /* normalized progress (0..1) through the current stage */
    float value;                /* current output, 0..1 */
    float release_start;        /* value captured at gate-off: release always falls from wherever it actually
                                  * was, not always from 1.0 (a release let go mid-attack/decay is shorter) */
    int stage;                  /* ENV_* */
} envelope_adsr_t;

static inline void envelope_adsr_init(envelope_adsr_t *e)
{
    e->attack_inc = e->decay_inc = e->release_inc = 0.0f;
    e->sustain_level = 1.0f;
    e->shape01 = 0.5f;
    e->t = 0.0f;
    e->value = 0.0f;
    e->release_start = 0.0f;
    e->stage = ENV_IDLE;
}

/* SELECT on ENV (crescent/app.c): a continuous exponential<->linear<->logarithmic shaper, not a discrete
 * choice (an earlier round had this as a 2-way LINEAR/EXPONENTIAL toggle; replaced per the user's own steer). */
static inline void envelope_adsr_set_shape(envelope_adsr_t *e, float shape01) { e->shape01 = fm_clampf(shape01, 0.0f, 1.0f); }

static inline void envelope_adsr_set(envelope_adsr_t *e, float attack_s, float decay_s, float sustain01,
                                      float release_s, float sample_rate)
{
    if (attack_s < 0.001f) attack_s = 0.001f;
    if (decay_s < 0.001f) decay_s = 0.001f;
    if (release_s < 0.001f) release_s = 0.001f;
    e->attack_inc = 1.0f / (attack_s * sample_rate);
    e->decay_inc = 1.0f / (decay_s * sample_rate);
    e->release_inc = 1.0f / (release_s * sample_rate);
    e->sustain_level = fm_clampf(sustain01, 0.0f, 1.0f);
}

static inline void envelope_adsr_gate_on(envelope_adsr_t *e) { e->stage = ENV_ATTACK; e->t = 0.0f; }
static inline void envelope_adsr_gate_off(envelope_adsr_t *e)
{
    if (e->stage != ENV_IDLE) { e->release_start = e->value; e->stage = ENV_RELEASE; e->t = 0.0f; }
}

static inline int envelope_adsr_active(const envelope_adsr_t *e) { return e->stage != ENV_IDLE; }

/* A hard, immediate silence (panic): drops the running state (stage, t, value) without touching the
 * attack_inc/decay_inc/release_inc/sustain_level/shape01 envelope_adsr_set/envelope_adsr_set_shape last
 * computed. envelope_adsr_init() looks like the obvious choice for a panic, but it also zeroes those -- fine
 * the first time (voice_init_all, before anything has set real values yet), a real bug as a repeatable panic
 * path (voice_all_off, called on every PLAY/STOP as of docs/ALPHA.md's transport-panic behavior): the next
 * note on that voice would have a zero attack_inc and stay stuck silently in ENV_ATTACK forever, found while
 * chasing a report that STEP/ARP playback stopped producing audio after the first PLAY press. */
static inline void envelope_adsr_silence(envelope_adsr_t *e)
{
    e->value = 0.0f;
    e->t = 0.0f;
    e->stage = ENV_IDLE;
}

/* The continuous exponential<->linear<->logarithmic shaping curve itself, shared by the real envelope
 * (below) and its visualization (crescent/app.c's draw_env_segment), so the picture always matches the
 * real curve: output = t^p, p = 2^((shape01 - 0.5) * ENV_SHAPE_K). p = 1 exactly at shape01 = 0.5 (linear);
 * p < 1 (shape01 toward 0) front-loads the rise/fall (reaches most of the way there quickly, then eases in --
 * reads as snappy/exponential); p > 1 (toward 1) back-loads it (slow start, fast finish -- reads as
 * logarithmic). ENV_SHAPE_K is tuned by feel, not derived from anything. */
#define ENV_SHAPE_K 4.0f
static inline float envelope_adsr_shape(float t, float shape01)
{
    float p = fm_exp2f((shape01 - 0.5f) * ENV_SHAPE_K);
    if (t <= 0.0f) return 0.0f;
    if (t >= 1.0f) return 1.0f;
    return fm_powf(t, p);
}

/* Advances one sample and returns the new value, 0..1. */
static inline float envelope_adsr_process(envelope_adsr_t *e)
{
    switch (e->stage) {
    case ENV_ATTACK:
        e->t += e->attack_inc;
        if (e->t >= 1.0f) { e->t = 0.0f; e->value = 1.0f; e->stage = ENV_DECAY; }
        else e->value = envelope_adsr_shape(e->t, e->shape01);
        break;
    case ENV_DECAY:
        e->t += e->decay_inc;
        if (e->t >= 1.0f) { e->t = 0.0f; e->value = e->sustain_level; e->stage = ENV_SUSTAIN; }
        else e->value = 1.0f - envelope_adsr_shape(e->t, e->shape01) * (1.0f - e->sustain_level);
        break;
    case ENV_SUSTAIN:
        e->value = e->sustain_level;
        break;
    case ENV_RELEASE:
        e->t += e->release_inc;
        if (e->t >= 1.0f) { e->t = 0.0f; e->value = 0.0f; e->stage = ENV_IDLE; }
        else e->value = e->release_start * (1.0f - envelope_adsr_shape(e->t, e->shape01));
        break;
    default:
        e->value = 0.0f;
        break;
    }
    return fm_flush(e->value);
}
