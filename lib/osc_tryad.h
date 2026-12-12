/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 the Crescent project */
/* TRYADS: Coupled triple physical-modeling resonators (Body A <-> Body B <-> Body C) arranged in an
 * asymmetric 3-node feedback triangle with irregular multi-edge topology/drive/filter/ratio curves,
 * continuous 17-stop 3-body cross-material morphing, and staggered 3-phase CdS vactrol-sag cycles.
 *
 * Dual-mode architecture:
 *   - OSC_TRYAD: playable mono voice with physical strike + amplitude-regulated bow/reed sustainer
 *                across all 3 bodies (zero dead zones across COUPLE=0..100%) + KS CYCLE vactrol waves.
 *   - FX_TRYAD:  true stereo 3-body coupled resonator (Body A -> L, Body B -> Center, Body C -> R).
 *
 * Hardware invariants:
 *   - Pure single-precision float, zero double, zero SPI-Flash LUTs in hot loops.
 *   - Zero static mutable state (100% Core-1 / Core-2 reentrant).
 *   - sizeof(tryad_t) ~ 12.7 KiB (fits comfortably inside voice_t.plaits_storage [18 KiB] AND fx_slot_t.mem [96 KiB]). */
#pragma once
#include <stdint.h>
#include "osc_dryad.h"

/* 17-stop continuous 3-body cross-material path (0=WOOD, 1=SKIN, 2=METAL, 3=REED, 4=TWIN-T).
 * Covers ALL 5 pure triads + 12 irregular 2- and 3-material combinations; strictly ONE body changes per step:
 *  0:WOOD   1:W-S-W  2:W-S-M  3:S-S-M  4:SKIN   5:S-M-S  6:S-M-R  7:M-M-R  8:METAL
 *  9:M-R-M 10:M-R-T 11:R-R-T 12:REED  13:T-R-R 14:T-W-R 15:T-W-T 16:TWIN-T */
static const uint8_t TRYAD_TRIP_A[17] = { 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 4, 4, 4, 4 };
static const uint8_t TRYAD_TRIP_B[17] = { 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 3, 0, 0, 4 };
static const uint8_t TRYAD_TRIP_C[17] = { 0, 0, 2, 2, 1, 1, 3, 3, 2, 2, 4, 4, 3, 3, 3, 4, 4 };

static inline void tryad_morph_weights(float m01, float w[3][5])
{
    float p = fm_clampf(m01, 0.0f, 1.0f) * 16.0f;
    int idx = (int)p;
    float f;
    int b, i;
    if (idx < 0) idx = 0;
    if (idx > 15) idx = 15;
    f = p - (float)idx;
    for (b = 0; b < 3; b++)
        for (i = 0; i < 5; i++) w[b][i] = 0.0f;
    w[0][TRYAD_TRIP_A[idx]]     += 1.0f - f;
    w[0][TRYAD_TRIP_A[idx + 1]] += f;
    w[1][TRYAD_TRIP_B[idx]]     += 1.0f - f;
    w[1][TRYAD_TRIP_B[idx + 1]] += f;
    w[2][TRYAD_TRIP_C[idx]]     += 1.0f - f;
    w[2][TRYAD_TRIP_C[idx + 1]] += f;
}

/* Irregular 11-stop 3-body pitch triad table (Body A = 0 st, Body B = stB, Body C = stC) */
static const float TRYAD_RATIO_STB[11] = {
    -12.0f,  0.18f,  3.0f,  5.0f,  6.0f,  7.0f,  3.86f, -7.0f,  6.02f,  9.30f, 12.0f
};
static const float TRYAD_RATIO_STC[11] = {
      7.0f, -0.14f,  7.0f, 12.0f, 11.0f, 14.0f,  9.69f, 13.0f, 14.64f, 19.80f, 24.0f
};

static inline void tryad_ratio_st(float k_ratio, float *stB, float *stC)
{
    float p = fm_clampf(k_ratio, 0.0f, 1.0f) * 10.0f;
    int idx = (int)p;
    float f;
    if (idx < 0) idx = 0;
    if (idx > 9) idx = 9;
    f = p - (float)idx;
    *stB = TRYAD_RATIO_STB[idx] + f * (TRYAD_RATIO_STB[idx + 1] - TRYAD_RATIO_STB[idx]);
    *stC = TRYAD_RATIO_STC[idx] + f * (TRYAD_RATIO_STC[idx + 1] - TRYAD_RATIO_STC[idx]);
}

typedef struct {
    /* Three 1024-sample waveguide delay lines (~43 Hz floor at 44.1 kHz, 12 KiB total) */
    float d[3][DRYAD_DLEN];
    uint32_t wr[3];

    /* Per-body waveguide loop LP, in-loop DC blocker, dispersion allpass, TPT SVF / Twin-T */
    float lp[3];
    float wg_dc[3];
    float ap_x[3], ap_y[3];
    float sv_ic1[3], sv_ic2[3];

    /* Per-edge coupling tilt LP/HP (edge 0: C->A, edge 1: A->B, edge 2: B->C) & output DC blockers */
    float f_lp[3], f_hp_x[3], f_hp_y[3];
    float dc_x[3], dc_y[3];

    /* Nonlinear dynamics: per-body envelopes & staggered 3-phase 2-pole CdS vactrol governors */
    float env[3];
    float sag1[3], sag2[3];
    float sag_lfo;
    float exc_env, exc_atk, exc_lp;
    float retrig_duck;
    float prev_y[3];

    /* Smoothed per-body & per-edge targets (zero zipper noise) */
    float sm_len[3];
    float sm_g[3];
    float sm_ce[3];
    float sm_rev;

    /* Parameters (0..1) */
    float k_couple;
    float k_drive;
    float k_ratio;
    float k_filter;
    float k_cycle;
    float k_morph;

    float note;
    float vel;
    uint32_t rng;
    uint8_t excited;
    uint8_t snap_pitch;
} tryad_t;

static inline void tryad_init(tryad_t *t, uint32_t seed)
{
    uint32_t i;
    int b;
    for (b = 0; b < 3; b++) {
        for (i = 0; i < DRYAD_DLEN; i++) t->d[b][i] = 0.0f;
        t->wr[b] = 0u;
        t->lp[b] = t->wg_dc[b] = 0.0f;
        t->ap_x[b] = t->ap_y[b] = 0.0f;
        t->sv_ic1[b] = t->sv_ic2[b] = 0.0f;
        t->f_lp[b] = t->f_hp_x[b] = t->f_hp_y[b] = 0.0f;
        t->dc_x[b] = t->dc_y[b] = 0.0f;
        t->env[b] = 0.0f;
        t->sag1[b] = t->sag2[b] = 0.0f;
        t->prev_y[b] = 0.0f;
    }
    t->sm_len[0] = 168.0f; t->sm_len[1] = 112.0f; t->sm_len[2] = 75.0f;
    t->sm_g[0] = 0.018f;   t->sm_g[1] = 0.028f;   t->sm_g[2] = 0.042f;
    t->sm_ce[0] = t->sm_ce[1] = t->sm_ce[2] = 0.25f;
    t->sm_rev = 0.2f;
    t->sag_lfo = 0.0f;
    t->exc_env = 0.0f;
    t->exc_atk = 0.0f;
    t->exc_lp = 0.0f;
    t->retrig_duck = 0.0f;
    t->k_couple = 0.45f;
    t->k_drive = 0.30f;
    t->k_ratio = 0.50f;
    t->k_filter = 0.50f;
    t->k_cycle = 0.20f;
    t->k_morph = 0.0f;
    t->note = 60.0f;
    t->vel = 1.0f;
    t->rng = seed ? seed : 0x54525941u;
    t->excited = 0u;
    t->snap_pitch = 1u;
}

static inline void tryad_set_params(tryad_t *t, float couple, float drive, float ratio,
                                    float filter, float cycle, float morph)
{
    t->k_couple = fm_clampf(couple, 0.0f, 1.0f);
    t->k_drive  = fm_clampf(drive,  0.0f, 1.0f);
    t->k_ratio  = fm_clampf(ratio,  0.0f, 1.0f);
    t->k_filter = fm_clampf(filter, 0.0f, 1.0f);
    t->k_cycle  = fm_clampf(cycle,  0.0f, 1.0f);
    t->k_morph  = fm_clampf(morph,  0.0f, 1.0f);
}

static inline void tryad_set_note(tryad_t *t, float midi_note)
{
    t->note = fm_clampf(midi_note, 24.0f, 108.0f);
}

static inline void tryad_trigger(tryad_t *t, float midi_note, float vel)
{
    t->note = fm_clampf(midi_note, 24.0f, 108.0f);
    t->vel = fm_clampf(vel, 0.05f, 1.0f);
    t->exc_env = 1.0f;
    t->exc_atk = 0.0f; /* smooth ~1.4 ms rise eliminates sample-0 click while keeping guitar pluck */
    t->excited = 1u;
    if (t->env[0] + t->env[1] + t->env[2] < 0.03f) {
        t->snap_pitch = 1u;
    } else {
        t->retrig_duck = 1.0f;
    }
}

/* Irregular 6-knot asymmetric 3-edge coupling topology across K1 COUPLE (0..1):
 *   0.0: Decoupled   0.2: Gentle Ring   0.4: Hub/Star (A drives B&C)
 *   0.6: Chiral Vortex (directional ring + inverted counter-wave)
 *   0.8: Frustrated Spin Triangle (negative B->C edge!)   1.0: Full Supercritical Storm */
static const float TRYAD_C_KNOTS[6][4] = {
    /* { e0(C->A), e1(A->B), e2(B->C), rev } */
    {  0.00f,  0.00f,  0.00f,  0.00f },
    {  0.11f,  0.14f,  0.08f,  0.18f },
    {  0.34f,  0.40f,  0.10f,  0.48f },
    {  0.58f,  0.54f,  0.52f, -0.22f },
    {  0.78f,  0.76f, -0.72f,  0.38f },
    {  1.15f,  1.08f,  1.18f,  0.65f }
};

/* Irregular 5-knot per-edge drive profile across K2 DRIVE (0..1):
 * { edge0_drv, edge1_drv, edge2_drv, post_drv } */
static const float TRYAD_D_KNOTS[5][4] = {
    { 0.00f, 0.00f, 0.00f, 0.00f },
    { 0.24f, 0.58f, 0.12f, 0.26f },
    { 0.68f, 0.34f, 0.84f, 0.54f },
    { 1.00f, 0.88f, 0.56f, 0.78f },
    { 1.00f, 1.00f, 1.00f, 1.00f }
};

/* Irregular 5-knot 3-edge spectral tilt prism across K4 FILTER (0..1):
 * { tilt_edge0, tilt_edge1, tilt_edge2 } where 0=dark LP, 0.5=open, 1=bright HP */
static const float TRYAD_F_KNOTS[5][3] = {
    { 0.06f, 0.14f, 0.08f }, /* All 3 dark wooden LP */
    { 0.84f, 0.14f, 0.48f }, /* 3-Band Spectral Prism (C->A bright, A->B bass, B->C mid) */
    { 0.50f, 0.52f, 0.48f }, /* Wide-open broadband triad */
    { 0.78f, 0.88f, 0.22f }, /* Crisscross bright/warm tilt */
    { 0.98f, 0.94f, 1.00f }  /* All 3 screaming glassy HP Larsen */
};

static inline void tryad_render_core(tryad_t *t, const float *in_l, const float *in_r,
                                     float *out_l, float *out_r, uint32_t n, float sr, int is_fx)
{
    static const float SAG_STAG[3] = { 1.00f, 1.24f, 0.80f };
    float inv_sr = sr > 1.0f ? (1.0f / sr) : (1.0f / 44100.0f);
    float w[3][5];
    float f[3], target_len[3], target_g[3];
    float svf_blend[3], disp[3], duff[3], wg_lp[3], ret_base[3], sv_k_base[3];
    float ce_tgt[3], rev_tgt;
    float edrv[3], b_gain[3], b_bias[3], b_dc[3], b_norm[3], b_fold[3];
    float f_lp_c[3], f_hp_c[3];
    float sag1_a[3], sag1_r[3], sag2_a[3], sag2_r[3];
    float stB, stC;
    float kc = t->k_couple, kd = t->k_drive, kf = t->k_filter, cyc = t->k_cycle;
    float m_metal, m_twint, m_reed;
    int b;

    tryad_morph_weights(t->k_morph, w);
    m_metal = (w[0][2] + w[1][2] + w[2][2]) * (1.0f / 3.0f);
    m_reed  = (w[0][3] + w[1][3] + w[2][3]) * (1.0f / 3.0f);
    m_twint = (w[0][4] + w[1][4] + w[2][4]) * (1.0f / 3.0f);

    /* Irregular 3-body pitch triad */
    tryad_ratio_st(t->k_ratio, &stB, &stC);
    f[0] = 440.0f * fm_exp2f((t->note - 69.0f) * (1.0f / 12.0f));
    f[1] = f[0] * fm_exp2f(stB * (1.0f / 12.0f));
    f[2] = f[0] * fm_exp2f(stC * (1.0f / 12.0f));

    /* Irregular 6-knot asymmetric 3-edge coupling matrix from K1 COUPLE */
    {
        float cp = kc * 5.0f;
        int ci = (int)cp;
        float cf;
        if (ci < 0) ci = 0;
        if (ci > 4) ci = 4;
        cf = cp - (float)ci;
        for (b = 0; b < 3; b++)
            ce_tgt[b] = TRYAD_C_KNOTS[ci][b] + cf * (TRYAD_C_KNOTS[ci + 1][b] - TRYAD_C_KNOTS[ci][b]);
        rev_tgt = TRYAD_C_KNOTS[ci][3] + cf * (TRYAD_C_KNOTS[ci + 1][3] - TRYAD_C_KNOTS[ci][3]);
    }
    float sust_zone = kc * (1.35f - 0.35f * kc);

    /* Irregular 5-knot per-edge drive + post-stage drive from K2 DRIVE */
    float post_drv;
    {
        float dp = kd * 4.0f;
        int di = (int)dp;
        float df;
        if (di < 0) di = 0;
        if (di > 3) di = 3;
        df = dp - (float)di;
        for (b = 0; b < 3; b++) {
            float d = TRYAD_D_KNOTS[di][b] + df * (TRYAD_D_KNOTS[di + 1][b] - TRYAD_D_KNOTS[di][b]);
            float d2 = d * d;
            edrv[b]   = d;
            b_gain[b] = 1.0f + 2.2f * d + 4.8f * d2;
            b_bias[b] = 0.36f * d;
            b_dc[b]   = dryad_tanh(b_bias[b]);
            b_norm[b] = 1.0f / (1.0f + 0.55f * d);
            b_fold[b] = (0.26f + 0.40f * m_metal + 0.25f * m_twint) * d2;
        }
        post_drv = TRYAD_D_KNOTS[di][3] + df * (TRYAD_D_KNOTS[di + 1][3] - TRYAD_D_KNOTS[di][3]);
    }
    float pd2 = post_drv * post_drv;
    float body_drv  = 1.0f + 1.4f * pd2;
    float body_norm = 1.0f / (1.0f + 0.92f * (body_drv - 1.0f));
    float body_bias = 0.15f * post_drv;
    float body_dc   = dryad_tanh(body_bias);
    float rail_sag  = 0.030f * post_drv;
    float out_pre   = 1.0f + 3.0f * post_drv + 5.0f * pd2;
    float out_bias  = 0.32f * post_drv;
    float out_dc    = dryad_tanh(out_bias);
    float out_fold  = (0.16f * post_drv + 0.62f * pd2) * (1.0f + 0.16f * m_metal + 0.16f * m_twint);
    if (out_fold > 0.90f) out_fold = 0.90f;
    float out_comp  = 1.0f / (1.0f + 0.12f * post_drv);

    /* Irregular 5-knot 3-edge spectral prism from K4 FILTER */
    {
        float fp = kf * 4.0f;
        int fi = (int)fp;
        float ff;
        if (fi < 0) fi = 0;
        if (fi > 3) fi = 3;
        ff = fp - (float)fi;
        for (b = 0; b < 3; b++) {
            float tk = TRYAD_F_KNOTS[fi][b] + ff * (TRYAD_F_KNOTS[fi + 1][b] - TRYAD_F_KNOTS[fi][b]);
            float lhz = tk < 0.55f ? (280.0f * fm_exp2f((tk / 0.55f) * 5.2f)) : 14000.0f;
            float hhz = tk > 0.45f ? (30.0f  * fm_exp2f(((tk - 0.45f) / 0.55f) * 5.9f)) : 28.0f;
            f_lp_c[b] = fm_clampf(6.2831853f * lhz * inv_sr / (1.0f + 6.2831853f * lhz * inv_sr), 0.025f, 0.94f);
            f_hp_c[b] = fm_clampf(1.0f / (1.0f + 6.2831853f * hhz * inv_sr), 0.45f, 0.996f);
        }
    }

    /* Staggered 3-phase 2-pole CdS vactrol governor from KS CYCLE:
     *   0..15%:   Plucked-only mallet zone (pure guitar-like triad pluck at 0% -> bow fades in to 15%)
     *   15..32%:  Steady sustained triad
     *   32..100%: Staggered 3-phase CdS vactrol waves (accelerating to fast chaotic bursts above 72%) */
    float bow_mix = is_fx ? 0.0f : fm_clampf(cyc * (1.0f / 0.15f), 0.0f, 1.0f);
    float sag_lin = cyc > 0.30f ? fm_clampf((cyc - 0.30f) * (1.0f / 0.70f), 0.0f, 1.0f) : 0.0f;
    float sag_depth = sag_lin * (1.70f - 0.70f * sag_lin);
    float fast_z = cyc > 0.72f ? fm_clampf((cyc - 0.72f) * (1.0f / 0.28f), 0.0f, 1.0f) : 0.0f;
    float spd_scale = 1.0f - 0.72f * fast_z;
    for (b = 0; b < 3; b++) {
        float sc = SAG_STAG[b] * spd_scale;
        sag1_a[b] = 1.0f - fm_clampf(inv_sr / ((0.020f + 0.022f * sag_lin) * sc), 0.0001f, 0.04f);
        sag1_r[b] = 1.0f - fm_clampf(inv_sr / ((0.045f + 0.145f * sag_lin) * sc), 0.00005f, 0.025f);
        sag2_a[b] = 1.0f - fm_clampf(inv_sr / ((0.028f + 0.052f * sag_lin) * sc), 0.0001f, 0.03f);
        sag2_r[b] = 1.0f - fm_clampf(inv_sr / ((0.065f + 0.230f * sag_lin) * sc), 0.00004f, 0.02f);
    }

    /* Per-body material-normalized physical constants */
    for (b = 0; b < 3; b++) {
        float ww = w[b][0], ws = w[b][1], wm = w[b][2], wr = w[b][3], wt = w[b][4];
        float base_r = (is_fx ? 0.912f : 0.962f) * ww + (is_fx ? 0.920f : 0.966f) * ws
                     + (is_fx ? 0.922f : 0.956f) * wm + (is_fx ? 0.920f : 0.966f) * wr + 0.930f * wt;
        svf_blend[b] = 0.20f * ww + 0.12f * ws + 0.14f * wm + 0.26f * wr + 1.00f * wt;
        disp[b]      = 0.05f * ww + 0.44f * ws + 0.66f * wm + 0.06f * wr;
        duff[b]      = 0.02f * ww + 0.34f * ws + 0.06f * wm + 0.02f * wr;
        wg_lp[b]     = 0.36f * ww + 0.54f * ws + 0.93f * wm + 0.56f * wr + 0.65f * wt;
        ret_base[b]  = base_r + (0.995f - base_r) * sust_zone;
        sv_k_base[b] = 0.090f - 0.078f * sust_zone;
        target_len[b] = fm_clampf((sr / fm_clampf(f[b], 44.0f, 5500.0f)) - 1.5f, 4.0f, (float)(DRYAD_DLEN - 6u));
        target_g[b]   = dryad_tpt_g(fm_clampf(f[b] * (1.0f + 0.10f * ww * (b == 1 ? 1.0f : 0.0f)), 35.0f, 10500.0f), inv_sr);
    }
    if (t->snap_pitch) {
        for (b = 0; b < 3; b++) {
            t->sm_len[b] = target_len[b];
            t->sm_g[b]   = target_g[b];
        }
        t->snap_pitch = 0u;
    }

    float xfm_depth = (0.46f * m_twint + 0.20f * m_metal + 0.12f * m_reed + 0.08f)
                    * (0.18f + 0.82f * kc) * (0.65f + 0.35f * cyc);
    float wg_xfm = (0.036f + 0.044f * m_metal + 0.024f * m_reed + 0.015f * m_twint)
                 * kc * kc * (0.65f + 0.35f * cyc);
    float exc_decay = 1.0f - fm_clampf(inv_sr / (0.022f + 0.012f * w[0][0] + 0.008f * w[0][1]), 0.0003f, 0.05f);
    float exc_lp_c  = 0.24f * w[0][0] + 0.38f * w[0][1] + 0.58f * w[0][2] + 0.42f * w[0][3] + 0.48f * w[0][4];
    float therm     = (kc > 0.52f && (is_fx || bow_mix > 0.25f))
                    ? ((kc - 0.52f) * 0.0052f * (1.0f + 1.4f * sag_depth) * (is_fx ? 1.0f : bow_mix)) : 0.0f;
    float pluck_damp = is_fx ? 0.0f : ((1.0f - bow_mix) * (0.024f - 0.012f * kc));
    for (b = 0; b < 3; b++) {
        ret_base[b]  -= pluck_damp;
        sv_k_base[b] += pluck_damp * 1.8f;
    }
    float bow_tgt_base = is_fx ? 0.0f : (0.26f * bow_mix * (1.0f - 0.22f * kc) * t->vel);
    float bow_noise_lvl = is_fx ? 0.0f : (0.013f * bow_mix * (0.45f + 0.55f * (1.0f - kc)) * t->vel);

    uint32_t i;
    for (i = 0; i < n; i++) {
        float noise = dryad_rng_f(&t->rng);
        float ext[3], coup[3], choke[3], out_b[3];

        t->sm_rev += 0.012f * (rev_tgt - t->sm_rev);
        t->sag_lfo += (0.00020f + 0.00050f * fast_z) * (noise * 0.48f - t->sag_lfo);
        t->exc_lp += exc_lp_c * (noise - t->exc_lp);

        float duck = t->retrig_duck;
        if (duck > 1e-4f) {
            t->retrig_duck *= 0.990f;
            for (b = 0; b < 3; b++) {
                t->sag1[b] *= (1.0f - 0.035f * duck);
                t->sag2[b] *= (1.0f - 0.030f * duck);
            }
        } else {
            duck = 0.0f;
            t->retrig_duck = 0.0f;
        }

        /* 1. Staggered 3-phase vactrol chokes + crackle-free smooth mallet/pick excitation */
        float strike = 0.0f;
        if (!is_fx && t->exc_env > 1e-5f) {
            t->exc_atk += 0.016f * (1.0f - t->exc_atk);
            float bump = t->exc_env * t->exc_env * (1.0f - t->exc_atk) * 0.48f;
            strike = (t->exc_lp * 0.90f + bump) * t->exc_env * t->exc_atk * t->vel;
            t->exc_env *= exc_decay;
        }
        float il = (is_fx && in_l) ? in_l[i] : 0.0f;
        float ir = (is_fx && in_r) ? in_r[i] : il;

        float avg_env = (t->env[0] + t->env[1] + t->env[2]) * (1.0f / 3.0f);
        for (b = 0; b < 3; b++) {
            t->sm_len[b] += 0.015f * (target_len[b] - t->sm_len[b]);
            t->sm_g[b]   += 0.020f * (target_g[b]   - t->sm_g[b]);
            t->sm_ce[b]  += 0.012f * (ce_tgt[b]     - t->sm_ce[b]);

            float e_drv = 0.68f * avg_env + 0.32f * t->env[b];
            float led = fm_clampf((e_drv - 0.11f) * 4.6f, 0.0f, 1.0f);
            float c1 = (led > t->sag1[b]) ? sag1_a[b] : sag1_r[b];
            t->sag1[b] = c1 * t->sag1[b] + (1.0f - c1) * led;
            float c2 = (t->sag1[b] > t->sag2[b]) ? sag2_a[b] : sag2_r[b];
            t->sag2[b] = c2 * t->sag2[b] + (1.0f - c2) * t->sag1[b];
            choke[b] = sag_depth * fm_clampf(t->sag2[b] * 1.85f - 0.05f, 0.0f, 1.0f);
            if (choke[b] > 1.0f) choke[b] = 1.0f;
        }

        if (is_fx) {
            ext[0] = il * 0.90f + ir * 0.12f;
            ext[1] = 0.56f * (il + ir);
            ext[2] = ir * 0.90f + il * 0.12f;
        } else {
            float w0 = t->excited ? (t->exc_lp * bow_noise_lvl * (1.0f - 0.88f * choke[0])) : 0.0f;
            float w1 = t->excited ? (-t->exc_lp * bow_noise_lvl * (1.0f - 0.88f * choke[1])) : 0.0f;
            float w2 = t->excited ? (noise * 0.65f * bow_noise_lvl * (1.0f - 0.88f * choke[2])) : 0.0f;
            ext[0] = strike * 1.05f + w0;
            ext[1] = strike * 0.72f + w1;
            ext[2] = strike * 0.54f + w2;
        }

        /* 2. Asymmetric 3-edge coupling bridge (edge 0: C->A, edge 1: A->B, edge 2: B->C + reverse leak) */
        for (b = 0; b < 3; b++) {
            int src_fwd = (b + 2) % 3; /* C->A, A->B, B->C */
            int src_rev = (b + 1) % 3; /* B->A, C->B, A->C */
            float raw_fb = t->prev_y[src_fwd] + t->sm_rev * 0.55f * t->prev_y[src_rev];
            float c_eff = t->sm_ce[b] * (1.0f - 0.95f * choke[b]) * (1.0f + 0.12f * sag_depth * t->sag_lfo);

            t->f_lp[b] += f_lp_c[b] * (raw_fb - t->f_lp[b]);
            float hp = f_hp_c[b] * (t->f_hp_y[b] + t->f_lp[b] - t->f_hp_x[b]);
            t->f_hp_x[b] = t->f_lp[b];
            t->f_hp_y[b] = hp;

            float sgn = (b & 1) ? -1.0f : 1.0f;
            float di = hp * c_eff * b_gain[b];
            float co = (dryad_tanh(di + sgn * b_bias[b]) - sgn * b_dc[b]) * b_norm[b];
            if (b_fold[b] > 0.001f) {
                float cf3 = co * (1.0f - 2.0f * co * co) * 1.45f;
                co += b_fold[b] * (cf3 - co);
            }
            coup[b] = co;
        }

        /* 3. Three coupled physical-modeling resonators (Body A, Body B, Body C) */
        for (b = 0; b < 3; b++) {
            int src_fm = (b + 2) % 3;
            float ret = ret_base[b] - 0.22f * choke[b] - 0.06f * duck;
            float sv_k = sv_k_base[b] + 0.44f * choke[b];
            float lp_eff = wg_lp[b] * (1.0f - 0.40f * choke[b]);
            float bow_tgt = bow_tgt_base * (1.0f - 0.94f * choke[b]);
            float def = (!is_fx && t->excited && bow_mix > 0.001f) ? fm_clampf(bow_tgt - t->env[b], -0.05f, 0.28f) : 0.0f;
            float th = therm * noise * (b == 1 ? -1.0f : 1.0f);
            float y_wg = 0.0f, y_sv = 0.0f;

            if (svf_blend[b] < 0.995f) {
                float len_m = fm_clampf(
                    t->sm_len[b] / (1.0f + duff[b] * t->env[b] * t->env[b])
                    * (1.0f + rail_sag * t->env[b] + 0.022f * choke[b] + wg_xfm * t->prev_y[src_fm]),
                    4.0f, (float)(DRYAD_DLEN - 6u));
                float rd = dryad_delay_read(t->d[b], t->wr[b], len_m);
                if (w[b][3] > 0.005f) {
                    float rd_h = dryad_delay_read(t->d[b], t->wr[b], 0.5f * len_m);
                    rd = rd * (1.0f - w[b][3]) - rd_h * w[b][3];
                }
                t->lp[b] += lp_eff * (rd - t->lp[b]);
                t->wg_dc[b] += 0.004f * (t->lp[b] - t->wg_dc[b]);
                float sig = t->lp[b] - t->wg_dc[b];
                if (disp[b] > 0.01f) {
                    float y1 = disp[b] * (sig - t->ap_y[b]) + t->ap_x[b];
                    t->ap_x[b] = sig;
                    t->ap_y[b] = y1;
                    sig = y1;
                }
                float bow = def * 0.48f * dryad_tanh(sig * 4.0f);
                float loop = sig * ret + bow;
                float in_b = ext[b] * 0.72f + coup[b] * 0.42f + th;
                float sgn = (b == 1) ? -1.0f : 1.0f;
                float wr_raw = (loop + in_b) * (body_drv * (1.0f / 1.35f));
                float wr_val = 1.35f * (dryad_tanh(wr_raw + sgn * body_bias) - sgn * body_dc) * body_norm;
                t->wr[b] = (t->wr[b] + 1u) & DRYAD_DMASK;
                t->d[b][t->wr[b]] = wr_val;
                /* Output resonated body wave (sig), never raw pre-delay exciter noise! */
                y_wg = sig;
            }

            if (svf_blend[b] > 0.005f) {
                float fm = 1.0f + xfm_depth * 0.72f * t->prev_y[src_fm] + duff[b] * 0.42f * t->env[b]
                         - rail_sag * t->env[b] - 0.028f * choke[b];
                float g = fm_clampf(t->sm_g[b] * fm, 0.003f, 0.85f);
                float a1 = 1.0f / (1.0f + g * (g + sv_k));
                float a2 = g * a1;
                float a3 = g * a2;
                float sv_bow = def * 0.88f * dryad_tanh(t->sv_ic1[b] * 3.2f);
                float ce_abs = fm_fabsf(t->sm_ce[b]) * (1.0f - 0.95f * choke[b]);
                float self_s = (w[b][4] > 0.05f && ce_abs > 0.22f)
                             ? w[b][4] * (ce_abs - 0.22f) * 0.82f * dryad_tanh(t->sv_ic1[b] * 1.8f) : 0.0f;
                float ex = ext[b] * 1.05f + coup[b] * (0.42f + 0.60f * sv_k) + y_wg * 0.20f + th * 3.2f + sv_bow + self_s;
                float v3 = ex - t->sv_ic2[b];
                float v1 = a1 * t->sv_ic1[b] + a2 * v3;
                float v2 = t->sv_ic2[b] + a2 * t->sv_ic1[b] + a3 * v3;
                float sv_ceil = 1.50f / (1.0f + 0.18f * post_drv);
                t->sv_ic1[b] = sv_ceil * dryad_tanh((2.0f * v1 - t->sv_ic1[b]) * (1.0f / sv_ceil));
                t->sv_ic2[b] = sv_ceil * dryad_tanh((2.0f * v2 - t->sv_ic2[b]) * (1.0f / sv_ceil));
                y_sv = v1 * 1.10f + v2 * 0.42f;
            }

            float yb = y_wg * (1.0f - svf_blend[b]) + y_sv * svf_blend[b];
            float ob = yb - t->dc_x[b] + 0.996f * t->dc_y[b];
            t->dc_x[b] = yb;
            t->dc_y[b] = fm_flush(ob);

            float ab = fm_fabsf(ob);
            t->env[b] += (ab > t->env[b] ? 0.045f : 0.0022f) * (ab - t->env[b]);
            out_b[b] = ob;
        }
        t->prev_y[0] = out_b[0];
        t->prev_y[1] = out_b[1];
        t->prev_y[2] = out_b[2];

        /* 4. Output staging: 3-body stereo spread (FX) or balanced triad mix (OSC) + Stage-3 analog drive */
        if (is_fx) {
            float sl = 0.64f * out_b[0] + 0.40f * out_b[1] + 0.16f * out_b[2];
            float sr_out = 0.16f * out_b[0] + 0.40f * out_b[1] + 0.64f * out_b[2];
            out_l[i] = dryad_drive_stage(sl, post_drv, out_pre, out_bias, out_dc, out_fold, out_comp);
            if (out_r) out_r[i] = dryad_drive_stage(sr_out, post_drv, out_pre, -out_bias, -out_dc, out_fold, out_comp);
        } else {
            float mono = 0.58f * out_b[0] + 0.54f * out_b[1] + 0.50f * out_b[2];
            out_l[i] = dryad_drive_stage(mono, post_drv, out_pre, out_bias, out_dc, out_fold, out_comp);
        }
    }
}

static inline void tryad_render_osc(tryad_t *t, float *out, uint32_t n, float sr)
{
    tryad_render_core(t, 0, 0, out, 0, n, sr, 0);
}

static inline void tryad_render_fx(tryad_t *t, const float *in_l, const float *in_r,
                                   float *out_l, float *out_r, uint32_t n, float sr)
{
    tryad_render_core(t, in_l, in_r, out_l, out_r, n, sr, 1);
}
