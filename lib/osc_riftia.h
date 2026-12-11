/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 the Crescent project */
/* RIFTIA: 16-partial non-Western / dissonant additive & ensemble oscillator inspired by the
 * 4ms Ensemble Oscillator. Fits completely inside voice_t.plaits_storage (0 B extra SRAM).
 * Strict single-precision float only (no double literals/calls, no 64-bit mul beside load). */
#pragma once
#include <stdint.h>
#include "fastmath.h"

#define RIFTIA_N          16
#define RIFTIA_N_TUNINGS  8

/* 65-entry quarter-wave signed 16-bit sine LUT (130 B Flash, 0 B SRAM; exact 256-step symmetry). */
static const int16_t RIFTIA_QSINE[65] = {
        0,   804,  1608,  2410,  3212,  4011,  4808,  5602,  6393,  7179,  7962,  8739,  9512, 10278, 11039, 11793,
    12539, 13279, 14010, 14732, 15446, 16151, 16846, 17530, 18204, 18868, 19519, 20159, 20787, 21403, 22005, 22594,
    23170, 23731, 24279, 24811, 25329, 25832, 26319, 26790, 27245, 27683, 28105, 28510, 28898, 29268, 29621, 29956,
    30273, 30571, 30852, 31113, 31356, 31580, 31785, 31971, 32137, 32285, 32412, 32521, 32609, 32678, 32728, 32757,
    32767
};

/* 8 curated non-Western & inharmonic partial ratio tables (Q8.8 fixed-point: ratio * 256, 256 B Flash).
 * Mostly non-consonant, with #3 OASIS as the rare consonant harbor. */
static const uint16_t RIFTIA_RATIOS[RIFTIA_N_TUNINGS][RIFTIA_N] = {
    /* 0 GOURD   (k+1)^0.76 compressed hollow wood/marimba */
    { 256, 379, 517, 643, 778, 916, 1052, 1190, 1336, 1485, 1644, 1805, 1974, 2145, 2330, 2522 },
    /* 1 PELOG   asymmetric Javanese Pelog shadow ratios */
    { 256, 276, 317, 384, 417, 507,  550,  635,  771,  835, 1014, 1101, 1272, 1541, 2022, 2547 },
    /* 2 SLENDRO equidistant 5-tone stretched metallophone */
    { 256, 294, 338, 389, 448, 515,  591,  681,  783,  901, 1037, 1193, 1372, 1577, 1815, 2086 },
    /* 3 OASIS   rare consonant harmonic series 1..16 */
    { 256, 512, 768, 1024, 1280, 1536, 1792, 2048, 2304, 2560, 2816, 3072, 3328, 3584, 3840, 4096 },
    /* 4 BOHLEN  Bohlen-Pierce 3^(k/13) tritave non-octave */
    { 256, 302, 358, 422, 502, 594,  704,  768,  909, 1075, 1270, 1503, 1779, 2107, 2304, 2714 },
    /* 5 CHLADNI physical circular plate & free-bar modes */
    { 256, 407, 548, 589, 678, 748,  809,  896,  922, 1039, 1085, 1178, 1306, 1395, 1567, 1766 },
    /* 6 PRIME   dense prime & 7/11/13-limit metallic clang */
    { 256, 340, 428, 596, 684, 940, 1108, 1452, 1620, 1964, 2476, 2637, 3149, 3507, 3661, 4019 },
    /* 7 GOLDEN  irrational phi-spiral partial cloud */
    { 256, 325, 414, 527, 670, 852, 1084, 1379, 1755, 2022, 2232, 2586, 2839, 3226, 3610, 4070 }
};

/* Divergent per-partial detune directions (-100..+100 -> -1..+1): opposing signs with uneven spread. */
static const int8_t RIFTIA_DET_DIR[RIFTIA_N] = {
    0, -85, 92, -64, 100, -95, 72, -58, 88, -100, 68, -82, 96, -74, 84, -90
};

typedef struct {
    uint32_t ph[RIFTIA_N];
    float amp[RIFTIA_N];
    float prev_s[RIFTIA_N];
    float drift_ph[RIFTIA_N];
    float note_f;
    float k[4];      /* 0=CENTR, 1=SHAPE, 2=TUNING, 3=DETUNE */
    float bumps;     /* SELECT: 0..1 spectral comb peaks */
    float twist;     /* ALGORITHM: 0..1 EnOsc-inspired Phase-Warp -> Cross-FM -> Soft Fold */
    float dc_x, dc_y;
} osc_riftia_t;

static inline float riftia_qsin(uint32_t idx)
{
    uint32_t q = (idx >> 6) & 3u;
    uint32_t p = idx & 63u;
    int32_t v = (q & 1u) ? (int32_t)RIFTIA_QSINE[64u - p] : (int32_t)RIFTIA_QSINE[p];
    return (float)((q & 2u) ? -v : v);
}

static inline float riftia_lut_u32(uint32_t ph)
{
    uint32_t idx = ph >> 24;
    float frac = (float)((ph >> 16) & 0xFFu) * (1.0f / 256.0f);
    float s0 = riftia_qsin(idx);
    float s1 = riftia_qsin((idx + 1u) & 255u);
    return (s0 + (s1 - s0) * frac) * (1.0f / 32767.0f);
}

static inline float riftia_cos_turns(float turns)
{
    int32_t fl = (int32_t)fm_floorf(turns);
    float f = turns - (float)fl;
    uint32_t ph = (uint32_t)(f * 4294967296.0f) + 0x40000000u;
    return riftia_lut_u32(ph);
}

#if defined(__clang__) && defined(__has_attribute)
#if __has_attribute(minsize)
#define RIFTIA_MINSIZE __attribute__((minsize, noinline))
#endif
#endif
#ifndef RIFTIA_MINSIZE
#define RIFTIA_MINSIZE
#endif

static RIFTIA_MINSIZE void riftia_eval_spectrum(float centr, float shape, float tuning, float detune, float bumps,
                                                float out_ratio[RIFTIA_N], float out_amp[RIFTIA_N])
{
    float ft = fm_clampf(tuning, 0.0f, 1.0f) * (float)(RIFTIA_N_TUNINGS - 1);
    int i0 = (int)ft;
    float tf;
    float width, d_curve, n_peaks, max_a = 0.001f;
    int k;
    if (i0 >= RIFTIA_N_TUNINGS - 1) { i0 = RIFTIA_N_TUNINGS - 2; tf = 1.0f; }
    else { tf = ft - (float)i0; }
    width = 0.46f - 0.37f * fm_clampf(shape, 0.0f, 1.0f);
    d_curve = detune * (0.25f + 0.75f * detune); /* fine ombak beating early, wild shear late */
    n_peaks = 1.0f + bumps * 5.0f;

    for (k = 0; k < RIFTIA_N; k++) {
        float r0 = (float)RIFTIA_RATIOS[i0][k] * (1.0f / 256.0f);
        float r1 = (float)RIFTIA_RATIOS[i0 + 1][k] * (1.0f / 256.0f);
        float base_r = r0 + (r1 - r0) * tf;
        float det_st = (float)RIFTIA_DET_DIR[k] * (0.01f * 1.85f) * d_curve;
        float r = base_r * fm_exp2f(det_st * (1.0f / 12.0f));
        float u = (float)k * (1.0f / (float)(RIFTIA_N - 1));
        float d = fm_fabsf(u - centr) / width;
        float d2 = d * d;
        float a = 1.0f / (1.0f + d2 * (1.0f + 0.45f * d2));
        if (k == 0) {
            float anchor = 0.32f * (1.0f - 0.55f * centr);
            if (a < anchor) a = anchor;
        }
        if (bumps > 0.005f) {
            float comb = 0.5f + 0.5f * riftia_cos_turns((u - centr) * n_peaks);
            a *= 1.0f - bumps * 0.88f * (1.0f - comb);
        }
        if (a > max_a) max_a = a;
        out_ratio[k] = r;
        out_amp[k] = a;
    }
    for (k = 0; k < RIFTIA_N; k++) out_amp[k] /= max_a;
}

static inline void osc_riftia_init(osc_riftia_t *s)
{
    int k;
    for (k = 0; k < RIFTIA_N; k++) {
        /* Golden-ratio staggered initial phases prevent a harsh DC spike on first note-on */
        s->ph[k] = (uint32_t)(k * 2654435761u);
        s->amp[k] = 0.0f;
        s->prev_s[k] = 0.0f;
        s->drift_ph[k] = (float)k * 0.0618034f;
    }
    s->note_f = 60.0f;
    s->k[0] = 0.35f; s->k[1] = 0.40f; s->k[2] = 0.14f; s->k[3] = 0.25f;
    s->bumps = 0.0f;
    s->twist = 0.30f;
    s->dc_x = 0.0f;
    s->dc_y = 0.0f;
}

static inline void osc_riftia_set_params(osc_riftia_t *s, float k0, float k1, float k2, float k3,
                                         float bumps, float twist)
{
    s->k[0] = fm_clampf(k0, 0.0f, 1.0f);
    s->k[1] = fm_clampf(k1, 0.0f, 1.0f);
    s->k[2] = fm_clampf(k2, 0.0f, 1.0f);
    s->k[3] = fm_clampf(k3, 0.0f, 1.0f);
    s->bumps = fm_clampf(bumps, 0.0f, 1.0f);
    s->twist = fm_clampf(twist, 0.0f, 1.0f);
}

static inline void osc_riftia_set_note(osc_riftia_t *s, float note_f)
{
    s->note_f = fm_clampf(note_f, 12.0f, 116.0f);
}

static inline void osc_riftia_note_on(osc_riftia_t *s, float note_f)
{
    s->note_f = fm_clampf(note_f, 12.0f, 116.0f);
}

static RIFTIA_MINSIZE void osc_riftia_render(osc_riftia_t *s, float *out, int n, float sr)
{
    float ratios[RIFTIA_N], tgt_amp[RIFTIA_N], amp_step[RIFTIA_N];
    uint32_t inc[RIFTIA_N];
    float f0 = 440.0f * fm_exp2f((s->note_f - 69.0f) * (1.0f / 12.0f));
    float inv_sr = 1.0f / (sr > 1.0f ? sr : 44100.0f);
    float hz_to_u32 = 4294967296.0f * inv_sr;
    float nyq_lo = 0.38f * sr, nyq_hi = 0.46f * sr;
    float inv_nyq_span = 1.0f / (nyq_hi - nyq_lo);
    float inv_n = 1.0f / (float)(n > 0 ? n : 1);
    float det = s->k[3];
    float drift_depth = det * det * 0.017f; /* up to +-29 cents alive ombak/chaotic wander at high DETUNE */
    float drift_speed = (0.18f + det * 1.45f) * (float)n * inv_sr;
    float sum_sq = 0.0f, norm;
    float tw = s->twist;
    /* 4ms Ensemble Oscillator-inspired Twist stages:
     * 0..35% self phase-warp (warm reed/brass), 30..75% adjacent Cross-FM (liquid metal/bells),
     * 60..100% soft LUT sine-fold on ensemble sum (complex snarling choir). */
    float self_fm = fm_clampf(tw * 2.6f, 0.0f, 1.0f) * 0.46f;
    float xfm     = fm_clampf((tw - 0.28f) * 1.9f, 0.0f, 1.0f) * 0.92f;
    float fold_m  = fm_clampf((tw - 0.60f) * 2.5f, 0.0f, 1.0f);
    float fold_g  = 1.0f + fold_m * 2.4f;
    uint32_t active_mask = 0u;
    int k, i;

    riftia_eval_spectrum(s->k[0], s->k[1], s->k[2], det, s->bumps, ratios, tgt_amp);

    for (k = 0; k < RIFTIA_N; k++) {
        float freq, a, dp;
        /* Autonomous triangle-wave drift per partial (zero trig!) */
        dp = s->drift_ph[k] + drift_speed * (0.75f + 0.13f * (float)k);
        if (dp >= 1.0f) dp -= 1.0f;
        s->drift_ph[k] = dp;
        {
            float tri = dp < 0.5f ? (dp * 4.0f - 1.0f) : (3.0f - dp * 4.0f);
            float drift_mul = 1.0f + tri * drift_depth * (k == 0 ? 0.15f : 1.0f);
            freq = f0 * ratios[k] * drift_mul;
        }
        a = tgt_amp[k];
        if (freq >= nyq_hi) {
            a = 0.0f;
            inc[k] = 0u;
        } else {
            if (freq > nyq_lo) a *= (nyq_hi - freq) * inv_nyq_span;
            if (freq < 8.0f) freq = 8.0f;
            inc[k] = (uint32_t)(freq * hz_to_u32);
        }
        tgt_amp[k] = a;
        sum_sq += a * a;
    }

    norm = 0.50f / fm_sqrtf(sum_sq + 0.22f);
    for (k = 0; k < RIFTIA_N; k++) {
        float ta = tgt_amp[k] * norm;
        amp_step[k] = (ta - s->amp[k]) * inv_n;
        if (ta > 0.0015f || s->amp[k] > 0.0015f) active_mask |= (1u << k);
    }

    for (i = 0; i < n; i++) {
        float sum = 0.0f;
        float prev_out = s->prev_s[RIFTIA_N - 1] * 0.35f; /* subtle wrap feedback into partial 0 */
        for (k = 0; k < RIFTIA_N; k++) {
            float ak = s->amp[k] + amp_step[k];
            s->amp[k] = ak;
            if (!(active_mask & (1u << k))) {
                s->prev_s[k] = 0.0f;
                continue;
            }
            s->ph[k] += inc[k];
            {
                float pm = self_fm * s->prev_s[k] + xfm * prev_out;
                /* Convert phase modulation (radians / 2pi -> 0..1 turns -> u32 offset) */
                int32_t pm_i = (int32_t)(pm * 683565275.0f); /* 2^32 / (2*pi) */
                float sv = riftia_lut_u32(s->ph[k] + (uint32_t)pm_i);
                s->prev_s[k] = sv;
                prev_out = sv;
                sum += sv * ak;
            }
        }
        if (fold_m > 0.001f) {
            /* Smooth EnOsc-style sine wavefolder via shared LUT */
            float fph = sum * fold_g * 0.25f;
            float wf = fph - fm_floorf(fph);
            float folded = riftia_lut_u32((uint32_t)(wf * 4294967296.0f)) * 0.72f;
            sum = sum + (folded - sum) * fold_m;
        }
        /* Gentle 1-pole DC blocker (~15 Hz) + soft clip */
        {
            float y = sum - s->dc_x + 0.996f * s->dc_y;
            s->dc_x = sum;
            s->dc_y = y;
            if (y > 0.95f) y = 0.95f + 0.05f * (y - 0.95f) / (1.0f + (y - 0.95f));
            else if (y < -0.95f) y = -0.95f + 0.05f * (y + 0.95f) / (1.0f - (y + 0.95f));
            out[i] = y;
        }
    }
}
