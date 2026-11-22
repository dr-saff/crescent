/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 the Crescent project */
/* A standard four-stage (attack/decay/sustain/release) envelope generator, exponential-ish segments (each stage
 * moves a fixed fraction of its remaining distance per sample, the classic cheap analog-style envelope curve:
 * no per-sample transcendental calls). One instance drives both the amp (VCA) and, scaled by an external "env
 * amount", the filter cutoff -- the caller reads envelope_adsr_value() once a sample and applies it wherever it
 * likes. Original implementation of a standard technique. */
#pragma once
#include "fastmath.h"

enum { ENV_IDLE, ENV_ATTACK, ENV_DECAY, ENV_SUSTAIN, ENV_RELEASE };

typedef struct {
    float attack_coef, decay_coef, release_coef; /* per-sample coefficients, recalculated on a time change */
    float sustain_level;                          /* 0..1 */
    float value;                                   /* current output, 0..1 */
    int stage;                                     /* ENV_* */
} envelope_adsr_t;

static inline void envelope_adsr_init(envelope_adsr_t *e)
{
    e->attack_coef = e->decay_coef = e->release_coef = 0.0f;
    e->sustain_level = 1.0f;
    e->value = 0.0f;
    e->stage = ENV_IDLE;
}

/* seconds: clamped to a sane minimum so a stage never divides toward infinity. */
static inline float envelope_adsr__coef(float seconds, float sample_rate)
{
    if (seconds < 0.001f) seconds = 0.001f;
    /* reach ~95% of the way in `seconds`: 1 - 0.05^(1/n), n = seconds*sample_rate */
    return 1.0f - fm_powf(0.05f, 1.0f / (seconds * sample_rate));
}

static inline void envelope_adsr_set(envelope_adsr_t *e, float attack_s, float decay_s, float sustain01,
                                      float release_s, float sample_rate)
{
    e->attack_coef = envelope_adsr__coef(attack_s, sample_rate);
    e->decay_coef = envelope_adsr__coef(decay_s, sample_rate);
    e->release_coef = envelope_adsr__coef(release_s, sample_rate);
    e->sustain_level = fm_clampf(sustain01, 0.0f, 1.0f);
}

static inline void envelope_adsr_gate_on(envelope_adsr_t *e) { e->stage = ENV_ATTACK; }
static inline void envelope_adsr_gate_off(envelope_adsr_t *e) { if (e->stage != ENV_IDLE) e->stage = ENV_RELEASE; }

static inline int envelope_adsr_active(const envelope_adsr_t *e) { return e->stage != ENV_IDLE; }

/* Advances one sample and returns the new value, 0..1. */
static inline float envelope_adsr_process(envelope_adsr_t *e)
{
    switch (e->stage) {
    case ENV_ATTACK:
        e->value += (1.02f - e->value) * e->attack_coef; /* overshoot target: a true asymptote never quite arrives */
        if (e->value >= 1.0f) { e->value = 1.0f; e->stage = ENV_DECAY; }
        break;
    case ENV_DECAY:
        e->value += (e->sustain_level - e->value) * e->decay_coef;
        if (fm_fabsf(e->value - e->sustain_level) < 0.001f) { e->value = e->sustain_level; e->stage = ENV_SUSTAIN; }
        break;
    case ENV_SUSTAIN:
        e->value = e->sustain_level;
        break;
    case ENV_RELEASE:
        e->value += (0.0f - e->value) * e->release_coef;
        if (e->value <= 0.0005f) { e->value = 0.0f; e->stage = ENV_IDLE; }
        break;
    default:
        e->value = 0.0f;
        break;
    }
    return fm_flush(e->value);
}
