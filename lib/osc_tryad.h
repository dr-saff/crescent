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
 *   - Shares dryad_step_subblock() & dryad_drive_block() with DRYADS for tiny XIP icache footprint.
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
    /* Hot per-body state at offset 0 for single-instruction PI32V2 addressing */
    dryad_body_t b[3];

    /* Nonlinear dynamics: staggered 3-phase 2-pole CdS vactrol governors */
    float sag1[3], sag2[3];
    float sag_lfo;
    float exc_env, exc_atk, exc_lp;
    float retrig_duck;

    /* Smoothed per-body & per-edge targets + per-sub-block linear ramps */
    float sm_len[3], sm_g[3], sm_ce[3];
    float cur_len[3], cur_g[3], cur_c_bg[3];
    float sm_rev, sm_morph, sm_drive, sm_filter;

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

    /* Large waveguide delay lines at the END (12 KiB) so hot scalars stay within small immediate offsets */
    float d[3][DRYAD_DLEN];
} tryad_t;

static inline void tryad_init(tryad_t *t, uint32_t seed)
{
    int b;
    dryad_clear_bodies(t->b, t->d, 3);
    for (b = 0; b < 3; b++) {
        t->b[b].wr = 0u;
        t->sag1[b] = t->sag2[b] = 0.0f;
        t->sm_ce[b] = t->cur_c_bg[b] = 0.25f;
    }
    t->sm_len[0] = t->cur_len[0] = 168.0f;
    t->sm_len[1] = t->cur_len[1] = 112.0f;
    t->sm_len[2] = t->cur_len[2] = 75.0f;
    t->sm_g[0]   = t->cur_g[0]   = 0.018f;
    t->sm_g[1]   = t->cur_g[1]   = 0.028f;
    t->sm_g[2]   = t->cur_g[2]   = 0.042f;
    t->sm_rev = 0.2f;
    t->sm_morph = 0.0f;
    t->sm_drive = 0.30f;
    t->sm_filter = 0.50f;
    t->sag_lfo = 0.0f;
    t->exc_env = t->exc_atk = t->exc_lp = t->retrig_duck = 0.0f;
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
    t->exc_atk = 0.0f;
    if (!t->excited || (t->b[0].env + t->b[1].env + t->b[2].env < 0.002f)) {
        t->snap_pitch = 1u;
    } else {
        t->retrig_duck = 1.0f;
    }
    t->excited = 1u;
}

/* Irregular 6-knot asymmetric 3-edge coupling topology across K1 COUPLE (0..1) */
static const float TRYAD_C_KNOTS[6][4] = {
    {  0.00f,  0.00f,  0.00f,  0.00f },
    {  0.11f,  0.14f,  0.08f,  0.18f },
    {  0.34f,  0.40f,  0.10f,  0.48f },
    {  0.58f,  0.54f,  0.52f, -0.22f },
    {  0.78f,  0.76f, -0.72f,  0.38f },
    {  1.15f,  1.08f,  1.18f,  0.65f }
};

/* Irregular 5-knot per-edge drive profile across K2 DRIVE (0..1) */
static const float TRYAD_D_KNOTS[5][4] = {
    { 0.00f, 0.00f, 0.00f, 0.00f },
    { 0.24f, 0.58f, 0.12f, 0.26f },
    { 0.68f, 0.34f, 0.84f, 0.54f },
    { 1.00f, 0.88f, 0.56f, 0.78f },
    { 1.00f, 1.00f, 1.00f, 1.00f }
};

/* Irregular 5-knot 3-edge spectral tilt prism across K4 FILTER (0..1) */
static const float TRYAD_F_KNOTS[5][3] = {
    { 0.06f, 0.14f, 0.08f },
    { 0.84f, 0.14f, 0.48f },
    { 0.50f, 0.52f, 0.48f },
    { 0.78f, 0.88f, 0.22f },
    { 0.98f, 0.94f, 1.00f }
};

#if defined(OSC_DRYAD_EXTERN) && !defined(OSC_DRYAD_IMPL)
void tryad_render_core(tryad_t *t, const float *in_l, const float *in_r,
                       float *out_l, float *out_r, uint32_t n, float sr, int is_fx);
#else
DRYAD_SHARED_ATTR DRYAD_MINSIZE void tryad_render_core(tryad_t *t, const float *in_l, const float *in_r,
                                         float *out_l, float *out_r, uint32_t n, float sr, int is_fx)
{
    static const float STRIKE_G[3] = { 1.05f, 0.72f, 0.54f };
    static const float WHISP_SGN[3] = { 1.0f, -1.0f, 0.65f };
    static const uint8_t FWD_IDX[3] = { 2u, 0u, 1u };
    static const uint8_t REV_IDX[3] = { 1u, 2u, 0u };
    float inv_sr = sr > 1.0f ? (1.0f / sr) : (1.0f / 44100.0f);
    float w[3][5], f[3], target_len[3], target_g[3];
    float duff[3], wg_lp[3], ret_base[3], sv_k_base[3];
    float ce_tgt[3], rev_tgt, b_gain[3];
    dryad_bpar_t bpar[3];
    dryad_sub_t sub;
    float stB, stC, post_drv;
    float kc = t->k_couple, cyc = t->k_cycle;
    float m_metal, m_twint, m_reed;
    int b;

    if (t->snap_pitch) {
        t->sm_morph  = t->k_morph;
        t->sm_drive  = t->k_drive;
        t->sm_filter = t->k_filter;
    } else {
        float a_p = fm_clampf(0.010f * (float)(n > 32u ? 32u : n), 0.01f, 0.30f);
        t->sm_morph  += a_p * (t->k_morph  - t->sm_morph);
        t->sm_drive  += a_p * (t->k_drive  - t->sm_drive);
        t->sm_filter += a_p * (t->k_filter - t->sm_filter);
    }
    float kd = t->sm_drive, kf = t->sm_filter;

    tryad_morph_weights(t->sm_morph, w);
    m_metal = (w[0][2] + w[1][2] + w[2][2]) * (1.0f / 3.0f);
    m_reed  = (w[0][3] + w[1][3] + w[2][3]) * (1.0f / 3.0f);
    m_twint = (w[0][4] + w[1][4] + w[2][4]) * (1.0f / 3.0f);

    tryad_ratio_st(t->k_ratio, &stB, &stC);
    f[0] = 440.0f * fm_exp2f((t->note - 69.0f) * (1.0f / 12.0f));
    f[1] = f[0] * fm_exp2f(stB * (1.0f / 12.0f));
    f[2] = f[0] * fm_exp2f(stC * (1.0f / 12.0f));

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
            float sgn = (b == 1) ? -1.0f : 1.0f;
            float bb = 0.36f * d;
            b_gain[b]      = 1.0f + 2.2f * d + 4.8f * d2;
            bpar[b].b_bias = sgn * bb;
            bpar[b].b_dc   = sgn * dryad_tanh(bb);
            bpar[b].b_norm = 1.0f / (1.0f + 0.55f * d);
            bpar[b].b_fold = (0.26f + 0.40f * m_metal + 0.25f * m_twint) * d2;
        }
        post_drv = TRYAD_D_KNOTS[di][3] + df * (TRYAD_D_KNOTS[di + 1][3] - TRYAD_D_KNOTS[di][3]);
    }
    float pd2 = post_drv * post_drv;
    float body_drv  = 1.0f + 1.4f * pd2;
    float body_bias = 0.15f * post_drv;
    float body_dc   = dryad_tanh(body_bias);
    float rail_sag  = 0.030f * post_drv;
    float out_pre   = 1.0f + 3.0f * post_drv + 5.0f * pd2;
    float out_bias  = 0.32f * post_drv;
    float out_dc    = dryad_tanh(out_bias);
    float out_fold  = (0.16f * post_drv + 0.62f * pd2) * (1.0f + 0.16f * m_metal + 0.16f * m_twint);
    if (out_fold > 0.90f) out_fold = 0.90f;
    float out_comp  = 1.0f / (1.0f + 0.12f * post_drv);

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
            bpar[b].f_lp_c = fm_clampf(6.2831853f * lhz * inv_sr / (1.0f + 6.2831853f * lhz * inv_sr), 0.025f, 0.94f);
            bpar[b].f_hp_c = fm_clampf(1.0f / (1.0f + 6.2831853f * hhz * inv_sr), 0.45f, 0.996f);
        }
    }

    float bow_mix = is_fx ? 0.0f : fm_clampf(cyc * (1.0f / 0.15f), 0.0f, 1.0f);
    float sag_lin = cyc > 0.30f ? fm_clampf((cyc - 0.30f) * (1.0f / 0.70f), 0.0f, 1.0f) : 0.0f;
    float sag_depth = sag_lin * (1.70f - 0.70f * sag_lin);
    float fast_z = cyc > 0.72f ? fm_clampf((cyc - 0.72f) * (1.0f / 0.28f), 0.0f, 1.0f) : 0.0f;
    float spd_scale = 1.0f - 0.72f * fast_z;
    float t1a = (0.020f + 0.022f * sag_lin) * spd_scale;
    float t1r = (0.045f + 0.145f * sag_lin) * spd_scale;
    float t2a = (0.028f + 0.052f * sag_lin) * spd_scale;
    float t2r = (0.065f + 0.230f * sag_lin) * spd_scale;

    float xfm_depth = (0.46f * m_twint + 0.20f * m_metal + 0.12f * m_reed + 0.08f)
                    * (0.18f + 0.82f * kc) * (0.65f + 0.35f * cyc);
    float wg_xfm = (0.032f + 0.038f * m_metal + 0.022f * m_reed + 0.014f * m_twint)
                 * kc * kc * (0.65f + 0.35f * cyc);
    float therm = (kc > 0.52f && (is_fx || bow_mix > 0.25f))
                ? ((kc - 0.52f) * 0.0052f * (1.0f + 1.4f * sag_depth) * (is_fx ? 1.0f : bow_mix)) : 0.0f;
    float pluck_damp = is_fx ? 0.0f : ((1.0f - bow_mix) * (0.024f - 0.012f * kc));
    float bow_tgt_base  = is_fx ? 0.0f : (0.26f * bow_mix * (1.0f - 0.22f * kc) * t->vel);
    float bow_noise_lvl = is_fx ? 0.0f : (0.013f * bow_mix * (0.45f + 0.55f * (1.0f - kc)) * t->vel);

    for (b = 0; b < 3; b++) {
        float ww = w[b][0], ws = w[b][1], wm = w[b][2], wr = w[b][3], wt = w[b][4];
        float sgn = (b == 1) ? -1.0f : 1.0f;
        float base_r = (is_fx ? 0.912f : 0.962f) * ww + (is_fx ? 0.920f : 0.966f) * ws
                     + (is_fx ? 0.922f : 0.956f) * wm + (is_fx ? 0.920f : 0.966f) * wr + 0.930f * wt;
        duff[b]       = 0.02f * ww + 0.30f * ws + 0.06f * wm + 0.02f * wr;
        wg_lp[b]      = 0.36f * ww + 0.52f * ws + 0.80f * wm + 0.54f * wr + 0.62f * wt;
        ret_base[b]   = base_r + (0.995f - base_r) * sust_zone - pluck_damp;
        sv_k_base[b]  = 0.090f - 0.078f * sust_zone + pluck_damp * 1.8f;
        target_len[b] = fm_clampf((sr / fm_clampf(f[b], 44.0f, 5500.0f)) - 1.5f, 4.0f, (float)(DRYAD_DLEN - 6u));
        target_g[b]   = dryad_tpt_g(fm_clampf(f[b] * (1.0f + 0.10f * ww * (b == 1 ? 1.0f : 0.0f)), 35.0f, 10500.0f), inv_sr);

        bpar[b].d_buf     = t->d[b];
        bpar[b].body_bias = sgn * body_bias;
        bpar[b].body_dc   = sgn * body_dc;
        bpar[b].therm     = sgn * therm;
        bpar[b].svf_blend = wt;
        bpar[b].w_reed    = wr;
        bpar[b].disp      = 0.05f * ww + 0.42f * ws + 0.58f * wm + 0.06f * wr;
        bpar[b].ext_wg    = 0.72f;
        bpar[b].ext_sv    = 1.05f;
        bpar[b].co_wg     = 0.42f;
        bpar[b].strike_g  = STRIKE_G[b];
        bpar[b].mode      = (wt <= 0.005f) ? 0u : ((wt >= 0.995f) ? 1u : 2u);
        bpar[b].fwd_i     = FWD_IDX[b];
        bpar[b].rev_i     = REV_IDX[b];

        if (bpar[b].mode == 0u) { t->b[b].sv_ic1 = 0.0f; t->b[b].sv_ic2 = 0.0f; }
        if (bpar[b].mode == 1u) { t->b[b].lp = 0.0f; t->b[b].wg_dc = 0.0f; t->b[b].ap_x = t->b[b].ap_y = 0.0f; }
    }

    if (t->snap_pitch) {
        for (b = 0; b < 3; b++) {
            t->sm_len[b]   = t->cur_len[b] = target_len[b];
            t->sm_g[b]     = t->cur_g[b]   = target_g[b];
            t->sm_ce[b]    = ce_tgt[b];
            t->cur_c_bg[b] = ce_tgt[b] * b_gain[b];
        }
        t->sm_rev = rev_tgt;
        t->snap_pitch = 0u;
    }

    sub.body_scale  = body_drv * (1.0f / 1.35f);
    sub.body_norm   = 1.35f / (1.0f + 0.92f * (body_drv - 1.0f));
    sub.sv_ceil     = 1.50f / (1.0f + 0.18f * post_drv);
    sub.inv_sv_ceil = 1.0f / sub.sv_ceil;
    sub.exc_decay   = 1.0f - fm_clampf(inv_sr / (0.022f + 0.012f * w[0][0] + 0.008f * w[0][1]), 0.0003f, 0.05f);
    sub.exc_lp_c    = 0.24f * w[0][0] + 0.38f * w[0][1] + 0.54f * w[0][2] + 0.42f * w[0][3] + 0.48f * w[0][4];
    sub.exc_bump    = 0.48f;
    sub.exc_env     = &t->exc_env;
    sub.exc_atk     = &t->exc_atk;
    sub.exc_lp      = &t->exc_lp;
    sub.vel         = t->vel;
    sub.rng         = &t->rng;
    sub.is_fx       = is_fx;

    static const float INV_SAG_STAG[3] = { 1.0f, 1.0f / 1.24f, 1.0f / 0.80f };
    float inv_t1a = 1.0f / t1a, inv_t1r = 1.0f / t1r;
    float inv_t2a = 1.0f / t2a, inv_t2r = 1.0f / t2r;

    /* Sub-block loop (<=32 samples = 0.72 ms) */
    uint32_t off = 0u;
    while (off < n) {
        uint32_t blk = n - off;
        if (blk > 32u) blk = 32u;
        float inv_blk = 1.0f / (float)blk;
        float dt_blk = (float)blk * inv_sr;
        float a_len = fm_clampf(0.015f * (float)blk, 0.015f, 0.50f);
        float a_g   = fm_clampf(0.020f * (float)blk, 0.020f, 0.60f);
        float a_c   = fm_clampf(0.012f * (float)blk, 0.012f, 0.45f);
        float len_end[3], g_end[3], c_end[3], sum_e[3];

        t->sm_rev += a_c * (rev_tgt - t->sm_rev);
        sub.rev_mix = t->sm_rev * 0.55f;
        {
            float n_blk = dryad_rng_f(&t->rng);
            t->sag_lfo += fm_clampf((0.00020f + 0.00050f * fast_z) * (float)blk, 0.001f, 0.28f)
                        * (n_blk * 0.48f - t->sag_lfo);
        }

        float duck = t->retrig_duck;
        if (duck > 1e-4f) {
            t->retrig_duck *= (1.0f - fm_clampf(0.010f * (float)blk, 0.01f, 0.60f));
            float sd1 = 1.0f - fm_clampf(0.035f * duck * (float)blk, 0.0f, 0.75f);
            float sd2 = 1.0f - fm_clampf(0.030f * duck * (float)blk, 0.0f, 0.65f);
            for (b = 0; b < 3; b++) { t->sag1[b] *= sd1; t->sag2[b] *= sd2; }
        } else {
            duck = 0.0f;
            t->retrig_duck = 0.0f;
        }

        float avg_env = (t->b[0].env + t->b[1].env + t->b[2].env) * (1.0f / 3.0f);
        float duck_c = 1.0f - 0.35f * duck;
        float max_dlen = 0.45f * (float)blk;
        for (b = 0; b < 3; b++) {
            float inv_sc = dt_blk * INV_SAG_STAG[b];
            float e_drv = 0.68f * avg_env + 0.32f * t->b[b].env;
            float led = fm_clampf((e_drv - 0.11f) * 4.6f, 0.0f, 1.0f);
            float c1 = fm_clampf(inv_sc * (led > t->sag1[b] ? inv_t1a : inv_t1r), 0.001f, 0.65f);
            float c2, ch, c_eff, eb, len_tgt, ce_abs;
            t->sm_len[b] += a_len * (target_len[b] - t->sm_len[b]);
            t->sm_g[b]   += a_g   * (target_g[b]   - t->sm_g[b]);
            t->sm_ce[b]  += a_c   * (ce_tgt[b]     - t->sm_ce[b]);
            t->sag1[b]   += c1 * (led - t->sag1[b]);
            c2 = fm_clampf(inv_sc * (t->sag1[b] > t->sag2[b] ? inv_t2a : inv_t2r), 0.001f, 0.55f);
            t->sag2[b]   += c2 * (t->sag1[b] - t->sag2[b]);
            ch = sag_depth * fm_clampf(t->sag2[b] * 1.85f - 0.05f, 0.0f, 1.0f);
            if (ch > 1.0f) ch = 1.0f;

            c_eff = t->sm_ce[b] * (1.0f - 0.95f * ch) * (1.0f + 0.12f * sag_depth * t->sag_lfo) * duck_c;
            c_end[b] = c_eff * b_gain[b];
            eb = fm_minf(t->b[b].env, 1.15f);
            len_tgt = t->sm_len[b] * (1.0f - duff[b] * eb * eb + rail_sag * eb + 0.022f * ch);
            len_end[b] = t->cur_len[b] + fm_clampf(len_tgt - t->cur_len[b], -max_dlen, max_dlen);
            g_end[b]   = t->sm_g[b] * (1.0f + duff[b] * 0.42f * eb - rail_sag * eb - 0.028f * ch);
            ce_abs = fm_fabsf(t->sm_ce[b]) * (1.0f - 0.95f * ch);

            bpar[b].len_cur = t->cur_len[b];
            bpar[b].d_len   = (len_end[b] - t->cur_len[b]) * inv_blk;
            bpar[b].len_fm  = fm_minf(t->sm_len[b] * wg_xfm, 8.0f);
            bpar[b].g_cur   = t->cur_g[b];
            bpar[b].d_g     = (g_end[b] - t->cur_g[b]) * inv_blk;
            bpar[b].g_fm    = t->sm_g[b] * xfm_depth * 0.72f;
            bpar[b].c_cur   = t->cur_c_bg[b];
            bpar[b].d_c     = (c_end[b] - t->cur_c_bg[b]) * inv_blk;
            bpar[b].ret     = ret_base[b] - 0.22f * ch - 0.06f * duck;
            bpar[b].sv_k    = sv_k_base[b] + 0.44f * ch;
            bpar[b].lp_eff  = wg_lp[b] * (1.0f - 0.40f * ch);
            bpar[b].whisp_g = (!is_fx && t->excited) ? (WHISP_SGN[b] * bow_noise_lvl * (1.0f - 0.88f * ch)) : 0.0f;
            bpar[b].def     = (!is_fx && t->excited && bow_mix > 0.001f)
                            ? fm_clampf(bow_tgt_base * (1.0f - 0.94f * ch) - t->b[b].env, -0.05f, 0.28f) : 0.0f;
            bpar[b].self_g  = (w[b][4] > 0.05f && ce_abs > 0.22f) ? (w[b][4] * (ce_abs - 0.22f) * 0.82f) : 0.0f;
            bpar[b].sv_cg   = 0.42f + 0.60f * bpar[b].sv_k;
        }

        dryad_step_subblock(t->b, bpar, 3, &sub,
                            in_l ? (in_l + off) : 0, in_r ? (in_r + off) : 0,
                            out_l + off, out_r ? (out_r + off) : 0, blk, sum_e);

        for (b = 0; b < 3; b++) {
            float avg = sum_e[b] * inv_blk;
            t->cur_len[b]  = len_end[b];
            t->cur_g[b]    = g_end[b];
            t->cur_c_bg[b] = c_end[b];
            t->b[b].env   += (avg > t->b[b].env ? 0.55f : 0.052f) * (avg - t->b[b].env);
        }
        off += blk;
    }

    /* Post-resonator drive & wavefold stage once per block */
    if (is_fx) {
        dryad_drive_block(out_l, n, out_pre, out_bias, out_dc, out_fold, out_comp, 0.56f);
        if (out_r) dryad_drive_block(out_r, n, out_pre, -out_bias, -out_dc, out_fold, out_comp, 0.56f);
    } else {
        dryad_drive_block(out_l, n, out_pre, out_bias, out_dc, out_fold, out_comp, 1.0f);
    }

    /* Once-per-call NaN/Inf state guard */
    if (!dryad_is_finite(t->b[0].prev_y) || !dryad_is_finite(t->b[1].prev_y) || !dryad_is_finite(t->b[2].prev_y) ||
        !dryad_is_finite(t->b[0].sv_ic1) || !dryad_is_finite(t->b[1].sv_ic1) || !dryad_is_finite(t->b[2].sv_ic1)) {
        dryad_clear_bodies(t->b, t->d, 3);
        t->snap_pitch = 1u;
    }
}
#endif

static inline void tryad_render_osc(tryad_t *t, float *out, uint32_t n, float sr)
{
    tryad_render_core(t, 0, 0, out, 0, n, sr, 0);
}

static inline void tryad_render_fx(tryad_t *t, const float *in_l, const float *in_r,
                                   float *out_l, float *out_r, uint32_t n, float sr)
{
    tryad_render_core(t, in_l, in_r, out_l, out_r, n, sr, 1);
}
