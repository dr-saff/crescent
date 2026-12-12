/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 the Crescent project */
/* RAINS: unified morphing 5-material stochastic-particle + phase-mod FM / sinusoidal wavefold DSP engine.
 *
 * Continuous KA BODY morph (0.00 .. 1.00 -> 0..4, coldest/brightest -> warmest/darkest):
 *   0.00 ICE     : High crystalline fractures with downward acoustic ice-skip chirp
 *   0.25 METAL   : Clangorous 2-op phase-mod FM + extra metallic sinusoidal wavefold shimmer
 *   0.50 CRYSTAL : Pure prismatic octaves/5ths + slowly blooming high shimmer harmonic on long tails
 *   0.75 GLASS   : Delicate singing wineglasses / glass curiosities (ethereal bowed swell at high ATTACK)
 *   1.00 WOOD    : -1 oct dark muted hollow cavities + woody low-pass damping (bamboo rainstick at low TONAL)
 *
 * 6 completely orthogonal knobs:
 *   K1 TONAL  : 0% = chaotic percussive PM-FM + self-feedback + sinusoidal wavefolding (atonal rain/rainstick!)
 *               <-> 100% = pure pitched material resonance (zero white-noise snare layer!)
 *   K2 DECAY  : Pure tail length (10 ms dry rainstick grains -> 1.9 s shimmering halos)
 *   K3 SPREAD : Pitch register span, visual field width & per-drop timbre/decay scatter
 *   K4 FLOW   : Organic stochastic drop pacing & pattern regimes:
 *                 0-35%  sparse single drops (0.7..4.2 Hz, true Poisson timing — zero clock feel)
 *                 35-65% natural rain shower with occasional organic doublets (4.2..10.5 Hz)
 *                 65-85% gusting squalls & sweeping density swells (10.5..18 Hz)
 *                 85-100% dense fluttering flurries & shaken percussion bursts (18..25 Hz max)
 *   KS ATTACK : 0% (8 o'clock) = short crisp percussive attack (~1.2 ms, zero pop)
 *               <-> 100% (4 o'clock) = long velvety clickless swell (~68 ms, bowed glass / drifting snow)
 *   KA BODY   : Continuous 0..100% morph across ICE -> METAL -> CRYSTAL -> GLASS -> WOOD
 *
 * Unconditionally stable & ultra-light on AC7911B FPU:
 *   - Pure-register 32-bit phase -> sine polynomial (rains_sin32 / rains_sin32_fast): ZERO SPI-Flash LUT
 *     reads, ZERO cache thrashing when running Unison X3 alongside raintree, ringy, and reverb!
 *   - 4 parallel micro-droplets/voice (12 simultaneous drops in Unison X3), 4 specialized register-only
 *     inner loops (1-sine tail fast-path, 2-sine tonal, 2-sine PM, 3-sine shatter + fold), cached flow LFO.
 * Strict single-precision float only (no double literals/calls, no 64-bit mul beside load). */
#pragma once
#include <stdint.h>
#include "fastmath.h"

#define RAINS_N_DROPS   4
#define RAINS_N_BODIES  5
#define RAINS_Q_LEN     8
#define RAINS_EV_LEN    8

typedef struct {
    uint32_t p1, dp1, dp1_tgt; /* carrier 32-bit phase, step & ICE chirp target step */
    uint32_t p2, dp2;          /* modulator / overtone 32-bit phase & step */
    float chirp_a;             /* per-block ICE pitch-glide coefficient */
    float env1, r1_blk;        /* carrier amplitude envelope & per-block decay multiplier */
    float env2, r2_blk;        /* modulator amplitude envelope & per-block decay multiplier */
    float fm_idx;              /* percussive/atonal phase-mod index (in Q12 cycle units!) */
    float rm_amt;              /* zero-pitch-bend 3rd-partial inharmonic ring-shatter (50% -> 0% TONAL) */
    float ov_mix;              /* additive overtone balance */
    float ov_atk, ov_atk_a;    /* CRYSTAL slow high-harmonic shimmer bloom (stepped per block) */
    float atk_env, atk_a;      /* smooth clickless attack ramp (1.2 ms at 0% -> 68 ms at 100%) */
    float gain;                /* droplet output gain */
    float fold_idx;            /* sinusoidal wavefold scale (0 = bypass, >960 = folding!) */
    uint8_t active;
} rains_drop_t;

/* Pre-scheduled lookahead drop: visual launches from sky immediately, audio rings exactly eta_s later on impact! */
typedef struct {
    float eta_s;
    float r_a, r_b, r_c, r_d;
    float u_bias;
    uint8_t active;
} rains_sched_t;

typedef struct {
    float u;       /* exact target horizontal position [0..1] */
    float tonal;   /* exact per-drop tonality [0..1] */
    float rel;     /* exact per-drop decay [0..1] */
    float lead_s;  /* exact seconds until audio impact (0.0f = immediate key-down surface hit) */
} rains_ev_t;

typedef struct {
    rains_drop_t drops[RAINS_N_DROPS];
    rains_sched_t q[RAINS_Q_LEN];
    rains_ev_t ev_ring[RAINS_EV_LEN];
    float note_f;
    float last_note_f;
    float f0_cache;            /* cached Hz for note_f (avoids fm_exp2f every 0.54 ms block!) */
    float k[4];                /* 0=TONAL, 1=DECAY, 2=SPREAD, 3=FLOW */
    float attack;              /* SELECT: 0=short crisp (8 o'clock) .. 1=long clickless swell (4 o'clock) */
    float body;                /* KA: 0..1 continuous morph (0=ICE, 0.25=METAL, 0.50=CRYSTAL, 0.75=GLASS, 1.0=WOOD) */
    uint8_t rr_idx;            /* round-robin steal cursor */
    uint8_t burst;             /* organic doublet-cluster burst counter */
    uint8_t immediate_hit;     /* 1 on note-on -> 0 ms audio latency first splash! */
    uint8_t q_active;          /* number of active entries in q[] (0 -> skip loop in 1 branch!) */
    uint8_t flow_div;          /* 16-block divider for slow gust/flurry flow LFO cache */
    uint32_t rng;              /* fast xorshift32 PRNG */
    float trig_acc;            /* stochastic Poisson trigger accumulator */
    float trig_next;           /* randomized next inter-arrival threshold (breaks clock/arp regularity!) */
    float rate_hz;             /* cached modulated flow rate (refreshed every ~8.7 ms) */
    float u_bias;              /* cached modulated flow u_bias (refreshed every ~8.7 ms) */
    float phys_t;              /* organic gust/flurry modulation clock (seconds) */
    float wood_lp;             /* WOOD dark warm low-pass mute filter state */
    float dc_x, dc_y;          /* 1-pole DC blocker */
    volatile uint32_t ev_seq;  /* monotonic lock-free visual event cursor */
} osc_rains_t;

#if defined(__clang__) && defined(__has_attribute)
#if __has_attribute(minsize)
#define RAINS_MINSIZE __attribute__((minsize, noinline))
#endif
#endif
#ifndef RAINS_MINSIZE
#define RAINS_MINSIZE
#endif

/* 8-mode pitch ratios (Q8.8: ratio * 256) in morph order: ICE, METAL, CRYSTAL, GLASS, WOOD */
static const uint16_t RAINS_RATIOS[RAINS_N_BODIES][8] = {
    /* 0 ICE: brittle high frost & glacial pings (1, 1.33, 1.88, 2.66, 3.85, 5.14, 6.90, 8.40) */
    { 256, 341, 481, 681, 986, 1316, 1766, 2150 },
    /* 1 METAL: clangorous bronze/bismuth FM partials (1, 1.19, 1.68, 2.24, 2.76, 3.55, 4.42, 5.40) */
    { 256, 305, 430, 573, 706, 909, 1132, 1382 },
    /* 2 CRYSTAL: pure radiant prismatic octaves/5ths (1, 1.50, 2.00, 2.50, 3.00, 4.00, 5.00, 6.00) */
    { 256, 384, 512, 640, 768, 1024, 1280, 1536 },
    /* 3 GLASS: delicate singing wineglasses & glass curios (1, 1.41, 2.0, 2.58, 3.16, 4.12, 5.0, 6.20) */
    { 256, 362, 512, 660, 809, 1055, 1280, 1587 },
    /* 4 WOOD: warm hollow marimba / mushroom plinks (1, 1.25, 1.50, 2.00, 2.50, 2.76, 3.30, 3.98) */
    { 256, 320, 384, 512, 640, 707, 845, 1019 }
};

/* Second-partial / FM modulator ratio per material (Q8.8) */
static const uint16_t RAINS_OV_RATIO[RAINS_N_BODIES] = {
    504, /* 0 ICE:     1.97x brittle frost overtone */
    706, /* 1 METAL:   2.76x clangorous FM modulator */
    512, /* 2 CRYSTAL: 2.00x pure octave shimmer bloom (no phantom 5th!) */
    660, /* 3 GLASS:   2.58x wineglass rim partial */
    640  /* 4 WOOD:    2.50x fast-damping woody overtone */
};

/* Register pitch multiplier per material (Q8.8, strictly octaves of root!): ICE +1 oct, WOOD -1 oct */
static const uint16_t RAINS_REG_MUL[RAINS_N_BODIES] = {
    512, /* 0 ICE:     2.00x (+1 octave crisp frost) */
    256, /* 1 METAL:   1.00x (root) */
    256, /* 2 CRYSTAL: 1.00x (root) */
    256, /* 3 GLASS:   1.00x (root) */
    128  /* 4 WOOD:    0.50x (-1 octave deep dark woody!) */
};

/* Pure-register C1 parabolic sine (~4 cycles, ZERO Flash/RAM loads) for FM modulators, ring-shatter & wavefold */
static inline float rains_sin32_fast(uint32_t p)
{
    float x = (float)(int32_t)p * (1.0f / 2147483648.0f);
    return 4.0f * x * (1.0f - fm_fabsf(x));
}

/* Pure-register -60 dB sine (~7 cycles, ZERO Flash/RAM loads) for clean tonal carriers */
static inline float rains_sin32(uint32_t p)
{
    float y = rains_sin32_fast(p);
    return y * (0.775f + 0.225f * fm_fabsf(y));
}

/* Register-only Buchla sinusoidal wavefolder (Q12 cycle scale: 4096 = 1 full cycle, zero int32 overflow!) */
static inline float rains_sin_fold(float sig, float scale_q12)
{
    return rains_sin32_fast((uint32_t)(int32_t)(sig * scale_q12) << 20);
}

static inline float rains_rad_sin(float rad)
{
    return rains_sin32_fast((uint32_t)(int32_t)(rad * 651.8986469f) << 20);
}

static inline float rains_tri_w(float bf, float center)
{
    float d = fm_fabsf(bf - center);
    return d < 1.0f ? (1.0f - d) : 0.0f;
}

static inline float rains_q8_lerp(uint16_t a, uint16_t b, float m)
{
    return ((float)a + ((float)b - (float)a) * m) * (1.0f / 256.0f);
}

static inline float rains_rand01(uint32_t *st)
{
    uint32_t x = *st;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *st = x;
    return (float)(x & 0xFFFFu) * (1.0f / 65536.0f);
}

static RAINS_MINSIZE void osc_rains_init(osc_rains_t *s, uint32_t seed)
{
    int i;
    for (i = 0; i < RAINS_N_DROPS; i++) {
        s->drops[i].p1 = s->drops[i].p2 = 0u;
        s->drops[i].env1 = s->drops[i].env2 = 0.0f;
        s->drops[i].atk_env = 0.0f;
        s->drops[i].active = 0u;
    }
    for (i = 0; i < RAINS_Q_LEN; i++) s->q[i].active = 0u;
    s->note_f = 60.0f;
    s->last_note_f = -999.0f;
    s->f0_cache = 261.6256f;
    s->k[0] = 0.65f; s->k[1] = 0.55f; s->k[2] = 0.65f; s->k[3] = 0.40f;
    s->attack = 0.20f; /* inverted: 0% = crisp short attack, 100% = long velvety swell */
    s->body = 0.50f;   /* 50% = CRYSTAL */
    s->rr_idx = 0u;
    s->burst = 0u;
    s->immediate_hit = 0u;
    s->q_active = 0u;
    s->flow_div = 15u;
    s->rng = seed ? seed : 0x5241494Eu;
    s->trig_acc = 0.0f;
    s->trig_next = 0.65f;
    s->rate_hz = 4.5f;
    s->u_bias = 0.5f;
    s->phys_t = 0.0f;
    s->wood_lp = 0.0f;
    s->dc_x = s->dc_y = 0.0f;
    s->ev_seq = 0u;
}

static RAINS_MINSIZE void osc_rains_set_params(osc_rains_t *s, float k0, float k1, float k2, float k3,
                                               float attack, float body01)
{
    float nk3 = fm_clampf(k3, 0.0f, 1.0f);
    if (nk3 != s->k[3]) s->flow_div = 15u; /* refresh cached rate_hz immediately on FLOW knob turn */
    s->k[0] = fm_clampf(k0, 0.0f, 1.0f);
    s->k[1] = fm_clampf(k1, 0.0f, 1.0f);
    s->k[2] = fm_clampf(k2, 0.0f, 1.0f);
    s->k[3] = nk3;
    s->attack = fm_clampf(attack, 0.0f, 1.0f);
    s->body = fm_clampf(body01, 0.0f, 1.0f);
}

static inline void osc_rains_set_note(osc_rains_t *s, float note_f)
{
    s->note_f = note_f;
}

static RAINS_MINSIZE void osc_rains_trigger(osc_rains_t *s, float note_f)
{
    int i;
    s->note_f = note_f;
    for (i = 0; i < RAINS_Q_LEN; i++) s->q[i].active = 0u;
    s->q_active = 0u;
    s->flow_div = 15u;
    /* Immediate 0 ms tactile splash on note-on, plus pre-scheduled falling follow-up drops! */
    s->immediate_hit = 1u;
    s->burst = (s->k[3] < 0.25f) ? 0u : 1u;
    s->trig_acc = 0.0f;
    s->trig_next = 0.28f + rains_rand01(&s->rng) * 0.36f;
}

static inline float rains_lead_time(const osc_rains_t *s)
{
    if (s->body < 0.14f && s->attack >= 0.48f) return 0.72f; /* drifting snowflakes on ICE */
    return 0.34f + s->attack * 0.22f; /* crisp 340 ms hail -> velvety 560 ms swell */
}

static inline void rains_push_ev(osc_rains_t *s, float u, float ti, float ri, float lead_s)
{
    uint32_t seq = s->ev_seq;
    rains_ev_t *ev = &s->ev_ring[seq & (RAINS_EV_LEN - 1u)];
    ev->u = u;
    ev->tonal = ti;
    ev->rel = ri;
    ev->lead_s = lead_s;
    __asm__ volatile("" ::: "memory");
    s->ev_seq = seq + 1u;
}

static __attribute__((noinline)) void rains_fire_drop(osc_rains_t *s, float f0, float inv_sr,
                                                      float r_a, float r_b, float r_c, float r_d, float u_bias)
{
    float tonal_base = s->k[0], decay_base = s->k[1], spread = s->k[2], attack = s->attack;
    float bf = s->body * 4.0f;
    int b0 = (int)bf;
    float bm, w[RAINS_N_BODIES];
    /* Arch-gated tonal scatter: 0% TONAL stays 100% shattered atonal rain; 100% stays pure tonal;
     * mid values scatter shattered drops & pure tonal bells side by side via SPREAD! */
    float ti = fm_clampf(tonal_base + (r_a - 0.5f) * 5.8f * spread * tonal_base * (1.0f - tonal_base), 0.0f, 1.0f);
    float chaos = 1.0f - ti;
    float shatter = fm_clampf((0.55f - ti) * (1.0f / 0.55f), 0.0f, 1.0f);
    float ri = fm_clampf(decay_base + (r_b - 0.5f) * 0.85f * spread, 0.01f, 1.0f);
    float pitch_u = fm_clampf(r_c + (u_bias - 0.5f) * 0.65f, 0.0f, 1.0f);
    int slot = -1, i, mode_idx;
    rains_drop_t *d;
    float ratio, ov_rat, freq, freq2, tau_s, ov_tau, vel, fold_drv;
    float hz_to_u32 = inv_sr * 4294967296.0f;

    if (b0 >= RAINS_N_BODIES - 1) { b0 = RAINS_N_BODIES - 2; bm = 1.0f; }
    else { bm = bf - (float)b0; }
    for (i = 0; i < RAINS_N_BODIES; i++) w[i] = rains_tri_w(bf, (float)i);

    /* Prefer inactive slot, otherwise steal quietest active drop (prevents abrupt pops at long DECAY!) */
    for (i = 0; i < RAINS_N_DROPS; i++) if (!s->drops[i].active) { slot = i; break; }
    if (slot < 0) {
        float min_e = 1e9f;
        for (i = 0; i < RAINS_N_DROPS; i++)
            if (s->drops[i].env1 < min_e) { min_e = s->drops[i].env1; slot = i; }
    }
    d = &s->drops[slot < 0 ? 0 : slot];

    /* Pitch mode: strictly root (mode 0 = 1.0x) at SPREAD=0%, expanding across modes 0..7 as SPREAD rises */
    mode_idx = (int)(pitch_u * spread * 7.99f);
    if (mode_idx < 0) mode_idx = 0;
    if (mode_idx > 7) mode_idx = 7;
    ratio = rains_q8_lerp(RAINS_RATIOS[b0][mode_idx], RAINS_RATIOS[b0 + 1][mode_idx], bm)
          * rains_q8_lerp(RAINS_REG_MUL[b0], RAINS_REG_MUL[b0 + 1], bm);
    ov_rat = rains_q8_lerp(RAINS_OV_RATIO[b0], RAINS_OV_RATIO[b0 + 1], bm);
    ratio *= 1.0f + (r_d - 0.5f) * (0.004f + (0.045f + 0.035f * (w[1] + w[0]) + 0.16f * shatter) * spread);

    freq = fm_clampf(f0 * ratio, 55.0f, 13500.0f);

    /* ICE acoustic fracture chirp: starts sharp & glides cleanly down to dp1_tgt */
    d->dp1_tgt = (uint32_t)(freq * hz_to_u32);
    if (w[0] > 0.08f) {
        float f_hi = freq * (1.0f + 0.16f * w[0] * (1.0f - 0.55f * attack));
        d->dp1 = (uint32_t)((f_hi > 15500.0f ? 15500.0f : f_hi) * hz_to_u32);
        d->chirp_a = 0.040f;
    } else {
        d->dp1 = d->dp1_tgt;
        d->chirp_a = 0.0f;
    }

    /* Modulator / overtone ratio: smoothly morphs toward high irrational ratios below noon (zero pitch bend!) */
    if (chaos > 0.08f)
        ov_rat += ((3.17f + r_c * 3.45f + shatter * 2.10f) - ov_rat) * chaos * 0.85f;
    else if (w[3] > 0.4f && ri > 0.55f && r_d > 0.55f)
        ov_rat = 1.0055f + 0.004f * spread;
    freq2 = freq * ov_rat;
    if (freq2 > 15200.0f) freq2 = freq * (1.73f + 0.61f * r_c);
    d->dp2 = (uint32_t)(freq2 * hz_to_u32);

    /* Decay time & smooth monotonic modulator decay (NO 25% cliff!) */
    tau_s = (0.011f + ri * ri * 1.45f) * (1.0f - 0.60f * w[4] + 0.34f * w[2] + 0.24f * w[1] + 0.16f * w[3] - 0.16f * w[0]);
    if (shatter > 0.3f && ri < 0.35f) tau_s *= (1.0f - 0.30f * shatter);
    if (tau_s < 0.009f) tau_s = 0.009f;

    {
        float body_ov = tau_s * (0.46f + 0.40f * w[2] + 0.22f * w[1] - 0.22f * w[4] + 0.32f * shatter);
        float perc_ov = 0.012f + chaos * 0.055f + ri * 0.045f;
        ov_tau = body_ov + (perc_ov - body_ov) * (3.2f * ti * (1.0f - ti));
        if (ov_tau < 0.006f) ov_tau = 0.006f;
    }

    d->r1_blk = fm_clampf(1.0f - (76.8f * inv_sr) / tau_s, 0.20f, 0.9985f);
    d->r2_blk = fm_clampf(1.0f - (81.6f * inv_sr) / ov_tau, 0.12f, 0.9975f);

    vel = 0.60f + 0.40f * r_d;
    d->p1 = 0u;
    d->p2 = (uint32_t)(r_a * 4294967296.0f);
    d->env1 = vel;
    d->env2 = vel;

    /* Zero-pitch-bend 2-op PM + 3-partial inharmonic ring-shatter + Buchla sinusoidal wavefolding */
    d->fm_idx = (chaos * 0.85f + chaos * chaos * 2.55f + w[1] * (0.55f + 0.55f * (1.0f - attack))) * 1024.0f;
    d->rm_amt = shatter * shatter * 0.86f;
    d->ov_mix = ti * (0.30f + 0.46f * w[2] + 0.22f * w[1] + 0.12f * w[0] - 0.16f * w[4]);

    fold_drv = chaos * 0.95f + shatter * shatter * 3.55f + w[1] * 1.25f;
    d->fold_idx = (fold_drv > 0.12f) ? ((1.0f + fold_drv) * 960.0f) : 0.0f;

    if (w[2] > 0.15f && ri > 0.30f && ti > 0.40f) {
        d->ov_atk = 0.12f;
        d->ov_atk_a = fm_clampf((24.0f * inv_sr) / (0.055f + 0.24f * ri), 0.01f, 0.25f);
    } else {
        d->ov_atk = 1.0f;
        d->ov_atk_a = 0.0f;
    }

    /* INVERTED KS ATTACK: 0% (8 o'clock) = short crisp (~1.2 ms), 100% (4 o'clock) = long swell (~68 ms) */
    d->atk_env = 0.0f;
    d->atk_a = fm_clampf((24.0f * inv_sr) / (0.0012f + attack * attack * 0.068f), 0.006f, 0.65f);
    d->gain = (0.52f + 0.16f * w[4]) * (1.0f + 0.22f * shatter);
    d->active = 1u;
}

static __attribute__((noinline)) void rains_schedule_drop(osc_rains_t *s, float f0, float inv_sr, float u_bias, int immediate)
{
    float r_a = rains_rand01(&s->rng), r_b = rains_rand01(&s->rng);
    float r_c = rains_rand01(&s->rng), r_d = rains_rand01(&s->rng);
    float tonal_base = s->k[0], decay_base = s->k[1], spread = s->k[2];
    float ti = fm_clampf(tonal_base + (r_a - 0.5f) * 5.8f * spread * tonal_base * (1.0f - tonal_base), 0.0f, 1.0f);
    float ri = fm_clampf(decay_base + (r_b - 0.5f) * 0.85f * spread, 0.01f, 1.0f);
    float u = fm_clampf(0.5f + (u_bias - 0.5f) * spread + (r_c - 0.5f) * (0.12f + 0.86f * spread), 0.03f, 0.97f);
    int i, slot = -1;

    if (!immediate && s->q_active < RAINS_Q_LEN) {
        for (i = 0; i < RAINS_Q_LEN; i++) if (!s->q[i].active) { slot = i; break; }
    }
    if (slot >= 0) {
        float lead_s = rains_lead_time(s);
        s->q[slot].eta_s = lead_s;
        s->q[slot].r_a = r_a; s->q[slot].r_b = r_b; s->q[slot].r_c = r_c; s->q[slot].r_d = r_d;
        s->q[slot].u_bias = u_bias;
        s->q[slot].active = 1u;
        s->q_active++;
        rains_push_ev(s, u, ti, ri, lead_s);
    } else {
        rains_fire_drop(s, f0, inv_sr, r_a, r_b, r_c, r_d, u_bias);
        rains_push_ev(s, u, ti, ri, 0.0f);
    }
}

static __attribute__((noinline)) void rains_refresh_flow_lfo(osc_rains_t *s)
{
    float flow = s->k[3];
    float rate_hz = 0.70f + flow * 7.5f + flow * flow * 16.5f;
    float u_bias = 0.5f;
    float pt = s->phys_t;

    if (flow > 0.62f) {
        float hi = (flow - 0.62f) * (1.0f / 0.38f);
        if (flow < 0.85f) {
            float g = 0.5f + 0.5f * rains_rad_sin(pt * 1.35f + 0.7f * rains_rad_sin(pt * 0.53f));
            rate_hz *= 0.45f + (0.65f + 0.75f * hi) * g * g;
            u_bias = 0.5f + 0.28f * rains_rad_sin(pt * 0.85f);
        } else {
            float sb = fm_fabsf(rains_rad_sin(pt * 3.8f + 0.9f * rains_rad_sin(pt * 1.1f)));
            rate_hz *= 0.32f + 1.48f * sb * sb;
            u_bias = 0.5f + 0.34f * rains_rad_sin(pt * 2.1f);
        }
    } else {
        rate_hz *= 0.78f + 0.44f * (0.5f + 0.5f * rains_rad_sin(pt * 0.92f));
    }
    s->rate_hz = rate_hz;
    s->u_bias = u_bias;
}

static inline void rains_step_flow(osc_rains_t *s, float f0, float inv_sr, float dt_blk)
{
    s->phys_t += dt_blk;
    if (s->phys_t > 3600.0f) s->phys_t -= 3600.0f;

    /* 1. Fire any pre-scheduled falling drops whose exact flight ETA just hit the decor! */
    if (s->q_active) {
        int j;
        for (j = 0; j < RAINS_Q_LEN; j++) {
            if (s->q[j].active) {
                s->q[j].eta_s -= dt_blk;
                if (s->q[j].eta_s <= 0.0f) {
                    s->q[j].active = 0u;
                    s->q_active--;
                    rains_fire_drop(s, f0, inv_sr, s->q[j].r_a, s->q[j].r_b,
                                    s->q[j].r_c, s->q[j].r_d, s->q[j].u_bias);
                }
            }
        }
    }

    /* 2. Refresh slow gust/flurry flow LFO only once every 16 blocks (~8.7 ms, zero Flash reads!) */
    if ((++s->flow_div & 15u) == 0u) rains_refresh_flow_lfo(s);

    /* 3. Key-down 0 ms immediate splash + lookahead scheduling for every subsequent falling drop */
    if (s->immediate_hit) {
        s->immediate_hit = 0u;
        rains_schedule_drop(s, f0, inv_sr, s->u_bias, 1);
    }
    if (s->burst > 0u) {
        s->burst--;
        rains_schedule_drop(s, f0, inv_sr, s->u_bias, 0);
        s->trig_acc = 0.0f;
        s->trig_next = 0.28f + rains_rand01(&s->rng) * 0.42f;
    } else {
        s->trig_acc += s->rate_hz * dt_blk;
        if (s->trig_acc >= s->trig_next) {
            float r = rains_rand01(&s->rng);
            float flow = s->k[3];
            s->trig_acc = 0.0f;
            s->trig_next = 0.22f + 2.13f * r * r;
            rains_schedule_drop(s, f0, inv_sr, s->u_bias, 0);
            if (flow > 0.35f && rains_rand01(&s->rng) < (flow - 0.30f) * 0.38f) {
                s->burst = 1u;
            }
        }
    }
}

/* Hot per-block DSP render: compiled at full -O2 (NEVER minsize!), ZERO SPI-Flash LUT reads,
 * pure-register sine/PM/ring-shatter/wavefold so Unison X3 + raintree + ringy + reverb never thrash cache! */
static __attribute__((noinline)) void osc_rains_render(osc_rains_t *s, float *out, int n, float sr)
{
    float inv_sr = (sr == 44100.0f) ? (1.0f / 44100.0f) : (1.0f / (sr > 1.0f ? sr : 44100.0f));
    float inv_n;
    float bf = s->body * 4.0f;
    float w_met = rains_tri_w(bf, 1.0f);
    float w_woo = rains_tri_w(bf, 4.0f);
    int i, k;

    if (n > 24) n = 24;
    if (n <= 0) return;
    inv_n = (n == 24) ? (1.0f / 24.0f) : (1.0f / (float)n);

    if (s->note_f != s->last_note_f) {
        s->last_note_f = s->note_f;
        s->f0_cache = 440.0f * fm_exp2f((s->note_f - 69.0f) * (1.0f / 12.0f));
    }
    rains_step_flow(s, s->f0_cache, inv_sr, (float)n * inv_sr);

    for (i = 0; i < n; i++) out[i] = 0.0f;

    /* Ultra-fast pure-register synthesis across 4 active micro-droplets (0 Flash data reads!) */
    for (k = 0; k < RAINS_N_DROPS; k++) {
        rains_drop_t *d = &s->drops[k];
        if (!d->active) continue;
        {
            uint32_t p1 = d->p1, dp1 = d->dp1;
            uint32_t p2 = d->p2, dp2 = d->dp2;
            float e1_0 = d->env1;
            float e1_1 = e1_0 * d->r1_blk;
            float e2 = d->env2;
            float ae0 = d->atk_env;
            float ae1 = ae0 + d->atk_a * (1.0f - ae0);
            float amp = e1_0 * ae0 * d->gain;
            float amp_step = (e1_1 * ae1 * d->gain - amp) * inv_n;
            float ova = d->ov_atk;
            float ovm;
            float fmi = d->fm_idx * e2;
            float rm = d->rm_amt;
            float fdrv = d->fold_idx;

            /* Block-rate ICE chirp & CRYSTAL shimmer bloom */
            if (d->chirp_a > 0.0f) {
                int32_t diff = (int32_t)d->dp1_tgt - (int32_t)dp1;
                dp1 = (uint32_t)((int32_t)dp1 + (int32_t)((float)diff * d->chirp_a));
                d->dp1 = dp1;
            }
            if (d->ov_atk_a > 0.0f) {
                ova += d->ov_atk_a * (1.0f - ova);
                d->ov_atk = ova;
            }
            ovm = d->ov_mix * e2 * ova;

            if (rm > 0.01f) {
                /* Tier 3 (TONAL 0..55%): 3-partial inharmonic PM + ring-shatter + sinusoidal wavefold (all in regs!) */
                float rm_keep = 1.0f - rm;
                float fd = (fdrv > 0.0f) ? fdrv : 960.0f;
                for (i = 0; i < n; i++) {
                    float s2, s1, sig;
                    p1 += dp1; p2 += dp2;
                    s2 = rains_sin32_fast(p2);
                    s1 = rains_sin32_fast(p1 + ((uint32_t)(int32_t)(fmi * s2) << 20));
                    s1 *= (rm_keep + rm * rains_sin32_fast(p1 + (p2 << 1)));
                    sig = s1 + s2 * ovm;
                    out[i] += rains_sin_fold(sig, fd) * amp;
                    amp += amp_step;
                }
            } else if (fdrv > 0.0f) {
                /* Tier 2 (TONAL 55..88% & METAL): 2-op PM + sinusoidal wavefold (no wasted ring-shatter sine!) */
                for (i = 0; i < n; i++) {
                    float s2, s1;
                    p1 += dp1; p2 += dp2;
                    s2 = rains_sin32_fast(p2);
                    s1 = rains_sin32_fast(p1 + ((uint32_t)(int32_t)(fmi * s2) << 20));
                    out[i] += rains_sin_fold(s1 + s2 * ovm, fdrv) * amp;
                    amp += amp_step;
                }
            } else if (fmi > 8.0f) {
                /* Tier 1 (TONAL 88..99%): lean 2-op PM without wavefold */
                for (i = 0; i < n; i++) {
                    float s2, s1;
                    p1 += dp1; p2 += dp2;
                    s2 = rains_sin32_fast(p2);
                    s1 = rains_sin32(p1 + ((uint32_t)(int32_t)(fmi * s2) << 20));
                    out[i] += (s1 + s2 * ovm) * amp;
                    amp += amp_step;
                }
            } else if (ovm > 0.004f) {
                /* Tier 0b (pure tonal with active overtone): 2 register sines */
                for (i = 0; i < n; i++) {
                    p1 += dp1; p2 += dp2;
                    out[i] += (rains_sin32(p1) + rains_sin32_fast(p2) * ovm) * amp;
                    amp += amp_step;
                }
            } else {
                /* Tier 0a (pure tonal decaying tail): 1 register sine fast-path! */
                for (i = 0; i < n; i++) {
                    p1 += dp1;
                    out[i] += rains_sin32(p1) * amp;
                    amp += amp_step;
                }
            }

            d->p1 = p1; d->p2 = p2;
            d->env1 = e1_1;
            d->env2 = e2 * d->r2_blk;
            d->atk_env = ae1;
            if (e1_1 < 0.006f) d->active = 0u;
        }
    }

    /* Hoisted post-mix material sculpting (0 Flash reads, zero per-sample material branches!) */
    {
        float dcx = s->dc_x, dcy = s->dc_y, wlp = s->wood_lp;
        if (w_met > 0.08f) {
            float m_drv = (1.0f + 1.35f * w_met) * 1024.0f;
            float m_mix = w_met * 0.48f;
            for (i = 0; i < n; i++) {
                float x = out[i] * 0.86f;
                float fx = rains_sin_fold(x, m_drv) * 0.82f;
                float y;
                x += (fx - x) * m_mix;
                y = x - dcx + 0.995f * dcy;
                dcx = x; dcy = y;
                if (y > 0.92f) y = 0.92f + 0.08f * (y - 0.92f) / (1.0f + (y - 0.92f));
                else if (y < -0.92f) y = -0.92f + 0.08f * (y + 0.92f) / (1.0f - (y + 0.92f));
                out[i] = y;
            }
            wlp = dcx;
        } else if (w_woo > 0.05f) {
            float wlp_a = 1.0f - 0.80f * w_woo;
            for (i = 0; i < n; i++) {
                float x = out[i] * 0.86f;
                float y;
                wlp += wlp_a * (x - wlp);
                x = wlp;
                y = x - dcx + 0.995f * dcy;
                dcx = x; dcy = y;
                if (y > 0.92f) y = 0.92f + 0.08f * (y - 0.92f) / (1.0f + (y - 0.92f));
                else if (y < -0.92f) y = -0.92f + 0.08f * (y + 0.92f) / (1.0f - (y + 0.92f));
                out[i] = y;
            }
        } else {
            for (i = 0; i < n; i++) {
                float x = out[i] * 0.86f;
                float y = x - dcx + 0.995f * dcy;
                dcx = x; dcy = y;
                if (y > 0.92f) y = 0.92f + 0.08f * (y - 0.92f) / (1.0f + (y - 0.92f));
                else if (y < -0.92f) y = -0.92f + 0.08f * (y + 0.92f) / (1.0f - (y + 0.92f));
                out[i] = y;
            }
            wlp = dcx;
        }
        s->wood_lp = wlp;
        s->dc_x = dcx;
        s->dc_y = dcy;
    }
}
