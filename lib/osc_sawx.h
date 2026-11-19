/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 the Crescent project */
/* SawX: a supersaw-style voice, after Noise Engineering's own description of the MicroFreak's "SawX" mode
 * (noiseengineering.us/blog/microfreak): "a supersaw-style mode with chorus and phase modulation", with Saw
 * Mod, Shape and Noise controls. Original implementation (see lib/osc_common.h): CRESCENT_SAWX_VOICES
 * band-limited (polyBLEP) sawtooths, detuned apart by `shape`, summed; `saw_mod` drives a shared slow sine
 * added to each voice's phase (a cheap stand-in for a modulated chorus delay line, lighter on RAM -- Noise
 * Engineering's own "chorus" is undocumented, so this is a judgment call, not a known match). */
#pragma once
#include <stdint.h>
#include "osc_common.h"

#define CRESCENT_SAWX_VOICES 7

typedef struct {
    float phase[CRESCENT_SAWX_VOICES];
    float detune[CRESCENT_SAWX_VOICES]; /* ratio around 1.0, set by osc_sawx_set_shape */
    float freq;                         /* cycles per sample, the center frequency */
    float shape;                        /* 0..1: detune spread, 0 = unison */
    float saw_mod;                      /* 0..1: shared slow phase-mod depth */
    float noise_mix;                    /* 0..1 */
    float mod_phase;                    /* the shared slow modulator, 0..1 turns */
    uint32_t rng;
} osc_sawx_t;

static inline float osc_sawx__blep(float t, float dt)
{
    if (dt <= 0.0f)
        return 0.0f;
    if (t < dt) {
        t /= dt;
        return t + t - t * t - 1.0f;
    }
    if (t > 1.0f - dt) {
        t = (t - 1.0f) / dt;
        return t * t + t + t + 1.0f;
    }
    return 0.0f;
}

static inline void osc_sawx__recalc_detune(osc_sawx_t *o)
{
    int i;
    /* spread voices evenly from -shape*maxCents to +shape*maxCents; the middle voice(s) stay near center */
    float max_cents = 24.0f; /* a moderate supersaw spread at shape=1 */
    for (i = 0; i < CRESCENT_SAWX_VOICES; i++) {
        float pos = (float)i / (float)(CRESCENT_SAWX_VOICES - 1) * 2.0f - 1.0f; /* -1..1 */
        float cents = pos * max_cents * o->shape;
        o->detune[i] = fm_exp2f(cents / 1200.0f);
    }
}

static inline void osc_sawx_init(osc_sawx_t *o, uint32_t seed)
{
    int i;
    for (i = 0; i < CRESCENT_SAWX_VOICES; i++) {
        /* spread the starting phases so the voices don't all click together at freq changes */
        o->phase[i] = (float)i / (float)CRESCENT_SAWX_VOICES;
    }
    o->freq = 0.0f;
    o->shape = 0.3f;
    o->saw_mod = 0.0f;
    o->noise_mix = 0.0f;
    o->mod_phase = 0.0f;
    o->rng = seed ? seed : 2463534242U;
    osc_sawx__recalc_detune(o);
}

static inline void osc_sawx_set_freq(osc_sawx_t *o, float hz, float sample_rate) { o->freq = hz / sample_rate; }
static inline void osc_sawx_set_shape(osc_sawx_t *o, float v01)
{
    o->shape = fm_clampf(v01, 0.0f, 1.0f);
    osc_sawx__recalc_detune(o);
}
static inline void osc_sawx_set_saw_mod(osc_sawx_t *o, float v01) { o->saw_mod = fm_clampf(v01, 0.0f, 1.0f); }
static inline void osc_sawx_set_noise(osc_sawx_t *o, float v01) { o->noise_mix = fm_clampf(v01, 0.0f, 1.0f); }

/* One sample, roughly -1..1 (summed voices are normalized by count). */
static inline float osc_sawx_process(osc_sawx_t *o)
{
    int i;
    float x = 0.0f, mod;

    o->mod_phase += o->freq * 0.015f + 0.00002f; /* slow relative to the note, never fully static */
    if (o->mod_phase >= 1.0f)
        o->mod_phase -= 1.0f;
    mod = fm_sin_turns(o->mod_phase) * o->saw_mod * 0.05f; /* a small shared phase wobble = chorus-ish motion */

    for (i = 0; i < CRESCENT_SAWX_VOICES; i++) {
        float dt = o->freq * o->detune[i];
        float ph = o->phase[i] + mod * (float)(i + 1) / (float)CRESCENT_SAWX_VOICES; /* each voice wobbles a
                                                                                       * little differently */
        float saw;
        ph -= fm_floorf(ph);
        saw = 2.0f * ph - 1.0f;
        saw -= osc_sawx__blep(ph, dt);
        x += saw;

        o->phase[i] += dt;
        if (o->phase[i] >= 1.0f)
            o->phase[i] -= 1.0f;
    }
    x *= 1.0f / (float)CRESCENT_SAWX_VOICES;

    if (o->noise_mix > 0.0f)
        x += o->noise_mix * 0.3f * osc_noise(&o->rng);
    return x;
}

static inline void osc_sawx_render(osc_sawx_t *o, float *out, uint32_t n)
{
    uint32_t i;
    for (i = 0; i < n; i++)
        out[i] = osc_sawx_process(o);
}
