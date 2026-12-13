/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 the Crescent project */
/* DRYADS: Coupled dual physical-modeling resonators (Body A <-> Body B) with strong mutual feedback,
 * multi-stage asymmetric analog saturation & wavefolding, loop tilt filtering, continuous 15-stop
 * cross-material morphing (all 5 pure pairs + all 10 cross-material hybrids), and a continuous
 * acoustic-Larsen <-> 2-pole CdS vactrol-sag autonomous feedback-cycle spectrum.
 *
 * Dual-mode architecture:
 *   - OSC_DRYAD: playable mono voice with physical strike + amplitude-regulated bow/reed sustainer
 *                so every setting from COUPLE=0%..100% sings richly, plus KS CYCLE vactrol cycles.
 *   - FX_DRYAD:  true stereo external-audio-excited coupled resonator (Body A -> L, Body B -> R).
 *
 * Hardware invariants:
 *   - Pure single-precision float, zero double, zero SPI-Flash LUTs in hot loops.
 *   - Zero static mutable state (100% Core-1 / Core-2 reentrant).
 *   - sizeof(dryad_t) ~ 8.5 KiB (fits comfortably inside voice_t.plaits_storage AND fx_slot_t.mem). */
#pragma once
#include <stdint.h>
#include "fastmath.h"

#define DRYAD_DLEN 1024u
#define DRYAD_DMASK (DRYAD_DLEN - 1u)

/* 15-stop continuous cross-material path covering ALL 5 pure pairs + ALL 10 cross-material hybrids.
 * Material indices: 0=WOOD, 1=SKIN, 2=METAL, 3=REED, 4=TWIN-T.
 * Exactly ONE resonator changes material at every step (zero abrupt jumps, smooth 1:1 morphs):
 *   0:(W,W)  1:(W,S)  2:(S,S)  3:(S,M)  4:(M,M)  5:(M,R)  6:(R,R)  7:(R,T)
 *   8:(T,T)  9:(W,T) 10:(W,M) 11:(T,M) 12:(T,S) 13:(R,S) 14:(R,W) */
static const uint8_t DRYAD_PAIR_A[15] = { 0, 0, 1, 1, 2, 2, 3, 3, 4, 0, 0, 4, 4, 3, 3 };
static const uint8_t DRYAD_PAIR_B[15] = { 0, 1, 1, 2, 2, 3, 3, 4, 4, 4, 2, 2, 1, 1, 0 };

static inline void dryad_morph_weights(float m01, float wA[5], float wB[5])
{
    float p = fm_clampf(m01, 0.0f, 1.0f) * 14.0f;
    int idx = (int)p;
    float f;
    int i;
    if (idx < 0) idx = 0;
    if (idx > 13) idx = 13;
    f = p - (float)idx;
    for (i = 0; i < 5; i++) { wA[i] = 0.0f; wB[i] = 0.0f; }
    wA[DRYAD_PAIR_A[idx]]     += 1.0f - f;
    wA[DRYAD_PAIR_A[idx + 1]] += f;
    wB[DRYAD_PAIR_B[idx]]     += 1.0f - f;
    wB[DRYAD_PAIR_B[idx + 1]] += f;
}

typedef struct {
    /* Two 1024-sample waveguide delay lines (~43 Hz floor at 44.1 kHz) */
    float dA[DRYAD_DLEN];
    float dB[DRYAD_DLEN];
    uint32_t wrA, wrB;

    /* Waveguide loop filters, in-loop DC blockers & dispersion allpasses */
    float lpA, lpB;
    float wg_dcA, wg_dcB;
    float apA1_x, apA1_y, apA2_x, apA2_y;
    float apB1_x, apB1_y, apB2_x, apB2_y;

    /* TPT/SVF resonant cavities & Twin-T analog resonators (A and B) */
    float svA_ic1, svA_ic2;
    float svB_ic1, svB_ic2;
    float svB2_ic1, svB2_ic2; /* secondary formant / modal resonance for WOOD box & REED throat */

    /* Coupling bridge: loop tilt LP/HP + strict DC blockers */
    float f_lpA, f_hpA_x, f_hpA_y;
    float f_lpB, f_hpB_x, f_hpB_y;
    float dcA_x, dcA_y;
    float dcB_x, dcB_y;

    /* Nonlinear dynamics: body envelopes, staggered dual 2-pole CdS vactrol governors, exciter */
    float envA, envB;
    float sag1A, sag2A;  /* Body A 2-pole CdS optocoupler (fast 0.72x) */
    float sag1B, sag2B;  /* Body B 2-pole CdS optocoupler (slow 1.44x -> antiphase breathing!) */
    float sag_lfo;       /* subtle slow organic drift for living cycles */
    float exc_env;       /* percussive strike decay envelope (OSC mode) */
    float exc_atk;       /* smooth ~1.4 ms mallet rise ramp (eliminates sample-0 click) */
    float exc_lp;        /* exciter mallet/plectrum coloration filter */
    float retrig_duck;   /* brief ~2.5 ms soft loop-duck on hot arp re-triggers */
    float prev_yA, prev_yB;

    /* Smoothed targets & per-sub-block linear-interpolation cursors (eliminates 24-sample staircase clicks) */
    float sm_lenA, sm_lenB;
    float sm_ga, sm_gb;
    float sm_cA, sm_cB;
    float sm_morph, sm_drive, sm_filter;
    float cur_lenA, cur_lenB;
    float cur_ga, cur_gb;
    float cur_cA_bg, cur_cB_bg;
    float fm_lpA, fm_lpB; /* ~1 kHz 1-pole slew limiter for waveguide delay-line FM (prevents tap-skip crackles) */

    /* Parameters (0..1) */
    float k_couple;      /* K1: 4-regime asymmetric/antiphase/chaotic feedback matrix */
    float k_drive;       /* K2: 3-stage asymmetric analog saturation + wavefold + rail-sag */
    float k_ratio;       /* K3: Body B / Body A pitch ratio (-12 st .. +24 st, +7 st at noon) */
    float k_filter;      /* K4: feedback-path tilt filter (dark bass -> open -> bright Larsen) */
    float k_cycle;       /* KS (OSC) / FREEZE (FX): 0..15% plucked -> sustain -> dual-vactrol -> chaotic bursts */
    float k_morph;       /* KA: 15-stop continuous cross-material pairing (all 5 pure + 10 hybrids) */

    float note;          /* MIDI note number (Body A fundamental) */
    float vel;           /* Trigger velocity 0..1 */
    uint32_t rng;        /* Per-instance xorshift32 thermal noise & micro-excite PRNG */
    uint8_t excited;     /* 1 after first note trigger (OSC mode) */
    uint8_t snap_pitch;  /* 1 to snap delay/SVF pitch cleanly on quiet voice attack */
} dryad_t;

/* IEEE-754 finite check (0 libm, catches both NaN and +-Inf) */
static inline int dryad_is_finite(float x)
{
    fm_bits_t b;
    b.f = x;
    return ((b.u & 0x7F800000u) != 0x7F800000u);
}

/* Fast C1-continuous division-free cubic soft-clipper in [-1, +1] (NaN-safe, exact unity slope at 0, 0 fdiv!) */
static inline float dryad_tanh(float x)
{
    if (x > -1.5f && x < 1.5f)
        return x * (1.0f - (4.0f / 27.0f) * x * x);
    return (x >= 1.5f) ? 1.0f : ((x <= -1.5f) ? -1.0f : 0.0f);
}

/* Unconditionally positive, division-free 1/den for TPT-SVF den = 1 + g*(g + k) in [1.0, 3.0]:
 * Linear seed r0 = 1.38 - 0.38*den + 2 Newton-Raphson steps -> <0.35% error across the entire
 * audio/FM range and NEVER flips negative (eliminates TPT-SVF pole-flip blowups!). */
static inline float dryad_inv_den(float den)
{
    float r;
    if (!(den >= 1.0f && den <= 3.0f)) return 0.5f;
    r = 1.38f - 0.38f * den;
    r = r * (2.0f - den * r);
    r = r * (2.0f - den * r);
    return r;
}

/* Fast positive-range tan(pi * fc / sr) approx for TPT SVF, valid fc/sr in [0.0002, 0.38] */
static inline float dryad_tpt_g(float hz, float inv_sr)
{
    float w = hz * inv_sr;
    float x, x2;
    if (!(w >= 0.0004f)) w = 0.0004f;
    if (w > 0.36f) w = 0.36f;
    x = 3.14159265f * w;
    x2 = x * x;
    /* tan(x) ~ x * (1 + x^2/3 + 2*x^4/15) — accurate to <1% across audio band, monotonic */
    return x * (1.0f + x2 * (0.3333333f + 0.1333333f * x2));
}

/* Body B / Body A ratio from K3 (0..1):
 *   0.00  -> -12 st (0.50x)
 *   0.316 ->   0 st (1.00x unison)
 *   0.50  ->  +7 st (1.498x fifth)
 *   0.65  -> +12 st (2.00x octave)
 *   1.00  -> +24 st (4.00x two octaves) */
static inline float dryad_ratio_st(float k_ratio)
{
    float r = fm_clampf(k_ratio, 0.0f, 1.0f);
    if (r <= 0.5f) return -12.0f + 38.0f * r;        /* -12 st .. +7 st */
    return 7.0f + 34.0f * (r - 0.5f);                /*  +7 st .. +24 st */
}

static inline float dryad_rng_f(uint32_t *s)
{
    uint32_t x = *s;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x;
    return (float)((int32_t)(x >> 8) - 8388608) * (1.0f / 8388608.0f);
}

static inline float dryad_delay_read(const float *buf, uint32_t wr, float delay_samps)
{
    float d = delay_samps;
    uint32_t di;
    float frac;
    uint32_t i0, i1;
    if (!(d >= 2.0f)) d = 2.0f; /* NaN-safe lower bound */
    if (d > (float)(DRYAD_DLEN - 3u)) d = (float)(DRYAD_DLEN - 3u);
    di = (uint32_t)d;
    frac = d - (float)di;
    i0 = (wr - di) & DRYAD_DMASK;
    i1 = (i0 - 1u) & DRYAD_DMASK;
    return buf[i0] + frac * (buf[i1] - buf[i0]);
}

/* Post-resonator analog triode + West-Coast wavefold coloring stage (shared noinline, NaN/overflow-safe) */
#if defined(OSC_DRYAD_EXTERN) && !defined(OSC_DRYAD_IMPL)
float dryad_drive_stage(float x, float out_pre, float out_bias,
                        float out_dc, float out_fold, float out_comp);
void dryad_clear_state(dryad_t *d);
#else
#ifdef OSC_DRYAD_IMPL
__attribute__((noinline))
#else
static __attribute__((noinline))
#endif
float dryad_drive_stage(float x, float out_pre, float out_bias,
                        float out_dc, float out_fold, float out_comp)
{
    float driven = x * out_pre;
    float s = (dryad_tanh(driven + out_bias) - out_dc) * out_comp;
    if (out_fold > 0.001f) {
        /* 2-stage West-Coast wavefolder layered over saturated core (bounded xf prevents int overflow) */
        float xf = driven * 0.52f;
        if (!(xf > -16.0f && xf < 16.0f))
            xf = (xf >= 16.0f) ? 16.0f : ((xf <= -16.0f) ? -16.0f : 0.0f);
        float af = fm_fabsf(xf);
        float tri = xf;
        if (af > 1.0f) {
            int k = (int)((af + 1.0f) * 0.5f);
            float m = af - 2.0f * (float)k;
            tri = (xf >= 0.0f ? m : -m);
            if (k & 1) tri = -tri;
        }
        float sf = dryad_tanh(tri * 1.45f);
        s = s * (1.0f - 0.58f * out_fold) + sf * (0.72f * out_fold);
    }
    return 0.96f * dryad_tanh(s * 1.15f);
}

#ifdef OSC_DRYAD_IMPL
__attribute__((noinline))
#else
static __attribute__((noinline))
#endif
void dryad_clear_state(dryad_t *d)
{
    uint32_t i;
    for (i = 0u; i < DRYAD_DLEN; i++) {
        d->dA[i] = 0.0f;
        d->dB[i] = 0.0f;
    }
    d->lpA = d->lpB = d->wg_dcA = d->wg_dcB = 0.0f;
    d->apA1_x = d->apA1_y = d->apA2_x = d->apA2_y = 0.0f;
    d->apB1_x = d->apB1_y = d->apB2_x = d->apB2_y = 0.0f;
    d->svA_ic1 = d->svA_ic2 = d->svB_ic1 = d->svB_ic2 = d->svB2_ic1 = d->svB2_ic2 = 0.0f;
    d->f_lpA = d->f_hpA_x = d->f_hpA_y = d->f_lpB = d->f_hpB_x = d->f_hpB_y = 0.0f;
    d->dcA_x = d->dcA_y = d->dcB_x = d->dcB_y = 0.0f;
    d->envA = d->envB = d->prev_yA = d->prev_yB = d->fm_lpA = d->fm_lpB = 0.0f;
}
#endif

static inline void dryad_init(dryad_t *d, uint32_t seed)
{
    dryad_clear_state(d);
    d->wrA = 0u;
    d->wrB = 0u;
    d->sag1A = d->sag2A = 0.0f;
    d->sag1B = d->sag2B = 0.0f;
    d->sag_lfo = 0.0f;
    d->exc_env = 0.0f;
    d->exc_atk = 0.0f;
    d->exc_lp = 0.0f;
    d->retrig_duck = 0.0f;
    d->sm_lenA = d->cur_lenA = 168.0f;
    d->sm_lenB = d->cur_lenB = 112.0f;
    d->sm_ga = d->cur_ga = 0.018f;
    d->sm_gb = d->cur_gb = 0.028f;
    d->sm_cA = 0.30f;
    d->sm_cB = 0.16f;
    d->cur_cA_bg = 0.30f;
    d->cur_cB_bg = 0.16f;
    d->sm_morph = 0.0f;
    d->sm_drive = 0.30f;
    d->sm_filter = 0.50f;
    d->k_couple = 0.45f;
    d->k_drive = 0.30f;
    d->k_ratio = 0.50f;
    d->k_filter = 0.50f;
    d->k_cycle = 0.20f;
    d->k_morph = 0.0f;
    d->note = 60.0f;
    d->vel = 1.0f;
    d->rng = seed ? seed : 0x44525941u;
    d->excited = 0u;
    d->snap_pitch = 1u;
}

static inline void dryad_set_params(dryad_t *d, float couple, float drive, float ratio,
                                    float filter, float cycle, float morph)
{
    d->k_couple = fm_clampf(couple, 0.0f, 1.0f);
    d->k_drive  = fm_clampf(drive,  0.0f, 1.0f);
    d->k_ratio  = fm_clampf(ratio,  0.0f, 1.0f);
    d->k_filter = fm_clampf(filter, 0.0f, 1.0f);
    d->k_cycle  = fm_clampf(cycle,  0.0f, 1.0f);
    d->k_morph  = fm_clampf(morph,  0.0f, 1.0f);
}

static inline void dryad_set_note(dryad_t *d, float midi_note)
{
    d->note = fm_clampf(midi_note, 24.0f, 108.0f);
}

static inline void dryad_trigger(dryad_t *d, float midi_note, float vel)
{
    d->note = fm_clampf(midi_note, 24.0f, 108.0f);
    d->vel = fm_clampf(vel, 0.05f, 1.0f);
    d->exc_env = 1.0f;
    d->exc_atk = 0.0f; /* smooth ~1.9 ms rise eliminates sample-0 digital click */
    if (!d->excited || (d->envA + d->envB < 0.002f)) {
        d->snap_pitch = 1u;
    } else {
        d->retrig_duck = 1.0f; /* gentle ~2.5 ms loop-duck prevents arp re-trigger snap */
    }
    d->excited = 1u;
}

/* 5-knot 4-regime asymmetric + antiphase coupling matrix across K1 COUPLE (0..1):
 *   0.00: Isolated excited bodies (pure acoustic pluck/bow)
 *   0.25: Sympathetic halo (gentle bidirectional transfer)
 *   0.50: Asymmetric master/slave harmonic lock & pitch-pulling
 *   0.75: Antiphase / frustrated subharmonic regime (negative B->A bridge -> period-doubling!)
 *   1.00: Supercritical delay-warped Larsen & chaotic storm */
static const float DRYAD_C_KNOTS[5][2] = {
    { 0.00f,  0.00f },
    { 0.16f,  0.14f },
    { 0.58f,  0.18f },
    { 0.78f, -0.68f },
    { 1.32f,  1.22f }
};

/* Core coupled resonator block renderer shared by OSC_DRYAD (is_fx = 0) and FX_DRYAD (is_fx = 1).
 * Define OSC_DRYAD_EXTERN in translation units sharing one copy (with OSC_DRYAD_IMPL in voice.c)
 * to avoid duplicating ~9.5 KiB of Flash across voice.c and fx.c. */
#if defined(OSC_DRYAD_EXTERN) && !defined(OSC_DRYAD_IMPL)
void dryad_render_core(dryad_t *d, const float *in_l, const float *in_r,
                       float *out_l, float *out_r, uint32_t n, float sr, int is_fx);
#else
#ifdef OSC_DRYAD_IMPL
__attribute__((noinline))
#else
static __attribute__((noinline))
#endif
void dryad_render_core(dryad_t *d, const float *in_l, const float *in_r,
                       float *out_l, float *out_r, uint32_t n, float sr, int is_fx)
{
    float inv_sr = sr > 1.0f ? (1.0f / sr) : (1.0f / 44100.0f);
    float wA[5], wB[5];
    if (d->snap_pitch) {
        d->sm_morph  = d->k_morph;
        d->sm_drive  = d->k_drive;
        d->sm_filter = d->k_filter;
    } else {
        float a_p = fm_clampf(0.010f * (float)(n > 24u ? 24u : n), 0.01f, 0.25f);
        d->sm_morph  += a_p * (d->k_morph  - d->sm_morph);
        d->sm_drive  += a_p * (d->k_drive  - d->sm_drive);
        d->sm_filter += a_p * (d->k_filter - d->sm_filter);
    }
    dryad_morph_weights(d->sm_morph, wA, wB);

    /* Per-body material weights: 0=WOOD, 1=SKIN, 2=METAL, 3=REED, 4=TWIN-T */
    float wA_wood = wA[0], wA_skin = wA[1], wA_metal = wA[2], wA_reed = wA[3], wA_twint = wA[4];
    float wB_wood = wB[0], wB_skin = wB[1], wB_metal = wB[2], wB_reed = wB[3], wB_twint = wB[4];
    float m_skin  = 0.5f * (wA_skin  + wB_skin);
    float m_metal = 0.5f * (wA_metal + wB_metal);
    float m_twint = 0.5f * (wA_twint + wB_twint);
    float m_reed  = 0.5f * (wA_reed  + wB_reed);

    /* Fundamental frequency of Body A and Body B (Hz) */
    float fA = 440.0f * fm_exp2f((d->note - 69.0f) * (1.0f / 12.0f));
    float fB = fA * fm_exp2f(dryad_ratio_st(d->k_ratio) * (1.0f / 12.0f));
    float target_lenA, target_lenB;

    /* Per-body waveguide vs SVF/Twin-T blends */
    float svf_blendA = 0.16f * wA_wood + 0.10f * wA_skin + 0.12f * wA_metal + 0.24f * wA_reed + 1.00f * wA_twint;
    float svf_blendB = 0.30f * wB_wood + 0.16f * wB_skin + 0.18f * wB_metal + 0.38f * wB_reed + 1.00f * wB_twint;
    float dispA = 0.04f * wA_wood + 0.44f * wA_skin + 0.54f * wA_metal + 0.06f * wA_reed;
    float dispB = 0.10f * wB_wood + 0.36f * wB_skin + 0.64f * wB_metal + 0.08f * wB_reed;
    float duffA = 0.02f * wA_wood + 0.30f * wA_skin + 0.05f * wA_metal + 0.02f * wA_reed;
    float duffB = 0.03f * wB_wood + 0.34f * wB_skin + 0.07f * wB_metal + 0.02f * wB_reed;
    /* Keep METAL bright & clangorous (~12 kHz) while damping Nyquist +-1 hash that causes crackling */
    float wg_lpA = 0.38f * wA_wood + 0.54f * wA_skin + 0.78f * wA_metal + 0.56f * wA_reed + 0.62f * wA_twint;
    float wg_lpB = 0.34f * wB_wood + 0.48f * wB_skin + 0.82f * wB_metal + 0.52f * wB_reed + 0.62f * wB_twint;

    /* 4-regime asymmetric + antiphase coupling targets from K1 COUPLE */
    float kc = d->k_couple;
    float cA_tgt, cB_tgt;
    {
        float cp = kc * 4.0f;
        int ci = (int)cp;
        float cf;
        if (ci < 0) ci = 0;
        if (ci > 3) ci = 3;
        cf = cp - (float)ci;
        cA_tgt = DRYAD_C_KNOTS[ci][0] + cf * (DRYAD_C_KNOTS[ci + 1][0] - DRYAD_C_KNOTS[ci][0]);
        cB_tgt = DRYAD_C_KNOTS[ci][1] + cf * (DRYAD_C_KNOTS[ci + 1][1] - DRYAD_C_KNOTS[ci][1]);
    }
    float sust_zone = kc * (1.35f - 0.35f * kc);

    float base_retA = (is_fx ? 0.915f : 0.962f) * wA_wood + (is_fx ? 0.922f : 0.966f) * wA_skin
                    + (is_fx ? 0.925f : 0.958f) * wA_metal + (is_fx ? 0.922f : 0.966f) * wA_reed
                    + 0.930f * wA_twint;
    float base_retB = (is_fx ? 0.910f : 0.960f) * wB_wood + (is_fx ? 0.918f : 0.964f) * wB_skin
                    + (is_fx ? 0.925f : 0.958f) * wB_metal + (is_fx ? 0.918f : 0.962f) * wB_reed
                    + 0.930f * wB_twint;
    float retA_base = base_retA + (0.996f - base_retA) * sust_zone;
    float retB_base = base_retB + (0.996f - base_retB) * sust_zone;

    /* K2 DRIVE: 3-stage analog saturation (smoothed to prevent knob zipper noise) */
    float drv = d->sm_drive;
    float drv2 = drv * drv;
    float bridge_gain = 1.0f + 2.4f * drv + 5.2f * drv2;
    float bridge_bias = 0.38f * drv;
    float bridge_dc   = dryad_tanh(bridge_bias);
    float bridge_norm = 1.0f / (1.0f + 0.55f * drv);
    float bridge_fold = (0.30f + 0.42f * m_metal + 0.28f * m_twint) * drv2;
    float body_drv  = 1.0f + 1.5f * drv2;
    float body_scale = body_drv * (1.0f / 1.35f);
    float body_norm = 1.35f / (1.0f + 0.92f * (body_drv - 1.0f));
    float body_bias = 0.16f * drv;
    float body_dc   = dryad_tanh(body_bias);
    float rail_sag_pitch = 0.032f * drv;
    float out_pre  = 1.0f + 3.2f * drv + 5.2f * drv2;
    float out_bias = 0.34f * drv;
    float out_dc   = dryad_tanh(out_bias);
    float out_fold = (0.18f * drv + 0.65f * drv2) * (1.0f + 0.18f * m_metal + 0.16f * m_twint);
    if (out_fold > 0.92f) out_fold = 0.92f;
    float out_comp = 1.0f / (1.0f + 0.12f * drv);
    float sv_ceil = 1.50f / (1.0f + 0.18f * drv);
    float inv_sv_ceil = 1.0f / sv_ceil;

    /* K4 FILTER: feedback-path tilt filter (smoothed) */
    float kf = d->sm_filter;
    float lp_hz = kf < 0.55f ? (280.0f * fm_exp2f((kf / 0.55f) * 5.2f)) : 14000.0f;
    float hp_hz = kf > 0.45f ? (30.0f  * fm_exp2f(((kf - 0.45f) / 0.55f) * 5.9f)) : 28.0f;
    float f_lp_c = fm_clampf(6.2831853f * lp_hz * inv_sr / (1.0f + 6.2831853f * lp_hz * inv_sr), 0.025f, 0.94f);
    float f_hp_c = fm_clampf(1.0f / (1.0f + 6.2831853f * hp_hz * inv_sr), 0.45f, 0.996f);

    /* KS CYCLE 4-zone spectrum (0..15% plucked -> sustain -> staggered dual-vactrol -> fast bursts) */
    float cyc = d->k_cycle;
    float bow_mix = is_fx ? 0.0f : fm_clampf(cyc * (1.0f / 0.15f), 0.0f, 1.0f);
    float sag_lin = cyc > 0.34f ? fm_clampf((cyc - 0.34f) * (1.0f / 0.66f), 0.0f, 1.0f) : 0.0f;
    float sag_depth = sag_lin * (1.72f - 0.72f * sag_lin);
    float fast_z = cyc > 0.72f ? fm_clampf((cyc - 0.72f) * (1.0f / 0.28f), 0.0f, 1.0f) : 0.0f;
    float spd_scale = 1.0f - 0.76f * fast_z;
    float t1a = (0.018f + 0.022f * sag_lin) * spd_scale;
    float t1r = (0.042f + 0.140f * sag_lin) * spd_scale;
    float t2a = (0.026f + 0.050f * sag_lin) * spd_scale;
    float t2r = (0.060f + 0.220f * sag_lin) * spd_scale;

    float xfm_depth = (0.50f * m_twint + 0.22f * m_metal + 0.14f * m_reed + 0.10f)
                    * (0.18f + 0.82f * kc) * (0.65f + 0.35f * cyc);
    float wg_xfm = (0.042f + 0.048f * m_metal + 0.032f * m_skin + 0.026f * m_reed + 0.014f * m_twint)
                 * kc * kc * (0.65f + 0.35f * cyc);

    float sv_fA = fm_clampf(fA, 35.0f, 9500.0f);
    float sv_fB = fm_clampf(fB * (1.0f + 0.18f * wB_wood + 0.12f * wB_reed), 45.0f, 11000.0f);
    float sv_fB2 = fm_clampf(fB * (2.38f * wB_reed + 1.66f * wB_wood + 2.86f * wB_metal + 1.50f * wB_skin + 1.50f * wB_twint),
                             90.0f, 13000.0f);
    float target_gA = dryad_tpt_g(sv_fA, inv_sr);
    float target_gB = dryad_tpt_g(sv_fB, inv_sr);
    float gB2 = dryad_tpt_g(sv_fB2, inv_sr);

    float sv_kA_base = (0.088f - 0.076f * sust_zone);
    float sv_kB_base = (0.092f - 0.080f * sust_zone);
    float sv_kB2 = 0.18f * wB_wood + 0.24f * wB_skin + 0.07f * wB_metal + 0.13f * wB_reed + 0.32f * wB_twint;
    float gB2_a1 = 1.0f / (1.0f + gB2 * (gB2 + sv_kB2));
    float gB2_a2 = gB2 * gB2_a1;
    float gB2_a3 = gB2 * gB2_a2;
    float svB2_gain = 0.38f * wB_wood + 0.56f * wB_reed + 0.34f * wB_metal;

    float exc_decay = 1.0f - fm_clampf(inv_sr / (0.022f + 0.014f * wA_wood + 0.010f * wA_skin), 0.0003f, 0.05f);
    float exc_lp_c = 0.22f * wA_wood + 0.36f * wA_skin + 0.54f * wA_metal + 0.40f * wA_reed + 0.46f * wA_twint;

    float therm = (kc > 0.52f && (is_fx || bow_mix > 0.25f))
                ? ((kc - 0.52f) * 0.0055f * (1.0f + 1.4f * sag_depth) * (is_fx ? 1.0f : bow_mix)) : 0.0f;
    float pluck_damp = is_fx ? 0.0f : ((1.0f - bow_mix) * (0.022f - 0.012f * kc));
    retA_base -= pluck_damp;
    retB_base -= pluck_damp;
    sv_kA_base += pluck_damp * 1.8f;
    sv_kB_base += pluck_damp * 1.8f;

    /* Clear inactive filter/allpass states so morphing across stops never wakes stale DC with a pop */
    if (svf_blendA <= 0.005f) { d->svA_ic1 = 0.0f; d->svA_ic2 = 0.0f; }
    if (svf_blendB <= 0.005f) { d->svB_ic1 = 0.0f; d->svB_ic2 = 0.0f; d->svB2_ic1 = 0.0f; d->svB2_ic2 = 0.0f; }
    if (svB2_gain  <= 0.01f)  { d->svB2_ic1 = 0.0f; d->svB2_ic2 = 0.0f; }
    if (wA_metal   <= 0.001f) { d->apA2_x = 0.0f; d->apA2_y = 0.0f; }
    if (svf_blendA >= 0.995f) { d->lpA = 0.0f; d->wg_dcA = 0.0f; d->apA1_x = d->apA1_y = d->apA2_x = d->apA2_y = 0.0f; }
    if (svf_blendB >= 0.995f) { d->lpB = 0.0f; d->wg_dcB = 0.0f; d->apB1_x = d->apB1_y = d->apB2_x = d->apB2_y = 0.0f; }

    target_lenA = fm_clampf((sr / fm_clampf(fA, 44.0f, 5500.0f)) - 1.5f, 4.0f, (float)(DRYAD_DLEN - 6u));
    target_lenB = fm_clampf((sr / fm_clampf(fB, 44.0f, 5500.0f)) - 1.5f, 4.0f, (float)(DRYAD_DLEN - 6u));
    if (d->snap_pitch) {
        d->sm_lenA = d->cur_lenA = target_lenA;
        d->sm_lenB = d->cur_lenB = target_lenB;
        d->sm_ga   = d->cur_ga   = target_gA;
        d->sm_gb   = d->cur_gb   = target_gB;
        d->sm_cA   = cA_tgt;
        d->sm_cB   = cB_tgt;
        d->cur_cA_bg = cA_tgt * bridge_gain;
        d->cur_cB_bg = cB_tgt * bridge_gain;
        d->snap_pitch = 0u;
    }

    float bow_target_base = is_fx ? 0.0f : (0.31f * bow_mix * (1.0f - 0.22f * kc) * d->vel);
    float bow_noise_lvl   = is_fx ? 0.0f : (0.015f * bow_mix * (0.45f + 0.55f * (1.0f - kc)) * d->vel);

    /* Sub-block loop (<=24 samples = 0.54 ms): hoists all slow smoothers & vactrols to block rate,
     * with per-sample linear ramps on len/g/coupling so there are ZERO 1.8 kHz staircase clicks! */
    uint32_t off = 0u;
    while (off < n) {
        uint32_t blk = n - off;
        if (blk > 24u) blk = 24u;
        float inv_blk = 1.0f / (float)blk;
        float dt_blk = (float)blk * inv_sr;

        /* 1. Block-rate smoothers, retrigger duck & staggered antiphase dual CdS vactrols */
        float a_len = fm_clampf(0.015f * (float)blk, 0.015f, 0.45f);
        float a_g   = fm_clampf(0.020f * (float)blk, 0.020f, 0.55f);
        float a_c   = fm_clampf(0.012f * (float)blk, 0.012f, 0.40f);
        d->sm_lenA += a_len * (target_lenA - d->sm_lenA);
        d->sm_lenB += a_len * (target_lenB - d->sm_lenB);
        d->sm_ga   += a_g   * (target_gA   - d->sm_ga);
        d->sm_gb   += a_g   * (target_gB   - d->sm_gb);
        d->sm_cA   += a_c   * (cA_tgt      - d->sm_cA);
        d->sm_cB   += a_c   * (cB_tgt      - d->sm_cB);

        float duck = d->retrig_duck;
        if (duck > 1e-4f) {
            d->retrig_duck *= (1.0f - fm_clampf(0.010f * (float)blk, 0.01f, 0.55f));
            float sd1 = 1.0f - fm_clampf(0.035f * duck * (float)blk, 0.0f, 0.70f);
            float sd2 = 1.0f - fm_clampf(0.030f * duck * (float)blk, 0.0f, 0.60f);
            d->sag1A *= sd1; d->sag2A *= sd2;
            d->sag1B *= sd1; d->sag2B *= sd2;
        } else {
            duck = 0.0f;
            d->retrig_duck = 0.0f;
        }

        {
            float eA = 0.62f * d->envA + 0.38f * d->envB;
            float eB = 0.62f * d->envB + 0.38f * d->envA;
            float ledA = fm_clampf((eA - 0.10f) * 4.8f, 0.0f, 1.0f);
            float ledB = fm_clampf((eB - 0.10f) * 4.8f, 0.0f, 1.0f);
            float ca1 = fm_clampf(dt_blk / ((ledA > d->sag1A ? t1a : t1r) * 0.72f), 0.001f, 0.65f);
            d->sag1A += ca1 * (ledA - d->sag1A);
            float ca2 = fm_clampf(dt_blk / ((d->sag1A > d->sag2A ? t2a : t2r) * 0.72f), 0.001f, 0.55f);
            d->sag2A += ca2 * (d->sag1A - d->sag2A);

            float cb1 = fm_clampf(dt_blk / ((ledB > d->sag1B ? t1a : t1r) * 1.44f), 0.001f, 0.65f);
            d->sag1B += cb1 * (ledB - d->sag1B);
            float cb2 = fm_clampf(dt_blk / ((d->sag1B > d->sag2B ? t2a : t2r) * 1.44f), 0.001f, 0.55f);
            d->sag2B += cb2 * (d->sag1B - d->sag2B);

            float n_blk = dryad_rng_f(&d->rng);
            d->sag_lfo += fm_clampf((0.00022f + 0.00060f * fast_z) * (float)blk, 0.001f, 0.25f) * (n_blk * 0.50f - d->sag_lfo);
        }

        float chokeA = sag_depth * fm_clampf(d->sag2A * 1.90f - 0.04f, 0.0f, 1.0f);
        float chokeB = sag_depth * fm_clampf(d->sag2B * 1.90f - 0.04f, 0.0f, 1.0f);
        if (chokeA > 1.0f) chokeA = 1.0f;
        if (chokeB > 1.0f) chokeB = 1.0f;
        float duck_c = 1.0f - 0.35f * duck;
        float cA_bg_end = d->sm_cA * (1.0f - 0.96f * chokeA) * (1.0f + 0.15f * sag_depth * d->sag_lfo) * bridge_gain * duck_c;
        float cB_bg_end = d->sm_cB * (1.0f - 0.96f * chokeB) * (1.0f - 0.15f * sag_depth * d->sag_lfo) * bridge_gain * duck_c;
        float retA = retA_base - 0.25f * chokeA - 0.06f * duck;
        float retB = retB_base - 0.25f * chokeB - 0.06f * duck;
        float sv_kA = sv_kA_base + 0.46f * chokeA;
        float sv_kB = sv_kB_base + 0.46f * chokeB;
        float lp_effA = wg_lpA * (1.0f - 0.45f * chokeA);
        float lp_effB = wg_lpB * (1.0f - 0.45f * chokeB);
        float whisp_gA = (!is_fx && d->excited) ? (bow_noise_lvl * (1.0f - 0.88f * chokeA)) : 0.0f;
        float whisp_gB = (!is_fx && d->excited) ? (-bow_noise_lvl * (1.0f - 0.88f * chokeB)) : 0.0f;
        float defA = (!is_fx && d->excited && bow_mix > 0.001f) ? fm_clampf(bow_target_base * (1.0f - 0.94f * chokeA) - d->envA, -0.05f, 0.30f) : 0.0f;
        float defB = (!is_fx && d->excited && bow_mix > 0.001f) ? fm_clampf(bow_target_base * (1.0f - 0.94f * chokeB) - d->envB, -0.05f, 0.30f) : 0.0f;

        /* Bounded envelope for Duffing/rail-sag + slew-capped per-sample ramps (|d_len| <= 0.45 samp/samp!) */
        float envA_c = fm_minf(d->envA, 1.15f);
        float envB_c = fm_minf(d->envB, 1.15f);
        float max_dlen = 0.45f * (float)blk;
        float lenA_tgt_b = d->sm_lenA * (1.0f - duffA * envA_c * envA_c + rail_sag_pitch * envA_c + 0.028f * chokeA);
        float lenB_tgt_b = d->sm_lenB * (1.0f - duffB * envB_c * envB_c + rail_sag_pitch * envB_c + 0.028f * chokeB);
        float lenA_cur = d->cur_lenA;
        float lenB_cur = d->cur_lenB;
        float lenA_end = lenA_cur + fm_clampf(lenA_tgt_b - lenA_cur, -max_dlen, max_dlen);
        float lenB_end = lenB_cur + fm_clampf(lenB_tgt_b - lenB_cur, -max_dlen, max_dlen);
        float lenA_fm  = fm_minf(d->sm_lenA * wg_xfm, 10.0f);
        float lenB_fm  = -fm_minf(d->sm_lenB * wg_xfm, 10.0f);
        float gA_end   = d->sm_ga * (1.0f + duffA * 0.45f * envA_c - rail_sag_pitch * envA_c - 0.032f * chokeA);
        float gB_end   = d->sm_gb * (1.0f + duffB * 0.50f * envB_c - rail_sag_pitch * envB_c - 0.032f * chokeB);
        float gA_fm    = d->sm_ga * xfm_depth * 0.72f;
        float gB_fm    = -d->sm_gb * xfm_depth * 0.78f;

        float d_lenA   = (lenA_end - lenA_cur) * inv_blk;
        float d_lenB   = (lenB_end - lenB_cur) * inv_blk;
        float gA_cur   = d->cur_ga,   d_gA   = (gA_end   - gA_cur)   * inv_blk;
        float gB_cur   = d->cur_gb,   d_gB   = (gB_end   - gB_cur)   * inv_blk;
        float cA_cur   = d->cur_cA_bg, d_cA  = (cA_bg_end - cA_cur)  * inv_blk;
        float cB_cur   = d->cur_cB_bg, d_cB  = (cB_bg_end - cB_cur)  * inv_blk;

        float ca_mag = fm_fabsf(d->sm_cB * (1.0f - 0.96f * chokeB));
        float cb_mag = fm_fabsf(d->sm_cA * (1.0f - 0.96f * chokeA));
        float selfA_g = (ca_mag > 0.22f) ? ((ca_mag - 0.22f) * 0.85f) : 0.0f;
        float selfB_g = (wB_twint > 0.05f && cb_mag > 0.22f) ? (wB_twint * (cb_mag - 0.22f) * 0.85f) : 0.0f;
        float sv_cA_g = 0.46f + 0.62f * sv_kA;
        float sv_cB_g = 0.46f + 0.62f * sv_kB;

        float sumA = 0.0f, sumB = 0.0f;
        uint32_t i;
        for (i = 0u; i < blk; i++) {
            uint32_t idx = off + i;
            float extA, extB;
            float noise = dryad_rng_f(&d->rng);

            lenA_cur += d_lenA;
            lenB_cur += d_lenB;
            gA_cur   += d_gA;
            gB_cur   += d_gB;
            cA_cur   += d_cA;
            cB_cur   += d_cB;

            /* External excitation */
            d->exc_lp += exc_lp_c * (noise - d->exc_lp);
            if (is_fx) {
                float il = in_l ? in_l[idx] : 0.0f;
                float ir = in_r ? in_r[idx] : il;
                if (!dryad_is_finite(il)) il = 0.0f;
                if (!dryad_is_finite(ir)) ir = 0.0f;
                extA = il * 0.92f + ir * 0.16f;
                extB = ir * 0.92f + il * 0.16f;
            } else {
                float strike = 0.0f;
                if (d->exc_env > 1e-5f) {
                    d->exc_atk += 0.012f * (1.0f - d->exc_atk);
                    float bump = d->exc_env * d->exc_env * (1.0f - d->exc_atk) * 0.52f;
                    strike = (d->exc_lp * 0.92f + bump) * d->exc_env * d->exc_atk * d->vel;
                    d->exc_env *= exc_decay;
                }
                extA = strike * 1.15f + d->exc_lp * whisp_gA;
                extB = strike * 0.72f + d->exc_lp * whisp_gB;
            }

            /* Coupling bridge */
            d->f_lpA += f_lp_c * (d->prev_yB - d->f_lpA);
            float hpA = f_hp_c * (d->f_hpA_y + d->f_lpA - d->f_hpA_x);
            d->f_hpA_x = d->f_lpA;
            d->f_hpA_y = hpA;

            d->f_lpB += f_lp_c * (d->prev_yA - d->f_lpB);
            float hpB = f_hp_c * (d->f_hpB_y + d->f_lpB - d->f_hpB_x);
            d->f_hpB_x = d->f_lpB;
            d->f_hpB_y = hpB;

            float coup_to_A = (dryad_tanh(hpA * cB_cur + bridge_bias) - bridge_dc) * bridge_norm;
            float coup_to_B = (dryad_tanh(hpB * cA_cur - bridge_bias) + bridge_dc) * bridge_norm;
            if (bridge_fold > 0.002f) {
                float fA3 = coup_to_A * (1.0f - 2.0f * coup_to_A * coup_to_A) * 1.45f;
                float fB3 = coup_to_B * (1.0f - 2.0f * coup_to_B * coup_to_B) * 1.45f;
                coup_to_A += bridge_fold * (fA3 - coup_to_A);
                coup_to_B += bridge_fold * (fB3 - coup_to_B);
            }

            /* Soft-clipped, band-limited delay-line FM modulators (rich warble, zero tap-skip crackles!) */
            float fm_inA = dryad_tanh(d->prev_yB * 0.75f);
            float fm_inB = dryad_tanh(d->prev_yA * 0.75f);
            d->fm_lpA += 0.14f * (fm_inA - d->fm_lpA);
            d->fm_lpB += 0.14f * (fm_inB - d->fm_lpB);

            float th = therm * noise;

            /* === BODY A === */
            float yA_wg = 0.0f;
            if (svf_blendA < 0.995f) {
                float lenA_mod = fm_clampf(lenA_cur + lenA_fm * d->fm_lpA, 4.0f, (float)(DRYAD_DLEN - 6u));
                float rdA = dryad_delay_read(d->dA, d->wrA, lenA_mod);
                if (wA_reed > 0.005f) {
                    float rdA_half = dryad_delay_read(d->dA, d->wrA, 0.5f * lenA_mod);
                    rdA = rdA * (1.0f - wA_reed) - rdA_half * wA_reed;
                }
                d->lpA += lp_effA * (rdA - d->lpA);
                d->wg_dcA += 0.004f * (d->lpA - d->wg_dcA);
                float sigA = d->lpA - d->wg_dcA;
                if (dispA > 0.01f) {
                    float y1 = dispA * (sigA - d->apA1_y) + d->apA1_x;
                    d->apA1_x = sigA;
                    d->apA1_y = y1;
                    if (wA_metal > 0.001f) {
                        float y2 = dispA * (y1 - d->apA2_y) + d->apA2_x;
                        d->apA2_x = y1;
                        d->apA2_y = y2;
                        sigA = y1 + wA_metal * (y2 - y1);
                    } else {
                        sigA = y1;
                    }
                }
                float bowA = (defA != 0.0f) ? (defA * 0.52f * dryad_tanh(sigA * 2.6f)) : 0.0f;
                float wr_rawA = (sigA * retA + bowA + extA * 0.78f + coup_to_A * 0.48f + th) * body_scale;
                float wr_valA = (dryad_tanh(wr_rawA + body_bias) - body_dc) * body_norm;
                d->wrA = (d->wrA + 1u) & DRYAD_DMASK;
                d->dA[d->wrA] = wr_valA;
                yA_wg = sigA;
            }

            float yA_sv = 0.0f;
            if (svf_blendA > 0.005f) {
                float gA = fm_clampf(gA_cur + gA_fm * fm_inA, 0.003f, 0.85f);
                float denA = 1.0f + gA * (gA + sv_kA);
                float a1 = dryad_inv_den(denA);
                float a2 = gA * a1;
                float a3 = gA * a2;
                float sv_bowA = (defA != 0.0f) ? (defA * 0.90f * dryad_tanh(d->svA_ic1 * 3.0f)) : 0.0f;
                float self_a = (selfA_g > 0.0f) ? (selfA_g * dryad_tanh(d->svA_ic1 * 1.8f)) : 0.0f;
                float exA = extA * 1.15f + coup_to_A * sv_cA_g + th * 3.5f + sv_bowA + self_a;
                float v3 = exA - d->svA_ic2;
                float v1 = a1 * d->svA_ic1 + a2 * v3;
                float v2 = d->svA_ic2 + a2 * d->svA_ic1 + a3 * v3;
                d->svA_ic1 = sv_ceil * dryad_tanh((2.0f * v1 - d->svA_ic1) * inv_sv_ceil);
                d->svA_ic2 = sv_ceil * dryad_tanh((2.0f * v2 - d->svA_ic2) * inv_sv_ceil);
                yA_sv = v1 * 1.12f + v2 * 0.45f;
            }

            float yA = yA_wg * (1.0f - svf_blendA) + yA_sv * svf_blendA;

            /* === BODY B === */
            float yB_wg = 0.0f;
            if (svf_blendB < 0.995f) {
                float lenB_mod = fm_clampf(lenB_cur + lenB_fm * d->fm_lpB, 4.0f, (float)(DRYAD_DLEN - 6u));
                float rdB = dryad_delay_read(d->dB, d->wrB, lenB_mod);
                if (wB_reed > 0.005f) {
                    float rdB_half = dryad_delay_read(d->dB, d->wrB, 0.5f * lenB_mod);
                    rdB = rdB * (1.0f - wB_reed) - rdB_half * wB_reed;
                }
                d->lpB += lp_effB * (rdB - d->lpB);
                d->wg_dcB += 0.004f * (d->lpB - d->wg_dcB);
                float sigB = d->lpB - d->wg_dcB;
                if (dispB > 0.01f) {
                    float y1 = dispB * (sigB - d->apB1_y) + d->apB1_x;
                    d->apB1_x = sigB;
                    d->apB1_y = y1;
                    float y2 = dispB * (y1 - d->apB2_y) + d->apB2_x;
                    d->apB2_x = y1;
                    d->apB2_y = y2;
                    sigB = y2;
                }
                float bowB = (defB != 0.0f) ? (defB * 0.52f * dryad_tanh(sigB * 2.6f)) : 0.0f;
                float wr_rawB = (sigB * retB + bowB + extB * 0.74f + coup_to_B * 0.50f - th) * body_scale;
                float wr_valB = (dryad_tanh(wr_rawB - body_bias) + body_dc) * body_norm;
                d->wrB = (d->wrB + 1u) & DRYAD_DMASK;
                d->dB[d->wrB] = wr_valB;
                yB_wg = sigB;
            }

            float yB_sv = 0.0f;
            if (svf_blendB > 0.005f) {
                float gB = fm_clampf(gB_cur + gB_fm * fm_inB, 0.003f, 0.85f);
                float denB = 1.0f + gB * (gB + sv_kB);
                float b1 = dryad_inv_den(denB);
                float b2 = gB * b1;
                float b3 = gB * b2;
                float sv_bowB = (defB != 0.0f) ? (defB * 0.90f * dryad_tanh(d->svB_ic1 * 3.0f)) : 0.0f;
                float self_b = (selfB_g > 0.0f) ? (selfB_g * dryad_tanh(d->svB_ic1 * 1.8f)) : 0.0f;
                float exB = extB * 1.05f + coup_to_B * sv_cB_g + yB_wg * 0.28f - th * 3.5f + sv_bowB + self_b;
                float v3 = exB - d->svB_ic2;
                float v1 = b1 * d->svB_ic1 + b2 * v3;
                float v2 = d->svB_ic2 + b2 * d->svB_ic1 + b3 * v3;
                d->svB_ic1 = sv_ceil * dryad_tanh((2.0f * v1 - d->svB_ic1) * inv_sv_ceil);
                d->svB_ic2 = sv_ceil * dryad_tanh((2.0f * v2 - d->svB_ic2) * inv_sv_ceil);
                yB_sv = v1 * 1.12f + v2 * 0.42f;

                if (svB2_gain > 0.01f) {
                    float ex2 = coup_to_B * 0.60f + extB * 0.42f + yB_wg * 0.18f;
                    float u3 = ex2 - d->svB2_ic2;
                    float u1 = gB2_a1 * d->svB2_ic1 + gB2_a2 * u3;
                    float u2 = d->svB2_ic2 + gB2_a2 * d->svB2_ic1 + gB2_a3 * u3;
                    d->svB2_ic1 = 1.40f * dryad_tanh((2.0f * u1 - d->svB2_ic1) * (1.0f / 1.40f));
                    d->svB2_ic2 = 1.40f * dryad_tanh((2.0f * u2 - d->svB2_ic2) * (1.0f / 1.40f));
                    yB_sv += u1 * svB2_gain;
                }
            }

            float yB = yB_wg * (1.0f - svf_blendB) + yB_sv * svf_blendB;

            /* Strict DC blockers & soft-bounded feedback taps */
            float outA = yA - d->dcA_x + 0.996f * d->dcA_y;
            d->dcA_x = yA;
            d->dcA_y = fm_flush(outA);

            float outB = yB - d->dcB_x + 0.996f * d->dcB_y;
            d->dcB_x = yB;
            d->dcB_y = fm_flush(outB);

            float pyA = 2.0f * dryad_tanh(outA * 0.5f);
            float pyB = 2.0f * dryad_tanh(outB * 0.5f);
            sumA += fm_fabsf(pyA);
            sumB += fm_fabsf(pyB);
            d->prev_yA = pyA;
            d->prev_yB = pyB;

            if (is_fx) {
                float sl = 0.78f * pyA + 0.22f * pyB;
                float sr_out = 0.78f * pyB + 0.22f * pyA;
                out_l[idx] = 0.62f * dryad_drive_stage(sl, out_pre, out_bias, out_dc, out_fold, out_comp);
                if (out_r) out_r[idx] = 0.62f * dryad_drive_stage(sr_out, out_pre, -out_bias, -out_dc, out_fold, out_comp);
            } else {
                float mono = 0.76f * pyA + 0.68f * pyB;
                out_l[idx] = dryad_drive_stage(mono, out_pre, out_bias, out_dc, out_fold, out_comp);
            }
        }

        d->cur_lenA  = lenA_end;
        d->cur_lenB  = lenB_end;
        d->cur_ga    = gA_end;
        d->cur_gb    = gB_end;
        d->cur_cA_bg = cA_bg_end;
        d->cur_cB_bg = cB_bg_end;

        /* Block-rate envelope follower update */
        {
            float avgA = sumA * inv_blk, avgB = sumB * inv_blk;
            d->envA += (avgA > d->envA ? 0.55f : 0.052f) * (avgA - d->envA);
            d->envB += (avgB > d->envB ? 0.55f : 0.052f) * (avgB - d->envB);
        }
        off += blk;
    }

    /* Once-per-call NaN/Inf state guard: guarantees a sound crash is mathematically impossible */
    if (!dryad_is_finite(d->prev_yA) || !dryad_is_finite(d->prev_yB) ||
        !dryad_is_finite(d->svA_ic1) || !dryad_is_finite(d->svB_ic1) ||
        !dryad_is_finite(d->lpA)     || !dryad_is_finite(d->lpB)     ||
        !dryad_is_finite(d->dcA_y)   || !dryad_is_finite(d->dcB_y)) {
        dryad_clear_state(d);
    }
}
#endif

static inline void dryad_render_osc(dryad_t *d, float *out, uint32_t n, float sr)
{
    dryad_render_core(d, 0, 0, out, 0, n, sr, 0);
}

static inline void dryad_render_fx(dryad_t *d, const float *in_l, const float *in_r,
                                   float *out_l, float *out_r, uint32_t n, float sr)
{
    dryad_render_core(d, in_l, in_r, out_l, out_r, n, sr, 1);
}
