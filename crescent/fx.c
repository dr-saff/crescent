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
}

static float fx_clip(const patch_t *p, float in)
{
    float drive = 1.0f + p->fx_k[0] * 15.0f;
    float level = p->fx_k[1];
    return fm_tanhf(in * drive) * level;
}

static float fx_delay(fx_state_t *fx, const patch_t *p, float in)
{
    float time_s = 0.01f + p->fx_k[0] * 0.99f; /* 10..1000 ms */
    float feedback = p->fx_k[1] * 0.95f;
    float tone_cutoff = 500.0f + p->fx_k[2] * 7500.0f;
    float mix = p->fx_k[3];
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
    float mix = p->fx_k[3];
    float l, r, wet;
    reverb_plate_set_decay(&fx->reverb, p->fx_k[0]);
    reverb_plate_set_damping(&fx->reverb, p->fx_k[1]);
    reverb_plate_process(&fx->reverb, in, &l, &r);
    wet = (l + r) * 0.5f * 6.0f; /* reverb_plate.h's own headroom: see its process() note on output level */
    return in * (1.0f - mix) + wet * mix;
}

float fx_process(fx_state_t *fx, const patch_t *p, float in, float sample_rate)
{
    (void)sample_rate;
    switch (p->fx_algo) {
    case FX_DELAY: return fx_delay(fx, p, in);
    case FX_REVERB: return fx_reverb(fx, p, in);
    default: return fx_clip(p, in);
    }
}
