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

    /* Nonlinear dynamics: body envelopes, 2-pole CdS vactrol-sag governor, exciter */
    float envA, envB;
    float sag_c1, sag_c2;/* 2-pole CdS optocoupler lag -> genuine Hopf/relaxation feedback cycles */
    float sag_lfo;       /* subtle slow organic drift for living cycles */
    float exc_env;       /* percussive strike envelope (OSC mode) */
    float exc_lp;        /* exciter mallet/plectrum coloration filter */
    float prev_yA, prev_yB;

    /* Smoothed targets (prevents zipper clicks during real-time knob/LFO sweeps) */
    float sm_lenA, sm_lenB;
    float sm_ga, sm_gb;
    float sm_couple;
    float sm_morph;

    /* Parameters (0..1) */
    float k_couple;      /* K1: mutual feedback matrix (full-range calibrated sweet spots) */
    float k_drive;       /* K2: 3-stage asymmetric analog saturation + wavefold + rail-sag */
    float k_ratio;       /* K3: Body B / Body A pitch ratio (-12 st .. +24 st, +7 st at noon) */
    float k_filter;      /* K4: feedback-path tilt filter (dark bass -> open -> bright Larsen) */
    float k_cycle;       /* KS (OSC) / FREEZE (FX): steady sustain <-> 2-pole CdS vactrol cycles */
    float k_morph;       /* KA: 15-stop continuous cross-material pairing (all 5 pure + 10 hybrids) */

    float note;          /* MIDI note number (Body A fundamental) */
    float vel;           /* Trigger velocity 0..1 */
    uint32_t rng;        /* Per-instance xorshift32 thermal noise & micro-excite PRNG */
    uint8_t excited;     /* 1 after first note trigger (OSC mode) */
} dryad_t;

/* Fast C1-continuous Padé tanh bounded strictly in [-1, +1], register-only */
static inline float dryad_tanh(float x)
{
    float x2;
    if (x > 3.0f) return 1.0f;
    if (x < -3.0f) return -1.0f;
    x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}

/* Fast positive-range tan(pi * fc / sr) approx for TPT SVF, valid fc/sr in [0.0002, 0.38] */
static inline float dryad_tpt_g(float hz, float inv_sr)
{
    float w = hz * inv_sr;
    float x, x2;
    if (w < 0.0004f) w = 0.0004f;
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
    if (d < 2.0f) d = 2.0f;
    if (d > (float)(DRYAD_DLEN - 3u)) d = (float)(DRYAD_DLEN - 3u);
    di = (uint32_t)d;
    frac = d - (float)di;
    i0 = (wr - di) & DRYAD_DMASK;
    i1 = (i0 - 1u) & DRYAD_DMASK;
    return buf[i0] + frac * (buf[i1] - buf[i0]);
}

/* Post-resonator analog triode + West-Coast wavefold coloring stage */
static inline float dryad_drive_stage(float x, float drv, float out_pre, float out_bias,
                                      float out_dc, float out_fold, float out_comp)
{
    float driven = x * out_pre;
    float s = (dryad_tanh(driven + out_bias) - out_dc) * out_comp;
    if (out_fold > 0.001f) {
        /* 2-stage West-Coast wavefolder (triangle-folded sine waveshape) layered over saturated core
         * so high DRIVE gets massively gritty & harmonic without ever losing weight or volume! */
        float xf = driven * 0.52f;
        /* Soft triangle fold around +-1: stays strong at all drive levels */
        float af = fm_fabsf(xf);
        float tri = xf;
        if (af > 1.0f) {
            float m = af - 2.0f * (float)((int)((af + 1.0f) * 0.5f));
            tri = (xf >= 0.0f ? m : -m);
            /* flip odd folds */
            if (((int)((af + 1.0f) * 0.5f)) & 1) tri = -tri;
        }
        float sf = dryad_tanh(tri * 1.45f);
        s = s * (1.0f - 0.58f * out_fold) + sf * (0.72f * out_fold);
    }
    return 0.96f * dryad_tanh(s * 1.15f);
}

static inline void dryad_init(dryad_t *d, uint32_t seed)
{
    uint32_t i;
    for (i = 0; i < DRYAD_DLEN; i++) {
        d->dA[i] = 0.0f;
        d->dB[i] = 0.0f;
    }
    d->wrA = 0u;
    d->wrB = 0u;
    d->lpA = d->lpB = 0.0f;
    d->wg_dcA = d->wg_dcB = 0.0f;
    d->apA1_x = d->apA1_y = d->apA2_x = d->apA2_y = 0.0f;
    d->apB1_x = d->apB1_y = d->apB2_x = d->apB2_y = 0.0f;
    d->svA_ic1 = d->svA_ic2 = 0.0f;
    d->svB_ic1 = d->svB_ic2 = 0.0f;
    d->svB2_ic1 = d->svB2_ic2 = 0.0f;
    d->f_lpA = d->f_hpA_x = d->f_hpA_y = 0.0f;
    d->f_lpB = d->f_hpB_x = d->f_hpB_y = 0.0f;
    d->dcA_x = d->dcA_y = 0.0f;
    d->dcB_x = d->dcB_y = 0.0f;
    d->envA = d->envB = 0.0f;
    d->sag_c1 = d->sag_c2 = 0.0f;
    d->sag_lfo = 0.0f;
    d->exc_env = 0.0f;
    d->exc_lp = 0.0f;
    d->prev_yA = d->prev_yB = 0.0f;
    d->sm_lenA = 168.0f;
    d->sm_lenB = 112.0f;
    d->sm_ga = 0.018f;
    d->sm_gb = 0.028f;
    d->sm_couple = 0.35f;
    d->sm_morph = 0.0f;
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
    d->excited = 1u;
    /* Brief dip on vactrol sag so fresh strikes always bloom immediately even mid-cycle */
    d->sag_c1 *= 0.25f;
    d->sag_c2 *= 0.35f;
}

/* Core coupled resonator block renderer shared by OSC_DRYAD (is_fx = 0) and FX_DRYAD (is_fx = 1).
 * In OSC mode, writes mono coupled mix to out_l (out_r may be NULL).
 * In FX mode, reads mono/stereo excitation from in_l (and in_r if non-NULL) and writes true stereo
 * (Body A leaning L, Body B leaning R) into out_l and out_r. */
static inline void dryad_render_core(dryad_t *d, const float *in_l, const float *in_r,
                                     float *out_l, float *out_r, uint32_t n, float sr, int is_fx)
{
    float inv_sr = sr > 1.0f ? (1.0f / sr) : (1.0f / 44100.0f);
    float wA[5], wB[5];
    dryad_morph_weights(d->k_morph, wA, wB);

    /* Per-body material weights: 0=WOOD, 1=SKIN, 2=METAL, 3=REED, 4=TWIN-T */
    float wA_wood = wA[0], wA_skin = wA[1], wA_metal = wA[2], wA_reed = wA[3], wA_twint = wA[4];
    float wB_wood = wB[0], wB_skin = wB[1], wB_metal = wB[2], wB_reed = wB[3], wB_twint = wB[4];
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

    /* Per-body dispersion allpasses (SKIN spring chirp, METAL plate inharmonicity) */
    float dispA = 0.04f * wA_wood + 0.46f * wA_skin + 0.58f * wA_metal + 0.06f * wA_reed;
    float dispB = 0.10f * wB_wood + 0.36f * wB_skin + 0.72f * wB_metal + 0.08f * wB_reed;

    /* Per-body Duffing tension pitch-pull (strongest on SKIN drum membrane) */
    float duffA = 0.02f * wA_wood + 0.32f * wA_skin + 0.05f * wA_metal + 0.02f * wA_reed;
    float duffB = 0.03f * wB_wood + 0.36f * wB_skin + 0.07f * wB_metal + 0.02f * wB_reed;

    /* Per-body intrinsic waveguide damping LP (kept open enough that fundamentals NEVER die out!) */
    float wg_lpA = 0.38f * wA_wood + 0.56f * wA_skin + 0.92f * wA_metal + 0.58f * wA_reed + 0.65f * wA_twint;
    float wg_lpB = 0.34f * wB_wood + 0.50f * wB_skin + 0.94f * wB_metal + 0.54f * wB_reed + 0.65f * wB_twint;

    /* Calibrated full-range K1 COUPLE curve (zero dead zone below 70%, wide 25..75% sweet spot!):
     *   0.00..0.32: decoupled excited bodies -> warm sympathetic halo (c: 0.00 -> 0.14)
     *   0.32..0.74: wide critical coupled-feedback sweet spot         (c: 0.14 -> 0.54)
     *   0.74..1.00: supercritical chaos, multiphonics & wild Larsen   (c: 0.54 -> 1.30) */
    float kc = d->k_couple;
    float couple_target, sust_zone;
    if (kc <= 0.32f) {
        float t = kc / 0.32f;
        couple_target = t * 0.14f;
        sust_zone = t * 0.22f;
    } else if (kc <= 0.74f) {
        float t = (kc - 0.32f) / 0.42f;
        couple_target = 0.14f + t * 0.40f;
        sust_zone = 0.22f + t * 0.56f;
    } else {
        float t = (kc - 0.74f) / 0.26f;
        couple_target = 0.54f + t * 0.76f;
        sust_zone = 0.78f + t * 0.22f;
    }

    /* Material-normalized waveguide retention: clean decay in FX at low COUPLE, synchronized Larsen edge! */
    float base_retA = (is_fx ? 0.915f : 0.964f) * wA_wood + (is_fx ? 0.922f : 0.968f) * wA_skin
                    + (is_fx ? 0.925f : 0.958f) * wA_metal + (is_fx ? 0.922f : 0.968f) * wA_reed
                    + 0.930f * wA_twint;
    float base_retB = (is_fx ? 0.910f : 0.962f) * wB_wood + (is_fx ? 0.918f : 0.966f) * wB_skin
                    + (is_fx ? 0.925f : 0.958f) * wB_metal + (is_fx ? 0.918f : 0.964f) * wB_reed
                    + 0.930f * wB_twint;
    float retA_base = base_retA + (0.996f - base_retA) * sust_zone;
    float retB_base = base_retB + (0.996f - base_retB) * sust_zone;

    /* K2 DRIVE: 3-stage analog saturation (coupling bridge + in-resonator overdrive + post tube/fold).
     * Rock-steady loudness and dramatically audible harmonic transformation at EVERY COUPLE setting! */
    float drv = d->k_drive;
    float drv2 = drv * drv;
    /* Stage 1: coupling bridge asymmetric tube + wavefold */
    float bridge_gain = 1.0f + 2.4f * drv + 5.2f * drv2;    /* 1.0x .. 8.6x */
    float bridge_bias = 0.38f * drv;
    float bridge_dc   = dryad_tanh(bridge_bias);
    float bridge_norm = 1.0f / (1.0f + 0.55f * drv);
    float bridge_fold = (0.30f + 0.42f * m_metal + 0.28f * m_twint) * drv2;
    /* Stage 2: in-resonator overdrive & analog rail-sag pitch pull (small-signal unity-normalized!) */
    float body_drv  = 1.0f + 1.5f * drv2;                   /* 1.0x .. 2.5x inside body saturator */
    float body_norm = 1.0f / (1.0f + 0.92f * (body_drv - 1.0f));
    float body_bias = 0.16f * drv;
    float body_dc   = dryad_tanh(body_bias);
    float rail_sag_pitch = 0.032f * drv;
    /* Stage 3: post-resonator analog triode + West-Coast wavefold */
    float out_pre  = 1.0f + 3.2f * drv + 5.2f * drv2;       /* 1.0x .. 9.4x */
    float out_bias = 0.34f * drv;
    float out_dc   = dryad_tanh(out_bias);
    float out_fold = (0.18f * drv + 0.65f * drv2) * (1.0f + 0.18f * m_metal + 0.16f * m_twint);
    if (out_fold > 0.92f) out_fold = 0.92f;
    float out_comp = 1.0f / (1.0f + 0.12f * drv);

    /* K4 FILTER: musical feedback-path tilt filter (never silences the loop at extremes!) */
    float kf = d->k_filter;
    float lp_hz = kf < 0.55f ? (280.0f * fm_exp2f((kf / 0.55f) * 5.2f)) : 14000.0f;
    float hp_hz = kf > 0.45f ? (30.0f  * fm_exp2f(((kf - 0.45f) / 0.55f) * 5.9f)) : 28.0f;
    float f_lp_c = fm_clampf(6.2831853f * lp_hz * inv_sr / (1.0f + 6.2831853f * lp_hz * inv_sr), 0.025f, 0.94f);
    float f_hp_c = fm_clampf(1.0f / (1.0f + 6.2831853f * hp_hz * inv_sr), 0.45f, 0.996f);

    /* KS CYCLE: 0..15% steady resonance -> 30..100% living 2-pole CdS vactrol pulsing cycles */
    float cyc = d->k_cycle;
    float sag_lin = cyc > 0.12f ? fm_clampf((cyc - 0.12f) * (1.0f / 0.88f), 0.0f, 1.0f) : 0.0f;
    float sag_depth = sag_lin * (1.65f - 0.65f * sag_lin); /* smooth concave ramp -> alive by 40% */
    /* 2-pole CdS optocoupler time constants -> genuine Hopf/relaxation pulsing (~0.6..4.5 Hz) */
    float sag1_atk = 1.0f - fm_clampf(inv_sr / (0.020f + 0.022f * sag_lin), 0.0001f, 0.02f);
    float sag1_rel = 1.0f - fm_clampf(inv_sr / (0.045f + 0.145f * sag_lin), 0.00005f, 0.01f);
    float sag2_atk = 1.0f - fm_clampf(inv_sr / (0.028f + 0.052f * sag_lin), 0.0001f, 0.015f);
    float sag2_rel = 1.0f - fm_clampf(inv_sr / (0.065f + 0.230f * sag_lin), 0.00004f, 0.008f);

    /* Audio-rate cross-FM depth (strong in TWIN-T, METAL & high COUPLE) */
    float xfm_depth = (0.50f * m_twint + 0.18f * m_metal + 0.08f * m_reed + 0.05f)
                    * (0.18f + 0.82f * kc) * (0.65f + 0.35f * cyc);

    /* SVF/Twin-T resonant frequencies & damping k = 1/Q */
    float sv_fA = fm_clampf(fA, 35.0f, 9500.0f);
    float sv_fB = fm_clampf(fB * (1.0f + 0.18f * wB_wood + 0.12f * wB_reed), 45.0f, 11000.0f);
    float sv_fB2 = fm_clampf(fB * (2.38f * wB_reed + 1.66f * wB_wood + 2.86f * wB_metal + 1.50f * wB_skin + 1.50f * wB_twint),
                             90.0f, 13000.0f);
    float target_gA = dryad_tpt_g(sv_fA, inv_sr);
    float target_gB = dryad_tpt_g(sv_fB, inv_sr);
    float gB2 = dryad_tpt_g(sv_fB2, inv_sr);

    /* SVF damping k: already singing cleanly at COUPLE=0 (0.085), climbing to edge of self-osc (0.012) */
    float sv_kA_base = (0.088f - 0.076f * sust_zone); /* 0.088 -> 0.012 */
    float sv_kB_base = (0.092f - 0.080f * sust_zone); /* 0.092 -> 0.012 */
    float sv_kB2 = 0.18f * wB_wood + 0.24f * wB_skin + 0.07f * wB_metal + 0.13f * wB_reed + 0.32f * wB_twint;
    float gB2_a1 = 1.0f / (1.0f + gB2 * (gB2 + sv_kB2));
    float gB2_a2 = gB2 * gB2_a1;
    float gB2_a3 = gB2 * gB2_a2;

    /* Exciter decay & coloration (material-matched mallet/stick/chiff strike) */
    float exc_decay = 1.0f - fm_clampf(inv_sr / (0.022f + 0.014f * wA_wood + 0.010f * wA_skin), 0.0003f, 0.05f);
    float exc_lp_c = 0.24f * wA_wood + 0.42f * wA_skin + 0.92f * wA_metal + 0.48f * wA_reed + 0.56f * wA_twint;

    /* Subtle thermal seed: wakes supercritical FX or OSC feedback cleanly from silence above COUPLE=55% */
    float therm = kc > 0.52f ? ((kc - 0.52f) * 0.0055f * (1.0f + 1.4f * sag_depth)) : 0.0f;

    /* Delay lengths in samples (full fundamental period; REED reads inverted tap at 0.5*len without null!) */
    target_lenA = fm_clampf((sr / fm_clampf(fA, 44.0f, 5500.0f)) - 1.5f, 4.0f, (float)(DRYAD_DLEN - 6u));
    target_lenB = fm_clampf((sr / fm_clampf(fB, 44.0f, 5500.0f)) - 1.5f, 4.0f, (float)(DRYAD_DLEN - 6u));

    /* OSC-mode amplitude-regulated bow/reed sustainer target (keeps COUPLE=0..50% rich & alive!) */
    float bow_target_base = is_fx ? 0.0f : (0.31f * (1.0f - 0.25f * kc) * d->vel);
    float bow_noise_lvl   = is_fx ? 0.0f : (0.015f * (0.45f + 0.55f * (1.0f - kc)) * d->vel);

    uint32_t i;
    for (i = 0; i < n; i++) {
        float extA = 0.0f, extB = 0.0f;
        float noise = dryad_rng_f(&d->rng);

        /* Smooth delay lengths & SVF cutoffs to prevent zipper artifacts */
        d->sm_lenA += 0.015f * (target_lenA - d->sm_lenA);
        d->sm_lenB += 0.015f * (target_lenB - d->sm_lenB);
        d->sm_ga   += 0.020f * (target_gA - d->sm_ga);
        d->sm_gb   += 0.020f * (target_gB - d->sm_gb);
        d->sm_couple += 0.012f * (couple_target - d->sm_couple);

        /* 2-pole CdS vactrol optocoupler governor:
         * High loop energy charges sag_c1 -> lags into sag_c2 -> S-curve choke pulls coupling,
         * retention, AND OSC bow energy down so energy drops, then recovers to re-ignite the cycle! */
        {
            float energy = 0.5f * (d->envA + d->envB);
            float led = fm_clampf((energy - 0.12f) * 4.2f, 0.0f, 1.0f);
            float c1 = (led > d->sag_c1) ? sag1_atk : sag1_rel;
            d->sag_c1 = c1 * d->sag_c1 + (1.0f - c1) * led;
            float c2 = (d->sag_c1 > d->sag_c2) ? sag2_atk : sag2_rel;
            d->sag_c2 = c2 * d->sag_c2 + (1.0f - c2) * d->sag_c1;
            d->sag_lfo += (0.00020f + 0.00028f * cyc) * (noise * 0.45f - d->sag_lfo);
        }

        /* Nonlinear CdS choke factor (0 = wide open, 1 = deep optocoupler choke) */
        float sag_choke = sag_depth * fm_clampf(d->sag_c2 * 1.75f - 0.05f, 0.0f, 1.0f);
        if (sag_choke > 1.0f) sag_choke = 1.0f;
        float c_eff = d->sm_couple * (1.0f - 0.96f * sag_choke) * (1.0f + 0.12f * sag_depth * d->sag_lfo);
        float retA = retA_base - 0.165f * sag_choke;
        float retB = retB_base - 0.165f * sag_choke;
        float sv_kA = sv_kA_base + 0.42f * sag_choke;
        float sv_kB = sv_kB_base + 0.42f * sag_choke;

        /* External excitation (FX stereo audio in OR OSC physical strike + friction/breath whisper) */
        d->exc_lp += exc_lp_c * (noise - d->exc_lp);
        if (is_fx) {
            float il = in_l ? in_l[i] : 0.0f;
            float ir = in_r ? in_r[i] : il;
            extA = il * 0.92f + ir * 0.16f;
            extB = ir * 0.92f + il * 0.16f;
        } else {
            float strike = 0.0f;
            if (d->exc_env > 1e-5f) {
                strike = (d->exc_lp * 0.90f + (d->exc_env > 0.86f ? 0.40f : 0.0f)) * d->exc_env * d->vel;
                d->exc_env *= exc_decay;
            }
            float whisper = d->excited ? (d->exc_lp * bow_noise_lvl * (1.0f - 0.85f * sag_choke)) : 0.0f;
            extA = strike * 1.15f + whisper;
            extB = strike * 0.72f - whisper * 0.85f;
        }

        /* Amplitude-regulated bow/reed sustain deficits for OSC mode (zero in FX mode) */
        float bow_tgt = bow_target_base * (1.0f - 0.92f * sag_choke);
        float defA = (!is_fx && d->excited) ? fm_clampf(bow_tgt - d->envA, -0.05f, 0.30f) : 0.0f;
        float defB = (!is_fx && d->excited) ? fm_clampf(bow_tgt - d->envB, -0.05f, 0.30f) : 0.0f;

        /* === COUPLING BRIDGE: Loop tilt filter + Asymmetric analog saturation & wavefold === */
        float fb_from_B = d->prev_yB;
        float fb_from_A = d->prev_yA;

        d->f_lpA += f_lp_c * (fb_from_B - d->f_lpA);
        float hpA = f_hp_c * (d->f_hpA_y + d->f_lpA - d->f_hpA_x);
        d->f_hpA_x = d->f_lpA;
        d->f_hpA_y = hpA;

        d->f_lpB += f_lp_c * (fb_from_A - d->f_lpB);
        float hpB = f_hp_c * (d->f_hpB_y + d->f_lpB - d->f_hpB_x);
        d->f_hpB_x = d->f_lpB;
        d->f_hpB_y = hpB;

        float drv_inA = hpA * c_eff * bridge_gain;
        float drv_inB = hpB * c_eff * bridge_gain;
        float coup_to_A = (dryad_tanh(drv_inA + bridge_bias) - bridge_dc) * bridge_norm;
        float coup_to_B = (dryad_tanh(drv_inB - bridge_bias) + bridge_dc) * bridge_norm;
        if (bridge_fold > 0.001f) {
            float fA3 = coup_to_A * (1.0f - 2.0f * coup_to_A * coup_to_A) * 1.45f;
            float fB3 = coup_to_B * (1.0f - 2.0f * coup_to_B * coup_to_B) * 1.45f;
            coup_to_A += bridge_fold * (fA3 - coup_to_A);
            coup_to_B += bridge_fold * (fB3 - coup_to_B);
        }

        float th = therm * noise;

        /* === BODY A: Waveguide (WOOD/SKIN/METAL/REED) <-> Twin-T Analog Resonator === */
        float yA_wg = 0.0f;
        if (svf_blendA < 0.995f) {
            float lenA_mod = d->sm_lenA / (1.0f + duffA * d->envA * d->envA)
                           * (1.0f + rail_sag_pitch * d->envA + 0.018f * xfm_depth * d->prev_yB);
            float rdA = dryad_delay_read(d->dA, d->wrA, lenA_mod);
            /* Closed-bore REED uses inverted half-length tap crossfaded cleanly (never cancels to 0!) */
            if (wA_reed > 0.005f) {
                float rdA_half = dryad_delay_read(d->dA, d->wrA, 0.5f * lenA_mod);
                rdA = rdA * (1.0f - wA_reed) - rdA_half * wA_reed;
            }
            d->lpA += wg_lpA * (rdA - d->lpA);
            d->wg_dcA += 0.004f * (d->lpA - d->wg_dcA);
            float sigA = d->lpA - d->wg_dcA;
            if (dispA > 0.01f) {
                float y1 = dispA * (sigA - d->apA1_y) + d->apA1_x;
                d->apA1_x = sigA;
                d->apA1_y = y1;
                if (wA_metal > 0.05f) {
                    float y2 = dispA * (y1 - d->apA2_y) + d->apA2_x;
                    d->apA2_x = y1;
                    d->apA2_y = y2;
                    sigA = y1 + wA_metal * (y2 - y1);
                } else {
                    sigA = y1;
                }
            }
            float bowA = defA * 0.48f * dryad_tanh(sigA * 4.0f);
            float loopA = sigA * retA + bowA;
            float inA = extA * 0.78f + coup_to_A * 0.44f + th;
            float wr_rawA = (loopA + inA) * (body_drv * (1.0f / 1.35f));
            float wr_valA = 1.35f * (dryad_tanh(wr_rawA + body_bias) - body_dc) * body_norm;
            d->wrA = (d->wrA + 1u) & DRYAD_DMASK;
            d->dA[d->wrA] = wr_valA;
            yA_wg = wr_valA;
        }

        float yA_sv = 0.0f;
        if (svf_blendA > 0.005f) {
            float fmA = 1.0f + xfm_depth * 0.72f * d->prev_yB + duffA * 0.45f * d->envA - rail_sag_pitch * d->envA;
            float gA = fm_clampf(d->sm_ga * fmA, 0.003f, 0.85f);
            float a1 = 1.0f / (1.0f + gA * (gA + sv_kA));
            float a2 = gA * a1;
            float a3 = gA * a2;
            float sv_bowA = defA * 0.90f * dryad_tanh(d->svA_ic1 * 3.2f);
            float self_a = (c_eff > 0.22f) ? (c_eff - 0.22f) * 0.85f * dryad_tanh(d->svA_ic1 * 1.8f) : 0.0f;
            float sv_cA = coup_to_A * (0.44f + 0.62f * sv_kA);
            float exA = extA * 1.15f + sv_cA + th * 3.5f + sv_bowA + self_a;
            float v3 = exA - d->svA_ic2;
            float v1 = a1 * d->svA_ic1 + a2 * v3;
            float v2 = d->svA_ic2 + a2 * d->svA_ic1 + a3 * v3;
            float sv_ceil = 1.50f / (1.0f + 0.18f * drv);
            d->svA_ic1 = sv_ceil * dryad_tanh((2.0f * v1 - d->svA_ic1) * (1.0f / sv_ceil));
            d->svA_ic2 = sv_ceil * dryad_tanh((2.0f * v2 - d->svA_ic2) * (1.0f / sv_ceil));
            yA_sv = v1 * 1.12f + v2 * 0.45f;
        }

        float yA = yA_wg * (1.0f - svf_blendA) + yA_sv * svf_blendA;

        /* === BODY B: Waveguide (WOOD/SKIN/METAL/REED) <-> Cavity / Twin-T B === */
        float yB_wg = 0.0f;
        if (svf_blendB < 0.995f) {
            float lenB_mod = d->sm_lenB / (1.0f + duffB * d->envB * d->envB)
                           * (1.0f + rail_sag_pitch * d->envB - 0.018f * xfm_depth * d->prev_yA);
            float rdB = dryad_delay_read(d->dB, d->wrB, lenB_mod);
            if (wB_reed > 0.005f) {
                float rdB_half = dryad_delay_read(d->dB, d->wrB, 0.5f * lenB_mod);
                rdB = rdB * (1.0f - wB_reed) - rdB_half * wB_reed;
            }
            d->lpB += wg_lpB * (rdB - d->lpB);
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
            float bowB = defB * 0.48f * dryad_tanh(sigB * 4.0f);
            float loopB = sigB * retB + bowB;
            float inB = extB * 0.74f + coup_to_B * 0.48f - th;
            float wr_rawB = (loopB + inB) * (body_drv * (1.0f / 1.35f));
            float wr_valB = 1.35f * (dryad_tanh(wr_rawB - body_bias) + body_dc) * body_norm;
            d->wrB = (d->wrB + 1u) & DRYAD_DMASK;
            d->dB[d->wrB] = wr_valB;
            yB_wg = wr_valB;
        }

        float yB_sv = 0.0f;
        if (svf_blendB > 0.005f) {
            float fmB = 1.0f - xfm_depth * 0.78f * d->prev_yA + duffB * 0.50f * d->envB - rail_sag_pitch * d->envB;
            float gB = fm_clampf(d->sm_gb * fmB, 0.003f, 0.85f);
            float b1 = 1.0f / (1.0f + gB * (gB + sv_kB));
            float b2 = gB * b1;
            float b3 = gB * b2;
            float sv_bowB = defB * 0.90f * dryad_tanh(d->svB_ic1 * 3.2f);
            float self_b = (wB_twint > 0.05f && c_eff > 0.22f)
                         ? wB_twint * (c_eff - 0.22f) * 0.85f * dryad_tanh(d->svB_ic1 * 1.8f) : 0.0f;
            float sv_cB = coup_to_B * (0.44f + 0.62f * sv_kB);
            float exB = extB * 1.05f + sv_cB + yB_wg * 0.28f - th * 3.5f + sv_bowB + self_b;
            float v3 = exB - d->svB_ic2;
            float v1 = b1 * d->svB_ic1 + b2 * v3;
            float v2 = d->svB_ic2 + b2 * d->svB_ic1 + b3 * v3;
            float sv_ceil = 1.50f / (1.0f + 0.18f * drv);
            d->svB_ic1 = sv_ceil * dryad_tanh((2.0f * v1 - d->svB_ic1) * (1.0f / sv_ceil));
            d->svB_ic2 = sv_ceil * dryad_tanh((2.0f * v2 - d->svB_ic2) * (1.0f / sv_ceil));
            yB_sv = v1 * 1.12f + v2 * 0.42f;

            /* Secondary vocal/wooden-box/metallic formant mode */
            if (wB_wood + wB_reed + wB_metal > 0.02f) {
                float ex2 = coup_to_B * 0.60f + extB * 0.42f + yB_wg * 0.18f;
                float u3 = ex2 - d->svB2_ic2;
                float u1 = gB2_a1 * d->svB2_ic1 + gB2_a2 * u3;
                float u2 = d->svB2_ic2 + gB2_a2 * d->svB2_ic1 + gB2_a3 * u3;
                d->svB2_ic1 = 1.40f * dryad_tanh((2.0f * u1 - d->svB2_ic1) * (1.0f / 1.40f));
                d->svB2_ic2 = 1.40f * dryad_tanh((2.0f * u2 - d->svB2_ic2) * (1.0f / 1.40f));
                yB_sv += u1 * (0.38f * wB_wood + 0.56f * wB_reed + 0.34f * wB_metal);
            }
        }

        float yB = yB_wg * (1.0f - svf_blendB) + yB_sv * svf_blendB;

        /* Strict DC blockers on both resonator outputs (zero DC drift even under asymmetric bias!) */
        float outA = yA - d->dcA_x + 0.996f * d->dcA_y;
        d->dcA_x = yA;
        d->dcA_y = fm_flush(outA);

        float outB = yB - d->dcB_x + 0.996f * d->dcB_y;
        d->dcB_x = yB;
        d->dcB_y = fm_flush(outB);

        /* Fast body energy followers (for bow sustainer, Duffing pull, rail-sag, and vactrol governor) */
        float absA = fm_fabsf(outA);
        float absB = fm_fabsf(outB);
        d->envA += (absA > d->envA ? 0.045f : 0.0022f) * (absA - d->envA);
        d->envB += (absB > d->envB ? 0.045f : 0.0022f) * (absB - d->envB);
        d->prev_yA = outA;
        d->prev_yB = outB;

        /* Output staging: Stage-3 analog triode + West-Coast wavefold coloring & soft limiter */
        if (is_fx) {
            float sl = 0.78f * outA + 0.22f * outB;
            float sr_out = 0.78f * outB + 0.22f * outA;
            out_l[i] = dryad_drive_stage(sl, drv, out_pre, out_bias, out_dc, out_fold, out_comp);
            if (out_r) out_r[i] = dryad_drive_stage(sr_out, drv, out_pre, -out_bias, -out_dc, out_fold, out_comp);
        } else {
            float mono = 0.76f * outA + 0.68f * outB;
            out_l[i] = dryad_drive_stage(mono, drv, out_pre, out_bias, out_dc, out_fold, out_comp);
        }
    }
}

static inline void dryad_render_osc(dryad_t *d, float *out, uint32_t n, float sr)
{
    dryad_render_core(d, 0, 0, out, 0, n, sr, 0);
}

static inline void dryad_render_fx(dryad_t *d, const float *in_l, const float *in_r,
                                   float *out_l, float *out_r, uint32_t n, float sr)
{
    dryad_render_core(d, in_l, in_r, out_l, out_r, n, sr, 1);
}
