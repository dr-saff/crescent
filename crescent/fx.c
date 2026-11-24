/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 the Crescent project */
#include "fx.h"
#include "fastmath.h"

void fx_init(fx_state_t *fx)
{
    int i, j;
    for (i = 0; i < 2; i++) {
        for (j = 0; j < 44100; j++) fx->delay_buf[i][j] = 0.0f;
        fx->delay_lp[i] = 0.0f;
    }
    fx->delay_pos = 0;
    fx->delay_len = 22050; /* 500 ms default */
    reverb_plate_init(&fx->reverb);
    reverb_plate_init(&fx->send_reverb);

    for (j = 0; j < FX_GRAIN_BUF_LEN; j++) fx->grain_buf[j] = 0.0f;
    fx->grain_write = 0;
    for (i = 0; i < FX_N_GRAINS; i++) fx->grains[i].len = 0.0f;
    fx->grain_next_spawn = 0.0f;
    fx->grain_rng = 0x6752414Eu; /* "GRAN", any nonzero seed */
    fx->grain_fb = 0.0f;
}

static float fx_clip(const patch_t *p, float in)
{
    float drive = 1.0f + p->fx_k[0] * 15.0f;
    float level = p->fx_k[1];
    float mix = p->fx_mix;
    float wet = fm_tanhf(in * drive) * level;
    return in * (1.0f - mix) + wet * mix; /* K4 = mix, same as every other FX algorithm */
}

static float fx_delay(fx_state_t *fx, const patch_t *p, float in)
{
    float time_s = 0.01f + p->fx_k[0] * 0.99f; /* 10..1000 ms */
    float feedback = p->fx_k[1] * 0.95f;
    float tone_cutoff = 500.0f + p->fx_k[2] * 7500.0f;
    float mix = p->fx_mix;
    float lp_coef = fm_clampf(tone_cutoff / 8000.0f, 0.02f, 1.0f);
    uint32_t len = (uint32_t)(time_s * 44100.0f);
    float wet, read_l, read_r, out;
    uint32_t read_pos;

    if (len < 1) len = 1;
    if (len > 44099) len = 44099;
    fx->delay_len = len;

    read_pos = (fx->delay_pos + 44100 - fx->delay_len) % 44100;
    read_l = fx->delay_buf[0][read_pos];
    read_r = fx->delay_buf[1][read_pos];

    fx->delay_lp[0] += (read_l - fx->delay_lp[0]) * lp_coef;
    fx->delay_lp[1] += (read_r - fx->delay_lp[1]) * lp_coef;

    wet = fx->delay_lp[0];
    fx->delay_buf[0][fx->delay_pos] = in + fx->delay_lp[0] * feedback;
    fx->delay_buf[1][fx->delay_pos] = in + fx->delay_lp[1] * feedback;
    fx->delay_pos = (fx->delay_pos + 1) % 44100;

    out = in * (1.0f - mix) + wet * mix;
    return out;
}

static float fx_reverb(fx_state_t *fx, const patch_t *p, float in)
{
    float mix = p->fx_mix;
    float l, r, wet;
    reverb_plate_set_decay(&fx->reverb, p->fx_k[0]);
    reverb_plate_set_damping(&fx->reverb, p->fx_k[1]);
    reverb_plate_process(&fx->reverb, in, &l, &r);
    wet = (l + r) * 0.5f * 6.0f; /* reverb_plate.h's own headroom: see its process() note on output level */
    return in * (1.0f - mix) + wet * mix;
}

/* ------------------------------------------------------------- granular (Clouds/Beads in spirit) --- */
static float fx_randf(fx_state_t *fx)
{
    fx->grain_rng ^= fx->grain_rng << 13; fx->grain_rng ^= fx->grain_rng >> 17; fx->grain_rng ^= fx->grain_rng << 5;
    return (float)(fx->grain_rng & 0xFFFFFFu) * (1.0f / 16777216.0f);
}

/* One linearly-interpolated sample, `back` samples behind the current write head (wrapping through the ring).
 * Linear interpolation throughout, matching the rest of this plain-C codebase (grain.h's LUT-based windows and
 * AudioBuffer's own interpolation modes are a vendored-engine technique, not reused here). */
static float fx_grain_read(const fx_state_t *fx, float back)
{
    float read_pos = (float)fx->grain_write - back;
    int32_t i0, i1;
    float frac;
    while (read_pos < 0.0f) read_pos += (float)FX_GRAIN_BUF_LEN;
    i0 = (int32_t)read_pos;
    frac = read_pos - (float)i0;
    i1 = (i0 + 1) % FX_GRAIN_BUF_LEN;
    return fx->grain_buf[i0] * (1.0f - frac) + fx->grain_buf[i1] * frac;
}

/* The grain engine shared by FX_GRAIN_CLOUD and FX_GRAIN_BEADS: writes `in` into the capture ring, spawns a new
 * grain at `rate_hz` into whichever pool slot just finished, each one centered `center_back` samples into the
 * past with a little randomized jitter on its position/size/pitch (the brief's "randomized position/size/
 * pitch"), and overlap-adds every currently active grain through a plain raised-cosine window (no LUT). */
static float fx_grain_common(fx_state_t *fx, float in, float center_back, float size_s, float rate_hz,
                              float pitch, float pitch_spread, float pos_spread_s)
{
    float out = 0.0f;
    int i;

    fx->grain_buf[fx->grain_write] = in;
    fx->grain_write = (fx->grain_write + 1) % FX_GRAIN_BUF_LEN;

    fx->grain_next_spawn -= 1.0f;
    if (fx->grain_next_spawn <= 0.0f && rate_hz > 0.01f) {
        for (i = 0; i < FX_N_GRAINS; i++) {
            fx_grain_t *g = &fx->grains[i];
            if (g->len > 0.0f && g->age < g->len) continue; /* still playing: leave it, try the next slot */
            {
                float back = center_back + (fx_randf(fx) * 2.0f - 1.0f) * pos_spread_s * 44100.0f;
                if (back < 1.0f) back = 1.0f;
                if (back > (float)(FX_GRAIN_BUF_LEN - 2)) back = (float)(FX_GRAIN_BUF_LEN - 2);
                g->pos = back;
                g->pitch = pitch + (fx_randf(fx) * 2.0f - 1.0f) * pitch_spread;
                g->len = (size_s * (0.85f + fx_randf(fx) * 0.3f)) * 44100.0f; /* +-15% random size */
                g->age = 0.0f;
            }
            break;
        }
        fx->grain_next_spawn = 44100.0f / rate_hz;
    }

    for (i = 0; i < FX_N_GRAINS; i++) {
        fx_grain_t *g = &fx->grains[i];
        float window, s;
        if (g->len <= 0.0f || g->age >= g->len) continue;
        window = 0.5f - 0.5f * fm_cosf(FM_TWO_PI * g->age / g->len); /* Hann: crossfades every grain in and out */
        s = fx_grain_read(fx, g->pos);
        out += s * window;
        g->pos -= g->pitch; /* recedes into the past at the grain's own pitch-scaled rate */
        if (g->pos < 1.0f) g->pos += (float)(FX_GRAIN_BUF_LEN - 2); /* ran off the live edge: wrap to stale
            material rather than read undefined samples -- only reachable at small POSITION + large SIZE */
        g->age += 1.0f;
    }
    return out;
}

/* Clouds-in-spirit: a frozen-buffer texture. POSITION/SIZE/DENSITY pick where in the last second of captured
 * audio grains are centered, how long each one is, and how many overlap -- a smeared, droning texture rather
 * than individual audible grains. */
static float fx_grain_cloud(fx_state_t *fx, const patch_t *p, float in)
{
    float size_s = 0.02f + p->fx_k[1] * 0.38f;                                 /* 20..400 ms */
    float density_hz = 2.0f + p->fx_k[2] * 38.0f;                              /* 2..40 Hz: overlap amount */
    float center_back = 100.0f + p->fx_k[0] * (float)(FX_GRAIN_BUF_LEN - 4000); /* near-live .. a second ago */
    float mix = p->fx_mix;
    float wet = fx_grain_common(fx, in, center_back, size_s, density_hz, 1.0f, 0.02f, size_s * 0.4f) * 0.4f;
    return in * (1.0f - mix) + wet * mix;
}

/* Beads-in-spirit: a pitched granular delay, read continuously close behind the write head rather than frozen.
 * DELAY sets how far behind; PITCH transposes each grain (Beads' signature move Clouds' texture mode doesn't
 * make); DENSITY trades grain rate for grain size, from a stuttery/glitchy feel at high density down to a
 * sparser, more percussive one at low density. Feedback (echoes re-entering the capture ring) is fixed rather
 * than a 5th knob -- a deliberate, bounded simplification, not a 4th control this alpha has room for. */
static float fx_grain_beads(fx_state_t *fx, const patch_t *p, float in)
{
    float pitch = fm_exp2f((p->fx_k[1] - 0.5f) * 2.0f);  /* 0.5x .. 2x (+-1 octave) */
    float density_hz = 3.0f + p->fx_k[2] * 27.0f;        /* 3..30 Hz */
    float size_s = 0.4f / density_hz;                    /* denser -> shorter grains: the glitch/stutter range */
    float center_back = 20.0f + p->fx_k[0] * 35000.0f;   /* ~0.5 ms .. ~790 ms behind the write head */
    float mix = p->fx_mix;
    const float feedback = 0.35f;
    float wet = fx_grain_common(fx, in + fx->grain_fb * feedback, center_back, size_s, density_hz, pitch,
                                 0.015f, size_s * 0.1f) * 0.45f;
    fx->grain_fb = wet;
    return in * (1.0f - mix) + wet * mix;
}

/* K4, always present regardless of FX_ALGORITHM: a one-knob Clouds-style reverb send, applied in series after
 * whichever algorithm just ran, as the final stage before the bus output (docs/ALPHA.md). "One-knob" means a
 * single 0..1 control jointly sweeping both wet mix and decay/room size together as it's turned up -- the
 * classic simple/foolproof one-knob-reverb pattern, not two separate parameters. Built on lib/reverb_plate.h
 * (its own instance, fx->send_reverb, independent of FX_REVERB's own) rather than a fresh port of Clouds'
 * clouds/dsp/fx/reverb.h: read it first -- it's the same Griesinger/Dattorro topology (4 allpass diffusers on
 * the input, then a loop of two cross-coupled allpass+delay tanks) reverb_plate.h already implements, the
 * difference being LFO-modulated delay-line interpolation for a slow shimmer/chorus smear. Not worth a second,
 * heavier DSP engine (a 16K-sample FxEngine, 12-bit delay format, its own LFO plumbing) for that one textural
 * difference when the existing plate reverb already gives a real, good-sounding send in the same family. */
static float fx_reverb_send(fx_state_t *fx, float send01, float in)
{
    float decay, damping, l, r, wet;
    if (send01 <= 0.001f) return in; /* bypassed: no DSP cost when the send is fully off */
    decay = 0.3f + send01 * 0.65f;   /* room grows with the same knob that raises the mix */
    damping = 0.35f;
    reverb_plate_set_decay(&fx->send_reverb, decay);
    reverb_plate_set_damping(&fx->send_reverb, damping);
    reverb_plate_process(&fx->send_reverb, in, &l, &r);
    wet = (l + r) * 0.5f * 6.0f; /* reverb_plate.h's own headroom: see its process() note on output level */
    return in * (1.0f - send01) + wet * send01;
}

float fx_process(fx_state_t *fx, const patch_t *p, float in, float sample_rate)
{
    float out;
    (void)sample_rate;
    switch (p->fx_algo) {
    case FX_DELAY: out = fx_delay(fx, p, in); break;
    case FX_REVERB: out = fx_reverb(fx, p, in); break;
    case FX_GRAIN_CLOUD: out = fx_grain_cloud(fx, p, in); break;
    case FX_GRAIN_BEADS: out = fx_grain_beads(fx, p, in); break;
    default: out = fx_clip(p, in); break;
    }
    return fx_reverb_send(fx, p->fx_k[3], out);
}
