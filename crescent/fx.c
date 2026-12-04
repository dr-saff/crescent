/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 the Crescent project */
#include "fx.h"
#include "fastmath.h"

void fx_init(fx_state_t *fx)
{
    int i, j;
    clouds_reverb_init(&fx->reverb);

    for (j = 0; j < FX_GRAIN_BUF_LEN; j++) fx->grain_buf[j] = 0;
    fx->grain_write = 0;
    for (i = 0; i < FX_N_GRAINS; i++) fx->grains[i].len = 0.0f;
    fx->grain_next_spawn = 0.0f;
    fx->grain_rng = 0x6752414Eu; /* "GRAN", any nonzero seed */
    fx->grain_fb = 0.0f;
    fx->bd_back = 44100.0f;
    fx->pp_back = 22050.0f; fx->pp_write = 0; fx->pp_lp[0] = fx->pp_lp[1] = 0.0f;
    fx->rv_lc[0] = fx->rv_lc[1] = 0.0f; fx->last_algo = 0;
    fx->grain_gain = 1.0f;
    for (j = 0; j < FX_DIFF_LEN; j++) fx->diff_buf[j] = 0;
    for (i = 0; i < 4; i++) fx->diff_pos[i] = 0;
    fx->env_in = 0.0f;
    fx->env_wet = 0.0f;
    fx->grain_spawn_count = 0;
    fx->last_grain = 0;
    fx->dist_hp1 = 0.0f;
    fx->dist_hp2 = 0.0f;
    fx->dist_lp = 0.0f;
    fx->crush_phase = 0.0f;
    fx->crush_hold = 0.0f;
}

/* Dreadbox Typhon / Sinevibes FX1-inspired Distortion & Bit Crush suite:
 *   0 S-CURVE   : smooth hyperbolic soft-saturation (default, backwards-compatible with old CLIP)
 *   1 HARD CLIP : sharp brickwall clipping
 *   2 FOLDBACK  : continuous multi-stage triangle wavefolder
 *   3 TRI CLIP  : piecewise triangular peak reflection back toward zero (hollow, reedy PWM-like bite)
 *   4 SHRED     : aggressive sawtooth-wrap wave-tearing distortion (even+odd jagged harmonics)
 *   5 BITCRUSH  : sample-rate decimation (K1 RATE) + bit-depth quantization (K3 BITS) */
float fx_crush_rate_hz(float k0)
{
    if (k0 < 0.01f) return 44100.0f;
    return 44100.0f * fm_exp2f(-k0 * 7.1f); /* 44.1 kHz down to ~322 Hz */
}

float fx_crush_bits(float k2)
{
    if (k2 < 0.01f) return 16.0f;
    return 16.0f * fm_exp2f(-k2 * 3.4f); /* 16b -> ~9b @25% -> ~5b @50% -> ~2.7b @75% -> 1.5b @100% */
}

/* Bipolar tone filter: < 0.45 post-LPF (420 Hz .. 17.7 kHz), 0.45..0.55 flat bypass, > 0.55 pre-HPF (30 Hz .. 2.7 kHz) */
float fx_dist_tone_hz(float tone, int *is_hp)
{
    if (tone < 0.45f) {
        if (is_hp) *is_hp = 0;
        return 420.0f * fm_exp2f((tone / 0.45f) * 5.4f);
    }
    if (tone > 0.55f) {
        if (is_hp) *is_hp = 1;
        return 30.0f * fm_exp2f(((tone - 0.55f) / 0.45f) * 6.5f);
    }
    if (is_hp) *is_hp = 0;
    return 0.0f;
}

float fx_dist_shape(uint8_t dist_type, float x, float k0, float k2)
{
    switch (dist_type) {
    case DIST_HARD: {
        float drive = 1.0f + k0 * 18.0f;
        return fm_clampf(x * drive, -1.0f, 1.0f);
    }
    case DIST_FOLD: {
        /* Continuous symmetric triangle wavefolder: unity slope inside [-1, 1], clean folds beyond */
        float v = x * (1.0f + k0 * 9.0f);
        float t = (v + 1.0f) * 0.25f;
        t -= fm_floorf(t);
        return 1.0f - 4.0f * fm_fabsf(t - 0.5f);
    }
    case DIST_TRI: {
        /* Triangle clipping: linear to +-1, reflects linearly back to 0 across 1..2, clamps at 0 beyond */
        float v = x * (1.0f + k0 * 11.0f);
        float av = fm_fabsf(v);
        if (av <= 1.0f) return v;
        if (av < 2.0f) return v > 0.0f ? (2.0f - av) : (av - 2.0f);
        return 0.0f;
    }
    case DIST_SHRED: {
        /* Sinevibes-inspired jagged sawtooth-wrap wave shredder (clean at 0, violent teeth past 0.65) */
        float v = x * (1.0f + k0 * 16.0f);
        float av = fm_fabsf(v);
        if (av <= 0.65f) return v;
        {
            float w = v * 0.5f + 0.5f;
            float saw = 2.0f * (w - fm_floorf(w)) - 1.0f;
            float blend = fm_clampf((av - 0.65f) * 1.4f, 0.0f, 1.0f);
            return fm_tanhf(v) * (1.0f - 0.72f * blend) + saw * (0.72f * blend);
        }
    }
    case DIST_CRUSH: {
        if (k2 < 0.01f) return fm_clampf(x, -1.0f, 1.0f);
        {
            float levels = fm_exp2f(fx_crush_bits(k2) - 1.0f);
            return fm_clampf(fm_floorf(x * levels + 0.5f) / levels, -1.0f, 1.0f);
        }
    }
    default: { /* DIST_SCURVE */
        float drive = 1.0f + k0 * 15.0f;
        return fm_tanhf(x * drive);
    }
    }
}

int fx_dist_overdriven(uint8_t dist_type, float x, float k0, float k2)
{
    float ax = fm_fabsf(x);
    switch (dist_type) {
    case DIST_HARD:  return ax * (1.0f + k0 * 18.0f) >= 0.98f;
    case DIST_FOLD:  return ax * (1.0f + k0 * 9.0f) > 1.0f;
    case DIST_TRI:   return ax * (1.0f + k0 * 11.0f) > 1.0f;
    case DIST_SHRED: return ax * (1.0f + k0 * 16.0f) > 0.65f;
    case DIST_CRUSH: return k0 >= 0.02f || k2 >= 0.02f;
    default:         return ax * (1.0f + k0 * 15.0f) > 1.15f;
    }
}

static float fx_distort(fx_state_t *fx, const patch_t *p, float in)
{
    uint8_t dt = p->fx_dist_type < N_DIST ? p->fx_dist_type : DIST_SCURVE;
    float tone = (dt == DIST_CRUSH) ? p->fx_k[3] : p->fx_k[2];
    int is_hp = 0;
    float fc = fx_dist_tone_hz(tone, &is_hp);
    float x = in, wet;
    float level = p->fx_k[1];
    float mix = p->fx_mix;

    /* Pre-distortion 2-pole HPF (Typhon FX1 style) when TONE > 55% */
    if (is_hp && fc > 0.0f) {
        float a = fc / (fc + 7018.7f); /* 44100 / (2*pi) */
        fx->dist_hp1 += a * (x - fx->dist_hp1);
        x -= fx->dist_hp1;
        fx->dist_hp2 += a * (x - fx->dist_hp2);
        x -= fx->dist_hp2;
    }

    if (dt == DIST_CRUSH) {
        float step = p->fx_k[0] < 0.01f ? 1.0f : (fx_crush_rate_hz(p->fx_k[0]) * (1.0f / 44100.0f));
        fx->crush_phase += step;
        if (fx->crush_phase >= 1.0f) {
            fx->crush_phase -= 1.0f;
            if (fx->crush_phase >= 1.0f) fx->crush_phase = 0.0f;
            fx->crush_hold = fx_dist_shape(DIST_CRUSH, x, p->fx_k[0], p->fx_k[2]);
        }
        wet = fx->crush_hold;
    } else {
        wet = fx_dist_shape(dt, x, p->fx_k[0], p->fx_k[2]);
    }

    /* Post-distortion 1-pole LPF when TONE < 45% */
    if (!is_hp && fc > 0.0f) {
        float a = fc / (fc + 7018.7f);
        fx->dist_lp += a * (wet - fx->dist_lp);
        wet = fx->dist_lp;
    }

    return in * (1.0f - mix) + wet * level * mix;
}

/* One mono sample through the shared Clouds reverb (stereo inside; its two tank outputs averaged back to mono,
 * as this chain is mono after the voices). Clouds crossfades dry to wet itself by `amount`. */

/* FX_REVERB, Clouds' reverb with its controls laid out on the knobs: K1 DECAY -> time (Clouds' own one-knob range,
 * 0.35..0.98), K2 DAMPING -> its in-loop low-pass (Clouds' feedback-driven 0.6..0.97, reversed: more damping is
 * darker), SELECT's MIX -> amount. send01 is K4's always-on send (fx_reverb_send below), folded into this one
 * pass's time rather than a second pass of the same instance. */
static float fx_reverb(fx_state_t *fx, const patch_t *p, float in, float send01, float *r_out)
{
    /* K1 DECAY, K2 HI DAMP (the loop's low-pass), K3 LO DAMP (a low cut on the tail, 10 Hz .. 1.3 kHz), K4 WIDTH
     * (the tail's side: 0 mono, 50 % as it comes, 100 % twice as wide); fully wet out of Clouds, mixed here */
    float time = fm_clampf(0.35f + 0.63f * p->fx_k[0] + send01 * 0.2f, 0.0f, 0.98f);
    float lp = 0.97f - 0.37f * p->fx_k[1];
    float fc = 10.0f * fm_exp2f(7.0f * fm_clampf(p->fx_k[2], 0.0f, 1.0f));
    float c = fm_clampf(FM_TWO_PI * fc / 44100.0f, 0.0f, 1.0f), w = 2.0f * fm_clampf(p->fx_k[3], 0.0f, 1.0f);
    float l = in, r = in, m, sd, mix = p->fx_mix;
    clouds_reverb_set(&fx->reverb, 1.0f, time, 0.7f, lp, 0.4f); /* 2x Clouds' 0.2: fully wet matches dry's level */
    clouds_reverb_process(&fx->reverb, &l, &r);
    fx->rv_lc[0] += c * (l - fx->rv_lc[0]); l -= fx->rv_lc[0];
    fx->rv_lc[1] += c * (r - fx->rv_lc[1]); r -= fx->rv_lc[1];
    m = 0.5f * (l + r); sd = 0.5f * (l - r) * w;
    l = m + sd; r = m - sd;
    *r_out = in + (r - in) * mix;
    return in + (l - in) * mix;
}

/* ------------------------------------------------------------------------------- ping-pong delay --- */
/* Two delay lines in grain_buf's halves (0.9 s each), each feeding the other: an echo crosses sides every repeat.
 * K1 TIME (a note value at the tempo), K2 FEEDBACK, K3 TONE (a low-pass in the loop), K4 WIDTH (0: the input into
 * both lines, a plain delay; 100 %: into the left only, the echoes bouncing). SELECT's MIX, as every FX. */
#define FX_PP_LEN (FX_GRAIN_BUF_LEN / 2)
const char *const FX_PP_TIME_NAMES[FX_PP_N_TIMES] = {"1/32", "1/16T", "1/16", "1/8T", "1/16D", "1/8", "1/4T",
                                                     "1/8D", "1/4", "1/4D", "1/2"};
static const float FX_PP_QN[FX_PP_N_TIMES] = {0.125f, 0.16667f, 0.25f, 0.33333f, 0.375f, 0.5f, 0.66667f, 0.75f,
                                              1.0f, 1.5f, 2.0f};
int fx_pp_time_idx(float k1)
{
    int i = (int)(fm_clampf(k1, 0.0f, 1.0f) * (float)(FX_PP_N_TIMES - 1) + 0.5f);
    return i < 0 ? 0 : (i >= FX_PP_N_TIMES ? FX_PP_N_TIMES - 1 : i);
}
float fx_pp_time_s(float k1, float bpm)
{
    float t = FX_PP_QN[fx_pp_time_idx(k1)] * 60.0f / (bpm > 20.0f ? bpm : 20.0f);
    return fm_clampf(t, 0.002f, (float)(FX_PP_LEN - 4) / 44100.0f);
}
static float fx_pp_read(const int16_t *buf, uint32_t write, float back)
{
    float pos = (float)write - back, frac;
    int32_t i0, i1;
    if (pos < 0.0f) pos += (float)FX_PP_LEN;
    i0 = (int32_t)pos;
    if (i0 >= FX_PP_LEN) i0 -= FX_PP_LEN;
    frac = pos - (float)i0;
    if (frac < 0.0f || frac >= 1.0f) frac = 0.0f;
    i1 = i0 + 1 == FX_PP_LEN ? 0 : i0 + 1;
    return ((float)buf[i0] * (1.0f - frac) + (float)buf[i1] * frac) * (1.0f / 32767.0f);
}
static int16_t fx_pp_sat(float x)
{
    x = fm_clampf(x, -3.0f, 3.0f);
    x = x * (27.0f + x * x) / (27.0f + 9.0f * x * x); /* tanh, near enough */
    return (int16_t)(x * 32767.0f);
}
static float fx_pingpong(fx_state_t *fx, const patch_t *p, float in, float *r_out, float *wet_aud)
{
    int16_t *bl = fx->grain_buf, *br = fx->grain_buf + FX_PP_LEN;
    float target = fx_pp_time_s(p->fx_k[0], p->tempo_bpm) * 44100.0f;
    float fb = 0.95f * fm_clampf(p->fx_k[1], 0.0f, 1.0f);
    float tone = fm_clampf(p->fx_k[2], 0.0f, 1.0f), c = 0.06f + 0.94f * tone * tone;
    float width = fm_clampf(p->fx_k[3], 0.0f, 1.0f), mix = p->fx_mix;
    float dl, dr;
    fx->pp_back += (target - fx->pp_back) * 0.0004f; /* a new time glides there (no click), as a tape would */
    dl = fx_pp_read(bl, fx->pp_write, fx->pp_back);
    dr = fx_pp_read(br, fx->pp_write, fx->pp_back);
    fx->pp_lp[0] += c * (dl - fx->pp_lp[0]);
    fx->pp_lp[1] += c * (dr - fx->pp_lp[1]);
    bl[fx->pp_write] = fx_pp_sat(in * (0.5f + 0.5f * width) + fb * fx->pp_lp[1]);
    br[fx->pp_write] = fx_pp_sat(in * (0.5f - 0.5f * width) + fb * fx->pp_lp[0]);
    if (++fx->pp_write >= FX_PP_LEN) fx->pp_write = 0;
    *wet_aud = fm_fabsf(fx->pp_lp[0]) + fm_fabsf(fx->pp_lp[1]);
    *r_out = in + (fx->pp_lp[1] - in) * mix;
    return in + (fx->pp_lp[0] - in) * mix;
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
    return ((float)fx->grain_buf[i0] * (1.0f - frac) + (float)fx->grain_buf[i1] * frac) * (1.0f / 32767.0f);
}

/* One sample into the 16-bit ring, soft-limited (feedback can push past full scale) */
static void fx_grain_write(fx_state_t *fx, float in)
{
    float x = fm_clampf(in, -3.0f, 3.0f);
    x = x * (27.0f + x * x) / (27.0f + 9.0f * x * x); /* tanh, near enough, to +-1 at +-3 */
    fx->grain_buf[fx->grain_write] = (int16_t)(x * 32767.0f);
    if (++fx->grain_write >= FX_GRAIN_BUF_LEN) fx->grain_write = 0;
}

/* The grain engine shared by Cloudy Granular (FX_GRAIN_CLOUD) and Beady (FX_GRAIN_BEADS): writes `in` into the
 * capture ring (unless frozen), spawns a new grain at `rate_hz` into whichever pool slot just finished, each one
 * centered `center_back` samples into the past with randomized jitter, and overlap-adds through a Hann window. */
static float fx_grain_common(fx_state_t *fx, float in, float center_back, float size_s, float rate_hz,
                              float pitch, float pitch_spread, float pos_spread_s, int random_rate, float edge,
                              int freeze)
{
    float out = 0.0f, wsum = 0.0f;
    int i;

    if (!freeze) fx_grain_write(fx, in);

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
                if (g->pitch < 0.125f) g->pitch = 0.125f;
                g->len = (size_s * (0.85f + fx_randf(fx) * 0.3f)) * 44100.0f; /* +-15% random size */
                g->age = 0.0f;
                g->wc = 1.0f; g->ws = 0.0f;
                g->rc = fm_cosf(FM_TWO_PI / g->len); g->rs = fm_sinf(FM_TWO_PI / g->len);
                fx->last_grain = (uint8_t)i;
                fx->grain_spawn_count++;
            }
            break;
        }
        fx->grain_next_spawn = 44100.0f / rate_hz;
        if (random_rate) fx->grain_next_spawn *= 2.0f * fx_randf(fx); /* the same mean rate, at random times */
    }

    for (i = 0; i < FX_N_GRAINS; i++) {
        fx_grain_t *g = &fx->grains[i];
        float window, s;
        if (g->len <= 0.0f || g->age >= g->len) continue;
        window = 0.5f - 0.5f * g->wc; /* Hann: crossfades every grain in and out */
        if (edge > 1.0f) { window *= edge; if (window > 1.0f) window = 1.0f; } /* CLOUDY TEXTURE: steeper, flat-topped */
        wsum += window;
        {   /* the phasor one step on: 4 multiplies instead of a cosine and a division */
            float c = g->wc * g->rc - g->ws * g->rs;
            g->ws = g->ws * g->rc + g->wc * g->rs;
            g->wc = c;
        }
        s = fx_grain_read(fx, g->pos);
        out += s * window;
        /* pos is distance behind write head: when live, head advances +1/sample; when frozen, head stays put. */
        g->pos += (freeze ? 0.0f : 1.0f) - g->pitch;
        if (g->pos < 1.0f) g->pos += (float)(FX_GRAIN_BUF_LEN - 2);
        else if (g->pos > (float)(FX_GRAIN_BUF_LEN - 2)) g->pos -= (float)(FX_GRAIN_BUF_LEN - 2);
        g->age += 1.0f;
    }
    {   /* overlapping grains add up: level them by 1/sqrt(the windows' sum), eased (no zipper as grains come and go) */
        float target = wsum > 1.0f ? 1.0f / fm_sqrtf(wsum) : 1.0f;
        fx->grain_gain += (target - fx->grain_gain) * 0.001f;
    }
    return out * fx->grain_gain;
}

/* Cloudy's diffuser (TEXTURE's top quarter smears the grains into a wash): four allpasses end to end, 16-bit. */
static const uint16_t DIFF_LEN[4] = {113, 162, 241, 399};
static float fx_diffuse(fx_state_t *fx, float x)
{
    int16_t *buf = fx->diff_buf;
    int k;
    for (k = 0; k < 4; k++) {
        uint32_t pos = fx->diff_pos[k];
        float d = (float)buf[pos] * (1.0f / 32767.0f), w = x + 0.625f * d;
        w = fm_clampf(w, -1.0f, 1.0f);
        buf[pos] = (int16_t)(w * 32767.0f);
        x = d - 0.625f * w;
        if (++pos >= DIFF_LEN[k]) pos = 0;
        fx->diff_pos[k] = (uint16_t)pos;
        buf += DIFF_LEN[k];
    }
    return x;
}

/* Cloudy Granular: K1 POSITION, K2 SIZE, K3 DENSITY (bipolar), K4 TEXTURE (window shape + diffuser), ALGORITHM PITCH,
 * OCT- + OCT+ FREEZE. */
float fx_cloud_size_s(float k2) { return 0.02f * fm_exp2f(k2 * 6.4f); }         /* 20 ms .. ~1.7 s */
float fx_density_hz(float k3)
{
    float d = fm_fabsf(k3 - 0.5f) * 2.0f;
    if (d < 0.04f) return 0.0f;
    return 0.5f * fm_exp2f((d - 0.04f) / 0.96f * 8.0f);                       /* 0.5 .. 128 Hz */
}

static float fx_grain_cloud(fx_state_t *fx, const patch_t *p, float in, float *wet_aud)
{
    float size_s = fx_cloud_size_s(p->fx_k[1]);
    float center_back = 100.0f + p->fx_k[0] * (float)(FX_GRAIN_BUF_LEN - 4000); /* near-live .. ~1.7 s ago */
    float tex = p->fx_k[3], mix = p->fx_mix, wet;
    float pitch = p->fx_pitch == 0 ? 1.0f : fm_exp2f((float)p->fx_pitch * (1.0f / 12.0f));
    float edge = tex < 0.75f ? 1.0f + (1.0f - tex / 0.75f) * 15.0f : 1.0f;
    if (center_back > (float)(FX_GRAIN_BUF_LEN - 4)) center_back = (float)(FX_GRAIN_BUF_LEN - 4);
    wet = fx_grain_common(fx, in, center_back, size_s, fx_density_hz(p->fx_k[2]), pitch, 0.02f * pitch,
                          size_s * 0.4f, p->fx_k[2] > 0.5f, edge, p->fx_freeze) * 0.7f;
    if (tex > 0.75f) {
        float dmix = (tex - 0.75f) * 4.0f;
        wet += (fx_diffuse(fx, wet) - wet) * dmix;
    }
    *wet_aud = wet * mix;
    return in * (1.0f - mix) + *wet_aud;
}

/* Beady: K1 TIME, K2 SIZE (fully clockwise = delay mode), K3 DENSITY (bipolar), K4 FEEDBACK, ALGORITHM PITCH,
 * OCT- + OCT+ FREEZE. */
float fx_beads_time_s(float k1) { return 0.01f * fm_exp2f(k1 * 7.45f); }        /* 10 ms .. ~1.75 s; noon ~130 ms */
float fx_beads_size_s(float k2) { return 0.03f * fm_exp2f(k2 / FX_BEADS_DELAY_K * 5.8f); } /* 30 ms .. ~1.67 s */

static float fx_grain_beads(fx_state_t *fx, const patch_t *p, float in, float *wet_aud)
{
    float back = fx_beads_time_s(p->fx_k[0]) * 44100.0f, mix = p->fx_mix, wet;
    float pitch = p->fx_pitch == 0 ? 1.0f : fm_exp2f((float)p->fx_pitch * (1.0f / 12.0f));
    if (back > (float)(FX_GRAIN_BUF_LEN - 4)) back = (float)(FX_GRAIN_BUF_LEN - 4);
    if (p->fx_k[1] >= FX_BEADS_DELAY_K) { /* delay mode */
        fx->bd_back += (back - fx->bd_back) * 0.0002f;
        wet = fx_grain_read(fx, fx->bd_back);
        if (!p->fx_freeze) fx_grain_write(fx, in + wet * p->fx_k[3]);
    } else {
        fx->bd_back = back;
        wet = fx_grain_common(fx, in + fx->grain_fb * p->fx_k[3], back, fx_beads_size_s(p->fx_k[1]),
                              fx_density_hz(p->fx_k[2]), pitch, 0.0f, 0.0f, p->fx_k[2] > 0.5f, 1.0f,
                              p->fx_freeze) * 0.7f;
        fx->grain_fb = wet;
    }
    *wet_aud = wet * mix;
    return in * (1.0f - mix) + *wet_aud;
}

/* Cloudy Stretch / Looping Delay / Spectral (lib/cloudy_fx.h, aliased inside fx->grain_buf: 0 extra SRAM). */
static float fx_cloudy_wrapped(fx_state_t *fx, const patch_t *p, int mode, float in, float *out_r, float *wet_aud)
{
    cloudy_params_t cp;
    float wl = 0.0f, wr = 0.0f, mix = p->fx_mix;
    cp.position = p->fx_k[0];
    cp.size = p->fx_k[1];
    cp.k3 = p->fx_k[2];
    cp.texture = p->fx_k[3];
    cp.pitch_st = (float)p->fx_pitch;
    cp.freeze = p->fx_freeze;
    cp.mode = (uint8_t)mode;
    cloudy_fx_process(fx->grain_buf, &cp, in, &wl, &wr);
    *wet_aud = 0.5f * (fm_fabsf(wl) + fm_fabsf(wr)) * mix;
    *out_r = in * (1.0f - mix) + wr * mix;
    return in * (1.0f - mix) + wl * mix;
}

/* HOME K4: the one-knob Cloudy reverb send, applied in series after whichever FX algorithm just ran. */
static void fx_reverb_send(fx_state_t *fx, float send01, float *l, float *r)
{
    if (send01 <= 0.001f) return; /* bypassed: no DSP cost when the send is fully off */
    clouds_reverb_set(&fx->reverb, send01 * 0.54f, 0.35f + 0.63f * send01, 0.7f, 0.785f, 0.2f);
    clouds_reverb_process(&fx->reverb, l, r);
}

static inline void fx_env_step(float *env, float mag, float atk, float rel)
{
    float e = *env + (mag - *env) * (mag > *env ? atk : rel);
    if (e < 1e-5f) e = 0.0f;
    *env = e;
}

float fx_process(fx_state_t *fx, const patch_t *p, float in, float sample_rate, float *out_r)
{
    float out, r, wet_aud = 0.0f, ai = fm_fabsf(in);
    (void)sample_rate;
    if (p->fx_algo != fx->last_algo) { /* the ring/workspace is shared: re-init cleanly on mode change */
        if (p->fx_algo == FX_CLOUDY_STRETCH)
            cloudy_fx_init(fx->grain_buf, sizeof(fx->grain_buf), CLOUDY_MODE_STRETCH);
        else if (p->fx_algo == FX_CLOUDY_LOOP)
            cloudy_fx_init(fx->grain_buf, sizeof(fx->grain_buf), CLOUDY_MODE_LOOP);
        else if (p->fx_algo == FX_CLOUDY_SPECTRAL)
            cloudy_fx_init(fx->grain_buf, sizeof(fx->grain_buf), CLOUDY_MODE_SPECTRAL);
        else {
            uint32_t j;
            for (j = 0; j < FX_GRAIN_BUF_LEN; j++) fx->grain_buf[j] = 0;
            for (j = 0; j < FX_N_GRAINS; j++) fx->grains[j].len = 0.0f;
            fx->grain_fb = 0.0f;
            fx->pp_back = fx_pp_time_s(p->fx_k[0], p->tempo_bpm) * 44100.0f;
            fx->pp_lp[0] = fx->pp_lp[1] = 0.0f;
        }
        fx->last_algo = p->fx_algo;
    }
    fx_env_step(&fx->env_in, ai, 0.015f, 0.00022f);
    switch (p->fx_algo) {
    case FX_REVERB:
        out = fx_reverb(fx, p, in, p->reverb_send, out_r); /* HOME's reverb send folded into this one pass */
        fx_env_step(&fx->env_wet, 0.5f * (fm_fabsf(out) + fm_fabsf(*out_r)), 0.012f, 0.00010f);
        return out;
    case FX_GRAIN_CLOUD:
        out = fx_grain_cloud(fx, p, in, &wet_aud);
        r = out;
        fx_env_step(&fx->env_wet, fm_fabsf(wet_aud), 0.014f, 0.00016f);
        break;
    case FX_CLOUDY_STRETCH:
        out = fx_cloudy_wrapped(fx, p, CLOUDY_MODE_STRETCH, in, &r, &wet_aud);
        fx_env_step(&fx->env_wet, wet_aud, 0.014f, 0.00014f);
        break;
    case FX_CLOUDY_LOOP:
        out = fx_cloudy_wrapped(fx, p, CLOUDY_MODE_LOOP, in, &r, &wet_aud);
        fx_env_step(&fx->env_wet, wet_aud, 0.014f, 0.00014f);
        break;
    case FX_CLOUDY_SPECTRAL:
        out = fx_cloudy_wrapped(fx, p, CLOUDY_MODE_SPECTRAL, in, &r, &wet_aud);
        fx_env_step(&fx->env_wet, wet_aud, 0.014f, 0.00012f);
        break;
    case FX_GRAIN_BEADS:
        out = fx_grain_beads(fx, p, in, &wet_aud);
        r = out;
        fx_env_step(&fx->env_wet, fm_fabsf(wet_aud), 0.014f, 0.00016f);
        break;
    case FX_PINGPONG:
        out = fx_pingpong(fx, p, in, &r, &wet_aud);
        fx_env_step(&fx->env_wet, wet_aud, 0.014f, 0.00012f);
        break;
    default:
        out = fx_distort(fx, p, in);
        r = out;
        fx_env_step(&fx->env_wet, fm_fabsf(out), 0.014f, 0.00018f);
        break;
    }
    fx_reverb_send(fx, p->reverb_send, &out, &r); /* HOME's reverb, after every algorithm */
    *out_r = r;
    return out;
}
