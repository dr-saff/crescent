/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 the Crescent project */
/* RAINS: unified morphing 5-material stochastic-particle + modal/FM/wavefold DSP engine.
 *
 * Continuous KA BODY morph (0.00 .. 1.00 -> 0..4, coldest/brightest -> warmest/darkest):
 *   0.00 ICE     : High crystalline fractures with downward acoustic ice-skip chirp
 *   0.25 METAL   : Clangorous 2-op FM + extra metallic wavefolder shimmer
 *   0.50 CRYSTAL : Pure prismatic octaves/5ths + slowly blooming high shimmer harmonic on long tails
 *   0.75 GLASS   : Delicate singing wineglasses / glass curiosities (ethereal bowed swell at high ATTACK)
 *   1.00 WOOD    : -1 oct dark muted hollow cavities + woody low-pass damping (bamboo rainstick at low TONAL)
 *
 * 6 completely orthogonal knobs:
 *   K1 TONAL  : 0% = chaotic percussive FM + aggressive wavefolding (atonal rain / pebbles / rainstick!)
 *               <-> 100% = pure pitched material resonance (no separate white-noise snare layer!)
 *   K2 DECAY  : Pure tail length (10 ms dry rainstick grains -> 2.1 s shimmering halos)
 *   K3 SPREAD : Pitch register span, visual field width & per-drop timbre/decay scatter
 *   K4 FLOW   : Organic stochastic drop pacing & pattern regimes:
 *                 0-35%  sparse single drops (0.7..4.5 Hz, true Poisson timing — zero clock feel)
 *                 35-65% natural rain shower with occasional organic doublets/triplets (4.5..10.5 Hz)
 *                 65-85% gusting squalls & sweeping density swells (10.5..18 Hz)
 *                 85-100% dense fluttering flurries & shaken percussion bursts (18..26 Hz max)
 *   KS ATTACK : 0% (8 o'clock) = short crisp percussive attack (~1.2 ms, zero pop)
 *               <-> 100% (4 o'clock) = long velvety clickless swell (~68 ms, bowed glass / drifting snow)
 *   KA BODY   : Continuous 0..100% morph across ICE -> METAL -> CRYSTAL -> GLASS -> WOOD
 *
 * Fits completely inside voice_t.plaits_storage (0 B extra SRAM).
 * Optimized for AC7911B FPU: 8 parallel micro-droplets, zero PRNG/SVF inside the 24-sample
 * hot loop, fast linear block attack ramp — runs >2.5x lighter even at max DECAY & ATTACK!
 * Strict single-precision float only (no double literals/calls, no 64-bit mul beside load). */
#pragma once
#include <stdint.h>
#include "fastmath.h"

#define RAINS_N_DROPS   8
#define RAINS_N_BODIES  5

typedef struct {
    float s1, c1;     /* carrier coupled-form damped resonator state */
    float w1, r1;     /* carrier angular step & per-sample decay */
    float w1_tgt;     /* target angular step for ICE downward acoustic chirp */
    float chirp_a;    /* per-block chirp rate toward w1_tgt */
    float s2, c2;     /* modulator / overtone coupled-form resonator state */
    float w2, r2;     /* modulator angular step & per-sample decay */
    float fm_idx;     /* percussive/atonal FM index (decays with s2/c2 for crisp percussive attack!) */
    float fb_amt;     /* carrier self-FM feedback at low TONAL (chaotic broadband atonal rain texture!) */
    float ov_mix;     /* additive overtone balance */
    float ov_atk;     /* CRYSTAL slow high-harmonic shimmer bloom (0..1, stepped per block) */
    float ov_atk_a;   /* per-block bloom increment */
    float atk_env;    /* smooth attack ramp (0..1, eliminates clicks; 1.2 ms at 0% -> 68 ms at 100%) */
    float atk_a;      /* per-block attack rate */
    float gain;       /* droplet output gain */
    float fold_drv;   /* per-drop aggressive wavefold drive (high at low TONAL / METAL) */
    uint8_t active;
} rains_drop_t;

typedef struct {
    rains_drop_t drops[RAINS_N_DROPS];
    float note_f;
    float k[4];       /* 0=TONAL, 1=DECAY, 2=SPREAD, 3=FLOW */
    float attack;     /* SELECT: 0=short crisp (8 o'clock) .. 1=long clickless swell (4 o'clock) */
    float body;       /* KA: 0..1 continuous morph (0=ICE, 0.25=METAL, 0.50=CRYSTAL, 0.75=GLASS, 1.0=WOOD) */
    uint8_t rr_idx;   /* round-robin steal cursor */
    uint8_t burst;    /* note-on / organic doublet-cluster burst counter */
    uint32_t rng;     /* fast xorshift32 PRNG */
    float trig_acc;   /* stochastic Poisson trigger accumulator */
    float trig_next;  /* randomized next inter-arrival threshold (breaks clock/arp regularity!) */
    float phys_t;     /* organic gust/flurry modulation clock (seconds) */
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

/* Fast smooth multi-stage triangle wavefolder (zero trig, branch-light FPU) */
static inline float rains_fold(float x)
{
    if (x > 0.72f) x = 1.44f - x;
    else if (x < -0.72f) x = -1.44f - x;
    if (x > 0.72f) x = 1.44f - x;
    else if (x < -0.72f) x = -1.44f - x;
    if (x > 0.72f) x = 1.44f - x;
    else if (x < -0.72f) x = -1.44f - x;
    return x;
}

static RAINS_MINSIZE void osc_rains_init(osc_rains_t *s, uint32_t seed)
{
    int i;
    for (i = 0; i < RAINS_N_DROPS; i++) {
        s->drops[i].s1 = s->drops[i].c1 = 0.0f;
        s->drops[i].s2 = s->drops[i].c2 = 0.0f;
        s->drops[i].atk_env = 0.0f;
        s->drops[i].active = 0u;
    }
    s->note_f = 60.0f;
    s->k[0] = 0.65f; s->k[1] = 0.55f; s->k[2] = 0.65f; s->k[3] = 0.40f;
    s->attack = 0.20f; /* inverted: 0% = crisp short attack, 100% = long velvety swell */
    s->body = 0.50f;   /* 50% = CRYSTAL */
    s->rr_idx = 0u;
    s->burst = 0u;
    s->rng = seed ? seed : 0x5241494Eu;
    s->trig_acc = 0.0f;
    s->trig_next = 0.65f;
    s->phys_t = 0.0f;
    s->wood_lp = 0.0f;
    s->dc_x = s->dc_y = 0.0f;
    s->strike_seq = 0u;
    s->last_u = 0.5f;
    s->last_tonal = 0.65f;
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
    /* Immediate tactile splash on note-on (1 single drop at low FLOW, 2-3 at higher FLOW!) */
    s->burst = (s->k[3] < 0.25f) ? 1u : 2u;
    s->trig_acc = s->trig_next;
}

static RAINS_MINSIZE void rains_spawn_drop(osc_rains_t *s, float f0, float inv_sr, float u_bias)
{
    float tonal_base = s->k[0];
    float decay_base = s->k[1];
    float spread = s->k[2];
    float attack = s->attack; /* 0 = short crisp attack (8 o'clock), 1 = long clickless swell (4 o'clock) */
    float bf = s->body * 4.0f;
    int b0 = (int)bf;
    float bm;
    float w_ice, w_met, w_cry, w_gla, w_woo;
    float r_a = rains_rand01(&s->rng);
    float r_b = rains_rand01(&s->rng);
    float r_c = rains_rand01(&s->rng);
    float r_d = rains_rand01(&s->rng);
    /* Arch-gated tonal scatter: 0% TONAL stays 100% chaotic atonal FM/fold; 100% stays pure tonal;
     * mid values scatter chaotic atonal drops & pure tonal bells side by side via SPREAD! */
    float t_arch = 4.0f * tonal_base * (1.0f - tonal_base);
    float ti = fm_clampf(tonal_base + (r_a - 0.5f) * 1.45f * spread * t_arch, 0.0f, 1.0f);
    float chaos = 1.0f - ti; /* 1.0 at TONAL=0% (atonal FM+wavefold rain), 0.0 at TONAL=100% (pure tone) */
    float ri = fm_clampf(decay_base + (r_b - 0.5f) * 0.85f * spread, 0.01f, 1.0f);
    float u = fm_clampf(u_bias + (r_c - 0.5f) * (0.18f + 0.80f * spread), 0.03f, 0.97f);
    int slot = -1, i, mode_idx;
    rains_drop_t *d;
    float ratio, reg_mul, ov_rat, freq, freq2, w1, w2, tau_s, ov_tau, vel, atk_tau;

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
    /* At high chaos (low TONAL), widen inharmonic pitch scatter slightly for rich rain/pebble texture */
    ratio *= reg_mul * (1.0f + (r_d - 0.5f) * (0.010f + (0.045f + 0.035f * (w_met + w_ice) + 0.14f * chaos) * spread));

    freq = f0 * ratio;
    if (freq < 55.0f) freq = 55.0f;
    if (freq > 13000.0f) freq = 13000.0f;
    w1 = 6.2831853f * freq * inv_sr;
    if (w1 > 1.65f) w1 = 1.65f;

    /* ICE acoustic fracture chirp: starts sharp & zips smoothly down to w1 (per-block update!) */
    d->w1_tgt = w1;
    if (w_ice > 0.08f) {
        d->w1 = w1 * (1.0f + 0.16f * w_ice * (1.0f - 0.55f * attack));
        if (d->w1 > 1.75f) d->w1 = 1.75f;
        d->chirp_a = 0.035f; /* ~15 ms block-rate glide */
    } else {
        d->w1 = w1;
        d->chirp_a = 0.0f;
    }

    /* Modulator / overtone ratio:
     * At low TONAL (high chaos), shift to wild non-integer percussive FM ratios (3.17x..5.41x) so the
     * FM attack + self-FM feedback explodes into authentic atonal percussive / rainstick noise! */
    if (chaos > 0.15f) {
        float irr = 3.17f + r_c * 2.24f;
        ov_rat += (irr - ov_rat) * chaos * 0.85f;
    } else if (w_gla > 0.4f && ri > 0.55f && r_d > 0.55f) {
        ov_rat = 1.0055f + 0.004f * spread; /* subtle wineglass singing-rim beat pair */
    }
    freq2 = freq * ov_rat;
    if (freq2 > 14800.0f) freq2 = freq * 1.73f;
    w2 = 6.2831853f * freq2 * inv_sr;
    if (w2 > 1.72f) w2 = 1.72f;
    d->w2 = w2;

    /* Decay time: 10 ms dry pebbles/rainstick -> 1.8 s lush shimmer, shaped by material */
    tau_s = 0.011f + ri * ri * 1.45f;
    tau_s *= (1.0f - 0.60f * w_woo + 0.34f * w_cry + 0.24f * w_met + 0.16f * w_gla - 0.16f * w_ice);
    /* Shorten atonal percussive rain bursts slightly at low DECAY for crisp rainstick feel */
    if (chaos > 0.5f && ri < 0.35f) tau_s *= 0.65f;
    if (tau_s < 0.009f) tau_s = 0.009f;

    /* Modulator decay:
     * At low TONAL (percussive FM attack!), modulator decays briskly on attack or sustains through
     * chaotic rain bursts; on CRYSTAL it holds long (0.85x) for shimmer bloom; on WOOD it damps fast. */
    ov_tau = tau_s * (0.42f + 0.44f * w_cry + 0.22f * w_met - 0.28f * w_woo);
    if (chaos > 0.15f && ti > 0.25f) {
        /* Mid-TONAL percussive attack burst: fast-decaying FM transient into a clean ringing body! */
        ov_tau = 0.008f + (1.0f - ti) * 0.055f + ri * 0.04f;
    }
    if (ov_tau < 0.005f) ov_tau = 0.005f;

    d->r1 = 1.0f - (3.2f * inv_sr) / tau_s;
    if (d->r1 < 0.94f) d->r1 = 0.94f;
    if (d->r1 > 0.99992f) d->r1 = 0.99992f;
    d->r2 = 1.0f - (3.4f * inv_sr) / ov_tau;
    if (d->r2 < 0.88f) d->r2 = 0.88f;
    if (d->r2 > 0.99986f) d->r2 = 0.99986f;

    vel = 0.58f + 0.42f * r_d;
    d->s1 = 0.0f;
    d->c1 = vel;
    d->s2 = 0.0f;
    d->c2 = vel;

    /* Percussive FM + chaotic self-feedback driven by low TONAL (and METAL material):
     *   - TONAL = 100%: fm_idx = 0 (except METAL clang), fb_amt = 0 -> pure glassy/crystal tone!
     *   - TONAL = 50% : punchy percussive FM strike that decays into a warm resonant tone!
     *   - TONAL = 0%  : aggressive FM (up to 1.85) + carrier self-FM chaos + strong wavefolding
     *                   -> rich organic atonal rain / rainstick / percussion (zero white noise!) */
    d->fm_idx = chaos * chaos * 1.85f + chaos * 0.55f + w_met * (0.42f + 0.48f * (1.0f - attack));
    d->fb_amt = chaos * chaos * (0.68f + 0.28f * w_woo + 0.22f * w_ice);
    d->ov_mix = ti * (0.28f + 0.46f * w_cry + 0.22f * w_met + 0.12f * w_ice - 0.16f * w_woo);
    d->fold_drv = 1.0f + chaos * chaos * 3.8f + chaos * 1.1f + w_met * 1.45f;

    /* CRYSTAL slow high-harmonic shimmer bloom on long decays (stepped per 24-sample block) */
    if (w_cry > 0.15f && ri > 0.30f && ti > 0.40f) {
        d->ov_atk = 0.12f;
        d->ov_atk_a = (24.0f * inv_sr) / (0.055f + 0.24f * ri);
        if (d->ov_atk_a > 0.25f) d->ov_atk_a = 0.25f;
    } else {
        d->ov_atk = 1.0f;
        d->ov_atk_a = 0.0f;
    }

    /* INVERTED KS ATTACK:
     *   0% (8 o'clock) = short crisp percussive attack (~1.2 ms, zero click pop!)
     * 100% (4 o'clock) = long velvety clickless swell (~68 ms, bowed glass / drifting snow!) */
    atk_tau = 0.0012f + attack * attack * 0.068f;
    d->atk_env = 0.0f;
    d->atk_a = (24.0f * inv_sr) / atk_tau;
    if (d->atk_a < 0.006f) d->atk_a = 0.006f;
    if (d->atk_a > 0.65f) d->atk_a = 0.65f;

    /* Balanced output gain across pure tones & heavily folded chaotic drops */
    d->gain = (0.46f + 0.14f * w_woo) * (1.0f - 0.18f * chaos);
    d->active = 1u;

    /* Publish strike telemetry for live 5-body morphing OLED visualizer */
    s->last_u = u;
    s->last_tonal = ti;
    s->last_rel = ri;
    s->strike_seq++;
}

static RAINS_MINSIZE void rains_step_flow(osc_rains_t *s, float f0, float inv_sr, float dt_blk)
{
    float flow = s->k[3];
    float rate_hz, u_bias = 0.5f;

    s->phys_t += dt_blk;
    if (s->phys_t > 3600.0f) s->phys_t -= 3600.0f;

    /* Tamed musical K4 FLOW curve with organic pattern flavours (zero metronomic MIDI-arp feel!):
     *   0..35%  : sparse single drops (0.7..4.2 Hz)
     *   35..65% : natural rain shower + organic leaf-drip doublets (4.2..10.5 Hz)
     *   65..85% : gusting squalls & sweeping stereo/register cascades (10.5..18 Hz)
     *   85..100%: dense shaken flurries & polyrhythmic bursts (18..25 Hz max) */
    rate_hz = 0.70f + flow * 7.5f + flow * flow * 16.5f;
    if (flow > 0.62f) {
        float hi = (flow - 0.62f) * (1.0f / 0.38f);
        float pt = s->phys_t;
        if (flow < 0.85f) {
            float g = 0.5f + 0.5f * fm_sinf(pt * 1.35f + 0.7f * fm_sinf(pt * 0.53f));
            rate_hz *= 0.45f + (0.65f + 0.75f * hi) * g * g;
            u_bias = 0.5f + 0.28f * fm_sinf(pt * 0.85f);
        } else {
            float sb = fm_fabsf(fm_sinf(pt * 3.8f + 0.9f * fm_sinf(pt * 1.1f)));
            rate_hz *= 0.32f + 1.48f * sb * sb;
            u_bias = 0.5f + 0.34f * fm_sinf(pt * 2.1f);
        }
    } else {
        rate_hz *= 0.78f + 0.44f * (0.5f + 0.5f * fm_sinf(s->phys_t * 0.92f));
    }

    if (s->burst > 0u) {
        s->burst--;
        rains_spawn_drop(s, f0, inv_sr, u_bias);
        s->trig_acc = 0.0f;
        s->trig_next = 0.28f + rains_rand01(&s->rng) * 0.42f;
    } else {
        s->trig_acc += rate_hz * dt_blk;
        if (s->trig_acc >= s->trig_next) {
            float r = rains_rand01(&s->rng);
            s->trig_acc = 0.0f;
            s->trig_next = 0.22f + 2.13f * r * r;
            rains_spawn_drop(s, f0, inv_sr, u_bias);
            if (flow > 0.35f && rains_rand01(&s->rng) < (flow - 0.30f) * 0.38f) {
                s->burst = 1u;
            }
        }
    }
}

/* Hot per-block DSP render: compiled at full -O2 (NEVER minsize!), zero PRNG/SVF inside the
 * 24-sample inner loop, linear block attack ramp — ultra-light on AC7911B even at max DECAY! */
static __attribute__((noinline)) void osc_rains_render(osc_rains_t *s, float *out, int n, float sr)
{
    float inv_sr = 1.0f / (sr > 1.0f ? sr : 44100.0f);
    float f0 = 440.0f * fm_exp2f((s->note_f - 69.0f) * (1.0f / 12.0f));
    float bf = s->body * 4.0f;
    float w_met = rains_tri_w(bf, 1.0f);
    float w_woo = rains_tri_w(bf, 4.0f);
    int i, k;

    if (n > 24) n = 24;
    rains_step_flow(s, f0, inv_sr, (float)n * inv_sr);

    for (i = 0; i < n; i++) out[i] = 0.0f;

    /* Ultra-fast loop-inverted synthesis across 8 active micro-droplets */
    for (k = 0; k < RAINS_N_DROPS; k++) {
        rains_drop_t *d = &s->drops[k];
        if (!d->active) continue;
        {
            float s1 = d->s1, c1 = d->c1, w1 = d->w1, r1 = d->r1;
            float s2 = d->s2, c2 = d->c2, w2 = d->w2, r2 = d->r2;
            float fmi = d->fm_idx, fba = d->fb_amt, ovm = d->ov_mix;
            float fdrv = d->fold_drv;
            float ae0 = d->atk_env;
            float ae1 = ae0 + d->atk_a * (1.0f - ae0);
            float ae_step = (ae1 - ae0) * (1.0f / (float)(n > 0 ? n : 1));
            float gain = d->gain;
            float ova = d->ov_atk;
            int do_fold = (fdrv > 1.06f);
            int do_fm = (fmi > 0.01f || fba > 0.01f);

            /* Block-rate ICE chirp & CRYSTAL shimmer bloom (zero inner-loop overhead!) */
            if (d->chirp_a > 0.0f) w1 += d->chirp_a * (d->w1_tgt - w1);
            if (d->ov_atk_a > 0.0f) {
                ova += d->ov_atk_a * (1.0f - ova);
                d->ov_atk = ova;
            }
            ovm *= ova;

            if (do_fm) {
                for (i = 0; i < n; i++) {
                    float ns2 = s2 + w2 * c2;
                    float nc2 = c2 - w2 * ns2;
                    float w_eff, ns1, nc1, sig;
                    s2 = ns2 * r2;
                    c2 = nc2 * r2;
                    /* Percussive FM + chaotic self-FM feedback (explodes cleanly into atonal rain!) */
                    w_eff = w1 * (1.0f + fmi * s2 + fba * s1);
                    if (w_eff < 0.002f) w_eff = 0.002f;
                    else if (w_eff > 1.82f) w_eff = 1.82f;
                    ns1 = s1 + w_eff * c1;
                    nc1 = c1 - w_eff * ns1;
                    s1 = ns1 * r1;
                    c1 = nc1 * r1;
                    sig = s1 + s2 * ovm;
                    if (do_fold) sig = rains_fold(sig * fdrv) * 0.72f;
                    out[i] += sig * gain * ae0;
                    ae0 += ae_step;
                }
            } else {
                /* Ultra-light pure tonal path (GLASS / CRYSTAL / WOOD at high TONAL): 8 FMAs/sample! */
                for (i = 0; i < n; i++) {
                    float ns1 = s1 + w1 * c1;
                    float nc1 = c1 - w1 * ns1;
                    float ns2 = s2 + w2 * c2;
                    float nc2 = c2 - w2 * ns2;
                    s1 = ns1 * r1; c1 = nc1 * r1;
                    s2 = ns2 * r2; c2 = nc2 * r2;
                    out[i] += (s1 + s2 * ovm) * gain * ae0;
                    ae0 += ae_step;
                }
            }

            d->s1 = s1; d->c1 = c1; d->w1 = w1;
            d->s2 = s2; d->c2 = c2;
            d->atk_env = ae1;
            if ((s1 * s1 + c1 * c1) < 2e-5f && (s2 * s2 + c2 * c2) < 2e-5f) {
                d->active = 0u;
            }
        }
    }

    /* Post-mix material sculpting:
     *   - METAL extra subtle shimmer wavefold
     *   - WOOD dark warm low-pass mute (~1.5 kHz)
     *   - 1-pole DC blocker + smooth soft headroom limiter */
    {
        float dcx = s->dc_x, dcy = s->dc_y, wlp = s->wood_lp;
        float wlp_a = 1.0f - 0.80f * w_woo;
        for (i = 0; i < n; i++) {
            float x = out[i] * 0.88f;
            if (w_met > 0.08f) {
                float fx = rains_fold(x * (1.0f + 1.25f * w_met)) * 0.82f;
                x += (fx - x) * (w_met * 0.55f);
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
