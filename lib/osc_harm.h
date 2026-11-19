/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 the Crescent project */
/* Harm: an additive voice, after Noise Engineering's own description of the MicroFreak's "Harm" mode
 * (noiseengineering.us/blog/microfreak): "the basic oscillator is a sinusoidal additive synth -- similar to
 * Basimilus [Iteritas]", with a "Rectification" control described as acting "like a partial-level half fold".
 * Original implementation (see lib/osc_common.h): a bank of harmonically-related sines, each with its own
 * level, summed; "brightness" tilts the level of higher harmonics down as it decreases; "rectification" folds
 * (half-wave rectifies) each harmonic's own level before summing, which is a reasonable literal reading of
 * "partial-level half fold" -- NE has not published the exact DSP, so this is this codebase's own reading of
 * that phrase, not a confirmed match. This sums each harmonic's sine directly (one fm_sin_turns call per
 * harmonic per sample); third_party/vendor/daisysp's HarmonicOscillator (Source/Synthesis/harmonic_osc.h, MIT,
 * itself ported from Plaits' harmonic_oscillator.h by Emilie Gillet) gets the same kind of sound from a
 * Chebyshev-polynomial recurrence instead, at a fraction of the CPU cost -- worth moving to if this turns out
 * too expensive on real hardware; CRESCENT_HARM_PARTIALS below is the knob for that trade-off meanwhile. */
#pragma once
#include <stdint.h>
#include "osc_common.h"

#define CRESCENT_HARM_PARTIALS 12

typedef struct {
    float phase;                         /* 0..1 turns, the fundamental */
    float freq;                          /* cycles per sample */
    float brightness;                    /* 0..1: 0 is just the fundamental, 1 is a flat stack */
    float rectify;                       /* 0..1: partial-level half fold */
    float level[CRESCENT_HARM_PARTIALS]; /* recomputed by osc_harm_set_brightness; read-only to the caller */
} osc_harm_t;

static inline void osc_harm_recalc(osc_harm_t *o)
{
    int i;
    float sum = 0.0f;
    for (i = 0; i < CRESCENT_HARM_PARTIALS; i++) {
        /* a gentle 1/n-ish rolloff, flattened toward equal level as brightness -> 1 */
        float natural = 1.0f / (float)(i + 1);
        o->level[i] = natural + o->brightness * (1.0f - natural);
        if (o->rectify > 0.0f) {
            float folded = fm_fabsf(o->level[i]) * (1.0f - o->rectify) +
                            fm_fabsf(fm_sin_turns(o->level[i] * 0.25f)) * o->rectify;
            o->level[i] = folded;
        }
        sum += o->level[i];
    }
    if (sum > 0.0f) {
        float norm = 1.0f / sum;
        for (i = 0; i < CRESCENT_HARM_PARTIALS; i++)
            o->level[i] *= norm;
    }
}

static inline void osc_harm_init(osc_harm_t *o)
{
    o->phase = 0.0f;
    o->freq = 0.0f;
    o->brightness = 0.5f;
    o->rectify = 0.0f;
    osc_harm_recalc(o);
}

static inline void osc_harm_set_freq(osc_harm_t *o, float hz, float sample_rate) { o->freq = hz / sample_rate; }
static inline void osc_harm_set_brightness(osc_harm_t *o, float v01)
{
    o->brightness = fm_clampf(v01, 0.0f, 1.0f);
    osc_harm_recalc(o);
}
static inline void osc_harm_set_rectify(osc_harm_t *o, float v01)
{
    o->rectify = fm_clampf(v01, 0.0f, 1.0f);
    osc_harm_recalc(o);
}

/* One sample, -1..1. Drops a harmonic once it is past Nyquist (freq*(i+1) >= 0.5 cycles/sample) instead of
 * aliasing it. */
static inline float osc_harm_process(osc_harm_t *o)
{
    int i;
    float x = 0.0f;
    o->phase += o->freq;
    if (o->phase >= 1.0f)
        o->phase -= 1.0f;
    for (i = 0; i < CRESCENT_HARM_PARTIALS; i++) {
        float hf = o->freq * (float)(i + 1);
        if (hf >= 0.5f)
            break;
        x += o->level[i] * fm_sin_turns(o->phase * (float)(i + 1));
    }
    return x;
}

static inline void osc_harm_render(osc_harm_t *o, float *out, uint32_t n)
{
    uint32_t i;
    for (i = 0; i < n; i++)
        out[i] = osc_harm_process(o);
}
