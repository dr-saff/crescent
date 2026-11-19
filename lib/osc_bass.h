/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 the Crescent project */
/* Bass: a west-coast-style low end/lead voice, after the description of Noise Engineering's "Bass" mode for
 * the MicroFreak (noiseengineering.us/blog/microfreak): "a waveshaping mode built on a quadrature oscillator
 * with wavefolding", with Saturate, Fold and Noise controls. Original implementation (see lib/osc_common.h for
 * what it is and is not based on): a sine and its quadrature (90-degree-shifted) partner are combined to break
 * the symmetry a single sine would fold into just more sine, then driven through saturation and a wavefolder.
 * One voice; stack several for a chord the way the rest of this codebase's voices do (see lib/touch.h, or
 * app_render in template/app.c, for how a voice is usually driven per note). */
#pragma once
#include <stdint.h>
#include "osc_common.h"

typedef struct {
    float phase;      /* 0..1 turns */
    float freq;       /* cycles per sample (set via osc_bass_set_freq) */
    float saturate;   /* 0..1 */
    float fold;       /* 0..1 */
    float noise_mix;  /* 0..1 */
    uint32_t rng;
} osc_bass_t;

static inline void osc_bass_init(osc_bass_t *o, uint32_t seed)
{
    o->phase = 0.0f;
    o->freq = 0.0f;
    o->saturate = 0.0f;
    o->fold = 0.0f;
    o->noise_mix = 0.0f;
    o->rng = seed ? seed : 2463534242U;
}

static inline void osc_bass_set_freq(osc_bass_t *o, float hz, float sample_rate)
{
    o->freq = hz / sample_rate;
}

static inline void osc_bass_set_saturate(osc_bass_t *o, float v01) { o->saturate = fm_clampf(v01, 0.0f, 1.0f); }
static inline void osc_bass_set_fold(osc_bass_t *o, float v01) { o->fold = fm_clampf(v01, 0.0f, 1.0f); }
static inline void osc_bass_set_noise(osc_bass_t *o, float v01) { o->noise_mix = fm_clampf(v01, 0.0f, 1.0f); }

/* One sample, roughly -1..1 (the fold can occasionally push a little past that; the caller's mix/gain stage
 * should expect it, same as any wavefolder). */
static inline float osc_bass_process(osc_bass_t *o)
{
    float quadrature, x, drive, fold_drive;

    o->phase += o->freq;
    if (o->phase >= 1.0f)
        o->phase -= 1.0f;

    quadrature = fm_sin_turns(o->phase + 0.25f);
    x = fm_sin_turns(o->phase) * (1.0f + 0.5f * quadrature);  /* asymmetric before it folds, or folding a pure
                                                                * sine just makes a smaller sine */
    if (o->noise_mix > 0.0f)
        x += o->noise_mix * 0.4f * osc_noise(&o->rng);

    drive = 1.0f + o->saturate * 6.0f;
    x = fm_tanhf(x * drive) / fm_tanhf(drive);     /* saturate=0 keeps unity gain through the tanh */

    fold_drive = 1.0f + o->fold * 7.0f;
    return osc_wavefold(x * fold_drive);
}

static inline void osc_bass_render(osc_bass_t *o, float *out, uint32_t n)
{
    uint32_t i;
    for (i = 0; i < n; i++)
        out[i] = osc_bass_process(o);
}
