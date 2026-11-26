/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 the Crescent project */
#include "fx.h"
#include "fastmath.h"

void fx_init(fx_state_t *fx)
{
    int i, j;
    clouds_reverb_init(&fx->reverb);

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

/* One mono sample through the shared Clouds reverb (stereo inside; its two tank outputs averaged back to mono,
 * as this chain is mono after the voices). Clouds crossfades dry to wet itself by `amount`. */
static float fx_clouds(fx_state_t *fx, float in)
{
    float l = in, r = in;
    clouds_reverb_process(&fx->reverb, &l, &r);
    return (l + r) * 0.5f;
}

/* FX_REVERB, Clouds' reverb with its controls laid out on the knobs: K1 DECAY -> time (Clouds' own one-knob range,
 * 0.35..0.98), K2 DAMPING -> its in-loop low-pass (Clouds' feedback-driven 0.6..0.97, reversed: more damping is
 * darker), SELECT's MIX -> amount. send01 is K4's always-on send (fx_reverb_send below), folded into this one
 * pass's time rather than a second pass of the same instance. */
static float fx_reverb(fx_state_t *fx, const patch_t *p, float in, float send01)
{
    float time = fm_clampf(0.35f + 0.63f * p->fx_k[0] + send01 * 0.2f, 0.0f, 0.98f);
    float lp = 0.97f - 0.37f * p->fx_k[1];
    clouds_reverb_set(&fx->reverb, p->fx_mix, time, 0.7f, lp, 0.4f); /* 2x Clouds' 0.2: fully wet matches dry's level */
    return fx_clouds(fx, in);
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
    if (read_pos < 0.0f) read_pos += (float)FX_GRAIN_BUF_LEN; /* back < FX_GRAIN_BUF_LEN: one wrap at most */
    i0 = (int32_t)read_pos;
    if (i0 >= FX_GRAIN_BUF_LEN) i0 -= FX_GRAIN_BUF_LEN;
    frac = read_pos - (float)i0;
    if (frac < 0.0f || frac >= 1.0f) frac = 0.0f; /* (only after the wrap just above, at the very edge) */
    i1 = i0 + 1;
    if (i1 == FX_GRAIN_BUF_LEN) i1 = 0; /* not %: an integer division per read, 8 grains a sample */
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
    if (++fx->grain_write >= FX_GRAIN_BUF_LEN) fx->grain_write = 0;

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
                g->wc = 1.0f; g->ws = 0.0f;
                g->rc = fm_cosf(FM_TWO_PI / g->len); g->rs = fm_sinf(FM_TWO_PI / g->len);
            }
            break;
        }
        fx->grain_next_spawn = 44100.0f / rate_hz;
    }

    for (i = 0; i < FX_N_GRAINS; i++) {
        fx_grain_t *g = &fx->grains[i];
        float window, s;
        if (g->len <= 0.0f || g->age >= g->len) continue;
        window = 0.5f - 0.5f * g->wc; /* Hann: crossfades every grain in and out */
        {   /* the phasor one step on: 4 multiplies instead of a cosine and a division */
            float c = g->wc * g->rc - g->ws * g->rs;
            g->ws = g->ws * g->rc + g->wc * g->rs;
            g->wc = c;
        }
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
    float center_back = 100.0f + p->fx_k[0] * (float)(FX_GRAIN_BUF_LEN - 4000); /* near-live .. ~0.9 s ago */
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

/* K4, always present regardless of FX_ALGORITHM: the one-knob reverb send of Mutable Instruments Clouds, applied
 * in series after whichever algorithm just ran. The knob maps exactly as Clouds' own REVERB knob does
 * (clouds/dsp/granular_processor.cc: amount = r * 0.54, time = 0.35 + 0.63 * r, diffusion 0.7, input gain 0.2),
 * the lp at Clouds' value for a mid FEEDBACK (0.6 + 0.37 * 0.5): the mapping VCV Rack's Clouds also plays. */
static float fx_reverb_send(fx_state_t *fx, float send01, float in)
{
    if (send01 <= 0.001f) return in; /* bypassed: no DSP cost when the send is fully off */
    clouds_reverb_set(&fx->reverb, send01 * 0.54f, 0.35f + 0.63f * send01, 0.7f, 0.785f, 0.2f);
    return fx_clouds(fx, in);
}

float fx_process(fx_state_t *fx, const patch_t *p, float in, float sample_rate)
{
    float out;
    (void)sample_rate;
    switch (p->fx_algo) {
    case FX_REVERB: return fx_reverb(fx, p, in, p->fx_k[3]); /* K4 folded into this one pass, not a second */
    case FX_GRAIN_CLOUD: out = fx_grain_cloud(fx, p, in); break;
    case FX_GRAIN_BEADS: out = fx_grain_beads(fx, p, in); break;
    default: out = fx_clip(p, in); break;
    }
    return fx_reverb_send(fx, p->fx_k[3], out);
}
