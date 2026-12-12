/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 the Crescent project */
/* DRYAD: Coupled dual physical-modeling resonators (Body A <-> Body B) with strong mutual feedback,
 * asymmetric analog saturation, loop tilt filtering, continuous 5-world material morphing, and a
 * continuous acoustic-Larsen <-> vactrol-sag autonomous feedback-cycle spectrum.
 *
 * Dual-mode architecture:
 *   - OSC_DRYAD: playable mono voice with physical strike/bow exciter + continuous KS CYCLE spectrum.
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

typedef struct {
    /* Two 1024-sample waveguide delay lines (~43 Hz floor at 44.1 kHz) */
    float dA[DRYAD_DLEN];
    float dB[DRYAD_DLEN];
    uint32_t wrA, wrB;

    /* Waveguide loop filters & dispersion allpasses */
    float lpA, lpB;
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
    float k_couple;      /* K1: mutual feedback matrix (warped edge-of-chaos curve) */
    float k_drive;       /* K2: asymmetric analog saturation + rail-sag inside coupling bridge */
    float k_ratio;       /* K3: Body B / Body A pitch ratio (-12 st .. +24 st, +7 st at noon) */
    float k_filter;      /* K4: feedback-path tilt filter (dark bass -> open -> bright Larsen) */
    float k_cycle;       /* KS (OSC) / FREEZE (FX): acoustic Larsen <-> vactrol-sag autonomous cycles */
    float k_morph;       /* KA: 0=WOOD, 0.25=SKIN, 0.50=METAL, 0.75=REED, 1.0=TWIN-T */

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
 *   0.00 -> -12 st (0.50x)
 *   0.316 ->  0 st (1.00x unison)
 *   0.50 ->  +7 st (1.498x fifth)
 *   0.65 -> +12 st (2.00x octave)
 *   1.00 -> +24 st (4.00x two octaves) */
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
    d->sm_couple = 0.55f;
    d->sm_morph = 0.0f;
    d->k_couple = 0.55f;
    d->k_drive = 0.35f;
    d->k_ratio = 0.50f;
    d->k_filter = 0.50f;
    d->k_cycle = 0.25f;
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
    float morph = d->k_morph;
    float bf = morph * 4.0f;

    /* 5-stop continuous triangular morph weights: WOOD(0) SKIN(1) METAL(2) REED(3) TWIN-T(4) */
    float w_wood  = bf < 1.0f ? (1.0f - bf) : 0.0f;
    float w_skin  = bf < 1.0f ? bf : (bf < 2.0f ? (2.0f - bf) : 0.0f);
    float w_metal = (bf >= 1.0f && bf < 2.0f) ? (bf - 1.0f) : ((bf >= 2.0f && bf < 3.0f) ? (3.0f - bf) : 0.0f);
    float w_reed  = (bf >= 2.0f && bf < 3.0f) ? (bf - 2.0f) : ((bf >= 3.0f && bf < 4.0f) ? (4.0f - bf) : 0.0f);
    float w_twint = bf > 3.0f ? (bf - 3.0f) : 0.0f;

    /* Fundamental frequency of Body A and Body B (Hz) */
    float fA = 440.0f * fm_exp2f((d->note - 69.0f) * (1.0f / 12.0f));
    float fB = fA * fm_exp2f(dryad_ratio_st(d->k_ratio) * (1.0f / 12.0f));
    float target_lenA, target_lenB;

    /* Waveguide & cavity parameters morphed continuously across the 5 worlds */
    /* REED uses a closed cylindrical bore (sign-inverted reflection at half-length -> pure odd harmonics!) */
    float bore_scaleA = 1.0f - 0.5f * w_reed;
    float reflA_sign  = 1.0f - 2.0f * w_reed; /* +1.0 -> -1.0 in REED */
    /* Body A waveguide vs SVF/Twin-T blend */
    float svf_blendA  = w_twint;              /* 0 in WOOD/SKIN/METAL/REED -> 1.0 in TWIN-T */
    /* Body B waveguide vs cavity/SVF blend */
    float svf_blendB  = 0.36f * w_wood + 0.20f * w_skin + 0.24f * w_metal + 0.64f * w_reed + 1.00f * w_twint;
    /* Allpass dispersion coefficients (SKIN spring chirp, METAL plate inharmonicity) */
    float dispA = 0.03f * w_wood + 0.48f * w_skin + 0.38f * w_metal + 0.05f * w_reed;
    float dispB = 0.12f * w_wood + 0.30f * w_skin + 0.72f * w_metal + 0.10f * w_reed;
    /* Duffing tension pitch-pull on Body B (strongest on SKIN drum membrane -> boing on hits) */
    float duffB = 0.02f * w_wood + 0.26f * w_skin + 0.06f * w_metal + 0.02f * w_reed;
    /* Per-world intrinsic waveguide damping (LP alpha: lower = warmer wood, higher = glassy metal) */
    float wg_lpA = 0.22f * w_wood + 0.40f * w_skin + 0.90f * w_metal + 0.46f * w_reed + 0.50f * w_twint;
    float wg_lpB = 0.16f * w_wood + 0.32f * w_skin + 0.94f * w_metal + 0.42f * w_reed + 0.50f * w_twint;

    /* Warped 3-zone edge-of-chaos K1 COUPLE curve:
     *   0.00..0.35: damped sympathy        (couple_g 0.00 -> 0.14, ret 0.92..0.96)
     *   0.35..0.72: wide critical surfing  (couple_g 0.14 -> 0.36, ret 0.96..0.988)
     *   0.72..1.00: supercritical ignition (couple_g 0.36 -> 0.82, ret 0.988..0.996) */
    float kc = d->k_couple;
    float couple_target, sust_zone;
    if (kc <= 0.35f) {
        float t = kc / 0.35f;
        couple_target = t * 0.14f;
        sust_zone = t * 0.30f;
    } else if (kc <= 0.72f) {
        float t = (kc - 0.35f) / 0.37f;
        couple_target = 0.14f + t * 0.22f;
        sust_zone = 0.30f + t * 0.45f;
    } else {
        float t = (kc - 0.72f) / 0.28f;
        couple_target = 0.36f + t * 0.46f;
        sust_zone = 0.75f + t * 0.25f;
    }

    /* Per-world base waveguide retention (at COUPLE=0 decays crisply; climbs smoothly into Larsen) */
    float base_retA = 0.925f * w_wood + 0.942f * w_skin + 0.960f * w_metal + 0.948f * w_reed + 0.90f * w_twint;
    float base_retB = 0.905f * w_wood + 0.935f * w_skin + 0.962f * w_metal + 0.936f * w_reed + 0.90f * w_twint;
    float retA_base = base_retA + (0.995f - base_retA) * sust_zone;
    float retB_base = base_retB + (0.995f - base_retB) * sust_zone;

    /* K2 DRIVE: asymmetric analog saturation + metallic wavefold accent + subtle rail-sag pitch pull.
     * Normalize small-signal slope gently so DRIVE adds harmonic grit/compression without prematurely
     * shifting the COUPLE self-oscillation threshold! */
    float drv = d->k_drive;
    float sat_gain = 1.0f + 4.0f * drv * drv + 1.6f * drv; /* 1.0x .. 6.6x */
    float sat_bias = 0.25f * drv;
    float sat_dc   = dryad_tanh(sat_bias);
    float sat_norm = 1.0f / (1.0f + 1.45f * drv);          /* preserves calibrated loop threshold */
    float fold_amt = (0.38f * w_metal + 0.16f * w_twint) * drv;
    float rail_sag_pitch = 0.020f * drv;

    /* K4 FILTER: loop tilt filter (0.0 = dark LP, 0.5 = open, 1.0 = screaming HP Larsen) */
    float kf = d->k_filter;
    float lp_hz = kf < 0.55f ? (220.0f * fm_exp2f((kf / 0.55f) * 5.4f)) : 13500.0f;
    float hp_hz = kf > 0.45f ? (36.0f * fm_exp2f(((kf - 0.45f) / 0.55f) * 6.2f)) : 30.0f;
    float f_lp_c = fm_clampf(6.2831853f * lp_hz * inv_sr / (1.0f + 6.2831853f * lp_hz * inv_sr), 0.015f, 0.94f);
    float f_hp_c = fm_clampf(1.0f / (1.0f + 6.2831853f * hp_hz * inv_sr), 0.36f, 0.996f);

    /* KS CYCLE: continuous acoustic-Larsen <-> continuous bow <-> 2-pole CdS vactrol relaxation cycles */
    float cyc = d->k_cycle;
    float sag_depth = cyc > 0.25f ? fm_clampf((cyc - 0.25f) * 1.333f, 0.0f, 1.0f) : 0.0f;
    /* 2-pole CdS optocoupler time constants:
     *   Stage 1 (LED/cell charge): ~35 ms rise, ~65..180 ms decay
     *   Stage 2 (CdS lag tail):    ~45..95 ms rise, ~95..320 ms decay -> 180 deg phase lag -> autonomous pulsing! */
    float sag1_atk = 1.0f - fm_clampf(inv_sr / (0.028f + 0.022f * sag_depth), 0.0001f, 0.02f);
    float sag1_rel = 1.0f - fm_clampf(inv_sr / (0.055f + 0.145f * sag_depth), 0.00005f, 0.01f);
    float sag2_atk = 1.0f - fm_clampf(inv_sr / (0.038f + 0.052f * sag_depth), 0.0001f, 0.015f);
    float sag2_rel = 1.0f - fm_clampf(inv_sr / (0.080f + 0.240f * sag_depth), 0.00004f, 0.008f);

    /* Continuous bow/breath drive in OSC mode (feeds acoustic sustain in mid-CYCLE, drops back at sag peak) */
    float bow_lvl = is_fx ? 0.0f : (cyc > 0.18f ? fm_clampf((cyc - 0.18f) * 1.1f, 0.0f, 0.58f) : 0.0f);
    /* Audio-rate cross-FM depth (strongest in TWIN-T & high CYCLE / METAL) */
    float xfm_depth = (0.42f * w_twint + 0.12f * w_metal + 0.07f * w_reed) * (0.35f + 0.65f * cyc) * (0.35f + 0.65f * kc);

    /* SVF/Twin-T resonant frequencies & damping k = 1/Q */
    float sv_fA = fm_clampf(fA, 35.0f, 9500.0f);
    float sv_fB = fm_clampf(fB * (1.0f + 0.24f * w_wood + 0.16f * w_reed), 45.0f, 11000.0f);
    float sv_fB2 = fm_clampf(fB * (2.40f * w_reed + 1.68f * w_wood + 2.92f * w_metal + 1.5f * w_skin + 1.5f * w_twint),
                             90.0f, 13000.0f);
    float target_gA = dryad_tpt_g(sv_fA, inv_sr);
    float target_gB = dryad_tpt_g(sv_fB, inv_sr);
    float gB2 = dryad_tpt_g(sv_fB2, inv_sr);

    /* SVF damping k (lower k = higher Q; Twin-T stays damped at low COUPLE, self-ignites at high COUPLE!) */
    float sv_kA_base = 0.26f - 0.242f * sust_zone; /* 0.26 -> 0.018 */
    float sv_kB_base = (0.30f * w_wood + 0.24f * w_skin + 0.06f * w_metal + 0.14f * w_reed + 0.26f * w_twint)
                     * (1.0f - 0.86f * sust_zone);
    if (sv_kB_base < 0.014f) sv_kB_base = 0.014f;
    float sv_kB2 = 0.20f * w_wood + 0.28f * w_skin + 0.07f * w_metal + 0.14f * w_reed + 0.35f * w_twint;
    float gB2_a1 = 1.0f / (1.0f + gB2 * (gB2 + sv_kB2));
    float gB2_a2 = gB2 * gB2_a1;
    float gB2_a3 = gB2 * gB2_a2;

    /* Exciter decay & coloration (woody thump vs skin snap vs bright steel strike vs soft reed puff) */
    float exc_decay = 1.0f - fm_clampf(inv_sr / (0.014f + 0.014f * w_wood + 0.010f * w_skin + 0.014f * cyc), 0.0003f, 0.05f);
    float exc_lp_c = 0.18f * w_wood + 0.34f * w_skin + 0.90f * w_metal + 0.42f * w_reed + 0.52f * w_twint;

    /* Thermal noise floor: wakes up cleanly in supercritical COUPLE (>0.68) so it self-ignites from silence */
    float therm = kc > 0.66f ? ((kc - 0.66f) * 0.0045f * (1.0f + 1.5f * sag_depth)) : 0.0f;

    /* Delay lengths in samples (clamped safely within DRYAD_DLEN) */
    target_lenA = fm_clampf((sr / fm_clampf(fA, 44.0f, 5500.0f)) * bore_scaleA - 1.5f, 4.0f, (float)(DRYAD_DLEN - 6u));
    target_lenB = fm_clampf((sr / fm_clampf(fB, 44.0f, 5500.0f)) - 1.5f, 4.0f, (float)(DRYAD_DLEN - 6u));

    uint32_t i;
    for (i = 0; i < n; i++) {
        float extA = 0.0f, extB = 0.0f;
        float noise = dryad_rng_f(&d->rng);

        /* Smooth delay lengths & SVF cutoffs to prevent zipper artifacts */
        d->sm_lenA += 0.015f * (target_lenA - d->sm_lenA);
        d->sm_lenB += 0.015f * (target_lenB - d->sm_lenB);
        d->sm_ga   += 0.020f * (target_gA - d->sm_ga);
        d->sm_gb   += 0.020f * (target_gB - d->sm_gb);
        d->sm_couple += 0.010f * (couple_target - d->sm_couple);

        /* External excitation (FX audio in OR OSC strike + continuous bow/breath) */
        if (is_fx) {
            float il = in_l ? in_l[i] : 0.0f;
            float ir = in_r ? in_r[i] : il;
            extA = il * 0.88f + ir * 0.12f;
            extB = ir * 0.88f + il * 0.12f;
        } else {
            float strike = 0.0f;
            if (d->exc_env > 1e-5f) {
                d->exc_lp += exc_lp_c * (noise - d->exc_lp);
                strike = (d->exc_lp * 0.85f + (d->exc_env > 0.88f ? 0.35f : 0.0f)) * d->exc_env * d->vel;
                d->exc_env *= exc_decay;
            }
            float bow = 0.0f;
            if (bow_lvl > 0.001f && d->excited) {
                float bow_gate = 1.0f - 0.85f * sag_depth * d->sag_c2;
                bow = (noise * 0.040f + 0.014f * d->prev_yB) * bow_lvl * bow_gate * d->vel;
            }
            extA = strike * 1.25f + bow;
            extB = strike * 0.48f - bow * 0.45f;
        }

        /* 2-pole CdS vactrol optocoupler governor:
         * High loop energy charges sag_c1 -> lags into sag_c2 -> nonlinear S-curve choke pulls BOTH
         * coupling gain AND body retention below unity so energy crashes, then slowly recovers to
         * re-ignite the next autonomous feedback pulse! */
        {
            float energy = 0.5f * (d->envA + d->envB);
            float led = fm_clampf((energy - 0.08f) * 4.2f, 0.0f, 1.0f);
            float c1 = (led > d->sag_c1) ? sag1_atk : sag1_rel;
            d->sag_c1 = c1 * d->sag_c1 + (1.0f - c1) * led;
            float c2 = (d->sag_c1 > d->sag_c2) ? sag2_atk : sag2_rel;
            d->sag_c2 = c2 * d->sag_c2 + (1.0f - c2) * d->sag_c1;
            d->sag_lfo += (0.00018f + 0.00025f * cyc) * (noise * 0.4f - d->sag_lfo);
        }

        /* Nonlinear CdS choke factor (0 = wide open / supercritical, 1 = deep optocoupler choke) */
        float sag_choke = sag_depth * fm_clampf(d->sag_c2 * 1.55f - 0.08f, 0.0f, 1.0f);
        /* Effective coupling & retention modulated together by the vactrol! */
        float c_eff = d->sm_couple * (1.0f - 0.90f * sag_choke) * (1.0f + 0.12f * sag_depth * d->sag_lfo);
        float retA = retA_base - 0.075f * sag_choke;
        float retB = retB_base - 0.075f * sag_choke;
        float sv_kA = sv_kA_base + 0.34f * sag_choke;
        float sv_kB = sv_kB_base + 0.34f * sag_choke;

        /* === COUPLING BRIDGE: Loop tilt filter + Asymmetric analog saturation (A -> B and B -> A) === */
        float fb_from_B = d->prev_yB;
        float fb_from_A = d->prev_yA;

        /* Loop tilt LP + HP inside coupling paths */
        d->f_lpA += f_lp_c * (fb_from_B - d->f_lpA);
        float hpA = f_hp_c * (d->f_hpA_y + d->f_lpA - d->f_hpA_x);
        d->f_hpA_x = d->f_lpA;
        d->f_hpA_y = hpA;

        d->f_lpB += f_lp_c * (fb_from_A - d->f_lpB);
        float hpB = f_hp_c * (d->f_hpB_y + d->f_lpB - d->f_hpB_x);
        d->f_hpB_x = d->f_lpB;
        d->f_hpB_y = hpB;

        /* Asymmetric analog saturation + metallic wavefold edge inside the coupling bridge */
        float drv_inA = hpA * c_eff * sat_gain;
        float drv_inB = hpB * c_eff * sat_gain;
        float coup_to_A = (dryad_tanh(drv_inA + sat_bias) - sat_dc) * sat_norm;
        float coup_to_B = (dryad_tanh(drv_inB - sat_bias) + sat_dc) * sat_norm;
        if (fold_amt > 0.001f) {
            float fA3 = coup_to_A * (1.0f - 1.65f * coup_to_A * coup_to_A);
            float fB3 = coup_to_B * (1.0f - 1.65f * coup_to_B * coup_to_B);
            coup_to_A += fold_amt * (fA3 - coup_to_A);
            coup_to_B += fold_amt * (fB3 - coup_to_B);
        }

        float th = therm * noise;

        /* === BODY A: Waveguide (String / Spring / Steel / Closed Bore) <-> Twin-T Analog Resonator === */
        float yA_wg = 0.0f;
        if (svf_blendA < 0.995f) {
            float lenA_mod = d->sm_lenA * (1.0f + rail_sag_pitch * d->envA + 0.015f * xfm_depth * d->prev_yB);
            float rdA = dryad_delay_read(d->dA, d->wrA, lenA_mod);
            d->lpA += wg_lpA * (rdA - d->lpA);
            float sigA = d->lpA;
            if (dispA > 0.01f) {
                float y1 = dispA * (sigA - d->apA1_y) + d->apA1_x;
                d->apA1_x = sigA;
                d->apA1_y = y1;
                sigA = y1;
            }
            float loopA = sigA * reflA_sign * retA;
            float inA = extA * 0.78f + coup_to_A * 0.34f + th;
            float wr_valA = 1.30f * dryad_tanh((loopA + inA) * (1.0f / 1.30f));
            d->wrA = (d->wrA + 1u) & DRYAD_DMASK;
            d->dA[d->wrA] = wr_valA;
            yA_wg = wr_valA;
        }

        float yA_sv = 0.0f;
        if (svf_blendA > 0.005f) {
            /* TPT SVF / Analog Twin-T Resonator A with audio-rate cross-FM from Body B */
            float fmA = 1.0f + xfm_depth * 0.65f * d->prev_yB - rail_sag_pitch * d->envA;
            float gA = fm_clampf(d->sm_ga * fmA, 0.003f, 0.85f);
            float a1 = 1.0f / (1.0f + gA * (gA + sv_kA));
            float a2 = gA * a1;
            float a3 = gA * a2;
            float self_a = (c_eff > 0.30f) ? (c_eff - 0.30f) * 0.95f * dryad_tanh(d->svA_ic1 * 1.6f) : 0.0f;
            float sv_cA = coup_to_A * (0.36f + 0.55f * sv_kA);
            float exA = extA * 1.15f + sv_cA + th * 3.5f + self_a;
            float v3 = exA - d->svA_ic2;
            float v1 = a1 * d->svA_ic1 + a2 * v3;
            float v2 = d->svA_ic2 + a2 * d->svA_ic1 + a3 * v3;
            d->svA_ic1 = 1.50f * dryad_tanh((2.0f * v1 - d->svA_ic1) * (1.0f / 1.50f));
            d->svA_ic2 = 1.50f * dryad_tanh((2.0f * v2 - d->svA_ic2) * (1.0f / 1.50f));
            yA_sv = v1 * 1.18f + v2 * 0.45f;
        }

        float yA = yA_wg * (1.0f - svf_blendA) + yA_sv * svf_blendA;

        /* === BODY B: Box / Duffing Membrane / Dispersive Plate / Vocal Throat / Twin-T B === */
        float yB_wg = 0.0f;
        if (svf_blendB < 0.995f) {
            float lenB_mod = d->sm_lenB / (1.0f + duffB * d->envB * d->envB)
                           * (1.0f + rail_sag_pitch * d->envB - 0.015f * xfm_depth * d->prev_yA);
            float rdB = dryad_delay_read(d->dB, d->wrB, lenB_mod);
            d->lpB += wg_lpB * (rdB - d->lpB);
            float sigB = d->lpB;
            if (dispB > 0.01f) {
                float y1 = dispB * (sigB - d->apB1_y) + d->apB1_x;
                d->apB1_x = sigB;
                d->apB1_y = y1;
                float y2 = dispB * (y1 - d->apB2_y) + d->apB2_x;
                d->apB2_x = y1;
                d->apB2_y = y2;
                sigB = y2;
            }
            float loopB = sigB * retB;
            float inB = extB * 0.72f + coup_to_B * 0.38f - th;
            float wr_valB = 1.30f * dryad_tanh((loopB + inB) * (1.0f / 1.30f));
            d->wrB = (d->wrB + 1u) & DRYAD_DMASK;
            d->dB[d->wrB] = wr_valB;
            yB_wg = wr_valB;
        }

        float yB_sv = 0.0f;
        if (svf_blendB > 0.005f) {
            float fmB = 1.0f - xfm_depth * 0.72f * d->prev_yA + duffB * 0.5f * d->envB - rail_sag_pitch * d->envB;
            float gB = fm_clampf(d->sm_gb * fmB, 0.003f, 0.85f);
            float b1 = 1.0f / (1.0f + gB * (gB + sv_kB));
            float b2 = gB * b1;
            float b3 = gB * b2;
            float self_b = (w_twint > 0.05f && c_eff > 0.30f)
                         ? w_twint * (c_eff - 0.30f) * 0.95f * dryad_tanh(d->svB_ic1 * 1.6f) : 0.0f;
            float sv_cB = coup_to_B * (0.36f + 0.55f * sv_kB);
            float exB = extB * 1.00f + sv_cB + yB_wg * 0.32f - th * 3.5f + self_b;
            float v3 = exB - d->svB_ic2;
            float v1 = b1 * d->svB_ic1 + b2 * v3;
            float v2 = d->svB_ic2 + b2 * d->svB_ic1 + b3 * v3;
            d->svB_ic1 = 1.50f * dryad_tanh((2.0f * v1 - d->svB_ic1) * (1.0f / 1.50f));
            d->svB_ic2 = 1.50f * dryad_tanh((2.0f * v2 - d->svB_ic2) * (1.0f / 1.50f));
            yB_sv = v1 * 1.18f + v2 * 0.42f;

            /* Secondary vocal/wooden-box formant mode */
            if (w_wood + w_reed + w_metal > 0.02f) {
                float ex2 = coup_to_B * 0.55f + extB * 0.35f;
                float u3 = ex2 - d->svB2_ic2;
                float u1 = gB2_a1 * d->svB2_ic1 + gB2_a2 * u3;
                float u2 = d->svB2_ic2 + gB2_a2 * d->svB2_ic1 + gB2_a3 * u3;
                d->svB2_ic1 = 1.40f * dryad_tanh((2.0f * u1 - d->svB2_ic1) * (1.0f / 1.40f));
                d->svB2_ic2 = 1.40f * dryad_tanh((2.0f * u2 - d->svB2_ic2) * (1.0f / 1.40f));
                yB_sv += u1 * (0.36f * w_wood + 0.56f * w_reed + 0.30f * w_metal);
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

        /* Fast body energy followers (for Duffing pitch pull, rail-sag, and vactrol governor) */
        float absA = fm_fabsf(outA);
        float absB = fm_fabsf(outB);
        d->envA += (absA > d->envA ? 0.045f : 0.0022f) * (absA - d->envA);
        d->envB += (absB > d->envB ? 0.045f : 0.0022f) * (absB - d->envB);
        d->prev_yA = outA;
        d->prev_yB = outB;

        /* Output staging: smooth C1-continuous soft-limiter */
        if (is_fx) {
            float sl = 0.78f * outA + 0.22f * outB;
            float sr_out = 0.78f * outB + 0.22f * outA;
            out_l[i] = 0.96f * dryad_tanh(sl * 1.05f);
            if (out_r) out_r[i] = 0.96f * dryad_tanh(sr_out * 1.05f);
        } else {
            float mono = 0.78f * outA + 0.65f * outB;
            out_l[i] = 0.96f * dryad_tanh(mono * 1.25f);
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
