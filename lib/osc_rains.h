/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 the Crescent project */
/* RAINS: unified morphing 5-material stochastic-particle + modal/FM/noise-grain DSP engine.
 *
 * Continuous KA BODY morph (0.00 .. 1.00 -> 0..4, coldest/brightest -> warmest/darkest):
 *   0.00 ICE     : High crystalline fractures with downward acoustic ice-skip chirp + frosty sleet air
 *   0.25 METAL   : Per-drop 2-op FM clang + smooth metallic wavefolder shimmer + wire-brush noise
 *   0.50 CRYSTAL : Pure prismatic octaves/5ths + slowly blooming high shimmer harmonic on long tails
 *   0.75 GLASS   : Delicate singing wineglasses / glass curiosities (ethereal bowed swell at ATTACK=0%)
 *   1.00 WOOD    : -1 oct dark muted hollow cavities + woody low-pass damping (bamboo rainstick at TONAL=0%)
 *
 * 6 completely orthogonal knobs:
 *   K1 TONAL  : 0% = 100% pure material-shaped bandpass noise grains (rainstick / maraca / sleet,
 *               strictly zero pitched tones even at high SPREAD) <-> 100% = pure pitched body resonance
 *   K2 DECAY  : Pure tail length (8 ms dry sand/maraca grains -> 2.2 s shimmering tails / rain wash)
 *   K3 SPREAD : Pitch register span, visual field spread & mixed noisy+tonal scatter (at mid TONAL)
 *   K4 FLOW   : Droplet density (sparse isolated drops <-> dense shower / maraca shake)
 *   KS ATTACK : 0% = 100% clickless soft swell (38 ms ramp, click exciter muted) <-> 100% crisp impact
 *   KA BODY   : Continuous 0..100% morph across ICE -> METAL -> CRYSTAL -> GLASS -> WOOD
 *
 * Fits completely inside voice_t.plaits_storage (0 B extra SRAM).
 * Strict single-precision float only (no double literals/calls, no 64-bit mul beside load). */
#pragma once
#include <stdint.h>
#include "fastmath.h"

#define RAINS_N_DROPS   10
#define RAINS_N_BODIES  5

typedef struct {
    float s1, c1;     /* fundamental coupled-form damped resonator state */
    float w1, r1;     /* fundamental angular step & per-sample decay */
    float w1_tgt;     /* target angular step for ICE downward acoustic chirp */
    float chirp_a;    /* chirp rate toward w1_tgt (0 when inactive) */
    float s2, c2;     /* overtone / FM modulator coupled-form resonator state */
    float w2, r2;     /* overtone angular step & per-sample decay */
    float fm_idx;     /* METAL per-drop FM index (decays with r2) */
    float ov_atk;     /* CRYSTAL slow shimmer harmonic bloom envelope (0..1) */
    float ov_atk_a;   /* bloom rate (1.0f = immediate for non-crystal) */
    float atk_env;    /* per-drop smooth attack envelope (0..1; eliminates clicks at ATTACK=0%) */
    float atk_a;      /* attack smoother coefficient */
    float nb_bp, nb_lp; /* 2-pole SVF bandpass noise grain state */
    float nb_f, nb_q; /* SVF bandpass frequency & damping (material-colored rainstick/maraca/sleet) */
    float nb_env;     /* noise grain amplitude envelope */
    float nb_dec;     /* noise grain per-sample decay */
    float click_env;  /* crisp impact click transient (0 when ATTACK=0%) */
    float click_dec;  /* click decay */
    float tone_gain;  /* fundamental + overtone amplitude */
    float ov_mix;     /* overtone additive balance */
    float noise_gain; /* bandpass noise grain amplitude */
    float click_gain; /* crisp transient amplitude (strictly 0 at ATTACK=0%) */
    uint8_t active;
} rains_drop_t;

typedef struct {
    rains_drop_t drops[RAINS_N_DROPS];
    float note_f;
    float k[4];       /* 0=TONAL, 1=DECAY, 2=SPREAD, 3=FLOW */
    float attack;     /* SELECT: 0..1 (0 = 100% clickless swell, 1 = crisp percussive hit) */
    float body;       /* KA: 0..1 continuous morph (0=ICE, 0.25=METAL, 0.50=CRYSTAL, 0.75=GLASS, 1.0=WOOD) */
    uint8_t rr_idx;   /* round-robin steal cursor */
    uint8_t burst;    /* note-on immediate tactile burst counter */
    uint32_t rng;     /* fast xorshift32 PRNG */
    float trig_acc;   /* stochastic trigger accumulator */
    float phys_t;     /* subtle natural cascade swell clock (seconds) */
    float wood_lp;    /* WOOD dark warm low-pass mute filter state */
    float dc_x, dc_y; /* 1-pole DC blocker */
    /* Lock-free visual telemetry for pv_rains */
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

/* 8-mode pitch ratios (Q8.8: ratio * 256) in the morph order: ICE, METAL, CRYSTAL, GLASS, WOOD */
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
    768, /* 2 CRYSTAL: 3.00x pure twelfth shimmer bloom */
    660, /* 3 GLASS:   2.58x wineglass rim partial */
    640  /* 4 WOOD:    2.50x fast-damping woody overtone */
};

/* Register pitch multiplier per material (Q8.8): ICE high, WOOD -1 octave dark */
static const uint16_t RAINS_REG_MUL[RAINS_N_BODIES] = {
    416, /* 0 ICE:     1.625x high frost glints */
    256, /* 1 METAL:   1.00x */
    320, /* 2 CRYSTAL: 1.25x sparkling upper mid */
    256, /* 3 GLASS:   1.00x */
    128  /* 4 WOOD:    0.50x (-1 octave deep dark woody!) */
};

/* Bandpass noise grain center freq base (Hz) & span (Hz) per material */
static const uint16_t RAINS_NOISE_LO[RAINS_N_BODIES] = { 3400, 2200, 2600, 1700, 480 };
static const uint16_t RAINS_NOISE_HI[RAINS_N_BODIES] = { 7600, 5800, 5600, 4200, 1450 };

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

static inline float rains_tri_w(float bf, float center)
{
    float d = fm_fabsf(bf - center);
    return d < 1.0f ? (1.0f - d) : 0.0f;
}

static RAINS_MINSIZE void osc_rains_init(osc_rains_t *s, uint32_t seed)
{
    int i;
    for (i = 0; i < RAINS_N_DROPS; i++) {
        s->drops[i].s1 = s->drops[i].c1 = 0.0f;
        s->drops[i].s2 = s->drops[i].c2 = 0.0f;
        s->drops[i].nb_bp = s->drops[i].nb_lp = 0.0f;
        s->drops[i].nb_env = s->drops[i].click_env = 0.0f;
        s->drops[i].atk_env = 0.0f;
        s->drops[i].active = 0u;
    }
    s->note_f = 60.0f;
    s->k[0] = 0.60f; s->k[1] = 0.55f; s->k[2] = 0.65f; s->k[3] = 0.55f;
    s->attack = 0.35f;
    s->body = 0.50f; /* 50% = CRYSTAL */
    s->rr_idx = 0u;
    s->burst = 0u;
    s->rng = seed ? seed : 0x5241494Eu;
    s->trig_acc = 0.0f;
    s->phys_t = 0.0f;
    s->wood_lp = 0.0f;
    s->dc_x = s->dc_y = 0.0f;
    s->strike_seq = 0u;
    s->last_u = 0.5f;
    s->last_tonal = 0.6f;
    s->last_rel = 0.55f;
}

static RAINS_MINSIZE void osc_rains_set_params(osc_rains_t *s, float k0, float k1, float k2, float k3,
                                               float attack, float body01)
{
    s->k[0] = fm_clampf(k0, 0.0f, 1.0f);
    s->k[1] = fm_clampf(k1, 0.0f, 1.0f);
    s->k[2] = fm_clampf(k2, 0.0f, 1.0f);
    s->k[3] = fm_clampf(k3, 0.0f, 1.0f);
    s->attack = fm_clampf(attack, 0.0f, 1.0f);
    s->body = fm_clampf(body01, 0.0f, 1.0f);
}

static inline void osc_rains_set_note(osc_rains_t *s, float note_f)
{
    s->note_f = note_f;
}

static RAINS_MINSIZE void osc_rains_trigger(osc_rains_t *s, float note_f)
{
    s->note_f = note_f;
    /* Immediate tactile multi-drop splash on note-on */
    s->burst = 3u;
    s->trig_acc = 1.0f;
}

static RAINS_MINSIZE void rains_spawn_drop(osc_rains_t *s, float f0, float inv_sr, float u_bias)
{
    float tonal_base = s->k[0];
    float decay_base = s->k[1];
    float spread = s->k[2];
    float attack = s->attack;
    float bf = s->body * 4.0f;
    int b0 = (int)bf;
    float bm;
    float w_ice, w_met, w_cry, w_gla, w_woo;
    float r_a = rains_rand01(&s->rng);
    float r_b = rains_rand01(&s->rng);
    float r_c = rains_rand01(&s->rng);
    float r_d = rains_rand01(&s->rng);
    /* Arch-gated tonal scatter: 0% TONAL stays 100% pure noise (rainstick/maraca!) even at high SPREAD;
     * 100% TONAL stays 100% pure resonance; mid TONAL mixes dry noisy grains & tonal bells simultaneously! */
    float t_arch = 4.0f * tonal_base * (1.0f - tonal_base);
    float ti = fm_clampf(tonal_base + (r_a - 0.5f) * 1.45f * spread * t_arch, 0.0f, 1.0f);
    float ri = fm_clampf(decay_base + (r_b - 0.5f) * 0.90f * spread, 0.01f, 1.0f);
    float u = fm_clampf(u_bias + (r_c - 0.5f) * (0.18f + 0.80f * spread), 0.03f, 0.97f);
    int slot = -1, i, mode_idx;
    rains_drop_t *d;
    float ratio, reg_mul, ov_rat, freq, freq2, w1, w2, tau_s, ov_tau, nb_tau, vel;
    float nlo, nhi, nf_hz, atk_tau;

    if (b0 >= RAINS_N_BODIES - 1) { b0 = RAINS_N_BODIES - 2; bm = 1.0f; }
    else { bm = bf - (float)b0; }

    w_ice = rains_tri_w(bf, 0.0f);
    w_met = rains_tri_w(bf, 1.0f);
    w_cry = rains_tri_w(bf, 2.0f);
    w_gla = rains_tri_w(bf, 3.0f);
    w_woo = rains_tri_w(bf, 4.0f);

    for (i = 0; i < RAINS_N_DROPS; i++) {
        if (!s->drops[i].active) { slot = i; break; }
    }
    if (slot < 0) {
        slot = (int)s->rr_idx;
        s->rr_idx = (uint8_t)((s->rr_idx + 1u) % RAINS_N_DROPS);
    }
    d = &s->drops[slot];

    /* Spatial register mapping across the 8 material ratios */
    mode_idx = (int)(u * 7.99f);
    if (mode_idx < 0) mode_idx = 0;
    if (mode_idx > 7) mode_idx = 7;
    {
        float r0 = (float)RAINS_RATIOS[b0][mode_idx];
        float r1 = (float)RAINS_RATIOS[b0 + 1][mode_idx];
        ratio = (r0 + (r1 - r0) * bm) * (1.0f / 256.0f);
        reg_mul = ((float)RAINS_REG_MUL[b0] + ((float)RAINS_REG_MUL[b0 + 1] - (float)RAINS_REG_MUL[b0]) * bm) * (1.0f / 256.0f);
        ov_rat = ((float)RAINS_OV_RATIO[b0] + ((float)RAINS_OV_RATIO[b0 + 1] - (float)RAINS_OV_RATIO[b0]) * bm) * (1.0f / 256.0f);
    }
    /* Subtle organic detune scatter (tighter on CRYSTAL/GLASS for pure sparkle, wider on METAL/ICE) */
    ratio *= reg_mul * (1.0f + (r_d - 0.5f) * (0.008f + (0.045f + 0.035f * (w_met + w_ice)) * spread));

    freq = f0 * ratio;
    if (freq < 55.0f) freq = 55.0f;
    if (freq > 13500.0f) freq = 13500.0f;
    w1 = 6.2831853f * freq * inv_sr;
    if (w1 > 1.72f) w1 = 1.72f;

    /* ICE acoustic fracture chirp: starts +16% sharp & zips smoothly down to w1 (frozen lake stone-skip!) */
    d->w1_tgt = w1;
    if (w_ice > 0.08f) {
        d->w1 = w1 * (1.0f + 0.16f * w_ice * (0.4f + 0.6f * attack));
        if (d->w1 > 1.78f) d->w1 = 1.78f;
        d->chirp_a = (1.0f - (1.0f - (inv_sr / 0.016f)));
        if (d->chirp_a > 0.02f) d->chirp_a = 0.02f;
    } else {
        d->w1 = w1;
        d->chirp_a = 0.0f;
    }

    /* Second partial: METAL uses it as a clangorous FM modulator; CRYSTAL blooms it slowly as a shimmer halo;
     * GLASS uses gentle double-rim beat or upper chime; WOOD damps it quickly for muted body knock. */
    if (w_gla > 0.4f && ri > 0.55f && r_d > 0.55f) {
        /* Subtle wineglass singing-rim beat pair on long GLASS decays */
        ov_rat = 1.0055f + 0.004f * spread;
    }
    freq2 = freq * ov_rat;
    if (freq2 > 15200.0f) freq2 = 0.0f;
    w2 = 6.2831853f * freq2 * inv_sr;
    if (w2 > 1.78f) w2 = 0.0f;
    d->w2 = w2;

    /* Independent K2 DECAY tail (8 ms dry grain up to 2.2 s shimmering resonance), shaped by material */
    tau_s = 0.012f + ri * ri * 1.65f;
    tau_s *= (1.0f - 0.62f * w_woo + 0.35f * w_cry + 0.28f * w_met + 0.15f * w_gla - 0.18f * w_ice);
    if (tau_s < 0.009f) tau_s = 0.009f;

    /* Overtone decay: WOOD damps fast (0.14x), CRYSTAL holds shimmer long (0.85x), METAL medium-long (0.62x) */
    ov_tau = tau_s * (0.45f + 0.42f * w_cry + 0.18f * w_met - 0.31f * w_woo);
    if (ov_tau < 0.005f) ov_tau = 0.005f;

    d->r1 = 1.0f - (3.2f * inv_sr) / tau_s;
    if (d->r1 < 0.94f) d->r1 = 0.94f;
    if (d->r1 > 0.99993f) d->r1 = 0.99993f;
    d->r2 = 1.0f - (3.4f * inv_sr) / ov_tau;
    if (d->r2 < 0.90f) d->r2 = 0.90f;
    if (d->r2 > 0.99988f) d->r2 = 0.99988f;

    vel = 0.58f + 0.42f * r_d;
    d->s1 = 0.0f;
    d->c1 = vel;
    d->s2 = 0.0f;
    d->c2 = (w2 > 0.0f) ? vel : 0.0f;

    /* METAL FM index (per-drop clangorous modulation decaying with s2/c2) */
    d->fm_idx = w_met * (0.35f + 0.55f * ti) * (0.45f + 0.55f * attack);

    /* CRYSTAL slow high-harmonic shimmer bloom on long decays */
    if (w_cry > 0.15f && ri > 0.30f) {
        d->ov_atk = 0.15f;
        d->ov_atk_a = inv_sr / (0.045f + 0.22f * ri);
        if (d->ov_atk_a > 0.05f) d->ov_atk_a = 0.05f;
    } else {
        d->ov_atk = 1.0f;
        d->ov_atk_a = 0.0f;
    }

    /* KS ATTACK: 0% = 42 ms silky clickless swell, 100% = 0.3 ms instant percussive strike! */
    {
        float inv_a = 1.0f - attack;
        atk_tau = 0.0003f + inv_a * inv_a * 0.042f;
        d->atk_env = 0.0f;
        d->atk_a = 1.0f - (1.0f - inv_sr / atk_tau);
        if (d->atk_a < 0.0004f) d->atk_a = 0.0004f;
        if (d->atk_a > 0.35f) d->atk_a = 0.35f;
    }

    /* Bandpass noise grain (material-colored rainstick / maraca / mineral sand / sleet wash) */
    nlo = (float)RAINS_NOISE_LO[b0] + ((float)RAINS_NOISE_LO[b0 + 1] - (float)RAINS_NOISE_LO[b0]) * bm;
    nhi = (float)RAINS_NOISE_HI[b0] + ((float)RAINS_NOISE_HI[b0 + 1] - (float)RAINS_NOISE_HI[b0]) * bm;
    nf_hz = nlo + (nhi - nlo) * fm_clampf(u + (r_d - 0.5f) * 0.35f * spread, 0.0f, 1.0f);
    d->nb_f = 6.2831853f * nf_hz * inv_sr;
    if (d->nb_f > 1.35f) d->nb_f = 1.35f;
    if (d->nb_f < 0.04f) d->nb_f = 0.04f;
    /* WOOD gets a slightly tighter hollow bamboo resonance; ICE/METAL broader airy sizzle */
    d->nb_q = 0.58f - 0.22f * w_woo + 0.14f * w_ice;
    d->nb_bp = 0.0f;
    d->nb_lp = 0.0f;
    d->nb_env = vel;
    /* Noise grain tail: 8 ms crisp maraca/sand grains up to 480 ms rushing rain/sleet wash */
    nb_tau = 0.008f + ri * ri * 0.46f;
    d->nb_dec = 1.0f - (3.5f * inv_sr) / nb_tau;
    if (d->nb_dec < 0.88f) d->nb_dec = 0.88f;
    if (d->nb_dec > 0.9997f) d->nb_dec = 0.9997f;

    /* Crisp click exciter: STRICTLY 0.0f below ATTACK=5%, ramps smoothly up to tactile click at ATTACK=100% */
    if (attack > 0.04f) {
        float aa = (attack - 0.04f) * (1.0f / 0.96f);
        d->click_env = vel;
        d->click_dec = 1.0f - (4.8f * inv_sr) / (0.0009f + 0.0022f * aa + 0.0015f * w_woo);
        if (d->click_dec < 0.78f) d->click_dec = 0.78f;
        if (d->click_dec > 0.992f) d->click_dec = 0.992f;
        d->click_gain = aa * aa * (0.48f + 0.38f * (1.0f - ti)) * (1.0f - 0.35f * w_gla);
    } else {
        d->click_env = 0.0f;
        d->click_dec = 0.8f;
        d->click_gain = 0.0f;
    }

    /* Equal-power-ish Noise <-> Tone crossfade:
     * ti == 0 -> strictly 0.0f tone_gain, full rainstick/maraca noise!
     * ti == 1 -> strictly 0.0f noise_gain, pure material tone! */
    d->noise_gain = (1.0f - ti) * (1.15f + 0.55f * w_woo + 0.25f * w_ice);
    d->tone_gain  = ti * (0.38f + 0.62f * ti) * (0.50f + 0.16f * w_woo);
    d->ov_mix     = (0.28f + 0.44f * w_cry + 0.22f * w_met + 0.10f * w_ice - 0.16f * w_woo) * (0.4f + 0.6f * ti);
    d->active = 1u;

    /* Publish strike telemetry for live 5-body morphing OLED visualizer */
    s->last_u = u;
    s->last_tonal = ti;
    s->last_rel = ri;
    s->strike_seq++;
}

/* Hot per-block DSP render: compiled at full -O2 (NEVER minsize!), loop-inverted so each active
 * droplet runs all 24 samples purely in FPU registers. */
static __attribute__((noinline)) void osc_rains_render(osc_rains_t *s, float *out, int n, float sr)
{
    float inv_sr = 1.0f / (sr > 1.0f ? sr : 44100.0f);
    float dt_blk = (float)n * inv_sr;
    float f0 = 440.0f * fm_exp2f((s->note_f - 69.0f) * (1.0f / 12.0f));
    float dens = s->k[3];
    float rate_hz = 2.6f + dens * dens * 64.0f + dens * 12.0f;
    float bf = s->body * 4.0f;
    float w_met = rains_tri_w(bf, 1.0f);
    float w_woo = rains_tri_w(bf, 4.0f);
    int i, k;

    if (n > 24) n = 24;
    s->phys_t += dt_blk;
    if (s->phys_t > 3600.0f) s->phys_t -= 3600.0f;

    /* Subtle natural organic swell across the body */
    rate_hz *= 0.84f + 0.32f * (0.5f + 0.5f * fm_sinf(s->phys_t * 1.55f));

    if (s->burst > 0u) {
        s->burst--;
        rains_spawn_drop(s, f0, inv_sr, 0.5f);
    } else {
        s->trig_acc += rate_hz * dt_blk;
        if (s->trig_acc >= 1.0f) {
            s->trig_acc -= 1.0f;
            if (s->trig_acc > 1.5f) s->trig_acc = 0.5f;
            rains_spawn_drop(s, f0, inv_sr, 0.5f);
        }
    }

    for (i = 0; i < n; i++) out[i] = 0.0f;

    for (k = 0; k < RAINS_N_DROPS; k++) {
        rains_drop_t *d = &s->drops[k];
        if (!d->active) continue;
        {
            float s1 = d->s1, c1 = d->c1, w1 = d->w1, r1 = d->r1;
            float w1t = d->w1_tgt, cha = d->chirp_a;
            float s2 = d->s2, c2 = d->c2, w2 = d->w2, r2 = d->r2;
            float fmi = d->fm_idx, ova = d->ov_atk, ova_a = d->ov_atk_a;
            float ae = d->atk_env, aa = d->atk_a;
            float nbp = d->nb_bp, nlp = d->nb_lp, nbf = d->nb_f, nbq = d->nb_q;
            float nbe = d->nb_env, nbd = d->nb_dec, nbg = d->noise_gain;
            float ce = d->click_env, cd = d->click_dec, cg = d->click_gain;
            float tg = d->tone_gain, ovm = d->ov_mix;
            uint32_t rng = s->rng ^ ((uint32_t)(k + 1) * 0x9E3779B1u);
            int do_tone = (tg > 0.002f && (s1 * s1 + c1 * c1) > 1e-6f);
            int do_ov = (do_tone && w2 > 0.0f && (s2 * s2 + c2 * c2) > 1e-6f);
            int do_noise = (nbg > 0.004f && nbe > 0.002f);
            int do_click = (cg > 0.004f && ce > 0.002f);

            for (i = 0; i < n; i++) {
                float sig = 0.0f;
                ae += aa * (1.0f - ae);

                if (do_tone) {
                    float w_eff = w1;
                    if (cha > 0.0f) w1 += cha * (w1t - w1);
                    if (do_ov) {
                        float ns2 = s2 + w2 * c2;
                        float nc2 = c2 - w2 * ns2;
                        s2 = ns2 * r2;
                        c2 = nc2 * r2;
                        if (fmi > 0.01f) {
                            /* METAL 2-op FM phase-step modulation */
                            w_eff = w1 * (1.0f + fmi * s2);
                            if (w_eff < 0.002f) w_eff = 0.002f;
                            else if (w_eff > 1.78f) w_eff = 1.78f;
                        }
                        if (ova_a > 0.0f) ova += ova_a * (1.0f - ova);
                        sig += s2 * ovm * ova;
                    }
                    {
                        float ns1 = s1 + w_eff * c1;
                        float nc1 = c1 - w_eff * ns1;
                        s1 = ns1 * r1;
                        c1 = nc1 * r1;
                        sig += s1;
                    }
                    sig *= tg * ae;
                }

                if (do_noise || do_click) {
                    float wn;
                    rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
                    wn = ((float)(int32_t)(rng >> 16) * (1.0f / 32768.0f) - 1.0f);
                    if (do_noise) {
                        /* 2-pole SVF bandpass grain (material-colored rainstick/maraca/sleet) */
                        float hp = wn - nlp - nbq * nbp;
                        nbp += nbf * hp;
                        nlp += nbf * nbp;
                        sig += nbp * nbe * nbg * ae;
                        nbe *= nbd;
                    }
                    if (do_click) {
                        sig += wn * ce * cg;
                        ce *= cd;
                    }
                }

                out[i] += sig;
            }
            if (do_noise || do_click) s->rng = rng;

            d->s1 = s1; d->c1 = c1; d->w1 = w1;
            d->s2 = s2; d->c2 = c2; d->ov_atk = ova;
            d->atk_env = ae;
            d->nb_bp = nbp; d->nb_lp = nlp; d->nb_env = nbe;
            d->click_env = ce;
            if ((!do_tone || (s1 * s1 + c1 * c1) < 1e-6f) && nbe < 0.002f && ce < 0.002f) {
                d->active = 0u;
            }
        }
    }

    /* Post-mix material sculpting:
     *   - METAL wavefolder shimmer (smooth triangle fold on peaks)
     *   - WOOD dark warm low-pass damping (~1.8 kHz gentle mute)
     *   - 1-pole DC blocker + crisp headroom limiter */
    {
        float dcx = s->dc_x, dcy = s->dc_y, wlp = s->wood_lp;
        float fold_drv = 1.0f + w_met * (1.35f + 0.95f * s->k[0]);
        float wlp_a = 1.0f - 0.78f * w_woo; /* 1.0 = bypass, 0.22 = warm dark woody mute */
        for (i = 0; i < n; i++) {
            float x = out[i] * 0.85f;
            if (w_met > 0.05f) {
                float fx = x * fold_drv;
                /* Fast single-stage wavefolder (zero trig, FPU branchless-friendly) */
                if (fx > 0.72f) fx = 1.44f - fx;
                else if (fx < -0.72f) fx = -1.44f - fx;
                if (fx > 0.72f) fx = 1.44f - fx;
                else if (fx < -0.72f) fx = -1.44f - fx;
                x += (fx * 0.78f - x) * (w_met * 0.72f);
            }
            if (w_woo > 0.05f) {
                wlp += wlp_a * (x - wlp);
                x = wlp;
            } else {
                wlp = x;
            }
            {
                float y = x - dcx + 0.995f * dcy;
                dcx = x; dcy = y;
                if (y > 0.92f) y = 0.92f + 0.08f * (y - 0.92f) / (1.0f + (y - 0.92f));
                else if (y < -0.92f) y = -0.92f + 0.08f * (y + 0.92f) / (1.0f - (y + 0.92f));
                out[i] = y;
            }
        }
        s->wood_lp = wlp;
        s->dc_x = dcx;
        s->dc_y = dcy;
    }
}
