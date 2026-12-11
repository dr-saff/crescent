/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 the Crescent project */
/* RAINS: shared hybrid stochastic-particle + modal micro-bell DSP engine for:
 *   - OSC_BODY_RAIN    (KA = BODY: CRYSTAL / GLASS / WOOD / METAL / ICE, K4 = FLOW)
 *   - OSC_PHYSICS_RAIN (KA = MODE: DRIZZLE / CASCADE / SHAKER / GUSTS / SWARM, K4 = DENS)
 *
 * Fits completely inside voice_t.plaits_storage (0 B extra SRAM).
 * Optimized for AC7911B FPU: 10 parallel micro-droplets using coupled-form damped sine
 * resonators (4 FMAs/sample, zero trig/exp in the 24-sample inner loop at full -O2) plus
 * a dry resonant gravel/click transient exciter that morphs continuously from rainstick
 * clicks (TONAL=0%) to shimmering jingle bells / crystal chimes (TONAL=100%), with
 * per-drop K3 SPREAD mixing dry clicks and tonal bells simultaneously.
 * Strict single-precision float only (no double literals/calls, no 64-bit mul beside load). */
#pragma once
#include <stdint.h>
#include "fastmath.h"

#define RAINS_N_DROPS   10
#define RAINS_N_MODES   5
#define RAINS_N_BODIES  5

typedef struct {
    float s1, c1;     /* fundamental coupled-form damped resonator state */
    float w1, r1;     /* fundamental angular step & per-sample decay */
    float s2, c2;     /* material overtone coupled-form resonator state */
    float w2, r2;     /* overtone angular step & per-sample decay */
    float click_env;  /* dry atonal click/gravel transient envelope */
    float click_dec;  /* per-sample click decay */
    float click_lp;   /* 1-pole click tone filter state */
    float click_a;    /* 1-pole filter coefficient */
    float click_gain; /* dry transient amplitude */
    float tone_gain;  /* fundamental + overtone amplitude */
    float ov_mix;     /* overtone balance */
    uint8_t active;
} rains_drop_t;

typedef struct {
    rains_drop_t drops[RAINS_N_DROPS];
    float note_f;
    float k[4];       /* 0=TONAL, 1=REL, 2=SPREAD, 3=DENS/FLOW */
    float width;      /* SELECT: 0..1 spatial/register width */
    uint8_t variant;  /* KA: 0..4 (BODY for BODY_RAIN, MODE for PHYSICS_RAIN) */
    uint8_t is_body;  /* 1 = BODY RAIN, 0 = PHYSICS RAIN */
    uint8_t rr_idx;   /* round-robin steal cursor */
    uint8_t burst;    /* note-on immediate cascade burst counter */
    uint32_t rng;     /* fast xorshift32 PRNG */
    float trig_acc;   /* stochastic trigger accumulator */
    float phys_t;     /* physics modulation clock (seconds) */
    float dc_x, dc_y; /* 1-pole DC blocker */
    /* Lock-free visual telemetry for pv_physics_rain / pv_body_rain */
    uint32_t strike_seq;
    float last_u;
    float last_tonal;
    float last_rel;
} osc_rains_t;

#if defined(__clang__) && defined(__has_attribute)
#if __has_attribute(minsize)
#define RAINS_MINSIZE __attribute__((minsize, noinline))
#endif
#endif
#ifndef RAINS_MINSIZE
#define RAINS_MINSIZE
#endif

/* 8-mode pitch ratios (Q8.8: ratio * 256) for the 5 BODY RAIN materials + 1 PHYSICS RAIN bell canopy.
 * Every ratio is musically tuned to track the played MIDI note cleanly across chords and arps. */
static const uint16_t RAINS_RATIOS[6][8] = {
    /* 0 CRYSTAL: sparkling quartz prismatic harmonics (1, 1.5, 2, 2.32, 3.01, 3.74, 4.50, 5.42) */
    { 256, 384, 512, 594, 771, 957, 1152, 1388 },
    /* 1 GLASS: delicate wineglass & glass marimba (1, 1.41, 2, 2.58, 3.16, 4.12, 5.0, 6.20) */
    { 256, 362, 512, 660, 809, 1055, 1280, 1587 },
    /* 2 WOOD: warm rosewood / marimba / rainstick pegs (1, 1.25, 1.5, 2, 2.76, 3.30, 3.98, 4.85) */
    { 256, 320, 384, 512, 707, 845, 1019, 1242 },
    /* 3 METAL: Tibetan bronze bell & micro-cymbal (1, 1.19, 1.68, 2.24, 2.76, 3.55, 4.42, 5.40) */
    { 256, 305, 430, 573, 706, 909, 1132, 1382 },
    /* 4 ICE: crystalline high-register frost glints (1, 1.33, 1.88, 2.48, 3.14, 4.28, 5.65, 6.90) */
    { 256, 341, 481, 635, 804, 1096, 1446, 1766 },
    /* 5 PHYSICS: open pentatonic / jingle-bell canopy (1, 1.12, 1.5, 2, 2.25, 2.76, 3.37, 4.50) */
    { 256, 287, 384, 512, 576, 706, 863, 1152 }
};

/* Second-partial overtone ratio per table (Q8.8) */
static const uint16_t RAINS_OV_RATIO[6] = {
    594, /* CRYSTAL: 2.32x */
    660, /* GLASS:   2.58x */
    748, /* WOOD:    2.92x */
    706, /* METAL:   2.76x */
    504, /* ICE:     1.97x */
    706  /* PHYSICS: 2.76x jingle bell/cymbal shimmer */
};

static inline uint32_t rains_xorshift(uint32_t *st)
{
    uint32_t x = *st;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *st = x;
    return x;
}

static inline float rains_rand01(uint32_t *st)
{
    return (float)(rains_xorshift(st) & 0xFFFFu) * (1.0f / 65536.0f);
}

static RAINS_MINSIZE void osc_rains_init(osc_rains_t *s, int is_body, uint32_t seed)
{
    int i;
    for (i = 0; i < RAINS_N_DROPS; i++) {
        s->drops[i].s1 = s->drops[i].c1 = 0.0f;
        s->drops[i].s2 = s->drops[i].c2 = 0.0f;
        s->drops[i].click_env = s->drops[i].click_lp = 0.0f;
        s->drops[i].active = 0;
    }
    s->note_f = 60.0f;
    s->k[0] = 0.52f; s->k[1] = 0.50f; s->k[2] = 0.60f; s->k[3] = 0.58f;
    s->width = 0.80f;
    s->variant = is_body ? 0u : 1u; /* CRYSTAL for BODY RAIN, CASCADE for PHYSICS RAIN */
    s->is_body = (uint8_t)(is_body ? 1 : 0);
    s->rr_idx = 0;
    s->burst = 0;
    s->rng = seed ? seed : 0x5241494Eu;
    s->trig_acc = 0.0f;
    s->phys_t = 0.0f;
    s->dc_x = s->dc_y = 0.0f;
    s->strike_seq = 0;
    s->last_u = 0.5f;
    s->last_tonal = 0.5f;
    s->last_rel = 0.5f;
}

static RAINS_MINSIZE void osc_rains_set_params(osc_rains_t *s, float k0, float k1, float k2, float k3,
                                               float width, uint8_t variant, int is_body)
{
    s->k[0] = fm_clampf(k0, 0.0f, 1.0f);
    s->k[1] = fm_clampf(k1, 0.0f, 1.0f);
    s->k[2] = fm_clampf(k2, 0.0f, 1.0f);
    s->k[3] = fm_clampf(k3, 0.0f, 1.0f);
    s->width = fm_clampf(width, 0.0f, 1.0f);
    s->variant = variant < 5u ? variant : 0u;
    s->is_body = (uint8_t)(is_body ? 1 : 0);
}

static inline void osc_rains_set_note(osc_rains_t *s, float note_f)
{
    s->note_f = note_f;
}

static RAINS_MINSIZE void osc_rains_trigger(osc_rains_t *s, float note_f)
{
    s->note_f = note_f;
    /* Immediate tactile multi-drop splash on note-on so arps/keys feel crisp and responsive */
    s->burst = 3u;
    s->trig_acc = 1.0f;
}

static RAINS_MINSIZE void rains_spawn_drop(osc_rains_t *s, float f0, float inv_sr, float u_bias)
{
    int tbl = s->is_body ? (int)s->variant : 5;
    float tonal_base = s->k[0];
    float rel_base = s->k[1];
    float spread = s->k[2];
    float width = s->width;
    float r_a = rains_rand01(&s->rng);
    float r_b = rains_rand01(&s->rng);
    float r_c = rains_rand01(&s->rng);
    float r_d = rains_rand01(&s->rng);
    /* Per-drop tonality & release scatter: at high SPREAD dry clicks & tonal bells coexist! */
    float ti = fm_clampf(tonal_base + (r_a - 0.5f) * 1.70f * spread, 0.0f, 1.0f);
    float ri = fm_clampf(rel_base + (r_b - 0.5f) * 1.10f * spread, 0.02f, 1.0f);
    float u = fm_clampf(u_bias + (r_c - 0.5f) * (0.12f + 0.84f * width), 0.03f, 0.97f);
    /* Pick a slot: prefer an inactive slot, otherwise round-robin steal */
    int slot = -1, i;
    rains_drop_t *d;
    float ratio, freq, freq2, w1, w2, tau_s, ov_tau, vel;
    int mode_idx;

    for (i = 0; i < RAINS_N_DROPS; i++) {
        if (!s->drops[i].active) { slot = i; break; }
    }
    if (slot < 0) {
        slot = (int)s->rr_idx;
        s->rr_idx = (uint8_t)((s->rr_idx + 1u) % RAINS_N_DROPS);
    }
    d = &s->drops[slot];

    /* Spatial register mapping: left = lower body/peg modes, right = upper shimmering modes */
    mode_idx = (int)(u * 7.99f);
    if (mode_idx < 0) mode_idx = 0;
    if (mode_idx > 7) mode_idx = 7;
    ratio = (float)RAINS_RATIOS[tbl][mode_idx] * (1.0f / 256.0f);
    /* Subtle organic detune scatter scaled by SPREAD + WIDTH */
    ratio *= 1.0f + (r_d - 0.5f) * (0.012f + 0.065f * spread + 0.025f * width);
    /* Body materials: WOOD sits warm in mid-low register, ICE/CRYSTAL sparkle an octave higher */
    if (s->is_body && s->variant == 4u) ratio *= 1.5f;
    else if (s->is_body && s->variant == 2u) ratio *= 0.75f;

    freq = f0 * ratio;
    if (freq < 55.0f) freq = 55.0f;
    if (freq > 13500.0f) freq = 13500.0f;
    w1 = 6.2831853f * freq * inv_sr;
    if (w1 > 1.75f) w1 = 1.75f;

    freq2 = freq * ((float)RAINS_OV_RATIO[tbl] * (1.0f / 256.0f));
    if (freq2 > 15500.0f) freq2 = 0.0f;
    w2 = 6.2831853f * freq2 * inv_sr;
    if (w2 > 1.80f) w2 = 0.0f;

    /* Decay time: 14 ms (dry tick/pebble) up to ~1.4 s (lush crystal/cymbal shimmer), shaped by material */
    tau_s = 0.014f + ri * ri * (0.22f + 1.15f * ti);
    if (s->is_body) {
        if (s->variant == 2u) tau_s *= 0.42f;      /* WOOD: punchy marimba decay */
        else if (s->variant == 3u) tau_s *= 1.35f; /* METAL: long shimmering tail */
        else if (s->variant == 0u) tau_s *= 1.15f; /* CRYSTAL: singing quartz Q */
    }
    ov_tau = tau_s * (s->is_body && s->variant == 3u ? 0.65f : 0.44f);
    /* Per-sample exponential decay via fast 1 - 1/(tau*sr) (exact within <0.1% for tau >= 10 ms!) */
    d->r1 = 1.0f - (3.2f * inv_sr) / (tau_s > 0.008f ? tau_s : 0.008f);
    if (d->r1 < 0.95f) d->r1 = 0.95f;
    if (d->r1 > 0.99992f) d->r1 = 0.99992f;
    d->r2 = 1.0f - (3.6f * inv_sr) / (ov_tau > 0.005f ? ov_tau : 0.005f);
    if (d->r2 < 0.92f) d->r2 = 0.92f;
    if (d->r2 > 0.99985f) d->r2 = 0.99985f;

    vel = 0.55f + 0.45f * r_d;
    d->w1 = w1;
    d->w2 = w2;
    d->s1 = 0.0f;
    d->c1 = vel;
    d->s2 = 0.0f;
    d->c2 = (w2 > 0.0f) ? vel : 0.0f;

    /* Dry click / rainstick grain transient: strong & crisp at low TONAL, light ping at high TONAL */
    d->click_env = vel;
    d->click_dec = 1.0f - (4.5f * inv_sr) / (0.0012f + (1.0f - ti) * 0.0045f + ri * 0.003f);
    if (d->click_dec < 0.80f) d->click_dec = 0.80f;
    if (d->click_dec > 0.996f) d->click_dec = 0.996f;
    d->click_lp = 0.0f;
    /* Brighter sandy click for ICE/CRYSTAL/PHYSICS, warmer knock for WOOD */
    d->click_a = (s->is_body && s->variant == 2u) ? (0.14f + 0.18f * u) : (0.28f + 0.42f * u);
    d->click_gain = (1.10f - 0.82f * ti) * (s->is_body && s->variant == 1u ? 0.72f : 1.0f);
    d->tone_gain = ti * (0.35f + 0.65f * ti) * 0.52f;
    d->ov_mix = (s->is_body && s->variant == 2u) ? 0.22f : (0.30f + 0.35f * ti);
    d->active = 1u;

    /* Publish strike telemetry for live OLED visualizer */
    s->last_u = u;
    s->last_tonal = ti;
    s->last_rel = ri;
    s->strike_seq++;
}

/* Hot per-block DSP render: compiled at full -O2 (NEVER minsize!), loop-inverted so each active
 * droplet runs all 24 samples purely in FPU registers (4 FMAs/sample per resonator). */
static __attribute__((noinline)) void osc_rains_render(osc_rains_t *s, float *out, int n, float sr)
{
    float inv_sr = 1.0f / (sr > 1.0f ? sr : 44100.0f);
    float dt_blk = (float)n * inv_sr;
    float f0 = 440.0f * fm_exp2f((s->note_f - 69.0f) * (1.0f / 12.0f));
    float dens = s->k[3];
    float rate_hz = 3.5f + dens * dens * 58.0f + dens * 12.0f;
    float u_bias = 0.5f;
    int i, k;

    if (n > 24) n = 24;
    s->phys_t += dt_blk;
    if (s->phys_t > 3600.0f) s->phys_t -= 3600.0f;

    /* Modulate droplet spawn pacing by PHYSICS RAIN KA MODE (or subtle crystal flow wave on BODY RAIN) */
    if (!s->is_body) {
        float pt = s->phys_t;
        if (s->variant == 0u) {        /* DRIZZLE: calm sparse pacing */
            rate_hz *= 0.58f + 0.20f * fm_sinf(pt * 1.1f);
        } else if (s->variant == 1u) { /* CASCADE: tilting rainstick sweep across stereo field */
            float ph = pt * 0.42f;
            float frac = ph - fm_floorf(ph);
            u_bias = 0.14f + frac * 0.72f;
            rate_hz *= 0.75f + 0.55f * (0.5f + 0.5f * fm_sinf(pt * 2.5f));
        } else if (s->variant == 2u) { /* SHAKER: rhythmic frame-bell / sistrum bursts */
            float sb = fm_fabsf(fm_sinf(pt * 5.2f));
            rate_hz *= 0.22f + 1.95f * sb * sb * sb;
        } else if (s->variant == 3u) { /* GUSTS: sweeping wind surges */
            float g = 0.5f + 0.5f * fm_sinf(pt * 1.45f);
            rate_hz *= 0.38f + 1.25f * g * g;
            u_bias = 0.5f + 0.24f * fm_sinf(pt * 0.9f);
        } else {                       /* SWARM: dense kinetic cloud */
            rate_hz *= 1.45f;
        }
    } else {
        /* BODY RAIN: subtle natural cascade swell across the geode cavity */
        rate_hz *= 0.82f + 0.36f * (0.5f + 0.5f * fm_sinf(s->phys_t * 1.7f));
    }

    if (s->burst > 0u) {
        s->burst--;
        rains_spawn_drop(s, f0, inv_sr, u_bias);
    } else {
        s->trig_acc += rate_hz * dt_blk;
        if (s->trig_acc >= 1.0f) {
            s->trig_acc -= 1.0f;
            if (s->trig_acc > 1.5f) s->trig_acc = 0.5f;
            rains_spawn_drop(s, f0, inv_sr, u_bias);
        }
    }

    for (i = 0; i < n; i++) out[i] = 0.0f;

    /* Loop-inverted synthesis across active micro-droplets */
    for (k = 0; k < RAINS_N_DROPS; k++) {
        rains_drop_t *d = &s->drops[k];
        if (!d->active) continue;
        {
            float s1 = d->s1, c1 = d->c1, w1 = d->w1, r1 = d->r1;
            float s2 = d->s2, c2 = d->c2, w2 = d->w2, r2 = d->r2;
            float ce = d->click_env, cd = d->click_dec, clp = d->click_lp, ca = d->click_a;
            float cg = d->click_gain, tg = d->tone_gain, ovm = d->ov_mix;
            uint32_t rng = s->rng ^ ((uint32_t)(k + 1) * 0x9E3779B1u);
            int do_click = (ce > 0.002f && cg > 0.005f);
            int do_ov = (w2 > 0.0f && (s2 * s2 + c2 * c2) > 1e-6f);

            if (do_click) {
                for (i = 0; i < n; i++) {
                    float ns1 = s1 + w1 * c1;
                    float nc1 = c1 - w1 * ns1;
                    float sig;
                    float wn;
                    s1 = ns1 * r1;
                    c1 = nc1 * r1;
                    sig = s1 * tg;
                    if (do_ov) {
                        float ns2 = s2 + w2 * c2;
                        float nc2 = c2 - w2 * ns2;
                        s2 = ns2 * r2;
                        c2 = nc2 * r2;
                        sig += s2 * tg * ovm;
                    }
                    rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
                    wn = ((float)(int32_t)(rng >> 16) * (1.0f / 32768.0f) - 1.0f);
                    clp += ca * (wn - clp);
                    /* High-pass edge + woody/mineral body click (volume-matched to tonal bells) */
                    sig += (wn - clp * 0.55f) * ce * cg * 1.15f;
                    ce *= cd;
                    out[i] += sig;
                }
                s->rng = rng;
            } else if (do_ov) {
                for (i = 0; i < n; i++) {
                    float ns1 = s1 + w1 * c1;
                    float nc1 = c1 - w1 * ns1;
                    float ns2 = s2 + w2 * c2;
                    float nc2 = c2 - w2 * ns2;
                    s1 = ns1 * r1; c1 = nc1 * r1;
                    s2 = ns2 * r2; c2 = nc2 * r2;
                    out[i] += (s1 + s2 * ovm) * tg;
                }
            } else {
                for (i = 0; i < n; i++) {
                    float ns1 = s1 + w1 * c1;
                    float nc1 = c1 - w1 * ns1;
                    s1 = ns1 * r1; c1 = nc1 * r1;
                    out[i] += s1 * tg;
                }
            }

            d->s1 = s1; d->c1 = c1;
            d->s2 = s2; d->c2 = c2;
            d->click_env = ce; d->click_lp = clp;
            if ((s1 * s1 + c1 * c1) < 1e-6f && ce < 0.002f) {
                d->active = 0u;
            }
        }
    }

    /* 1-pole DC blocker + gentle soft-clipper for crisp headroom */
    {
        float dcx = s->dc_x, dcy = s->dc_y;
        for (i = 0; i < n; i++) {
            float x = out[i] * 0.85f;
            float y = x - dcx + 0.995f * dcy;
            dcx = x; dcy = y;
            if (y > 0.92f) y = 0.92f + 0.08f * (y - 0.92f) / (1.0f + (y - 0.92f));
            else if (y < -0.92f) y = -0.92f + 0.08f * (y + 0.92f) / (1.0f - (y + 0.92f));
            out[i] = y;
        }
        s->dc_x = dcx; s->dc_y = dcy;
    }
}
