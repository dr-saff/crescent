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

static float fx_distort(fx_state_t *fx, uint8_t dt, float k0, float level, float k2, float mix,
                        int is_hp, float tone_a, float crush_step, float crush_levels, float in)
{
    float x = in, wet;

    /* Pre-distortion 2-pole HPF (Typhon FX1 style) when TONE > 55% */
    if (is_hp && tone_a > 0.0f) {
        fx->dist_hp1 += tone_a * (x - fx->dist_hp1);
        x -= fx->dist_hp1;
        fx->dist_hp2 += tone_a * (x - fx->dist_hp2);
        x -= fx->dist_hp2;
    }

    if (dt == DIST_CRUSH) {
        fx->crush_phase += crush_step;
        if (fx->crush_phase >= 1.0f) {
            fx->crush_phase -= 1.0f;
            if (fx->crush_phase >= 1.0f) fx->crush_phase = 0.0f;
            if (crush_levels <= 0.0f) fx->crush_hold = fm_clampf(x, -1.0f, 1.0f);
            else fx->crush_hold = fm_clampf(fm_floorf(x * crush_levels + 0.5f) / crush_levels, -1.0f, 1.0f);
        }
        wet = fx->crush_hold;
    } else {
        wet = fx_dist_shape(dt, x, k0, k2);
    }

    /* Post-distortion 1-pole LPF when TONE < 45% */
    if (!is_hp && tone_a > 0.0f) {
        fx->dist_lp += tone_a * (wet - fx->dist_lp);
        wet = fx->dist_lp;
    }

    return in * (1.0f - mix) + wet * level * mix;
}

/* Global Clouds reverb now runs in fx_home_reverb_block() below (controlled on HOME). */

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
static float fx_pingpong(fx_state_t *fx, float target, float fb, float c, float width, float mix,
                         float in, float *r_out, float *wet_aud)
{
    int16_t *bl = fx->grain_buf, *br = fx->grain_buf + FX_PP_LEN;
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

static float fx_grain_cloud(fx_state_t *fx, float k0, float k2, float tex, float mix, uint8_t freeze,
                            float size_s, float rate_hz, float pitch, float in, float *wet_aud)
{
    float center_back = 100.0f + k0 * (float)(FX_GRAIN_BUF_LEN - 4000); /* near-live .. ~1.7 s ago */
    float wet;
    float edge = tex < 0.75f ? 1.0f + (1.0f - tex * (1.0f / 0.75f)) * 15.0f : 1.0f;
    if (center_back > (float)(FX_GRAIN_BUF_LEN - 4)) center_back = (float)(FX_GRAIN_BUF_LEN - 4);
    wet = fx_grain_common(fx, in, center_back, size_s, rate_hz, pitch, 0.02f * pitch,
                          size_s * 0.4f, k2 > 0.5f, edge, freeze) * 0.7f;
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

static float fx_grain_beads(fx_state_t *fx, float k1, float k2, float k3, float mix, uint8_t freeze,
                            float back, float size_s, float rate_hz, float pitch, float in, float *wet_aud)
{
    float wet;
    if (back > (float)(FX_GRAIN_BUF_LEN - 4)) back = (float)(FX_GRAIN_BUF_LEN - 4);
    if (k1 >= FX_BEADS_DELAY_K) { /* delay mode */
        fx->bd_back += (back - fx->bd_back) * 0.0002f;
        wet = fx_grain_read(fx, fx->bd_back);
        if (!freeze) fx_grain_write(fx, in + wet * k3);
    } else {
        fx->bd_back = back;
        wet = fx_grain_common(fx, in + fx->grain_fb * k3, back, size_s, rate_hz,
                              pitch, 0.0f, 0.0f, k2 > 0.5f, 1.0f, freeze) * 0.7f;
        fx->grain_fb = wet;
    }
    *wet_aud = wet * mix;
    return in * (1.0f - mix) + *wet_aud;
}

/* Global HOME Cloudy Reverb: K1 DECAY, K2 LO DAMP, K3 HI DAMP, K4 WIDTH, SELECT MIX (p->reverb_send).
 * Runs in series after whichever master FX is active on FX, completely bypassed (0 CPU) when MIX == 0.
 * Computes parameters and calls clouds_reverb_process_block() once per block instead of per sample. */
static float rev_mod_at(uint8_t dest, float lfo_v, uint8_t lfo_dest, float dr_v, uint8_t dr_dest)
{
    return (lfo_dest == dest ? lfo_v : 0.0f) + (dr_dest == dest ? dr_v : 0.0f);
}

static void fx_home_reverb_block(fx_state_t *fx, const patch_t *p, float *l_buf, float *r_buf, uint32_t n,
                                 float lfo_v, uint8_t lfo_dest, float dr_v, uint8_t dr_dest)
{
    float mix = fm_clampf(p->reverb_send + rev_mod_at(LFODEST_REV_MIX, lfo_v, lfo_dest, dr_v, dr_dest), 0.0f, 1.0f);
    if (mix <= 0.001f || n == 0u) return;
    {
        float dcy = fm_clampf(p->rev_decay + rev_mod_at(LFODEST_REV_DCY, lfo_v, lfo_dest, dr_v, dr_dest), 0.0f, 1.0f);
        float hi = fm_clampf(p->rev_hi_damp + rev_mod_at(LFODEST_REV_HI, lfo_v, lfo_dest, dr_v, dr_dest), 0.0f, 1.0f);
        float lo_k = fm_clampf(p->rev_lo_damp + rev_mod_at(LFODEST_REV_LO, lfo_v, lfo_dest, dr_v, dr_dest), 0.0f, 1.0f);
        float wid = fm_clampf(p->rev_width + rev_mod_at(LFODEST_REV_WID, lfo_v, lfo_dest, dr_v, dr_dest), 0.0f, 1.0f);
        float time = fm_clampf(0.35f + 0.63f * dcy, 0.0f, 0.98f);
        float lp = 0.97f - 0.37f * hi;
        float fc = 10.0f * fm_exp2f(7.0f * lo_k);
        float c = fm_clampf(FM_TWO_PI * fc / 44100.0f, 0.0f, 1.0f);
        float w = 2.0f * wid;
        float wet_l[32], wet_r[32];
        uint32_t off = 0u, i;
        clouds_reverb_set(&fx->reverb, 1.0f, time, 0.7f, lp, 0.4f);
        while (off < n) {
            uint32_t chunk = n - off;
            if (chunk > 32u) chunk = 32u;
            for (i = 0; i < chunk; i++) { wet_l[i] = l_buf[off + i]; wet_r[i] = r_buf[off + i]; }
            clouds_reverb_process_block(&fx->reverb, wet_l, wet_r, chunk);
            for (i = 0; i < chunk; i++) {
                float l = wet_l[i], r = wet_r[i], m, sd;
                fx->rv_lc[0] += c * (l - fx->rv_lc[0]); l -= fx->rv_lc[0];
                fx->rv_lc[1] += c * (r - fx->rv_lc[1]); r -= fx->rv_lc[1];
                m = 0.5f * (l + r); sd = 0.5f * (l - r) * w;
                l = m + sd; r = m - sd;
                l_buf[off + i] += (l - l_buf[off + i]) * mix;
                r_buf[off + i] += (r - r_buf[off + i]) * mix;
            }
            off += chunk;
        }
    }
}

static inline void fx_env_step(float *env, float mag, float atk, float rel)
{
    float e = *env + (mag - *env) * (mag > *env ? atk : rel);
    if (e < 1e-5f) e = 0.0f;
    *env = e;
}

static void fx_ensure_mode(fx_state_t *fx, const patch_t *p)
{
    if (p->fx_algo == fx->last_algo) return;
    if (p->fx_algo == FX_CLOUDY_STRETCH)
        cloudy_fx_init(fx->grain_buf, sizeof(fx->grain_buf), CLOUDY_MODE_STRETCH);
    else if (p->fx_algo == FX_CLOUDY_LOOP)
        cloudy_fx_init(fx->grain_buf, sizeof(fx->grain_buf), CLOUDY_MODE_LOOP);
    else if (p->fx_algo == FX_CLOUDY_SPECTRAL)
        cloudy_fx_init(fx->grain_buf, sizeof(fx->grain_buf), CLOUDY_MODE_SPECTRAL);
    else if (p->fx_algo != FX_DISTORT) {
        uint32_t j;
        uint32_t *w = (uint32_t *)fx->grain_buf;
        for (j = 0; j < FX_GRAIN_BUF_LEN / 2u; j++) w[j] = 0u;
        for (j = 0; j < FX_N_GRAINS; j++) fx->grains[j].len = 0.0f;
        fx->grain_fb = 0.0f;
        fx->bd_back = fx_beads_time_s(p->fx_k[0]) * 44100.0f;
        fx->pp_back = fx_pp_time_s(p->fx_k[0], p->tempo_bpm) * 44100.0f;
        fx->pp_lp[0] = fx->pp_lp[1] = 0.0f;
    }
    fx->last_algo = p->fx_algo;
}

static inline int fx_dest_slot(uint8_t d)
{
    /* 0..3 = FX K1..K4, 4 = FX KS (MIX), 5 = FX KA (PITCH / DISTORT curve), -1 = none */
    if (d >= LFODEST_FXK1 && d <= LFODEST_FXKA) return (int)(d - LFODEST_FXK1);
    return -1;
}

static void fx_dist_prep(uint8_t dt, float k0, float k2, float k3,
                         int *is_hp, float *tone_a, float *crush_step, float *crush_levels)
{
    float tone = (dt == DIST_CRUSH) ? k3 : k2;
    float fc = fx_dist_tone_hz(tone, is_hp);
    *tone_a = fc > 0.0f ? (fc / (fc + 7018.7f)) : 0.0f;
    if (dt == DIST_CRUSH) {
        *crush_step = k0 < 0.01f ? 1.0f : (fx_crush_rate_hz(k0) * (1.0f / 44100.0f));
        *crush_levels = k2 < 0.01f ? 0.0f : fm_exp2f(fx_crush_bits(k2) - 1.0f);
    } else {
        *crush_step = 1.0f;
        *crush_levels = 0.0f;
    }
}

void fx_process_block(fx_state_t *fx, const patch_t *p_in, float *dry_and_r, float *out_l,
                      const float *lfo, uint8_t lfo_dest, float dr0, float dr1, uint8_t dr_dest, uint32_t n)
{
    uint8_t fx_algo = p_in->fx_algo;
    uint8_t fx_freeze = p_in->fx_freeze;
    float tempo_bpm = p_in->tempo_bpm;
    int sl = fx_dest_slot(lfo_dest), sd = fx_dest_slot(dr_dest);
    float base_k[4] = {p_in->fx_k[0], p_in->fx_k[1], p_in->fx_k[2], p_in->fx_k[3]};
    float cur_k[4] = {base_k[0], base_k[1], base_k[2], base_k[3]};
    float base_mix = p_in->fx_mix, cur_mix = base_mix;
    float base_pitch = (float)p_in->fx_pitch;
    uint8_t base_dist = p_in->fx_dist_type < N_DIST ? p_in->fx_dist_type : DIST_SCURVE;
    uint8_t cur_dist = base_dist;
    float dd = (n && sd >= 0) ? (dr1 - dr0) / (float)n : 0.0f;
    uint32_t i;

    if (n == 0u) return;
    if (n > 256u) n = 256u;
    fx_ensure_mode(fx, p_in);

    if (fx_is_cloudy_wrap(fx_algo)) {
        /* Chunked Cloudy Stretch / Looping Delay / Spectral (64-sample chunks keep Core-2 stack small). */
        cloudy_params_t cp;
        float wet_l[64], wet_r[64];
        float mid_lfo = (lfo && sl >= 0) ? lfo[n >> 1] : 0.0f;
        float mid_dr = sd >= 0 ? 0.5f * (dr0 + dr1) : 0.0f;
        float mpitch = base_pitch;
        int mode = fx_algo == FX_CLOUDY_STRETCH ? CLOUDY_MODE_STRETCH
                 : fx_algo == FX_CLOUDY_LOOP ? CLOUDY_MODE_LOOP : CLOUDY_MODE_SPECTRAL;
        uint32_t off = 0u;
        if (sl >= 0 && sl < 4) cur_k[sl] = fm_clampf(cur_k[sl] + mid_lfo, 0.0f, 1.0f);
        else if (sl == 5) mpitch = fm_clampf(mpitch + mid_lfo * 24.0f, -24.0f, 24.0f);
        if (sd >= 0 && sd < 4) cur_k[sd] = fm_clampf(cur_k[sd] + mid_dr, 0.0f, 1.0f);
        else if (sd == 5) mpitch = fm_clampf(mpitch + mid_dr * 24.0f, -24.0f, 24.0f);

        cp.position = cur_k[0];
        cp.size = cur_k[1];
        cp.k3 = cur_k[2];
        cp.texture = cur_k[3];
        cp.pitch_st = mpitch;
        cp.freeze = fx_freeze;
        cp.mode = (uint8_t)mode;
        while (off < n) {
            uint32_t chunk = n - off;
            if (chunk > 64u) chunk = 64u;
            cloudy_fx_process_block(fx->grain_buf, &cp, dry_and_r + off, wet_l, wet_r, chunk);
            for (i = 0; i < chunk; i++) {
                float dry = dry_and_r[off + i];
                float mix = base_mix;
                float wl = wet_l[i], wr = wet_r[i];
                if (sl == 4 && lfo) mix += lfo[off + i];
                if (sd == 4) mix += dr0 + dd * (float)(off + i);
                mix = fm_clampf(mix, 0.0f, 1.0f);
                fx_env_step(&fx->env_in, fm_fabsf(dry), 0.015f, 0.00022f);
                fx_env_step(&fx->env_wet, 0.5f * (fm_fabsf(wl) + fm_fabsf(wr)) * mix, 0.014f, 0.00014f);
                out_l[off + i] = dry + (wl - dry) * mix;
                dry_and_r[off + i] = dry + (wr - dry) * mix;
            }
            off += chunk;
        }
    } else {
        int has_mod = (sl >= 0 || sd >= 0);
        float c_size = 0.0f, c_rate = 0.0f, c_back = 0.0f, c_pitch = 1.0f;
        float pp_target = 0.0f, pp_fb = 0.0f, pp_c = 0.5f, pp_w = 0.5f;
        int d_hp = 0;
        float d_tone_a = 0.0f, d_cstep = 1.0f, d_clevels = 0.0f;
        if (fx_algo == FX_GRAIN_CLOUD) {
            c_size = fx_cloud_size_s(base_k[1]);
            c_rate = fx_density_hz(base_k[2]);
            c_pitch = (base_pitch > -0.01f && base_pitch < 0.01f) ? 1.0f : fm_exp2f(base_pitch * (1.0f / 12.0f));
        } else if (fx_algo == FX_GRAIN_BEADS) {
            c_back = fx_beads_time_s(base_k[0]) * 44100.0f;
            c_size = fx_beads_size_s(base_k[1]);
            c_rate = fx_density_hz(base_k[2]);
            c_pitch = (base_pitch > -0.01f && base_pitch < 0.01f) ? 1.0f : fm_exp2f(base_pitch * (1.0f / 12.0f));
        } else if (fx_algo == FX_PINGPONG) {
            float tone = fm_clampf(base_k[2], 0.0f, 1.0f);
            pp_target = fx_pp_time_s(base_k[0], tempo_bpm) * 44100.0f;
            pp_fb = 0.95f * fm_clampf(base_k[1], 0.0f, 1.0f);
            pp_c = 0.06f + 0.94f * tone * tone;
            pp_w = fm_clampf(base_k[3], 0.0f, 1.0f);
        } else {
            fx_dist_prep(cur_dist, base_k[0], base_k[2], base_k[3], &d_hp, &d_tone_a, &d_cstep, &d_clevels);
        }
        for (i = 0; i < n; i++) {
            float in = dry_and_r[i], out, r, wet_aud = 0.0f;
            if (has_mod) {
                float lv = (lfo && sl >= 0) ? lfo[i] : 0.0f;
                float dv = sd >= 0 ? (dr0 + dd * (float)i) : 0.0f;
                int j;
                for (j = 0; j < 4; j++) {
                    float m = (sl == j ? lv : 0.0f) + (sd == j ? dv : 0.0f);
                    cur_k[j] = m != 0.0f ? fm_clampf(base_k[j] + m, 0.0f, 1.0f) : base_k[j];
                }
                {
                    float mm = (sl == 4 ? lv : 0.0f) + (sd == 4 ? dv : 0.0f);
                    cur_mix = mm != 0.0f ? fm_clampf(base_mix + mm, 0.0f, 1.0f) : base_mix;
                }
                if ((i & 15u) == 0u) {
                    float ma = (sl == 5 ? lv : 0.0f) + (sd == 5 ? dv : 0.0f);
                    float pitch_st = ma != 0.0f ? fm_clampf(base_pitch + ma * 24.0f, -24.0f, 24.0f) : base_pitch;
                    if (fx_algo == FX_DISTORT) {
                        if (ma != 0.0f) {
                            int dt = (int)base_dist + (int)fm_floorf(ma * (float)(N_DIST - 1) + 0.5f);
                            if (dt < 0) dt = 0;
                            if (dt >= N_DIST) dt = N_DIST - 1;
                            cur_dist = (uint8_t)dt;
                        } else {
                            cur_dist = base_dist;
                        }
                        fx_dist_prep(cur_dist, cur_k[0], cur_k[2], cur_k[3], &d_hp, &d_tone_a, &d_cstep, &d_clevels);
                    } else if (fx_algo == FX_GRAIN_CLOUD) {
                        c_size = fx_cloud_size_s(cur_k[1]);
                        c_rate = fx_density_hz(cur_k[2]);
                        c_pitch = (pitch_st > -0.01f && pitch_st < 0.01f) ? 1.0f : fm_exp2f(pitch_st * (1.0f / 12.0f));
                    } else if (fx_algo == FX_GRAIN_BEADS) {
                        c_back = fx_beads_time_s(cur_k[0]) * 44100.0f;
                        c_size = fx_beads_size_s(cur_k[1]);
                        c_rate = fx_density_hz(cur_k[2]);
                        c_pitch = (pitch_st > -0.01f && pitch_st < 0.01f) ? 1.0f : fm_exp2f(pitch_st * (1.0f / 12.0f));
                    } else if (fx_algo == FX_PINGPONG) {
                        float tone = fm_clampf(cur_k[2], 0.0f, 1.0f);
                        pp_target = fx_pp_time_s(cur_k[0], tempo_bpm) * 44100.0f;
                        pp_fb = 0.95f * fm_clampf(cur_k[1], 0.0f, 1.0f);
                        pp_c = 0.06f + 0.94f * tone * tone;
                        pp_w = fm_clampf(cur_k[3], 0.0f, 1.0f);
                    }
                }
            }
            fx_env_step(&fx->env_in, fm_fabsf(in), 0.015f, 0.00022f);
            switch (fx_algo) {
            case FX_GRAIN_CLOUD:
                out = fx_grain_cloud(fx, cur_k[0], cur_k[2], cur_k[3], cur_mix, fx_freeze,
                                     c_size, c_rate, c_pitch, in, &wet_aud);
                r = out;
                fx_env_step(&fx->env_wet, fm_fabsf(wet_aud), 0.014f, 0.00016f);
                break;
            case FX_GRAIN_BEADS:
                out = fx_grain_beads(fx, cur_k[1], cur_k[2], cur_k[3], cur_mix, fx_freeze,
                                     c_back, c_size, c_rate, c_pitch, in, &wet_aud);
                r = out;
                fx_env_step(&fx->env_wet, fm_fabsf(wet_aud), 0.014f, 0.00016f);
                break;
            case FX_PINGPONG:
                out = fx_pingpong(fx, pp_target, pp_fb, pp_c, pp_w, cur_mix, in, &r, &wet_aud);
                fx_env_step(&fx->env_wet, wet_aud, 0.014f, 0.00012f);
                break;
            default:
                out = fx_distort(fx, cur_dist, cur_k[0], cur_k[1], cur_k[2], cur_mix,
                                 d_hp, d_tone_a, d_cstep, d_clevels, in);
                r = out;
                fx_env_step(&fx->env_wet, fm_fabsf(out), 0.014f, 0.00018f);
                break;
            }
            out_l[i] = out;
            dry_and_r[i] = r;
        }
    }

    /* Global HOME Cloudy Reverb in series after every FX (0 CPU when effective MIX == 0). */
    fx_home_reverb_block(fx, p_in, out_l, dry_and_r, n,
                         lfo ? lfo[n >> 1] : 0.0f, lfo_dest, 0.5f * (dr0 + dr1), dr_dest);
}

float fx_process(fx_state_t *fx, const patch_t *p, float in, float sample_rate, float *out_r)
{
    float dr = in, ol = 0.0f;
    (void)sample_rate;
    fx_process_block(fx, p, &dr, &ol, 0, LFODEST_NONE, 0.0f, 0.0f, LFODEST_NONE, 1u);
    *out_r = dr;
    return ol;
}
