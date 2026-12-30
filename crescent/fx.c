/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 the Crescent project */
#include "state.h"
#include "fastmath.h"
#define fm_exp2f cr_exp2f
#define fm_log2f cr_log2f
#define fm_sinf  cr_sinf
#define fm_cosf  cr_cosf
#define fm_tanhf cr_tanhf
#define fm_powf  cr_powf
#include "fx.h"

#if defined(__GNUC__) || defined(__clang__)
#define FX_NOINLINE __attribute__((noinline))
#define FX_ALWAYS_INLINE static inline __attribute__((always_inline))
#else
#define FX_NOINLINE
#define FX_ALWAYS_INLINE static inline
#endif
#if defined(__clang__) && defined(__has_attribute)
#if __has_attribute(minsize)
#define FX_MINSIZE __attribute__((minsize))
#endif
#endif
#ifndef FX_MINSIZE
#define FX_MINSIZE
#endif
static FX_NOINLINE FX_MINSIZE float fx_clampf(float x, float lo, float hi)
{
    return x < lo ? lo : (x > hi ? hi : x);
}
static FX_NOINLINE FX_MINSIZE float fx_clamp01(float x)
{
    return fx_clampf(x, 0.0f, 1.0f);
}
static inline float fx_clamp_in(float x, float lo, float hi)
{
    return x < lo ? lo : (x > hi ? hi : x);
}
#define fm_clampf(x, lo, hi) \
    ((__builtin_constant_p(lo) && __builtin_constant_p(hi) && (lo) == 0.0f && (hi) == 1.0f) \
        ? fx_clamp01(x) : fx_clampf((x), (lo), (hi)))
#define OSC_DRYAD_EXTERN
#include "osc_dryad.h"
#include "osc_tryad.h"
typedef char fx_dryad_fits_mem_[(sizeof(dryad_t) <= sizeof(((fx_slot_t *)0)->mem.grain_buf)) ? 1 : -1];
typedef char fx_tryad_fits_mem_[(sizeof(tryad_t) <= sizeof(((fx_slot_t *)0)->mem.grain_buf)) ? 1 : -1];

static FX_NOINLINE FX_MINSIZE void fx_slot_init(fx_slot_t *s)
{
    int i, j;
    for (j = 0; j < FX_GRAIN_BUF_LEN; j++) s->mem.grain_buf[j] = 0;
    s->grain_write = 0;
    s->grain_rng = 0x6752414Eu; /* "GRAN", any nonzero seed */
    s->pp_back = 11025.0f;
    s->pp_write = 0;
    s->pp_lp[0] = s->pp_lp[1] = 0.0f;
    s->td_back = 11025.0f;
    s->td_wow_ph = 0.0f;
    s->td_flut_ph = 0.0f;
    s->td_lp = 0.0f;
    s->td_hp = 0.0f;
    s->td_hiss_lp = 0.0f;
    s->td_drop_env = 1.0f;
    s->crush_phase[1] = 1.0f; /* FX_TAPE_DELAY initial varispeed = 1.0x */
    s->rm_phase = 0.0f;
    s->rm_lp[0] = s->rm_lp[1] = 0.0f;
    s->rv_lc[0] = s->rv_lc[1] = 0.0f;
    s->last_algo = 0xFFu; /* force fx_slot_ensure_mode() on first block */
    s->env_in = 0.0f;
    s->env_wet = 0.0f;
    s->grain_spawn_count = 0;
    s->last_grain = 0;
    for (i = 0; i < 2; i++) {
        s->dist_hp1[i] = 0.0f;
        s->dist_hp2[i] = 0.0f;
        s->dist_lp[i] = 0.0f;
        s->crush_phase[i] = 0.0f;
        s->crush_hold[i] = 0.0f;
    }
}

FX_MINSIZE void fx_init(fx_state_t *fx)
{
    fx_slot_init(&fx->slot[0]);
    fx_slot_init(&fx->slot[1]);
    fx->dc_x[0] = fx->dc_x[1] = 0.0f;
    fx->dc_y[0] = fx->dc_y[1] = 0.0f;
    fx->rm_track_hz = 261.6256f; /* C4 default until first note plays */
    fx->rm_track_note = 60.0f;
    fx->note_seed_seq = 0u;
}

FX_MINSIZE void fx_set_track_note(fx_state_t *fx, float note)
{
    if (note >= 0.0f && note <= 127.0f) {
        fx->rm_track_note = note;
        fx->rm_track_hz = 440.0f * fm_exp2f((note - 69.0f) * (1.0f / 12.0f));
    }
}

FX_MINSIZE void fx_note_seed(fx_state_t *fx)
{
    fx->note_seed_seq++;
}

/* Symmetric fine sub-semitone detune steps around 0 (±5c, ±12c, ±25c, ±50c).
 * Encoded in int8_t fx_pitch as ±101..±104 so existing -24..+24 whole-semitone presets & MIDI CCs stay compatible. */
static const float FX_FINE_ST[4] = {0.05f, 0.12f, 0.25f, 0.50f};

FX_MINSIZE int fx_pitch_valid(int8_t code)
{
    int c = (int)code;
    if (c >= -24 && c <= 24) return 1;
    return (c >= 101 && c <= 104) || (c <= -101 && c >= -104);
}

FX_MINSIZE float fx_pitch_to_st(int8_t code)
{
    int c = (int)code;
    if (c >= 101 && c <= 104) return FX_FINE_ST[c - 101];
    if (c <= -101 && c >= -104) return -FX_FINE_ST[(-c) - 101];
    if (c < -24) c = -24;
    if (c > 24) c = 24;
    return (float)c;
}

static FX_MINSIZE int fx_pitch_to_idx(int8_t code)
{
    int c = (int)code;
    if (c >= -24 && c <= -1) return c + 24;          /* 0..23 -> -24..-1 st */
    if (c <= -101 && c >= -104) return 28 + (c + 100); /* 24..27 -> -50c..-5c */
    if (c == 0) return 28;                           /* 28 -> 0 st */
    if (c >= 101 && c <= 104) return 28 + (c - 100); /* 29..32 -> +5c..+50c */
    if (c >= 1 && c <= 24) return 32 + c;            /* 33..56 -> +1..+24 st */
    return 28;
}

FX_MINSIZE int8_t fx_pitch_step(int8_t cur, int32_t delta)
{
    int idx = fx_pitch_to_idx(cur) + (int)delta;
    if (idx < 0) idx = 0;
    if (idx > 56) idx = 56;
    if (idx < 24) return (int8_t)(idx - 24);
    if (idx < 28) return (int8_t)(-(28 - idx) - 100);
    if (idx == 28) return 0;
    if (idx <= 32) return (int8_t)((idx - 28) + 100);
    return (int8_t)(idx - 32);
}

FX_MINSIZE float fx_pitch_norm01(int8_t code)
{
    return (float)fx_pitch_to_idx(code) * (1.0f / 56.0f);
}

FX_MINSIZE float fx_rings_tune_st(float k3)
{
    float k = fm_clampf(k3, 0.0f, 1.0f);
    float d = k - 0.5f;
    float ad = d < 0.0f ? -d : d;
    float sign = d < 0.0f ? -1.0f : 1.0f;
    if (ad <= 0.01f) return 0.0f; /* clean noon detent for exact unison */
    /* 4 clicks each side of noon (0.02..0.08): smooth sub-semitone detune ±5c, ±12c, ±25c, ±50c;
     * 5th click (0.10) lands cleanly on ±1.0 ST, then linear to ±24.0 ST at extremes. */
    if (ad <= 0.10f) {
        static const float KNOTS[6] = {0.0f, 0.05f, 0.12f, 0.25f, 0.50f, 1.00f};
        float u = ad * 50.0f; /* 0.02 per click -> 0..5 */
        int idx = (int)u;
        float f = u - (float)idx;
        if (idx >= 5) return sign * 1.0f;
        return sign * (KNOTS[idx] + (KNOTS[idx + 1] - KNOTS[idx]) * f);
    }
    return sign * (1.0f + (ad - 0.10f) * (23.0f / 0.40f)); /* ±1 .. ±24 semitones */
}

/* Dreadbox Typhon / Sinevibes FX1-inspired Distortion & Bit Crush suite:
 *   0 S-CURVE   : smooth hyperbolic soft-saturation (default, backwards-compatible with old CLIP)
 *   1 HARD CLIP : sharp brickwall clipping
 *   2 FOLDBACK  : continuous multi-stage triangle wavefolder
 *   3 TRI CLIP  : piecewise triangular peak reflection back toward zero (hollow, reedy PWM-like bite)
 *   4 SHRED     : aggressive sawtooth-wrap wave-tearing distortion (even+odd jagged harmonics)
 *   5 BITCRUSH  : sample-rate decimation (K1 RATE) + bit-depth quantization (K3 BITS) */
FX_MINSIZE float fx_crush_rate_hz(float k0)
{
    if (k0 < 0.01f) return 44100.0f;
    return 44100.0f * fm_exp2f(-k0 * 8.2f); /* 44.1 kHz down to ~150 Hz */
}

FX_MINSIZE float fx_crush_bits(float k2)
{
    if (k2 < 0.01f) return 16.0f;
    return 16.0f * fm_exp2f(-k2 * 3.8f); /* 16b -> ~8.3b @25% -> ~4.3b @50% -> ~2.2b @75% -> ~1.15b @100% */
}

/* Division-free C1 tanh-matched soft-clipper: unity slope at 0, smooth knee to +-1.0 at |x| = 2.5, NaN->0. */
static inline float fx_soft_clip(float x)
{
    float ax = fm_fabsf(x);
    if (ax < 2.5f) return x * (1.0f - ax * (0.32f - 0.032f * ax));
    return (x > 0.0f) ? 1.0f : ((x < 0.0f) ? -1.0f : 0.0f);
}

static inline float fx_tri_fold(float xf)
{
    float y = fm_fabsf(xf + 1.0f);
    y -= 4.0f * fm_floorf(y * 0.25f);
    return y <= 2.0f ? (y - 1.0f) : (3.0f - y);
}

FX_MINSIZE float fx_dist_drive(uint8_t dist_type, float k0)
{
    switch (dist_type) {
    case DIST_HARD:  return fm_exp2f(k0 * 6.5f); /* 1x .. 90.5x  (brutal brickwall fuzz) */
    case DIST_FOLD:  return fm_exp2f(k0 * 5.2f); /* 1x .. 36.8x  (many folds around even on a single voice) */
    case DIST_TRI:   return fm_exp2f(k0 * 5.5f); /* 1x .. 45.3x  (aggressive spiky peak reflection) */
    case DIST_SHRED: return fm_exp2f(k0 * 5.8f); /* 1x .. 55.7x  (violent multi-wrap sawtooth shredder) */
    case DIST_DRYAD: return 1.0f + 3.0f * k0 + 5.2f * k0 * k0; /* 1x .. 9.2x (~0..+19 dB warm resonant drive) */
    default:         return fm_exp2f(k0 * 6.0f); /* DIST_SCURVE: 1x .. 64x (thick saturated fuzz wall) */
    }
}

FX_MINSIZE float fx_reverb_diffuse(float k3)
{
    float u = fm_clampf(k3, 0.0f, 1.0f);
    /* Smooth quadratic-tapered Clouds Reverb diffusion: 0.15 sparse -> ~0.68..0.71 classic hall -> 0.85 dense cloud */
    return 0.15f + 0.70f * (u * (1.5f - 0.5f * u));
}

/* Bipolar tone filter: < 0.45 post-LPF (420 Hz .. 17.7 kHz), 0.45..0.55 flat bypass, > 0.55 pre-HPF (30 Hz .. 2.7 kHz) */
FX_MINSIZE float fx_dist_tone_hz(float tone, int *is_hp)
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

static FX_NOINLINE FX_MINSIZE float fx_dist_curve(uint8_t dist_type, float v)
{
    switch (dist_type) {
    case DIST_HARD:
        return fm_clampf(v, -1.0f, 1.0f);
    case DIST_FOLD: {
        /* Continuous symmetric triangle wavefolder: unity slope inside [-1, 1], many clean folds beyond */
        float t = (v + 1.0f) * 0.25f;
        t -= fm_floorf(t);
        return 1.0f - 4.0f * fm_fabsf(t - 0.5f);
    }
    case DIST_TRI: {
        /* Triangle clipping: linear to +-1, reflects linearly back to 0 across 1..2, clamps at 0 beyond */
        float av = fm_fabsf(v);
        if (av <= 1.0f) return v;
        if (av < 2.0f) return v > 0.0f ? (2.0f - av) : (av - 2.0f);
        return 0.0f;
    }
    case DIST_SHRED: {
        /* Sinevibes-inspired jagged sawtooth-wrap wave shredder (clean at 0, violent multi-wrap teeth past 0.65) */
        float av = fm_fabsf(v);
        if (av <= 0.65f) return v;
        {
            float w = v * 0.5f + 0.5f;
            float saw = 2.0f * (w - fm_floorf(w)) - 1.0f;
            float blend = fm_clampf((av - 0.65f) * 1.4f, 0.0f, 1.0f);
            return fm_tanhf(v) * (1.0f - 0.85f * blend) + saw * (0.85f * blend);
        }
    }
    default: /* DIST_SCURVE */
        return fm_tanhf(v);
    }
}

static inline float fx_dist_dryad_eval(float x, float d_drive, float k0, float k2, int ch, float sag)
{
    if (k0 < 0.005f && k2 < 0.005f) return x;
    {
        float sign = ch ? -1.0f : 1.0f;
        float bias = sign * (0.34f * k0 + 0.14f * k2);
        float dc = fx_soft_clip(bias);
        float sag_g = 1.0f - 0.28f * fm_clampf(sag, 0.0f, 1.2f);
        float dr = x * d_drive * sag_g;
        float tri = fx_soft_clip(dr + bias) - dc;
        float fmix = fm_clampf(0.18f * k0 * k0 + 0.72f * k2, 0.0f, 0.85f);
        float fld = fmix > 0.005f ? fx_soft_clip(fx_tri_fold(dr * 0.55f) * 1.45f) : 0.0f;
        float norm = 1.0f - 0.28f * fm_fabsf(dc);
        return fx_soft_clip((tri * (1.0f - 0.52f * fmix) + fld * (0.78f * fmix)) * norm);
    }
}

static inline float fx_dist_shape_ch(uint8_t dt, float x, float drive, float k2, int ch)
{
    if (k2 <= 0.005f) return fx_dist_curve(dt, x * drive);
    {
        float b = (ch ? -0.45f : 0.45f) * k2;
        return fm_clampf(fx_dist_curve(dt, x * drive + b) - fx_dist_curve(dt, b), -1.0f, 1.0f);
    }
}

FX_MINSIZE float fx_dist_shape(uint8_t dist_type, float x, float k0, float k2)
{
    if (dist_type == DIST_DRYAD)
        return fx_dist_dryad_eval(x, fx_dist_drive(DIST_DRYAD, k0), k0, k2, 0, 0.0f);
    if (dist_type == DIST_CRUSH) {
        if (k2 < 0.01f) return fm_clampf(x, -1.0f, 1.0f);
        {
            float c_gain = 1.0f + k2 * 3.0f;
            float levels = fm_exp2f(fx_crush_bits(k2) - 1.0f);
            float xs = fm_clampf(x * c_gain, -1.0f, 1.0f);
            return fm_clampf(fm_floorf(xs * levels + 0.5f) / levels, -1.0f, 1.0f);
        }
    }
    return fx_dist_shape_ch(dist_type, x, fx_dist_drive(dist_type, k0), k2, 0);
}

FX_MINSIZE int fx_dist_overdriven(uint8_t dist_type, float x, float k0, float k2)
{
    float ax = fm_fabsf(x);
    if (dist_type == DIST_CRUSH) return k0 >= 0.02f || k2 >= 0.02f;
    {
        float d = fx_dist_drive(dist_type, k0);
        switch (dist_type) {
        case DIST_HARD:  return ax * d >= 0.98f;
        case DIST_FOLD:  return ax * d > 1.0f;
        case DIST_TRI:   return ax * d > 1.0f;
        case DIST_SHRED: return ax * d > 0.65f;
        case DIST_DRYAD: return (k0 >= 0.02f || k2 >= 0.02f) && (ax * d > 0.72f || k2 > 0.25f);
        default:         return ax * d > 1.15f;
        }
    }
}

/* ------------------------------------------------------------------------------- ping-pong delay --- */
/* Two delay lines in grain_buf's halves (0.54 s each), each feeding the other: an echo crosses sides every repeat.
 * K1 TIME (a note value at the tempo), K2 FEEDBACK, K3 TONE (a low-pass in the loop), K4 WIDTH (0: the input into
 * both lines, a plain delay; 100 %: into the left only, the echoes bouncing). SELECT's MIX, as every FX. */
#define FX_PP_LEN (FX_GRAIN_BUF_LEN / 2)
const char *const FX_SYNC_NAMES[FX_SYNC_N] = {"1/32", "1/16T", "1/16", "1/8T", "1/16D", "1/8", "1/4T",
                                              "1/8D", "1/4", "1/4D", "1/2"};
static const float FX_SYNC_QN[FX_SYNC_N] = {0.125f, 0.16667f, 0.25f, 0.33333f, 0.375f, 0.5f, 0.66667f, 0.75f,
                                            1.0f, 1.5f, 2.0f};
FX_MINSIZE int fx_hybrid_is_sync(float k1) { return k1 < 0.495f; }
FX_MINSIZE int fx_hybrid_sync_idx(float k1)
{
    int i = (int)(fm_clampf(k1 * (1.0f / 0.49f), 0.0f, 1.0f) * (float)(FX_SYNC_N - 1) + 0.5f);
    return i < 0 ? 0 : (i >= FX_SYNC_N ? FX_SYNC_N - 1 : i);
}
FX_MINSIZE float fx_hybrid_time_s(float k1, float bpm, float min_s, float max_s)
{
    if (fx_hybrid_is_sync(k1)) {
        float t = FX_SYNC_QN[fx_hybrid_sync_idx(k1)] * 60.0f / (bpm > 20.0f ? bpm : 20.0f);
        return fm_clampf(t, 0.002f, max_s);
    }
    {
        float u = fm_clampf((k1 - 0.50f) * 2.0f, 0.0f, 1.0f);
        return max_s * fm_exp2f(-u * fm_log2f(max_s / min_s));
    }
}
FX_MINSIZE float fx_pp_time_s(float k1, float bpm)
{
    return fx_hybrid_time_s(k1, bpm, 0.010f, (float)(FX_PP_LEN - 4) / 44100.0f);
}
static inline float fx_pp_read(const int16_t *buf, uint32_t write, float back)
{
    float pos = (float)write - back, frac, a;
    int32_t i0, i1;
    if (pos < 0.0f) pos += (float)FX_PP_LEN;
    i0 = (int32_t)pos;
    if (i0 >= FX_PP_LEN) i0 -= FX_PP_LEN;
    frac = pos - (float)i0;
    if (frac < 0.0f || frac >= 1.0f) frac = 0.0f;
    i1 = i0 + 1 == FX_PP_LEN ? 0 : i0 + 1;
    a = (float)buf[i0];
    return (a + ((float)buf[i1] - a) * frac) * (1.0f / 32767.0f);
}
static inline int16_t fx_pp_sat(float x)
{
    return (int16_t)(fx_soft_clip(x) * 32767.0f);
}
static FX_NOINLINE FX_MINSIZE void fx_pingpong(fx_slot_t *s, float target, float fb, float c_lp, float c_hp, float width, float mix,
                        float dry_l, float dry_r, float in_m, float *l_out, float *r_out, float *wet_aud)
{
    int16_t *bl = s->mem.grain_buf, *br = s->mem.grain_buf + FX_PP_LEN;
    float dl, dr, wl, wr;
    s->pp_back += (target - s->pp_back) * 0.0004f; /* a new time glides there (no click), as a tape would */
    dl = fx_pp_read(bl, s->pp_write, s->pp_back);
    dr = fx_pp_read(br, s->pp_write, s->pp_back);
    s->pp_lp[0] += c_lp * (dl - s->pp_lp[0]);
    s->pp_lp[1] += c_lp * (dr - s->pp_lp[1]);
    if (c_hp > 0.0f) {
        s->rm_lp[0] += c_hp * (s->pp_lp[0] - s->rm_lp[0]);
        s->rm_lp[1] += c_hp * (s->pp_lp[1] - s->rm_lp[1]);
        wl = s->pp_lp[0] - s->rm_lp[0];
        wr = s->pp_lp[1] - s->rm_lp[1];
    } else {
        s->rm_lp[0] = s->rm_lp[1] = 0.0f;
        wl = s->pp_lp[0];
        wr = s->pp_lp[1];
    }
    bl[s->pp_write] = fx_pp_sat(in_m * (0.5f + 0.5f * width) + fb * wr);
    br[s->pp_write] = fx_pp_sat(in_m * (0.5f - 0.5f * width) + fb * wl);
    if (++s->pp_write >= FX_PP_LEN) s->pp_write = 0;
    *wet_aud = fm_fabsf(wl) + fm_fabsf(wr);
    *l_out = dry_l + (wl - dry_l) * mix;
    *r_out = dry_r + (wr - dry_r) * mix;
}

/* ------------------------------------------------------------- granular (Clouds/Beads in spirit) --- */
static inline float fx_randf(fx_slot_t *s)
{
    s->grain_rng ^= s->grain_rng << 13; s->grain_rng ^= s->grain_rng >> 17; s->grain_rng ^= s->grain_rng << 5;
    return (float)(s->grain_rng & 0xFFFFFFu) * (1.0f / 16777216.0f);
}

/* One linearly-interpolated sample, `back` samples behind the current write head (wrapping through the ring).
 * Linear interpolation throughout, matching the rest of this plain-C codebase (grain.h's LUT-based windows and
 * AudioBuffer's own interpolation modes are a vendored-engine technique, not reused here). */
static inline float fx_grain_read_n(const fx_slot_t *s, float back, int32_t ring_len)
{
    float read_pos = (float)s->grain_write - back;
    int32_t i0, i1;
    float frac, a;
    if (read_pos < 0.0f) read_pos += (float)ring_len; /* back < ring_len: one wrap at most */
    i0 = (int32_t)read_pos;
    if (i0 >= ring_len) i0 -= ring_len;
    frac = read_pos - (float)i0;
    if (frac < 0.0f || frac >= 1.0f) frac = 0.0f; /* (only after the wrap just above, at the very edge) */
    i1 = i0 + 1;
    if (i1 == ring_len) i1 = 0; /* not %: an integer division per read, 8 grains a sample */
    a = (float)s->mem.grain_buf[i0];
    return (a + ((float)s->mem.grain_buf[i1] - a) * frac) * (1.0f / 32767.0f);
}
static inline float fx_grain_read(const fx_slot_t *s, float back)
{
    return fx_grain_read_n(s, back, FX_GRAIN_BUF_LEN);
}

/* One sample into the 16-bit ring, soft-limited (feedback can push past full scale) */
static void fx_grain_write_n(fx_slot_t *s, float in, uint32_t ring_len)
{
    s->mem.grain_buf[s->grain_write] = (int16_t)(fx_soft_clip(in) * 32767.0f);
    if (++s->grain_write >= ring_len) s->grain_write = 0;
}
static inline void fx_grain_write(fx_slot_t *s, float in)
{
    fx_grain_write_n(s, in, FX_GRAIN_BUF_LEN);
}

/* ---------------------------------------------------------------------------- gritty tape delay --- */
/* Single 1.088 s 16-bit tape loop (reusing grain_buf, 0 B extra SRAM) with dual staggered stereo heads,
 * smoothly slewed delay time (tape pitch warble on turns), wow & flutter modulation, asymmetric magnetic
 * preamp & feedback saturation (musical self-oscillation up to 110% feedback), loop HF/LF erosion, and
 * oxide hiss/dropouts.
 * K1 TIME (before noon: SYNC 1/32..1/2; after noon: FREE 25..1000 ms), K2 FEEDBACK (0..110%), K3 WEAR,
 * K4 DRIVE (0..+22 dB tape preamp/bias saturation), KA TONE (LP..WARM..HP), SELECT MIX. */
FX_MINSIZE float fx_td_time_s(float k1, float bpm)
{
    return fx_hybrid_time_s(k1, bpm, 0.025f, 1.000f);
}
FX_MINSIZE float fx_td_drive(float k3)
{
    float d = fm_clampf(k3, 0.0f, 1.0f);
    return 1.0f + 11.0f * d * d; /* 1.0x (0 dB clean) .. 12.0x (+22 dB hot tape saturation) */
}
FX_ALWAYS_INLINE float fx_fast_sin01(float ph)
{
    float t = ph * 2.0f - 1.0f;
    return -4.0f * t * (1.0f - fm_fabsf(t));
}
static inline float fx_tape_sat(float x)
{
    return fx_soft_clip(x + 0.12f * x * x);
}
typedef struct {
    float target, fb_gain, in_drive, fb_drive, inv_fb_norm, wear, c_lp, c_hp, out_g;
    float q_steps, q_inv, q_mix, speed, width;
    uint8_t freeze;
} fx_td_p_t;
static inline float fx_tape_crunch(float x, const fx_td_p_t *p)
{
    /* Asymmetric magnetic bias saturation + oxide grit on the feedback path */
    float d = x * p->fb_drive;
    float bias = (0.24f + 0.38f * p->wear) * d * fm_fabsf(d) * 0.35f;
    float sat = fx_tape_sat(d + bias);
    if (p->q_mix > 0.0f) {
        float q = fm_floorf(sat * p->q_steps + 0.5f) * p->q_inv;
        sat += (q - sat) * p->q_mix;
    }
    return sat * p->inv_fb_norm;
}
static FX_NOINLINE FX_MINSIZE void fx_td_prep(fx_td_p_t *p, float k0, float k1, float k2, float k3,
                                              float tone_in, float tempo_bpm,
                                              float pitch_st, float width01, uint8_t freeze)
{
    float fbk = fm_clampf(k1, 0.0f, 1.0f);
    float wear = fm_clampf(k2, 0.0f, 1.0f);
    float drv = fm_clampf(k3, 0.0f, 1.0f);
    float tone = fm_clampf(tone_in, 0.0f, 1.0f);
    float eff_tone = tone * (1.0f - 0.18f * wear);
    float hp_tilt = tone > 0.50f ? ((tone - 0.50f) * 2.0f) : 0.0f;
    float clp, chp, dark_comp, fb_drive0, inv_norm0;
    p->target = fx_td_time_s(k0, tempo_bpm) * 44100.0f;
    fb_drive0 = 1.0f + 1.8f * fbk * fbk;
    inv_norm0 = 1.0f / (1.0f + 0.25f * (fb_drive0 - 1.0f));
    /* Calibrated so small-signal loop gain = 1.25 * fbk with WEAR=0, DRIVE=0:
     * k1=0.80 (100% readout) is exact unity / self-oscillation threshold; >100% (up to 125%) self-oscillates. */
    p->fb_gain = (1.25f * fbk) / (fb_drive0 * inv_norm0);
    p->in_drive = fx_td_drive(drv) + 0.35f * wear;
    p->fb_drive = fb_drive0 + 8.0f * drv * drv + 4.5f * wear * wear;
    p->inv_fb_norm = fm_clampf(1.0f / (1.0f + 0.25f * (p->fb_drive - 1.0f)), 0.58f, 1.0f);
    p->wear = wear;
    if (wear > 0.25f) {
        float g = (wear - 0.25f) * (1.0f / 0.75f);
        p->q_steps = 18.0f - 13.0f * g;
        p->q_inv = 1.0f / p->q_steps;
        p->q_mix = 0.78f * g * g;
    } else {
        p->q_steps = 1.0f; p->q_inv = 1.0f; p->q_mix = 0.0f;
    }
    /* 2-pole wet LP sweeps ~310 Hz dark dub (0%) -> ~1.4 kHz warm tape (50%) -> open crisp (100%) */
    clp = 0.068f + 0.89f * eff_tone * eff_tone;
    /* 1-pole HP removes rumble below 50% and sweeps up to ~2.1 kHz airy/radio tape past 50% */
    chp = 0.005f + 0.29f * hp_tilt * hp_tilt + 0.014f * wear;
    dark_comp = clp < 0.25f ? ((0.25f - clp) * 3.8f) : 0.0f;
    p->c_lp = clp;
    p->c_hp = chp;
    p->out_g = (1.15f + dark_comp + chp * 1.4f) / (1.0f + 0.35f * drv * drv);
    p->speed = (pitch_st > -0.02f && pitch_st < 0.02f) ? 1.0f : fm_exp2f(pitch_st * (1.0f / 12.0f));
    p->width = fm_clampf(width01, 0.0f, 1.0f);
    p->freeze = freeze;
}
static inline float fx_td_read_abs(const int16_t *buf, float pos)
{
    int32_t i0, i1;
    float frac, a;
    if (pos < 0.0f) pos += (float)FX_GRAIN_BUF_LEN;
    if (pos >= (float)FX_GRAIN_BUF_LEN) pos -= (float)FX_GRAIN_BUF_LEN;
    i0 = (int32_t)pos;
    if (i0 < 0) i0 += FX_GRAIN_BUF_LEN;
    if (i0 >= FX_GRAIN_BUF_LEN) i0 -= FX_GRAIN_BUF_LEN;
    frac = pos - (float)i0;
    if (frac < 0.0f || frac >= 1.0f) frac = 0.0f;
    i1 = i0 + 1 == FX_GRAIN_BUF_LEN ? 0 : i0 + 1;
    a = (float)buf[i0];
    return (a + ((float)buf[i1] - a) * frac) * (1.0f / 32767.0f);
}
static FX_NOINLINE FX_MINSIZE void fx_tape_delay(fx_slot_t *s, const fx_td_p_t *p, float mix, float dry_l, float dry_r,
                          float in_m, float *l_out, float *r_out, float *wet_aud)
{
    float wear = p->wear, c_lp = p->c_lp, c_hp = p->c_hp;
    float speed, mod, tl, tr, tl_d, tr_d, wl_f, wr_f, fb_in;
    float hiss = 0.0f, crackle = 0.0f, fb_sig, rec, wl_raw, wr_raw, mid, side, wl, wr;
    /* Reuses inactive Bark/Ping-Pong fields inside fx_slot_t (0 B extra SRAM):
     * crush_phase[0] = wp_frac (0..1), crush_phase[1] = slewed speed (0.25..4.0),
     * crush_hold[0] = prev_rec, crush_hold[1] = frz_pos, pp_write = frz_base, bark_sag[0] = was_frozen. */
    s->td_back += (p->target - s->td_back) * 0.00035f;
    if (s->crush_phase[1] < 0.1f) s->crush_phase[1] = 1.0f;
    s->crush_phase[1] += (p->speed - s->crush_phase[1]) * 0.004f;
    speed = s->crush_phase[1];
    s->td_wow_ph += 1.2471655e-5f * speed; /* ~0.55 Hz wow scaled by capstan speed */
    if (s->td_wow_ph >= 1.0f) s->td_wow_ph -= fm_floorf(s->td_wow_ph);
    s->td_flut_ph += 1.5419501e-4f * speed; /* ~6.8 Hz flutter scaled by capstan speed */
    if (s->td_flut_ph >= 1.0f) s->td_flut_ph -= fm_floorf(s->td_flut_ph);

    if (p->freeze && s->bark_sag[0] == 0.0f) {
        s->pp_write = s->grain_write;
        s->crush_hold[1] = 0.0f;
        s->bark_sag[0] = 1.0f;
    } else if (!p->freeze) {
        s->bark_sag[0] = 0.0f;
    }

    if (wear > 0.005f && !p->freeze) {
        float wow_d = wear * fm_clampf(s->td_back * 0.032f, 18.0f, 750.0f);
        float flut_d = wear * wear * 65.0f;
        float n = fx_randf(s) * 2.0f - 1.0f;
        float act = fm_clampf((s->env_in + s->env_wet) * 4.5f + 0.10f * wear, 0.0f, 1.0f);
        mod = fx_fast_sin01(s->td_wow_ph) * wow_d + fx_fast_sin01(s->td_flut_ph) * flut_d;
        s->td_hiss_lp += 0.38f * (n - s->td_hiss_lp);
        hiss = (n - s->td_hiss_lp) * (wear * wear * 0.055f) * act;
        if (wear > 0.30f && (s->grain_rng & 0xFFFFu) < (uint32_t)(wear * wear * 28.0f))
            crackle = (fx_randf(s) * 2.0f - 1.0f) * (0.20f * wear) * act;
        if (wear > 0.25f && (s->grain_rng & 0xFFFFFu) < (uint32_t)(wear * wear * 55.0f))
            s->td_drop_env *= (1.0f - 0.72f * wear);
        s->td_drop_env += (1.0f - s->td_drop_env) * 0.00055f;
    } else {
        mod = 0.0f;
        s->td_drop_env = 1.0f;
    }

    if (p->freeze) {
        /* Lossless varispeed loop over the frozen tape slice */
        float flen = fm_clampf(s->td_back, 32.0f, (float)(FX_GRAIN_BUF_LEN - 16));
        float fpos = s->crush_hold[1];
        float start, pos_r;
        while (fpos >= flen) fpos -= flen;
        start = (float)s->pp_write - flen;
        if (start < 0.0f) start += (float)FX_GRAIN_BUF_LEN;
        pos_r = fpos - flen * 0.032f;
        if (pos_r < 0.0f) pos_r += flen;
        tl = fx_td_read_abs(s->mem.grain_buf, start + fpos);
        tr = fx_td_read_abs(s->mem.grain_buf, start + pos_r);
        fpos += speed;
        if (fpos >= flen) fpos -= flen;
        s->crush_hold[1] = fpos;
    } else {
        float wp_f = (float)s->grain_write + s->crush_phase[0];
        float back_l = fm_clampf(s->td_back + mod, 32.0f, (float)(FX_GRAIN_BUF_LEN - 16));
        float back_r = fm_clampf(s->td_back * 0.962f - mod * 0.65f, 32.0f, (float)(FX_GRAIN_BUF_LEN - 16));
        tl = fx_td_read_abs(s->mem.grain_buf, wp_f - back_l);
        tr = fx_td_read_abs(s->mem.grain_buf, wp_f - back_r);
    }

    tl_d = tl * s->td_drop_env;
    tr_d = tr * s->td_drop_env;

    /* 2-pole LP + 1-pole HP tone stack on wet stereo outputs; gentler 1-pole LP + partial HP on
     * feedback so dark dub & airy radio TONE both color repeat #1 strongly AND sustain self-oscillation. */
    s->td_lp += c_lp * (tl_d - s->td_lp);
    s->pp_lp[0] += c_lp * (s->td_lp - s->pp_lp[0]);
    s->td_hp += c_hp * (s->pp_lp[0] - s->td_hp);
    wl_f = s->pp_lp[0] - s->td_hp;

    s->rm_lp[0] += c_lp * (tr_d - s->rm_lp[0]);
    s->pp_lp[1] += c_lp * (s->rm_lp[0] - s->pp_lp[1]);
    s->rm_lp[1] += c_hp * (s->pp_lp[1] - s->rm_lp[1]);
    wr_f = s->pp_lp[1] - s->rm_lp[1];

    if (!p->freeze) {
        /* Feedback crunch, hiss, crackle & magnetic head preamp saturation + varispeed fractional write */
        float next_f = s->crush_phase[0] + speed;
        int32_t adv = (int32_t)next_f;
        s->crush_phase[0] = next_f - (float)adv;
        fb_in = s->td_lp - s->td_hp * 0.55f;
        fb_sig = fx_tape_crunch(fb_in, p);
        rec = fx_tape_sat(in_m * p->in_drive + p->fb_gain * fb_sig + hiss + crackle);
        if (adv == 1) {
            s->mem.grain_buf[s->grain_write] = (int16_t)(rec * 32767.0f);
            if (++s->grain_write >= FX_GRAIN_BUF_LEN) s->grain_write = 0;
            s->crush_hold[0] = rec;
        } else if (adv > 1) {
            int32_t n_adv = adv <= 4 ? adv : 4;
            float inv = 1.0f / (float)n_adv;
            float prev = s->crush_hold[0], dr = rec - prev;
            int32_t k;
            for (k = 1; k <= n_adv; k++) {
                float v = prev + dr * ((float)k * inv);
                s->mem.grain_buf[s->grain_write] = (int16_t)(v * 32767.0f);
                if (++s->grain_write >= FX_GRAIN_BUF_LEN) s->grain_write = 0;
            }
            s->crush_hold[0] = rec;
        }
    }

    wl_raw = wl_f * p->out_g + hiss * 0.72f + crackle * 0.55f;
    wr_raw = wr_f * p->out_g - hiss * 0.72f - crackle * 0.55f;
    mid = 0.5f * (wl_raw + wr_raw);
    side = 0.5f * (wl_raw - wr_raw) * p->width;
    wl = mid + side;
    wr = mid - side;
    *wet_aud = 0.5f * (fm_fabsf(wl) + fm_fabsf(wr));
    *l_out = dry_l + (wl - dry_l) * mix;
    *r_out = dry_r + (wr - dry_r) * mix;
}

/* ------------------------------------------------------------------------ stereo ring modulator --- */
/* Audio-rate stereo ring modulator & vintage diode-bridge waveshaper (zero delay buffer needed).
 * K1 FREQ (FREE 1 Hz..4096 Hz log sweep, or TRACK 0.25x..4.0x ratio of last MIDI note via ALGO),
 * K2 WAVE (sine -> triangle -> soft-clipped square + nonlinear diode bridge),
 * K3 SPREAD (0..180 deg stereo quadrature carrier phase offset),
 * K4 TONE (post-mod low-pass warmth), SELECT MIX. */
FX_MINSIZE float fx_rm_free_hz(float k0)
{
    return fm_exp2f(fm_clampf(k0, 0.0f, 1.0f) * 12.0f); /* 1.0 Hz .. 4096 Hz */
}
FX_MINSIZE float fx_rm_track_ratio(float k0)
{
    return fm_exp2f(fx_rings_tune_st(k0) * (1.0f / 12.0f)); /* 0.25x .. 4.0x, fine cents around 1.00x */
}
FX_ALWAYS_INLINE float fx_rm_diode(float a)
{
    if (a <= 0.08f) return 0.0f;
    {
        float d = a - 0.08f;
        return (d * d) / (0.35f + 0.65f * a);
    }
}
FX_ALWAYS_INLINE float fx_rm_ch(float in, float ph, float wave)
{
    float s = fx_fast_sin01(ph);
    float sin_v = 0.225f * (s * fm_fabsf(s) - s) + s; /* <0.1% error smooth sine */
    float u = ph + 0.25f;
    float tri_v, car, ideal;
    if (u >= 1.0f) u -= 1.0f;
    tri_v = 1.0f - 4.0f * fm_fabsf(u - 0.5f);
    if (wave <= 0.5f) {
        car = sin_v + (tri_v - sin_v) * (wave * 2.0f);
        return in * car;
    } else {
        float w = (wave - 0.5f) * 2.0f;
        float sq = fx_clamp_in(sin_v * 4.5f, -1.0f, 1.0f);
        float diode_v;
        sq = sq * (1.5f - 0.5f * sq * sq);
        car = tri_v + (sq - tri_v) * w;
        ideal = in * car;
        diode_v = 0.65f * (fx_rm_diode(fm_fabsf(in + car)) - fx_rm_diode(fm_fabsf(in - car)));
        return ideal + (diode_v - ideal) * w;
    }
}

/* ----------------------------------------- upgraded stereo granular & Beady/Cloudy engine --- */
/* Fast symmetric rational mu-law-like 8-bit companding (0 B LUT, pure single-precision float). */
static FX_NOINLINE FX_MINSIZE int8_t fx_ulaw_enc(float x)
{
    float ax = x < 0.0f ? -x : x;
    float y;
    int32_t q;
    if (ax > 1.0f) ax = 1.0f;
    y = (ax * 16.0f) / (1.0f + 15.0f * ax);
    q = (int32_t)(y * 127.0f + 0.5f);
    if (q > 127) q = 127;
    return (int8_t)(x < 0.0f ? -q : q);
}

/* Exact inverse of fx_ulaw_enc(x) scaled to 0..32767 (256 B LUT; eliminates 700k fdiv/s in SCORCH & CLOUDY LO-FI). */
static const uint16_t FX_ULAW_DEC[128] = {
        0,    16,    33,    49,    66,    84,   101,   119,   137,   155,   174,   193,   212,   232,   252,   272,
      293,   313,   335,   356,   378,   401,   424,   447,   470,   494,   519,   544,   569,   595,   621,   648,
      676,   704,   732,   761,   791,   821,   852,   883,   915,   948,   982,  1016,  1051,  1087,  1123,  1161,
     1199,  1238,  1278,  1319,  1361,  1404,  1448,  1493,  1539,  1587,  1636,  1685,  1737,  1789,  1844,  1899,
     1956,  2015,  2075,  2138,  2202,  2268,  2336,  2406,  2478,  2553,  2630,  2710,  2792,  2877,  2965,  3056,
     3151,  3249,  3350,  3456,  3565,  3679,  3798,  3921,  4050,  4184,  4324,  4470,  4624,  4784,  4952,  5128,
     5314,  5508,  5714,  5930,  6159,  6401,  6658,  6930,  7220,  7529,  7858,  8211,  8589,  8996,  9436,  9910,
    10426, 10987, 11601, 12274, 13017, 13840, 14758, 15787, 16948, 18271, 19790, 21553, 23623, 26088, 29075, 32767
};

static inline int32_t fx_ulaw_i16(int8_t q)
{
    int32_t v = (int32_t)FX_ULAW_DEC[(q < 0 ? -q : q) & 127];
    return q < 0 ? -v : v;
}

/* Buffer sample rate ratio (relative to 44.1 kHz) and ring capacity per quality mode:
 *   0 COLD (16-bit 44.1 kHz):    46080 samp = 1.045 s
 *   1 SUNNY (12-bit 33.075 kHz): 46080 samp = 1.393 s
 *   2 TAPE (16-bit 22.05 kHz):   46080 samp = 2.089 s
 *   3 SCORCH (8-bit u-law 22k):  92160 samp = 4.179 s */
static inline float fx_gm_rate_scale(uint8_t qual)
{
    if (qual == BEADY_QUAL_SUNNY) return 0.75f;
    if (qual >= BEADY_QUAL_TAPE)  return 0.50f;
    return 1.0f;
}

FX_MINSIZE float fx_beads_max_s(uint8_t qual)
{
    if (qual == BEADY_QUAL_SUNNY)  return (float)FX_GRAIN_RING_LEN / (44100.0f * 0.75f);
    if (qual == BEADY_QUAL_TAPE)   return (float)FX_GRAIN_RING_LEN / (44100.0f * 0.50f);
    if (qual == BEADY_QUAL_SCORCH) return (float)(FX_GRAIN_RING_LEN * 2u) / (44100.0f * 0.50f);
    return (float)FX_GRAIN_RING_LEN / 44100.0f;
}

static inline float fx_gm_read_raw(const fx_grain_mem_t *__restrict gm, int32_t cap, float fcap,
                                   float fwp, float back, int is_ulaw)
{
    float rp = fwp - back;
    int32_t i0, i1;
    float frac;
    if (rp < 0.0f) rp += fcap;
    i0 = (int32_t)rp;
    if (i0 >= cap) i0 = 0;
    frac = rp - (float)i0;
    i1 = i0 + 1;
    if (i1 >= cap) i1 = 0;
    if (is_ulaw) {
        const int8_t *b8 = (const int8_t *)(const void *)gm->buf;
        int32_t s0 = fx_ulaw_i16(b8[i0]);
        int32_t s1 = fx_ulaw_i16(b8[i1]);
        return (float)s0 + (float)(s1 - s0) * frac;
    } else {
        int32_t s0 = gm->buf[i0];
        int32_t s1 = gm->buf[i1];
        return (float)s0 + (float)(s1 - s0) * frac;
    }
}

static FX_NOINLINE FX_MINSIZE float fx_gm_read_tap(const fx_grain_mem_t *__restrict gm, float back)
{
    int32_t cap = (int32_t)gm->buf_cap;
    return fx_gm_read_raw(gm, cap, (float)cap, (float)gm->write_pos, back, gm->active_qual == BEADY_QUAL_SCORCH);
}

static FX_NOINLINE FX_MINSIZE int fx_gm_write(fx_grain_mem_t *gm, float in, uint8_t qual)
{
    float x;
    if (qual == BEADY_QUAL_SUNNY) {
        /* 3-of-4 decimation (~33.075 kHz effective) + 12-bit quantization */
        gm->sunny_phase = (uint8_t)((gm->sunny_phase + 1u) & 3u);
        if (gm->sunny_phase == 3u) return 0;
        x = fx_soft_clip(in);
        gm->buf[gm->write_pos] = (int16_t)(((int32_t)(x * 32767.0f)) & ~15);
    } else if (qual >= BEADY_QUAL_TAPE) {
        /* 2:1 anti-aliased decimation (22.05 kHz): Tape = 16-bit, Scorched/Lo-Fi = 8-bit u-law */
        gm->aa_in += 0.62f * (in - gm->aa_in);
        gm->half_phase ^= 1u;
        if (gm->half_phase) return 0;
        x = fx_soft_clip(gm->aa_in);
        if (qual == BEADY_QUAL_SCORCH) {
            int8_t *b8 = (int8_t *)(void *)gm->buf;
            b8[gm->write_pos] = fx_ulaw_enc(x);
        } else {
            gm->buf[gm->write_pos] = (int16_t)(x * 32767.0f);
        }
    } else {
        x = fx_soft_clip(in);
        gm->buf[gm->write_pos] = (int16_t)(x * 32767.0f);
    }
    if (++gm->write_pos >= gm->buf_cap) gm->write_pos = 0u;
    return 1;
}

/* Beads GrainEnvelope (faithful to beads/dsp/grain_envelope.h):
 *   shape 0.00 = Square, 0.33 = Percussive Decay, 0.66 = Smooth Bell, 1.00 = Reverse Swell. */
static FX_NOINLINE FX_MINSIZE void fx_grain_env_start(fx_grain_t *g, float dur_samp, float shape)
{
    float s = fm_clampf(shape, 0.0f, 1.0f);
    float sus = 1.0f - 3.0f * s;
    float sh = (s - 0.33333333f) * 1.5f;
    float atk, rel, d_atk, d_sus, d_rel;
    if (sus < 0.0f) sus = 0.0f;
    if (sh < 0.0f) sh = 0.0f;
    else if (sh < 0.5f) sh = sh * sh * sh * 4.0f;
    atk = sh;
    rel = (1.0f - atk) * (1.0f - sus);
    d_atk = dur_samp * atk;
    if (d_atk < 22.0f * (1.0f + 3.0f * sus)) d_atk = 22.0f * (1.0f + 3.0f * sus);
    d_sus = dur_samp * sus;
    if (d_sus < 2.0f) d_sus = 2.0f;
    d_rel = dur_samp * rel;
    if (d_rel < 220.0f) d_rel = 220.0f;
    g->stage = 0u;
    g->env_ph = 0.0f;
    g->env_inc[0] = 1.0f / d_atk;
    g->env_inc[1] = 1.0f / d_sus;
    g->env_inc[2] = 1.0f / d_rel;
    g->smooth = atk < 0.5f ? 2.0f * atk : 2.0f - 2.0f * atk;
}

static inline float fx_grain_env_step(fx_grain_t *g)
{
    float v;
    if (g->stage >= 3u) return 0.0f;
    if (g->stage == 1u) {
        v = 1.0f;
    } else {
        float t = (g->stage == 0u) ? g->env_ph : (1.0f - g->env_ph);
        float base = (g->stage == 0u) ? t : (t * t) * (t * t);
        float ss = t * t * (3.0f - 2.0f * t);
        v = base + (ss - base) * g->smooth;
    }
    g->env_ph += g->env_inc[g->stage];
    if (g->env_ph >= 1.0f) {
        g->env_ph -= 1.0f;
        g->stage++;
        if (g->stage >= 3u) return 0.0f;
    }
    return v;
}

/* Beads Attenurandomizer helper: CW (>0) = per-grain uniform scatter; CCW (<0) = sparse dramatic outliers. */
static FX_NOINLINE FX_MINSIZE float fx_bd_rnd_grain(fx_slot_t *s, float base, float rnd, float range, int clamp01)
{
    float r, u, blend;
    if (rnd > -0.005f && rnd < 0.005f) return base;
    if (rnd > 0.0f) {
        blend = rnd;
    } else {
        blend = -rnd * fx_randf(s) * 3.0f;
        if (blend > 1.0f) blend = 1.0f;
        blend = blend * blend * blend;
    }
    u = clamp01 ? (fx_randf(s) * range - base) : ((fx_randf(s) * 2.0f - 1.0f) * range);
    r = base + u * blend;
    if (clamp01) r = fm_clampf(r, 0.0f, 1.0f);
    return r;
}

static FX_NOINLINE FX_MINSIZE float fx_bd_rw_step(fx_slot_t *s, fx_grain_mem_t *gm, int idx, float rnd)
{
    float step = (rnd <= 0.0f ? 0.000018f : 0.00014f) * 16.0f;
    float ph = gm->rw_phase[idx] + step;
    if (ph >= 1.0f) {
        ph -= 1.0f;
        gm->rw_from[idx] = gm->rw_to[idx];
        gm->rw_to[idx] = fx_randf(s) * 2.0f - 1.0f;
    }
    gm->rw_phase[idx] = ph;
    {
        float ss = ph * ph * (3.0f - 2.0f * ph);
        return (gm->rw_from[idx] + (gm->rw_to[idx] - gm->rw_from[idx]) * ss) * rnd;
    }
}

/* 4-allpass stereo diffuser inside fx_grain_mem_t (shared by Cloudy TEXTURE/SMEAR).
 * Operates in int16-scaled float space to avoid 7 float scale muls per sample across the 4 stages. */
static const uint16_t DIFF_LEN[4] = {113, 162, 241, 399};
static FX_NOINLINE FX_MINSIZE float fx_diffuse(fx_grain_mem_t *__restrict gm, float x)
{
    int16_t *__restrict buf = gm->diff_buf;
    float y = x * 32767.0f;
    int k;
    for (k = 0; k < 4; k++) {
        uint32_t pos = gm->diff_pos[k];
        float d = (float)buf[pos];
        float w = y + 0.625f * d;
        w = fx_clamp_in(w, -32767.0f, 32767.0f);
        buf[pos] = (int16_t)w;
        y = d - 0.625f * w;
        if (++pos >= DIFF_LEN[k]) pos = 0;
        gm->diff_pos[k] = (uint16_t)pos;
        buf += DIFF_LEN[k];
    }
    return y * (1.0f / 32767.0f);
}

static FX_NOINLINE FX_MINSIZE void fx_gm_reset(fx_slot_t *s, uint8_t qual, float init_back_s, uint32_t note_seq)
{
    fx_grain_mem_t *gm = &s->mem.grain;
    uint32_t j;
    uint32_t *w = (uint32_t *)(void *)gm;
    for (j = 0; j < sizeof(*gm) / 4u; j++) w[j] = 0u;
    gm->buf_cap = (qual == BEADY_QUAL_SCORCH) ? (uint32_t)(FX_GRAIN_RING_LEN * 2u) : (uint32_t)FX_GRAIN_RING_LEN;
    gm->gain = 1.0f;
    gm->lim_env = 1.0f;
    gm->active_qual = qual;
    gm->last_note_seq = note_seq;
    {
        float b = init_back_s * 44100.0f * fx_gm_rate_scale(qual);
        float maxb = (float)(gm->buf_cap - 4u);
        if (b < 4.0f) b = 4.0f;
        if (b > maxb) b = maxb;
        gm->bd_back[0] = b;
        gm->bd_back[1] = b;
    }
}

FX_MINSIZE float fx_cloud_size_s(float k2) { return 0.02f * fm_exp2f(k2 * 5.75f); } /* 20 ms .. ~1.07 s */
FX_MINSIZE int   fx_density_is_note(float k3) { return fm_fabsf(k3 - 0.5f) < 0.03f; }
FX_MINSIZE float fx_density_hz(float k3)
{
    float d = fm_fabsf(k3 - 0.5f) * 2.0f;
    if (d < 0.06f) return 0.0f; /* NOTE detent at noon */
    return 0.5f * fm_exp2f((d - 0.06f) / 0.94f * 8.0f); /* 0.5 .. 128 Hz */
}
FX_MINSIZE float fx_beads_time_s(float k1, float bpm, uint8_t qual)
{
    return fx_hybrid_time_s(k1, bpm, 0.010f, fx_beads_max_s(qual));
}
FX_MINSIZE float fx_beads_size_s(float k2, int *is_rev)
{
    /* Beads bipolar SIZE: < 0.333 reverse (long -> short), 0.333..0.97 forward (short -> long), >= 0.97 DELAY. */
    float norm;
    if (k2 < 0.333333f) {
        if (is_rev) *is_rev = 1;
        norm = 1.0f - (k2 * 3.0f);
    } else {
        if (is_rev) *is_rev = 0;
        norm = (k2 - 0.333333f) / (FX_BEADS_DELAY_K - 0.333333f);
    }
    norm = fm_clampf(norm, 0.0f, 1.0f);
    return 0.015f * fm_exp2f(norm * 6.1f); /* 15 ms .. ~1.03 s */
}

static FX_NOINLINE FX_MINSIZE void fx_grain_spawn_one(fx_slot_t *s, int is_beads, uint8_t qual,
                                                      const float k[4], float pitch_st, float pitch_ratio,
                                                      float base_back_s, float rscale, float maxb,
                                                      int random_rate, const float rnd[4], float stereo_w)
{
    fx_grain_mem_t *gm = &s->mem.grain;
    int i, pick = -1;
    float oldest_age = -1.0f;
    for (i = 0; i < FX_N_GRAINS; i++) {
        fx_grain_t *g = &gm->grains[i];
        if (g->stage >= 3u || g->len <= 0.0f) { pick = i; break; }
        if (g->age > oldest_age) { oldest_age = g->age; pick = i; }
    }
    if (pick < 0) return;
    {
        fx_grain_t *g = &gm->grains[pick];
        float pos01, size_s, shape01, gpitch, back_b, pan, spread;
        int rev = 0;
        if (is_beads) {
            float max_s = fx_beads_max_s(qual);
            float sz_k = fx_bd_rnd_grain(s, fm_clampf(k[1], 0.0f, FX_BEADS_DELAY_K - 0.005f),
                                         rnd[1], 0.65f, 1);
            float p_st = fx_bd_rnd_grain(s, pitch_st, rnd[2], 24.0f, 0);
            float t_n = fm_clampf(base_back_s / max_s, 0.0f, 1.0f);
            t_n = fx_bd_rnd_grain(s, t_n, rnd[0], 0.85f, 1);
            back_b = 4.0f + t_n * (maxb - 8.0f);
            size_s = fx_beads_size_s(sz_k, &rev);
            shape01 = fx_bd_rnd_grain(s, k[3], rnd[3], 1.0f, 1);
            gpitch = (p_st > -0.02f && p_st < 0.02f) ? 1.0f : fm_exp2f(p_st * (1.0f / 12.0f));
            spread = fm_fabsf(rnd[0]) + fm_fabsf(rnd[1]) + fm_fabsf(rnd[2]) + fm_fabsf(rnd[3])
                   + (random_rate ? 0.35f : 0.12f);
            if (spread > 1.0f) spread = 1.0f;
        } else {
            /* Cloudy Granular: K1 POS, K2 SIZE, K4 TEXTURE (<0.75 shape, >0.75 diffuser), P2 STEREO & RND */
            float jr = rnd[0]; /* Cloudy Page 2 K4 GRAIN RND (0..1) */
            pos01 = fm_clampf(k[0] + (fx_randf(s) * 2.0f - 1.0f) * jr * 0.28f, 0.0f, 1.0f);
            back_b = 24.0f + pos01 * (maxb - 48.0f);
            size_s = fx_cloud_size_s(k[1]) * (0.85f + fx_randf(s) * 0.30f);
            shape01 = k[3] < 0.75f ? (k[3] * (0.66f / 0.75f)) : 0.66f;
            gpitch = pitch_ratio * (1.0f + (fx_randf(s) * 2.0f - 1.0f) * jr * 0.04f);
            spread = stereo_w;
        }
        if (gpitch < 0.125f) gpitch = 0.125f;
        if (gpitch > 4.0f) gpitch = 4.0f;
        g->pos = back_b;
        g->pitch = (rev ? -gpitch : gpitch) * rscale;
        g->rev = (uint8_t)rev;
        g->len = size_s * 44100.0f;
        if (g->len < 440.0f) g->len = 440.0f;
        g->age = 0.0f;
        fx_grain_env_start(g, g->len, shape01);
        pan = 0.5f + (fx_randf(s) - 0.5f) * spread;
        pan = fm_clampf(pan, 0.0f, 1.0f);
        g->pan_l = (1.0f - pan) * (1.29f - 0.29f * (1.0f - pan));
        g->pan_r = pan * (1.29f - 0.29f * pan);
        s->last_grain = (uint8_t)pick;
        s->grain_spawn_count++;
    }
}

/* Block-level upgraded stereo granular + Beady multi-tap delay processor (44.1 kHz).
 * Handles both FX_GRAIN_BEADS (4 Quality modes, bipolar reverse SIZE, Beads GrainEnvelope, 4 Attenurandomizers,
 * NOTE seeding, smooth pitched stereo Delay mode) and FX_GRAIN_CLOUD (Granular with STEREO, LO-FI, SMEAR, RND, FB). */
static FX_NOINLINE FX_MINSIZE void fx_grain_process_block(fx_slot_t *__restrict s, int is_beads, uint8_t qual,
                                                          const float k[4], float pitch_st, float pitch_ratio,
                                                          float base_back_s, float rate_hz, uint8_t freeze,
                                                          const float rnd[4], float fb_amt, float stereo_w, float smear,
                                                          int note_trig, const float *__restrict in_l,
                                                          const float *__restrict in_r, int mono_in,
                                                          float *__restrict out_l, float *__restrict out_r, uint32_t n)
{
    static const float DIV_RATIOS[6] = {0.25f, 0.333333f, 0.5f, 0.666667f, 0.75f, 1.0f};
    fx_grain_mem_t *__restrict gm = &s->mem.grain;
    int is_ulaw = (qual == BEADY_QUAL_SCORCH);
    int32_t cap = (int32_t)gm->buf_cap;
    float fcap = (float)cap;
    float maxb = fcap - 6.0f;
    float rscale = fx_gm_rate_scale(qual);
    float lp_c = (qual == BEADY_QUAL_SCORCH) ? 0.42f
               : (qual == BEADY_QUAL_TAPE)   ? 0.68f
               : (qual == BEADY_QUAL_SUNNY)  ? 0.86f : 0.98f;
    float drive = (qual == BEADY_QUAL_SCORCH) ? 1.75f
                : (qual == BEADY_QUAL_TAPE)   ? 1.40f
                : (qual == BEADY_QUAL_SUNNY)  ? 1.20f : 1.00f;
    float fb_scale = fb_amt * 1.15f;
    float fb_sat_w = 0.45f + 0.55f * fb_amt;
    int random_rate = k[2] > 0.5f;
    int is_note = fx_density_is_note(k[2]);
    float spawn_period = rate_hz > 0.01f ? (44100.0f / rate_hz) : 0.0f;
    float tgt_d = (is_beads && k[1] >= FX_BEADS_DELAY_K) ? 1.0f : 0.0f;
    float dmix = 0.0f;
    float rc = (qual == BEADY_QUAL_SCORCH) ? 0.55f : 0.75f;
    float bw = fm_clampf(0.5f * (1.0f + rnd[1]), 0.0f, 1.0f);
    float tc = 0.05f + 0.95f * bw * bw;
    float div_r = 1.0f, r_scale = 1.0f;
    float win_b = 2646.0f * rscale;
    float inv_win_b = 1.0f / win_b;
    float tap_pw = fm_clampf(k[3], 0.12f, 0.95f);
    float tap_inv_pw = 1.0f / tap_pw;
    float tap_inv_1mpw = 1.0f / (1.0f - tap_pw);
    float tap_depth = fm_clampf((k[3] - 0.12f) * 1.15f, 0.0f, 1.0f);
    float wow_off = 0.0f;
    float target_b = base_back_s * 44100.0f * rscale;
    float p_eff = pitch_ratio, head_inc = (1.0f - pitch_ratio) * rscale * inv_win_b;
    float tap_inc = 1.0f / 882.0f;
    float gain_tgt = 1.0f;
    uint32_t si;

    if (!is_beads) {
        dmix = (k[3] > 0.75f ? (k[3] - 0.75f) * 4.0f : 0.0f) + smear * 0.85f;
        if (dmix > 1.0f) dmix = 1.0f;
        gm->delay_xfade = 0.0f;
    } else {
        if (k[2] < 0.47f) {
            int di = (int)(k[2] * (6.0f / 0.47f));
            if (di < 0) di = 0;
            if (di > 5) di = 5;
            div_r = DIV_RATIOS[di];
        } else if (k[2] > 0.53f) {
            r_scale = 1.0f - (k[2] - 0.53f) * 0.78f;
        }
    }

    for (si = 0u; si < n; si++) {
        float in_m = mono_in ? in_l[si] : 0.5f * (in_l[si] + in_r[si]);
        float gl = 0.0f, gr = 0.0f, wsum = 0.0f;
        int wrote;
        float fwp;

        /* Control-rate updates every 16 samples (2.75 kHz: wow/flutter, delay RW/pitch, tap rate) */
        if ((si & 15u) == 0u) {
            if (qual == BEADY_QUAL_SCORCH) {
                gm->bd_wow_ph += 0.95f * (16.0f / 44100.0f); if (gm->bd_wow_ph >= 1.0f) gm->bd_wow_ph -= 1.0f;
                gm->bd_flut_ph += 6.7f * (16.0f / 44100.0f); if (gm->bd_flut_ph >= 1.0f) gm->bd_flut_ph -= 1.0f;
                wow_off = (fx_fast_sin01(gm->bd_wow_ph) * 28.0f + fx_fast_sin01(gm->bd_flut_ph) * 6.0f) * rscale;
            }
            if (is_beads && gm->delay_xfade > 0.001f) {
                float rw_t = rnd[0] != 0.0f ? fx_bd_rw_step(s, gm, 0, rnd[0]) : 0.0f;
                float rw_p = rnd[2] != 0.0f ? fx_bd_rw_step(s, gm, 2, rnd[2]) : 0.0f;
                float period_s = gm->bd_back[0] / rscale;
                target_b = base_back_s * 44100.0f * rscale * (1.0f + rw_t * 0.15f) * div_r;
                if (target_b < 8.0f) target_b = 8.0f;
                if (target_b > maxb) target_b = maxb;
                p_eff = rw_p != 0.0f ? fm_exp2f(fm_clampf(pitch_st + rw_p * 12.0f, -24.0f, 24.0f) * (1.0f / 12.0f)) : pitch_ratio;
                head_inc = (1.0f - p_eff) * rscale * inv_win_b;
                if (period_s < 882.0f) period_s = 882.0f;
                tap_inc = 1.0f / period_s;
            }
        }

        /* Per-media feedback conditioning: DC blocker + media LPF + saturation + limiter. */
        {
            float fb_mono = 0.5f * (gm->fb_l + gm->fb_r);
            float dc = fb_mono - gm->dc_x[0] + 0.996f * gm->dc_y[0];
            float fb_in;
            gm->dc_x[0] = fb_mono; gm->dc_y[0] = dc;
            gm->lp_fb[0] += lp_c * (dc - gm->lp_fb[0]);
            fb_in = in_m + gm->lp_fb[0] * fb_scale;
            if (drive > 1.01f) fb_in = in_m + (fx_soft_clip(fb_in * drive) - in_m) * fb_sat_w;
            if ((si & 7u) == 0u) {
                float a = fm_fabsf(fb_in);
                float tgt = a > 0.92f ? (0.92f / a) : 1.0f;
                gm->lim_env += (tgt - gm->lim_env) * (tgt < gm->lim_env ? 0.48f : 0.004f);
            }
            fb_in *= gm->lim_env;
            wrote = freeze ? 0 : fx_gm_write(gm, fb_in, qual);
        }
        fwp = (float)gm->write_pos;

        /* Smooth Granular <-> Delay mode transition for Beady (~90 ms clickless crossfade) */
        if (is_beads && gm->delay_xfade != tgt_d) {
            gm->delay_xfade += (tgt_d - gm->delay_xfade) * (1.0f / 600.0f);
            if (gm->delay_xfade < 0.001f && tgt_d == 0.0f) gm->delay_xfade = 0.0f;
            if (gm->delay_xfade > 0.999f && tgt_d == 1.0f) gm->delay_xfade = 1.0f;
        }

        /* --- Granular path (runs unless 100% in Delay mode) --- */
        if (gm->delay_xfade < 0.999f) {
            int want_spawn = 0;
            if (is_note) {
                if (note_trig && si == 0u) want_spawn = 1;
            } else if (spawn_period > 0.0f) {
                gm->next_spawn -= 1.0f;
                if (gm->next_spawn <= 0.0f) {
                    want_spawn = 1;
                    gm->next_spawn = random_rate ? (spawn_period * 2.0f * fx_randf(s)) : spawn_period;
                }
            }
            if (want_spawn) {
                fx_grain_spawn_one(s, is_beads, qual, k, pitch_st, pitch_ratio,
                                   base_back_s, rscale, maxb, random_rate, rnd, stereo_w);
            }
            {
                int gi;
                float w_adv = wrote ? 1.0f : 0.0f;
                for (gi = 0; gi < FX_N_GRAINS; gi++) {
                    fx_grain_t *g = &gm->grains[gi];
                    float env, smp, rp;
                    if (g->stage >= 3u || g->len <= 0.0f) continue;
                    env = fx_grain_env_step(g);
                    if (g->stage >= 3u) { g->len = 0.0f; continue; }
                    rp = g->pos + wow_off;
                    if (rp < 2.0f) rp = 2.0f;
                    else if (rp > maxb) rp = maxb;
                    smp = fx_gm_read_raw(gm, cap, fcap, fwp, rp, is_ulaw) * env;
                    gl += smp * g->pan_l;
                    gr += smp * g->pan_r;
                    wsum += env;
                    g->pos += w_adv - g->pitch;
                    if (g->pos < 2.0f) g->pos += maxb - 4.0f;
                    else if (g->pos > maxb) g->pos -= maxb - 4.0f;
                    g->age += 1.0f;
                }
            }
            if ((si & 7u) == 0u) gain_tgt = wsum > 1.0f ? fm_rsqrtf(wsum) : 1.0f;
            gm->gain += (gain_tgt - gm->gain) * 0.0015f;
            {
                float gs = gm->gain * (0.85f / 32767.0f);
                gl *= gs;
                gr *= gs;
            }
        }

        /* --- Beady Upgraded Pitched Stereo Multi-Tap Delay path (SIZE >= 97%) --- */
        if (is_beads && gm->delay_xfade > 0.001f) {
            float dl_s, dr_s;
            gm->bd_back[0] += (target_b - gm->bd_back[0]) * 0.00035f;
            if (fm_fabsf(p_eff - 1.0f) < 0.003f) {
                dl_s = fx_gm_read_tap(gm, fx_clamp_in(gm->bd_back[0] + wow_off, 2.0f, maxb)) * (1.0f / 32767.0f);
                dr_s = fx_gm_read_tap(gm, fx_clamp_in(gm->bd_back[0] * r_scale + wow_off, 2.0f, maxb)) * (1.0f / 32767.0f);
            } else {
                float ph0 = gm->bd_head_ph;
                float ph1 = ph0 + 0.5f;
                float w0, w1, ds[2];
                int ch;
                if (ph1 >= 1.0f) ph1 -= 1.0f;
                gm->bd_head_ph += head_inc;
                if (gm->bd_head_ph >= 1.0f) gm->bd_head_ph -= 1.0f;
                else if (gm->bd_head_ph < 0.0f) gm->bd_head_ph += 1.0f;
                w0 = ph0 < 0.5f ? (2.0f * ph0) : (2.0f * (1.0f - ph0));
                w1 = 1.0f - w0;
                for (ch = 0; ch < 2; ch++) {
                    float bb = (ch ? (gm->bd_back[0] * r_scale) : gm->bd_back[0]) + wow_off;
                    float b0 = fx_clamp_in(bb + ph0 * win_b, 2.0f, maxb);
                    float b1 = fx_clamp_in(bb + ph1 * win_b, 2.0f, maxb);
                    ds[ch] = (fx_gm_read_tap(gm, b0) * w0 + fx_gm_read_tap(gm, b1) * w1) * (1.0f / 32767.0f);
                }
                dl_s = ds[0]; dr_s = ds[1];
            }
            if (k[3] > 0.12f) {
                float ph, tap_env;
                gm->bd_tap_ph += tap_inc;
                if (gm->bd_tap_ph >= 1.0f) gm->bd_tap_ph -= 1.0f;
                ph = gm->bd_tap_ph;
                tap_env = (ph < tap_pw) ? (ph * tap_inv_pw) : (1.0f - (ph - tap_pw) * tap_inv_1mpw);
                tap_env = 1.0f + (tap_env - 1.0f) * tap_depth;
                dl_s *= tap_env;
                dr_s *= tap_env;
            }
            gm->tone_lp[0] += tc * (dl_s - gm->tone_lp[0]);
            gm->tone_lp[1] += tc * (dr_s - gm->tone_lp[1]);
            dl_s = gm->tone_lp[0];
            dr_s = gm->tone_lp[1];
            gl += (dl_s - gl) * gm->delay_xfade;
            gr += (dr_s - gr) * gm->delay_xfade;
        }

        if (dmix > 0.005f) {
            float dm = fx_diffuse(gm, 0.5f * (gl + gr));
            gl += (dm - gl) * dmix;
            gr += (dm * 0.5f - gr) * dmix;
        }

        if (qual >= BEADY_QUAL_TAPE) {
            gm->aa_out[0] += rc * (gl - gm->aa_out[0]);
            gm->aa_out[1] += rc * (gr - gm->aa_out[1]);
            gl = gm->aa_out[0];
            gr = gm->aa_out[1];
        }

        gm->fb_l = gl;
        gm->fb_r = gr;
        out_l[si] = gl;
        out_r[si] = gr;
    }
}

static inline void fx_env_step(float *env, float mag, float atk, float rel)
{
    float e = *env + (mag - *env) * (mag > *env ? atk : rel);
    if (e < 1e-5f) e = 0.0f;
    *env = e;
}

static FX_NOINLINE FX_MINSIZE void fx_slot_ensure_mode(fx_slot_t *s, uint8_t algo, uint8_t sub_mode,
                                                       uint8_t cl_lofi, float k0, float bpm, uint32_t note_seq)
{
    uint8_t want_qual = (algo == FX_GRAIN_BEADS) ? (sub_mode < N_BEADY_QUAL ? sub_mode : BEADY_QUAL_COLD)
                      : (algo == FX_GRAIN_CLOUD && cl_lofi ? BEADY_QUAL_SCORCH : BEADY_QUAL_COLD);
    if (algo == s->last_algo) {
        if ((algo == FX_GRAIN_BEADS || algo == FX_GRAIN_CLOUD) && s->mem.grain.active_qual != want_qual) {
            fx_gm_reset(s, want_qual, fx_beads_time_s(k0, bpm, want_qual), note_seq);
        }
        return;
    }
    if (algo == FX_REVERB) {
        clouds_reverb_init(&s->mem.reverb);
        s->rv_lc[0] = s->rv_lc[1] = 0.0f;
    } else if (algo == FX_CLOUDY_STRETCH) {
        cloudy_fx_init(s->mem.grain_buf, sizeof(s->mem.grain_buf), CLOUDY_MODE_STRETCH);
    } else if (algo == FX_CLOUDY_LOOP) {
        cloudy_fx_init(s->mem.grain_buf, sizeof(s->mem.grain_buf), CLOUDY_MODE_LOOP);
    } else if (algo == FX_CLOUDY_SPECTRAL) {
        cloudy_fx_init(s->mem.grain_buf, sizeof(s->mem.grain_buf), CLOUDY_MODE_SPECTRAL);
    } else if (algo == FX_RINGS) {
        rings_fx_init(s->mem.grain_buf, sizeof(s->mem.grain_buf),
                      sub_mode < N_RINGS_MODEL ? (int)sub_mode : RINGS_MODEL_MODAL);
    } else if (algo == FX_DRYAD) {
        dryad_init((dryad_t *)(void *)s->mem.grain_buf, 0x44525941u);
    } else if (algo == FX_TRYAD) {
        tryad_init((tryad_t *)(void *)s->mem.grain_buf, 0x54525941u);
    } else if (algo == FX_SAP) {
        sap_init((sap_state_t *)(void *)s->mem.grain_buf, 0x53415021u);
    } else if (algo == FX_DISTORT) {
        int c;
        for (c = 0; c < 2; c++) {
            s->dist_hp1[c] = s->dist_hp2[c] = s->dist_lp[c] = 0.0f;
            s->crush_phase[c] = s->crush_hold[c] = 0.0f;
            s->bark_sag[c] = 0.0f;
        }
        s->rm_phase = 0.0f;
    } else if (algo == FX_GRAIN_BEADS || algo == FX_GRAIN_CLOUD) {
        fx_gm_reset(s, want_qual, fx_beads_time_s(k0, bpm, want_qual), note_seq);
    } else {
        uint32_t j;
        uint32_t *w = (uint32_t *)s->mem.grain_buf;
        for (j = 0; j < FX_GRAIN_BUF_LEN / 2u; j++) w[j] = 0u;
        s->grain_write = 0;
        s->pp_back = fx_pp_time_s(k0, bpm) * 44100.0f;
        s->pp_write = 0;
        s->pp_lp[0] = s->pp_lp[1] = 0.0f;
        s->rm_lp[0] = s->rm_lp[1] = 0.0f;
        s->td_back = fx_td_time_s(k0, bpm) * 44100.0f;
        s->td_wow_ph = 0.0f;
        s->td_flut_ph = 0.0f;
        s->td_lp = 0.0f;
        s->td_hp = 0.0f;
        s->td_hiss_lp = 0.0f;
        s->td_drop_env = 1.0f;
        s->crush_phase[0] = 0.0f;
        s->crush_phase[1] = 1.0f;
        s->crush_hold[0] = 0.0f;
        s->crush_hold[1] = 0.0f;
        s->bark_sag[0] = 0.0f;
        s->rm_lp[0] = s->rm_lp[1] = 0.0f;
    }
    s->env_in = 0.0f;
    s->env_wet = 0.0f;
    s->last_algo = algo;
}

static inline int fx_dest_slot0(uint8_t d)
{
    /* 0..3 = FX1 K1..K4, 4 = FX1 MIX, 5 = FX1 ALGO param, 6 = FX1 FREEZE, -1 = none */
    if (d >= LFODEST_FXK1 && d <= LFODEST_FXKA) return (int)(d - LFODEST_FXK1);
    if (d == LFODEST_FX1_FRZ) return 6;
    return -1;
}

static inline int fx_dest_slot1(uint8_t d)
{
    /* 0..3 = FX2 K1..K4 (REV DCY/LO/HI/WID), 4 = FX2 MIX (REV MIX), 5 = FX2 ALGO param (FX2 KA), 6 = FX2 FREEZE */
    switch (d) {
    case LFODEST_REV_DCY: return 0;
    case LFODEST_REV_LO:  return 1;
    case LFODEST_REV_HI:  return 2;
    case LFODEST_REV_WID: return 3;
    case LFODEST_REV_MIX: return 4;
    case LFODEST_FX2_KA:  return 5;
    case LFODEST_FX2_FRZ: return 6;
    default:              return -1;
    }
}

static FX_NOINLINE FX_MINSIZE void fx_dist_prep(uint8_t dt, float k0, float k2, float k3,
                         int *is_hp, float *tone_a, float *d_drive,
                         float *crush_step, float *crush_levels, float *crush_inv_levels, float *crush_gain)
{
    float fc = fx_dist_tone_hz(k3, is_hp); /* TONE is consistently K4 across all 6 distortion/bitcrush modes */
    *tone_a = fc > 0.0f ? (fc / (fc + 7018.7f)) : 0.0f;
    if (dt == DIST_CRUSH) {
        *d_drive = 1.0f;
        *crush_step = k0 < 0.01f ? 1.0f : (fx_crush_rate_hz(k0) * (1.0f / 44100.0f));
        *crush_levels = k2 < 0.01f ? 0.0f : fm_exp2f(fx_crush_bits(k2) - 1.0f);
        *crush_inv_levels = (*crush_levels > 0.0f) ? (1.0f / *crush_levels) : 1.0f;
        *crush_gain = 1.0f + k2 * 3.0f;
    } else {
        *d_drive = fx_dist_drive(dt, k0);
        *crush_step = 1.0f;
        *crush_levels = 0.0f;
        *crush_inv_levels = 1.0f;
        *crush_gain = 1.0f;
    }
}

typedef struct {
    float c_rate, c_back_s, c_pitch_st, c_pitch;
    float pp_target, pp_fb, pp_c, pp_c_hp, pp_w;
    fx_td_p_t td;
    float rm_inc, rm_wave, rm_spread, rm_mix;
    int d_hp, rm_post;
    float d_tone_a, d_drive, d_cstep, d_clevels, d_cinv_levels, d_cgain;
    uint8_t cur_dist;
} fx_prep_t;

static FX_NOINLINE FX_MINSIZE void fx_slot_prep(fx_prep_t *pr, uint8_t fx_algo, uint8_t base_dist, float base_pitch,
                                                float base_width, float tempo_bpm, float track_hz,
                                                const float k[4], const uint8_t bark_p2[5],
                                                float td_width, uint8_t fx_freeze, float ma)
{
    float pitch_st = ma != 0.0f ? fm_clampf(base_pitch + ma * 24.0f, -24.0f, 24.0f) : base_pitch;
    if (fx_algo == FX_DISTORT) {
        if (ma != 0.0f) {
            int dt = (int)base_dist + (int)fm_floorf(ma * (float)(N_DIST - 1) + 0.5f);
            if (dt < 0) dt = 0;
            if (dt >= N_DIST) dt = N_DIST - 1;
            pr->cur_dist = (uint8_t)dt;
        } else {
            pr->cur_dist = base_dist < N_DIST ? base_dist : DIST_SCURVE;
        }
        fx_dist_prep(pr->cur_dist, k[0], k[2], k[3],
                     &pr->d_hp, &pr->d_tone_a, &pr->d_drive, &pr->d_cstep, &pr->d_clevels, &pr->d_cinv_levels, &pr->d_cgain);
        pr->rm_mix = (float)bark_p2[3] * 0.01f;
        pr->rm_post = (bark_p2[4] & 2u) != 0u;
        if (pr->rm_mix > 0.001f) {
            float rk0 = (float)bark_p2[0] * 0.01f;
            float hz = (bark_p2[4] & 1u) ? (track_hz * fx_rm_track_ratio(rk0)) : fx_rm_free_hz(rk0);
            pr->rm_inc = fm_clampf(hz, 0.5f, 16000.0f) * (1.0f / 44100.0f);
            pr->rm_wave = (float)bark_p2[1] * 0.01f;
            pr->rm_spread = (float)bark_p2[2] * 0.01f;
        }
    } else if (fx_algo == FX_GRAIN_CLOUD) {
        pr->c_rate = fx_density_hz(k[2]);
        pr->c_pitch_st = pitch_st;
        pr->c_pitch = (pitch_st > -0.01f && pitch_st < 0.01f) ? 1.0f : fm_exp2f(pitch_st * (1.0f / 12.0f));
    } else if (fx_algo == FX_GRAIN_BEADS) {
        uint8_t qual = base_dist < N_BEADY_QUAL ? base_dist : BEADY_QUAL_COLD;
        pr->c_back_s = fx_beads_time_s(k[0], tempo_bpm, qual);
        pr->c_rate = fx_density_hz(k[2]);
        pr->c_pitch_st = pitch_st;
        pr->c_pitch = (pitch_st > -0.01f && pitch_st < 0.01f) ? 1.0f : fm_exp2f(pitch_st * (1.0f / 12.0f));
    } else if (fx_algo == FX_PINGPONG) {
        float tone = fm_clampf(k[3], 0.0f, 1.0f);
        pr->pp_target = fx_pp_time_s(k[0], tempo_bpm) * 44100.0f;
        pr->pp_fb = 0.95f * fm_clampf(k[1], 0.0f, 1.0f);
        if (tone < 0.48f) {
            float fc = 300.0f * fm_exp2f((tone * (1.0f / 0.48f)) * 5.3219f); /* 300 Hz .. 12 kHz LP */
            float w = 6.2831853f * fc * (1.0f / 44100.0f);
            pr->pp_c = w / (1.0f + w);
            pr->pp_c_hp = 0.0f;
        } else if (tone > 0.52f) {
            float fc = 80.0f * fm_exp2f(((tone - 0.52f) * (1.0f / 0.48f)) * 5.8138f); /* 80 Hz .. 4.5 kHz HP */
            float w = 6.2831853f * fc * (1.0f / 44100.0f);
            pr->pp_c = 1.0f;
            pr->pp_c_hp = w / (1.0f + w);
        } else {
            pr->pp_c = 1.0f;
            pr->pp_c_hp = 0.0f;
        }
        pr->pp_w = fm_clampf(base_width + ma, 0.0f, 1.0f);
    } else if (fx_algo == FX_TAPE_DELAY) {
        fx_td_prep(&pr->td, k[0], k[1], k[2], k[3], fm_clampf(base_width + ma, 0.0f, 1.0f),
                   tempo_bpm, base_pitch, td_width, fx_freeze);
    }
}

static FX_NOINLINE FX_MINSIZE void fx_rm_apply_block(fx_slot_t *__restrict s, const fx_prep_t *__restrict pr,
                                                     float *__restrict bl, float *__restrict br, uint32_t n)
{
    float rm_ph = s->rm_phase;
    float rm_inc = pr->rm_inc;
    float rm_sp = 0.5f * pr->rm_spread;
    float rm_wave = pr->rm_wave;
    float rm_mix = pr->rm_mix;
    uint32_t i;
    for (i = 0u; i < n; i++) {
        float ph[2];
        int ch;
        ph[0] = rm_ph;
        ph[1] = rm_ph + rm_sp;
        if (ph[1] >= 1.0f) ph[1] -= 1.0f;
        rm_ph += rm_inc;
        if (rm_ph >= 1.0f) rm_ph -= fm_floorf(rm_ph);
        for (ch = 0; ch < 2; ch++) {
            float *dst = ch ? &br[i] : &bl[i];
            float v = *dst;
            *dst = v + (fx_rm_ch(v, ph[ch], rm_wave) - v) * rm_mix;
        }
    }
    s->rm_phase = rm_ph;
}

static FX_NOINLINE FX_MINSIZE void fx_bark_process_block(fx_slot_t *__restrict s, const fx_prep_t *__restrict pr,
                                                         const float k[4], const float *__restrict in_l,
                                                         const float *__restrict in_r, int mono_in,
                                                         float *__restrict out_l, float *__restrict out_r, uint32_t n)
{
    int has_rm = pr->rm_mix > 0.001f;
    int rm_pre = has_rm && !pr->rm_post;
    uint8_t dt = pr->cur_dist;
    int has_asym = (dt != DIST_DRYAD && dt != DIST_CRUSH && k[2] > 0.005f);
    int nch = (!mono_in || has_rm || dt == DIST_DRYAD || has_asym) ? 2 : 1;
    int do_hp = pr->d_hp && pr->d_tone_a > 0.0f;
    int do_lp = !pr->d_hp && pr->d_tone_a > 0.0f;
    float tone_a = pr->d_tone_a;
    float drive = pr->d_drive;
    float lvl = k[1];
    int dryad_bypass = (k[0] < 0.005f && k[2] < 0.005f);
    float d_bias = 0.34f * k[0] + 0.14f * k[2];
    float d_dc = fx_soft_clip(d_bias);
    float d_fmix = fx_clamp_in(0.18f * k[0] * k[0] + 0.72f * k[2], 0.0f, 0.85f);
    float d_norm = 1.0f - 0.28f * d_dc;
    float d_wtri = (1.0f - 0.52f * d_fmix) * d_norm;
    float d_wfld = (0.78f * d_fmix) * d_norm;
    int d_has_fld = d_fmix > 0.005f;
    float asym_b = 0.45f * k[2];
    float asym_dc0 = has_asym ? fx_dist_curve(dt, asym_b) : 0.0f;
    float asym_dc1 = has_asym ? fx_dist_curve(dt, -asym_b) : 0.0f;
    const float *src_l = in_l;
    const float *src_r = in_r;
    uint32_t si;

    if (rm_pre) {
        for (si = 0u; si < n; si++) {
            float dl = in_l[si];
            out_l[si] = dl;
            out_r[si] = mono_in ? dl : in_r[si];
        }
        fx_rm_apply_block(s, pr, out_l, out_r, n);
        src_l = out_l;
        src_r = out_r;
        mono_in = 0;
    }

    for (si = 0u; si < n; si++) {
        float sig[2];
        int ch;
        sig[0] = src_l[si];
        sig[1] = mono_in ? sig[0] : src_r[si];
        for (ch = 0; ch < nch; ch++) {
            float x = sig[ch], wet;
            if (do_hp) {
                s->dist_hp1[ch] += tone_a * (x - s->dist_hp1[ch]);
                x -= s->dist_hp1[ch];
                s->dist_hp2[ch] += tone_a * (x - s->dist_hp2[ch]);
                x -= s->dist_hp2[ch];
            }
            if (dt == DIST_DRYAD) {
                if (dryad_bypass) {
                    wet = x;
                } else {
                    float ax = fm_fabsf(x);
                    float sag = s->bark_sag[ch];
                    float sag_c, dr, bias, dc, tri, fld;
                    sag += (ax > sag ? 0.012f : 0.0005f) * (ax - sag);
                    s->bark_sag[ch] = sag;
                    sag_c = sag > 1.2f ? 1.2f : (sag < 0.0f ? 0.0f : sag);
                    dr = x * drive * (1.0f - 0.28f * sag_c);
                    bias = ch ? -d_bias : d_bias;
                    dc = ch ? -d_dc : d_dc;
                    tri = fx_soft_clip(dr + bias) - dc;
                    fld = d_has_fld ? fx_soft_clip(fx_tri_fold(dr * 0.55f) * 1.45f) : 0.0f;
                    wet = fx_soft_clip(tri * d_wtri + fld * d_wfld);
                }
            } else if (dt == DIST_CRUSH) {
                float cp = s->crush_phase[ch] + pr->d_cstep;
                if (cp >= 1.0f) {
                    cp -= 1.0f;
                    if (cp >= 1.0f) cp = 0.0f;
                    if (pr->d_clevels <= 0.0f) {
                        s->crush_hold[ch] = fx_clamp_in(x, -1.0f, 1.0f);
                    } else {
                        float xs = fx_clamp_in(x * pr->d_cgain, -1.0f, 1.0f);
                        s->crush_hold[ch] = fx_clamp_in(fm_floorf(xs * pr->d_clevels + 0.5f) * pr->d_cinv_levels, -1.0f, 1.0f);
                    }
                }
                s->crush_phase[ch] = cp;
                wet = s->crush_hold[ch];
            } else if (has_asym) {
                float b = ch ? -asym_b : asym_b;
                float dc = ch ? asym_dc1 : asym_dc0;
                wet = fx_clamp_in(fx_dist_curve(dt, x * drive + b) - dc, -1.0f, 1.0f);
            } else {
                wet = fx_dist_curve(dt, x * drive);
            }
            if (do_lp) {
                s->dist_lp[ch] += tone_a * (wet - s->dist_lp[ch]);
                wet = s->dist_lp[ch];
            }
            sig[ch] = wet * lvl;
        }
        out_l[si] = sig[0];
        out_r[si] = (nch == 1) ? sig[0] : sig[1];
    }

    if (has_rm && pr->rm_post) {
        fx_rm_apply_block(s, pr, out_l, out_r, n);
    }
}

static FX_NOINLINE FX_MINSIZE void fx_env_bypass(fx_slot_t *s, const float *buf_l, const float *buf_r,
                                                 uint32_t n, int mono_in, int wet_tracks_in, float wet_rel)
{
    uint32_t i;
    for (i = 0; i < n; i += 8u) {
        float mag = buf_l ? (mono_in ? fm_fabsf(buf_l[i]) : 0.5f * (fm_fabsf(buf_l[i]) + fm_fabsf(buf_r[i]))) : 0.0f;
        fx_env_step(&s->env_in, mag, buf_l ? 0.11f : 0.16f, buf_l ? 0.00176f : 0.0040f);
        fx_env_step(&s->env_wet, wet_tracks_in ? mag : 0.0f, 0.105f, wet_rel);
    }
}

static FX_NOINLINE FX_MINSIZE float fx_chunk_mid_mod(float cur_k[4], uint8_t *cur_freeze,
                                                     const float *lfo, int sl, float dr0, float dr1, int sd, uint32_t n)
{
    float mid_lfo = (lfo && sl >= 0) ? lfo[(n >> 1) >> 3] : 0.0f;
    float mid_dr = sd >= 0 ? 0.5f * (dr0 + dr1) : 0.0f;
    if (sl >= 0 && sl < 4) cur_k[sl] = fm_clampf(cur_k[sl] + mid_lfo, 0.0f, 1.0f);
    if (sd >= 0 && sd < 4) cur_k[sd] = fm_clampf(cur_k[sd] + mid_dr, 0.0f, 1.0f);
    if (cur_freeze && (sl == 6 || sd == 6)) {
        float mf = (sl == 6 ? mid_lfo : 0.0f) + (sd == 6 ? mid_dr : 0.0f);
        *cur_freeze = (uint8_t)(mf >= 0.0f);
    }
    return (sl == 5 ? mid_lfo : 0.0f) + (sd == 5 ? mid_dr : 0.0f);
}

typedef struct {
    fx_slot_t *s;
    float *buf_l, *buf_r;
    const float *lfo;
    float base_mix, dr0, dd, wet_rel;
    int mono_in, sl, sd;
} fx_mix_ctx_t;

static FX_NOINLINE FX_MINSIZE void fx_chunk_mix(const fx_mix_ctx_t *__restrict mc,
                                                const float *__restrict wet_l, const float *__restrict wet_r,
                                                uint32_t off, uint32_t chunk)
{
    uint32_t i;
    fx_slot_t *__restrict s = mc->s;
    float *__restrict bl = mc->buf_l + off;
    float *__restrict br = mc->buf_r + off;
    const float *__restrict lfo = mc->lfo;
    int mono_in = mc->mono_in, sl = mc->sl, sd = mc->sd;
    int mod_mix = (sl == 4 && lfo) || (sd == 4);
    float fixed_mix = fm_clampf(mc->base_mix, 0.0f, 1.0f);
    float base_mix = mc->base_mix, dr0 = mc->dr0, dd = mc->dd, wet_rel = mc->wet_rel;
    for (i = 0; i < chunk; i++) {
        float dl = bl[i], dr = mono_in ? dl : br[i];
        float mix = fixed_mix;
        float wl = wet_l[i], wr = wet_r[i];
        if (mod_mix) {
            mix = base_mix;
            if (sl == 4 && lfo) mix += lfo[(off + i) >> 3];
            if (sd == 4) mix += dr0 + dd * (float)(off + i);
            mix = fx_clamp_in(mix, 0.0f, 1.0f);
        }
        if ((i & 7u) == 0u) {
            float mag = mono_in ? fm_fabsf(dl) : 0.5f * (fm_fabsf(dl) + fm_fabsf(dr));
            fx_env_step(&s->env_in, mag, 0.11f, 0.00176f);
            fx_env_step(&s->env_wet, 0.5f * (fm_fabsf(wl) + fm_fabsf(wr)) * mix, 0.105f, wet_rel);
        }
        bl[i] = dl + (wl - dl) * mix;
        br[i] = dr + (wr - dr) * mix;
    }
}

static FX_NOINLINE FX_MINSIZE void fx_slot_process_block(fx_state_t *fx, const patch_t *p_in, int slot_idx,
                                  uint8_t fx_algo, float base_mix, float *buf_l, float *buf_r, int mono_in,
                                  const float *lfo, int sl, float dr0, float dr1, int sd, uint32_t n)
{
    fx_slot_t *s = &fx->slot[slot_idx];
    float track_hz = fx->rm_track_hz;
    float track_note = fx->rm_track_note;
    uint32_t note_seq = fx->note_seed_seq;
    uint8_t base_dist = slot_idx ? p_in->fx2_dist_type : p_in->fx_dist_type;
    int8_t  pitch_i   = slot_idx ? p_in->fx2_pitch     : p_in->fx_pitch;
    uint8_t fx_freeze = slot_idx ? p_in->fx2_freeze    : p_in->fx_freeze;
    float   base_width = slot_idx ? p_in->fx2_width    : p_in->fx_width;
    float   tempo_bpm  = p_in->tempo_bpm;
    const int8_t  *bd_rnd = slot_idx ? p_in->fx2_bd_rnd : p_in->fx_bd_rnd;
    uint8_t        bd_fb  = slot_idx ? p_in->fx2_bd_fb  : p_in->fx_bd_fb;
    const uint8_t *cl_p2  = slot_idx ? p_in->fx2_cl_p2  : p_in->fx_cl_p2;
    uint8_t        cl_fb  = slot_idx ? p_in->fx2_cl_fb  : p_in->fx_cl_fb;
    const uint8_t *bark_p2 = slot_idx ? p_in->fx2_bark_p2 : p_in->fx_bark_p2;
    uint8_t        td_w_raw = slot_idx ? p_in->fx2_td_width : p_in->fx_td_width;
    float          td_width = (td_w_raw == 0u) ? 1.0f : ((float)(td_w_raw > 101u ? 100u : (td_w_raw - 1u)) * 0.01f);
    float base_k[4];
    float cur_k[4];
    float cur_mix = base_mix;
    float base_pitch = fx_pitch_to_st(pitch_i);
    float dd = (n && sd >= 0) ? (dr1 - dr0) / (float)n : 0.0f;
    fx_mix_ctx_t mc;
    float wet_l[128], wet_r[128]; /* shared across RINGS/CLOUDY, DRYAD/TRYAD, SAP, GRAIN, BARK (~2 KiB less Core-2 stack) */
    uint32_t i;

    mc.s = s; mc.buf_l = buf_l; mc.buf_r = buf_r; mc.lfo = lfo;
    mc.base_mix = base_mix; mc.dr0 = dr0; mc.dd = dd; mc.wet_rel = 0.00112f;
    mc.mono_in = mono_in; mc.sl = sl; mc.sd = sd;

    if (slot_idx) {
        base_k[0] = p_in->rev_decay; base_k[1] = p_in->rev_lo_damp;
        base_k[2] = p_in->rev_hi_damp; base_k[3] = p_in->rev_width;
    } else {
        base_k[0] = p_in->fx_k[0]; base_k[1] = p_in->fx_k[1];
        base_k[2] = p_in->fx_k[2]; base_k[3] = p_in->fx_k[3];
    }
    for (i = 0; i < 4u; i++) cur_k[i] = base_k[i];

    if (fx_algo == FX_NONE) {
        s->last_algo = FX_NONE;
        s->env_in = 0.0f;
        s->env_wet = 0.0f;
        return;
    }

    fx_slot_ensure_mode(s, fx_algo, base_dist, cl_p2[1], base_k[0], tempo_bpm, note_seq);

    if (fx_algo == FX_REVERB) {
        float mid_lfo = (lfo && sl >= 0) ? lfo[(n >> 1) >> 3] : 0.0f;
        float mid_dr = sd >= 0 ? 0.5f * (dr0 + dr1) : 0.0f;
        float ma = fx_chunk_mid_mod(cur_k, 0, lfo, sl, dr0, dr1, sd, n);
        float cur_wid = fm_clampf(base_width + ma, 0.0f, 1.0f);
        if (sl == 4) cur_mix = fm_clampf(cur_mix + mid_lfo, 0.0f, 1.0f);
        if (sd == 4) cur_mix = fm_clampf(cur_mix + mid_dr, 0.0f, 1.0f);

        if (cur_mix <= 0.001f) {
            fx_env_bypass(s, buf_l, buf_r, n, mono_in, 0, 0.00112f);
            return;
        }
        for (i = 0; i < n; i += 8u) {
            float mag = mono_in ? fm_fabsf(buf_l[i]) : 0.5f * (fm_fabsf(buf_l[i]) + fm_fabsf(buf_r[i]));
            fx_env_step(&s->env_in, mag, 0.11f, 0.00176f);
        }
        {
            float dcy = cur_k[0], lo_k = cur_k[1], hi = cur_k[2];
            float diff = fx_reverb_diffuse(cur_k[3]);
            float time = fm_clampf(0.35f + 0.63f * dcy, 0.0f, 0.98f);
            float lp = 0.97f - 0.37f * hi;
            float fc = 10.0f * fm_exp2f(7.0f * lo_k);
            float c = fm_clampf(FM_TWO_PI * fc / 44100.0f, 0.0f, 1.0f);
            clouds_reverb_set(&s->mem.reverb, 1.0f, time, diff, lp, 0.4f);
            clouds_reverb_process_mix(&s->mem.reverb, buf_l, buf_r, n, c, 2.0f * cur_wid, cur_mix, s->rv_lc);
        }
        for (i = 0; i < n; i += 8u) {
            float mag = 0.5f * (fm_fabsf(buf_l[i]) + fm_fabsf(buf_r[i])) * cur_mix;
            fx_env_step(&s->env_wet, mag, 0.105f, 0.00112f);
        }
        return;
    }

    if (fx_algo == FX_RINGS || fx_is_cloudy_wrap(fx_algo)) {
        /* Chunked Rings / Cloudy Stretch / Looping Delay / Spectral (64-sample chunks keep Core-2 stack small). */
        rings_fx_params_t rp;
        cloudy_params_t cp;
        float *in_m = wet_l + 64; /* reuse upper half of wet_l[128] for 64-sample mono fold-down (0 extra stack) */
        uint8_t cur_freeze = fx_freeze;
        float ma = fx_chunk_mid_mod(cur_k, &cur_freeze, lfo, sl, dr0, dr1, sd, n);
        uint32_t off = 0u;

        if (fx_algo == FX_RINGS) {
            uint8_t rmodel = base_dist < N_RINGS_MODEL ? base_dist : RINGS_MODEL_MODAL;
            if (ma != 0.0f) {
                int rm = (int)rmodel + (int)fm_floorf(ma * (float)(N_RINGS_MODEL - 1) + 0.5f);
                if (rm < 0) rm = 0;
                if (rm >= N_RINGS_MODEL) rm = N_RINGS_MODEL - 1;
                rmodel = (uint8_t)rm;
            }
            rp.structure = cur_k[0];
            rp.brightness = cur_k[1];
            rp.damping = cur_k[2];
            rp.tune_st = fx_rings_tune_st(cur_k[3]);
            rp.base_note = track_note;
            rp.model = rmodel;
        } else {
            int mode = fx_algo == FX_CLOUDY_STRETCH ? CLOUDY_MODE_STRETCH
                     : fx_algo == FX_CLOUDY_LOOP ? CLOUDY_MODE_LOOP : CLOUDY_MODE_SPECTRAL;
            if (fx_algo == FX_CLOUDY_LOOP && !cur_freeze) {
                float max_s = cloudy_fx_loop_max_s(s->mem.grain_buf);
                cp.position = fm_clampf(fx_hybrid_time_s(cur_k[0], tempo_bpm, 0.015f, max_s) / max_s, 0.0f, 1.0f);
            } else {
                cp.position = cur_k[0];
            }
            cp.size = cur_k[1];
            cp.k3 = cur_k[2];
            cp.texture = cur_k[3];
            cp.pitch_st = fm_clampf(base_pitch + ma * 24.0f, -24.0f, 24.0f);
            cp.stereo = (float)cl_p2[0] * 0.01f;
            cp.lofi = (uint8_t)(cl_p2[1] != 0u);
            cp.smear = (float)cl_p2[2] * 0.01f;
            cp.extra_fb = (float)cl_fb * 0.01f;
            cp.freeze = cur_freeze;
            cp.mode = (uint8_t)mode;
        }
        while (off < n) {
            uint32_t chunk = n - off;
            const float *src;
            if (chunk > 64u) chunk = 64u;
            if (mono_in) {
                src = buf_l + off;
            } else {
                for (i = 0; i < chunk; i++) in_m[i] = 0.5f * (buf_l[off + i] + buf_r[off + i]);
                src = in_m;
            }
            if (fx_algo == FX_RINGS)
                rings_fx_process_block(s->mem.grain_buf, &rp, src, wet_l, wet_r, chunk);
            else
                cloudy_fx_process_block(s->mem.grain_buf, &cp, src, wet_l, wet_r, chunk);
            fx_chunk_mix(&mc, wet_l, wet_r, off, chunk);
            off += chunk;
        }
        return;
    }

    if (fx_algo == FX_DRYAD || fx_algo == FX_TRYAD) {
        /* Chunked stereo coupled resonators (128-sample chunks halve per-block setup calls while fitting Core-2 stack). */
        int is_try = (fx_algo == FX_TRYAD);
        uint8_t cur_freeze = fx_freeze;
        float ma = fx_chunk_mid_mod(cur_k, &cur_freeze, lfo, sl, dr0, dr1, sd, n);
        float cur_morph = fm_clampf(base_width + ma, 0.0f, 1.0f);
        uint32_t off = 0u;
        if (is_try) {
            tryad_t *tr = (tryad_t *)(void *)s->mem.grain_buf;
            tryad_set_note(tr, track_note);
            tryad_set_params(tr, cur_k[0], cur_k[1], cur_k[2], cur_k[3],
                             cur_freeze ? 0.90f : 0.22f, cur_morph);
        } else {
            dryad_t *dr = (dryad_t *)(void *)s->mem.grain_buf;
            dryad_set_note(dr, track_note);
            dryad_set_params(dr, cur_k[0], cur_k[1], cur_k[2], cur_k[3],
                             cur_freeze ? 0.90f : 0.22f, cur_morph);
        }
        while (off < n) {
            uint32_t chunk = n - off;
            if (chunk > 128u) chunk = 128u;
            if (is_try)
                tryad_render_fx((tryad_t *)(void *)s->mem.grain_buf, buf_l + off, mono_in ? 0 : (buf_r + off),
                                wet_l, wet_r, chunk, 44100.0f);
            else
                dryad_render_fx((dryad_t *)(void *)s->mem.grain_buf, buf_l + off, mono_in ? 0 : (buf_r + off),
                                wet_l, wet_r, chunk, 44100.0f);
            fx_chunk_mix(&mc, wet_l, wet_r, off, chunk);
            off += chunk;
        }
        return;
    }

    if (fx_algo == FX_SAP) {
        /* 5-algorithm SAP stereo phase/chorus hybrid (128-sample chunks halve per-block setup calls). */
        float ma = fx_chunk_mid_mod(cur_k, 0, lfo, sl, dr0, dr1, sd, n);
        uint8_t smode = base_dist < N_SAP_MODE ? base_dist : SAP_LATEX;
        uint32_t off = 0u;
        if (ma != 0.0f) {
            int sm = (int)smode + (int)fm_floorf(ma * (float)(N_SAP_MODE - 1) + 0.5f);
            if (sm < 0) sm = 0;
            if (sm >= N_SAP_MODE) sm = N_SAP_MODE - 1;
            smode = (uint8_t)sm;
        }
        if (sl < 0 && sd < 0 && base_mix <= 0.001f) {
            fx_env_bypass(s, buf_l, buf_r, n, mono_in, 0, 0.00144f);
            return;
        }
        mc.wet_rel = 0.00128f;
        while (off < n) {
            uint32_t chunk = n - off;
            if (chunk > 128u) chunk = 128u;
            sap_process_chunk((sap_state_t *)(void *)s->mem.grain_buf, smode,
                              buf_l + off, mono_in ? 0 : (buf_r + off),
                              wet_l, wet_r, chunk, cur_k[0], cur_k[1], cur_k[2], cur_k[3]);
            fx_chunk_mix(&mc, wet_l, wet_r, off, chunk);
            off += chunk;
        }
        return;
    }

    if (fx_algo == FX_GRAIN_CLOUD || fx_algo == FX_GRAIN_BEADS || fx_algo == FX_DISTORT) {
        /* Chunked block-level Granular/Beady and BARK distortion+RM (128-sample chunks). */
        int has_mod = (sl >= 0 || sd >= 0);
        fx_prep_t pr;
        int is_beads = (fx_algo == FX_GRAIN_BEADS);
        int is_dist = (fx_algo == FX_DISTORT);
        uint8_t g_qual = is_beads ? (base_dist < N_BEADY_QUAL ? base_dist : BEADY_QUAL_COLD)
                                  : (cl_p2[1] ? BEADY_QUAL_SCORCH : BEADY_QUAL_COLD);
        float g_rnd[4];
        float g_fb = is_beads ? ((float)bd_fb * 0.01f) : ((float)cl_fb * 0.01f);
        float g_stereo = (float)cl_p2[0] * 0.01f;
        float g_smear = (float)cl_p2[2] * 0.01f;
        int note_trig_blk = 0;
        uint32_t off = 0u;
        if (is_dist && !has_mod && base_mix <= 0.001f) {
            fx_env_bypass(s, buf_l, buf_r, n, mono_in, 1, 0.00144f);
            return;
        }
        if (is_beads) {
            int j;
            for (j = 0; j < 4; j++) g_rnd[j] = (float)bd_rnd[j] * 0.01f;
        } else {
            g_rnd[0] = (float)cl_p2[3] * 0.01f;
            g_rnd[1] = g_rnd[2] = g_rnd[3] = 0.0f;
        }
        if (!is_dist && s->mem.grain.last_note_seq != note_seq) {
            s->mem.grain.last_note_seq = note_seq;
            note_trig_blk = 1;
        }
        if (!has_mod) {
            fx_slot_prep(&pr, fx_algo, base_dist, base_pitch, base_width, tempo_bpm, track_hz, cur_k, bark_p2, td_width, fx_freeze, 0.0f);
        }
        mc.wet_rel = is_dist ? 0.00144f : 0.00128f;
        while (off < n) {
            uint32_t chunk = n - off;
            uint8_t cur_freeze = fx_freeze;
            if (chunk > 128u) chunk = 128u;
            if (has_mod) {
                int j;
                float ma;
                for (j = 0; j < 4; j++) cur_k[j] = base_k[j];
                ma = fx_chunk_mid_mod(cur_k, &cur_freeze, lfo ? (lfo + off) : 0, sl,
                                      dr0 + dd * (float)off, dr0 + dd * (float)(off + chunk), sd, chunk);
                fx_slot_prep(&pr, fx_algo, base_dist, base_pitch, base_width, tempo_bpm, track_hz, cur_k, bark_p2, td_width, cur_freeze, ma);
            }
            if (is_dist) {
                fx_bark_process_block(s, &pr, cur_k, buf_l + off, buf_r + off, mono_in, wet_l, wet_r, chunk);
            } else {
                fx_grain_process_block(s, is_beads, g_qual, cur_k, pr.c_pitch_st, pr.c_pitch,
                                       pr.c_back_s, pr.c_rate, cur_freeze, g_rnd, g_fb, g_stereo, g_smear,
                                       (off == 0u) ? note_trig_blk : 0,
                                       buf_l + off, buf_r + off, mono_in, wet_l, wet_r, chunk);
            }
            fx_chunk_mix(&mc, wet_l, wet_r, off, chunk);
            off += chunk;
        }
        return;
    }

    {
        int has_mod = (sl >= 0 || sd >= 0);
        fx_prep_t pr;
        fx_slot_prep(&pr, fx_algo, base_dist, base_pitch, base_width, tempo_bpm, track_hz, base_k, bark_p2, td_width, fx_freeze, 0.0f);
        for (i = 0; i < n; i++) {
            float dl = buf_l[i], dr = mono_in ? dl : buf_r[i];
            float in_m = mono_in ? dl : 0.5f * (dl + dr);
            float ol, or_, wet_aud = 0.0f;
            if (has_mod) {
                float lv = (lfo && sl >= 0) ? lfo[i >> 3] : 0.0f;
                float dv = sd >= 0 ? (dr0 + dd * (float)i) : 0.0f;
                int j;
                for (j = 0; j < 4; j++) {
                    float m = (sl == j ? lv : 0.0f) + (sd == j ? dv : 0.0f);
                    cur_k[j] = m != 0.0f ? fx_clamp_in(base_k[j] + m, 0.0f, 1.0f) : base_k[j];
                }
                {
                    float mm = (sl == 4 ? lv : 0.0f) + (sd == 4 ? dv : 0.0f);
                    cur_mix = mm != 0.0f ? fx_clamp_in(base_mix + mm, 0.0f, 1.0f) : base_mix;
                }
                if ((i & 15u) == 0u) {
                    float ma = (sl == 5 ? lv : 0.0f) + (sd == 5 ? dv : 0.0f);
                    uint8_t cur_frz = fx_freeze;
                    if (sl == 6 || sd == 6) {
                        float mf = (sl == 6 ? lv : 0.0f) + (sd == 6 ? dv : 0.0f);
                        cur_frz = (mf > 0.05f) ? 1u : 0u;
                    }
                    fx_slot_prep(&pr, fx_algo, base_dist, base_pitch, base_width, tempo_bpm, track_hz, cur_k, bark_p2, td_width, cur_frz, ma);
                }
            }
            if (fx_algo == FX_PINGPONG)
                fx_pingpong(s, pr.pp_target, pr.pp_fb, pr.pp_c, pr.pp_c_hp, pr.pp_w, cur_mix, dl, dr, in_m, &ol, &or_, &wet_aud);
            else
                fx_tape_delay(s, &pr.td, cur_mix, dl, dr, in_m, &ol, &or_, &wet_aud);
            if ((i & 7u) == 0u) {
                fx_env_step(&s->env_in, fm_fabsf(in_m), 0.11f, 0.00176f);
                fx_env_step(&s->env_wet, wet_aud, 0.105f, 0.00096f);
            }
            buf_l[i] = ol;
            buf_r[i] = or_;
        }
    }
}

FX_MINSIZE void fx_process_block(fx_state_t *fx, const patch_t *p_in, float *dry_and_r, float *out_l,
                      const float *lfo, uint8_t lfo_dest, float dr0, float dr1, uint8_t dr_dest, uint32_t n)
{
    uint8_t fx1_algo = p_in->fx_algo < N_FX ? p_in->fx_algo : FX_GRAIN_CLOUD;
    uint8_t fx2_algo = p_in->fx2_algo < N_FX ? p_in->fx2_algo : FX_REVERB;
    uint8_t route = p_in->fx_route < N_FXROUTE ? p_in->fx_route : FXROUTE_SERIES;
    int s0l = fx_dest_slot0(lfo_dest), s0d = fx_dest_slot0(dr_dest);
    int s1l = fx_dest_slot1(lfo_dest), s1d = fx_dest_slot1(dr_dest);
    float dd = n ? (dr1 - dr0) / (float)n : 0.0f;
    uint32_t i;

    if (n == 0u) return;
    if (n > 256u) n = 256u;

    /* One-slot exclusivity belt-and-suspenders guard (also enforced in UI, MIDI, and settings_load). */
    if ((fx1_algo == FX_CLOUDY_SPECTRAL && fx2_algo == FX_CLOUDY_SPECTRAL) ||
        (fx1_algo == FX_RINGS && fx2_algo == FX_RINGS))
        fx2_algo = FX_REVERB;

    {
        int ser = (route == FXROUTE_SERIES);
        int par = (route == FXROUTE_PARALLEL);
        int run1 = ser || (fx1_algo != FX_NONE && (!par || p_in->fx_mix > 0.001f || (s0l == 4 && lfo) || s0d == 4));
        int run2 = !par || (fx2_algo != FX_NONE && (p_in->reverb_send > 0.001f || (s1l == 4 && lfo) || s1d == 4));
        uint32_t step = ser ? n : FX_ROUTE_CHUNK;
        uint32_t off;
        for (off = 0u; off < n; off += step) {
            uint32_t ch = n - off;
            const float *clfo;
            float cdr0, cdr1;
            float *ol = out_l + off, *dr_r = dry_and_r + off;
            if (ch > step) ch = step;
            clfo = lfo ? (lfo + (off >> 3)) : 0;
            cdr0 = ser ? dr0 : (dr0 + dd * (float)off);
            cdr1 = ser ? dr1 : (dr0 + dd * (float)(off + ch));
            for (i = 0; i < ch; i++) {
                float d = dr_r[i];
                ol[i] = d;
                if (!ser) fx->route_dry[i] = d;
                if (par) { fx->route_l[i] = d; fx->route_r[i] = d; }
            }
            if (run1) {
                fx_slot_process_block(fx, p_in, 0, fx1_algo, ser ? p_in->fx_mix : 1.0f, ol, dr_r, 1,
                                      clfo, (!ser && s0l == 4) ? -1 : s0l, cdr0, cdr1,
                                      (!ser && s0d == 4) ? -1 : s0d, ch);
            } else if (fx1_algo == FX_NONE) {
                if (!par) for (i = 0; i < ch; i++) { ol[i] = 0.0f; dr_r[i] = 0.0f; }
                fx->slot[0].last_algo = FX_NONE;
                fx->slot[0].env_in = fx->slot[0].env_wet = 0.0f;
            } else {
                fx_env_bypass(&fx->slot[0], 0, 0, ch, 1, 0, 0.00112f);
            }
            if (run2) {
                fx_slot_process_block(fx, p_in, 1, fx2_algo, par ? 1.0f : p_in->reverb_send,
                                      par ? fx->route_l : ol, par ? fx->route_r : dr_r, par,
                                      clfo, (par && s1l == 4) ? -1 : s1l, cdr0, cdr1,
                                      (par && s1d == 4) ? -1 : s1d, ch);
            } else if (fx2_algo == FX_NONE) {
                fx->slot[1].last_algo = FX_NONE;
                fx->slot[1].env_in = fx->slot[1].env_wet = 0.0f;
            } else {
                fx_env_bypass(&fx->slot[1], 0, 0, ch, 1, 0, 0.00112f);
            }
            if (!ser) {
                for (i = 0; i < ch; i++) {
                    float m1 = 0.0f, d = fx->route_dry[i];
                    if (run1) {
                        m1 = p_in->fx_mix + (s0l == 4 && clfo ? clfo[i >> 3] : 0.0f) + (s0d == 4 ? (cdr0 + dd * (float)i) : 0.0f);
                        m1 = fm_clampf(m1, 0.0f, 1.0f);
                    }
                    if (par) {
                        float m2 = 0.0f, dry_g, ms, ws, w1, w2;
                        if (run2) {
                            m2 = p_in->reverb_send + (s1l == 4 && clfo ? clfo[i >> 3] : 0.0f) + (s1d == 4 ? (cdr0 + dd * (float)i) : 0.0f);
                            m2 = fm_clampf(m2, 0.0f, 1.0f);
                        }
                        dry_g = 1.0f - (m1 > m2 ? m1 : m2);
                        ms = m1 + m2;
                        ws = (ms > 1.0f) ? (1.0f / (0.5f + 0.5f * ms)) : 1.0f;
                        w1 = run1 ? (m1 * ws) : 0.0f;
                        w2 = run2 ? (m2 * ws) : 0.0f;
                        ol[i]   = d * dry_g + w1 * ol[i]   + w2 * fx->route_l[i];
                        dr_r[i] = d * dry_g + w1 * dr_r[i] + w2 * fx->route_r[i];
                    } else {
                        float dry_g = 1.0f - m1;
                        ol[i]   = d * dry_g + m1 * ol[i];
                        dr_r[i] = d * dry_g + m1 * dr_r[i];
                    }
                }
            }
        }
    }

    /* Master 10 Hz stereo DC blocker (runs on Core 2 after FX2 to eliminate asymmetric engine/granular drift). */
    {
        float x0 = fx->dc_x[0], y0 = fx->dc_y[0];
        float x1 = fx->dc_x[1], y1 = fx->dc_y[1];
        for (i = 0; i < n; i++) {
            float il = out_l[i], ir = dry_and_r[i];
            y0 = il - x0 + 0.9985f * y0; x0 = il; out_l[i] = y0;
            y1 = ir - x1 + 0.9985f * y1; x1 = ir; dry_and_r[i] = y1;
        }
        fx->dc_x[0] = x0; fx->dc_y[0] = y0;
        fx->dc_x[1] = x1; fx->dc_y[1] = y1;
    }
}

FX_MINSIZE float fx_process(fx_state_t *fx, const patch_t *p, float in, float sample_rate, float *out_r)
{
    float dr = in, ol = 0.0f;
    (void)sample_rate;
    fx_process_block(fx, p, &dr, &ol, 0, LFODEST_NONE, 0.0f, 0.0f, LFODEST_NONE, 1u);
    *out_r = dr;
    return ol;
}
