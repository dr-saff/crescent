/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 the Crescent project */
#include "fx.h"
#include "fastmath.h"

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
#define fm_exp2f cr_exp2f
#define fm_log2f cr_log2f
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
    for (i = 0; i < FX_N_GRAINS; i++) s->grains[i].len = 0.0f;
    s->grain_next_spawn = 0.0f;
    s->grain_rng = 0x6752414Eu; /* "GRAN", any nonzero seed */
    s->grain_fb = 0.0f;
    s->bd_back = 22050.0f;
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
    s->rm_phase = 0.0f;
    s->rm_lp[0] = s->rm_lp[1] = 0.0f;
    s->rv_lc[0] = s->rv_lc[1] = 0.0f;
    s->last_algo = 0xFFu; /* force fx_slot_ensure_mode() on first block */
    s->grain_gain = 1.0f;
    for (j = 0; j < FX_DIFF_LEN; j++) s->diff_buf[j] = 0;
    for (i = 0; i < 4; i++) s->diff_pos[i] = 0;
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
}

FX_MINSIZE void fx_set_track_note(fx_state_t *fx, int note)
{
    if (note >= 0 && note <= 127) {
        fx->rm_track_note = (float)note;
        fx->rm_track_hz = 440.0f * fm_exp2f((float)(note - 69) * (1.0f / 12.0f));
    }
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

FX_MINSIZE float fx_dist_drive(uint8_t dist_type, float k0)
{
    switch (dist_type) {
    case DIST_HARD:  return fm_exp2f(k0 * 6.5f); /* 1x .. 90.5x  (brutal brickwall fuzz) */
    case DIST_FOLD:  return fm_exp2f(k0 * 5.2f); /* 1x .. 36.8x  (many folds around even on a single voice) */
    case DIST_TRI:   return fm_exp2f(k0 * 5.5f); /* 1x .. 45.3x  (aggressive spiky peak reflection) */
    case DIST_SHRED: return fm_exp2f(k0 * 5.8f); /* 1x .. 55.7x  (violent multi-wrap sawtooth shredder) */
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

static inline float fx_dist_shape_driven(uint8_t dist_type, float x, float drive)
{
    switch (dist_type) {
    case DIST_HARD:
        return fm_clampf(x * drive, -1.0f, 1.0f);
    case DIST_FOLD: {
        /* Continuous symmetric triangle wavefolder: unity slope inside [-1, 1], many clean folds beyond */
        float v = x * drive;
        float t = (v + 1.0f) * 0.25f;
        t -= fm_floorf(t);
        return 1.0f - 4.0f * fm_fabsf(t - 0.5f);
    }
    case DIST_TRI: {
        /* Triangle clipping: linear to +-1, reflects linearly back to 0 across 1..2, clamps at 0 beyond */
        float v = x * drive;
        float av = fm_fabsf(v);
        if (av <= 1.0f) return v;
        if (av < 2.0f) return v > 0.0f ? (2.0f - av) : (av - 2.0f);
        return 0.0f;
    }
    case DIST_SHRED: {
        /* Sinevibes-inspired jagged sawtooth-wrap wave shredder (clean at 0, violent multi-wrap teeth past 0.65) */
        float v = x * drive;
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
        return fm_tanhf(x * drive);
    }
}

FX_MINSIZE float fx_dist_shape(uint8_t dist_type, float x, float k0, float k2)
{
    if (dist_type == DIST_CRUSH) {
        if (k2 < 0.01f) return fm_clampf(x, -1.0f, 1.0f);
        {
            float c_gain = 1.0f + k2 * 3.0f;
            float levels = fm_exp2f(fx_crush_bits(k2) - 1.0f);
            float xs = fm_clampf(x * c_gain, -1.0f, 1.0f);
            return fm_clampf(fm_floorf(xs * levels + 0.5f) / levels, -1.0f, 1.0f);
        }
    }
    return fx_dist_shape_driven(dist_type, x, fx_dist_drive(dist_type, k0));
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
        default:         return ax * d > 1.15f;
        }
    }
}

static FX_NOINLINE float fx_distort_ch(fx_slot_t *s, int ch, uint8_t dt, float d_drive, float level, float mix,
                           int is_hp, float tone_a, float crush_step, float crush_levels, float crush_gain, float in)
{
    float x = in, wet;

    /* Pre-distortion 2-pole HPF (Typhon FX1 style) when TONE > 55% */
    if (is_hp && tone_a > 0.0f) {
        s->dist_hp1[ch] += tone_a * (x - s->dist_hp1[ch]);
        x -= s->dist_hp1[ch];
        s->dist_hp2[ch] += tone_a * (x - s->dist_hp2[ch]);
        x -= s->dist_hp2[ch];
    }

    if (dt == DIST_CRUSH) {
        s->crush_phase[ch] += crush_step;
        if (s->crush_phase[ch] >= 1.0f) {
            s->crush_phase[ch] -= 1.0f;
            if (s->crush_phase[ch] >= 1.0f) s->crush_phase[ch] = 0.0f;
            if (crush_levels <= 0.0f) {
                s->crush_hold[ch] = fm_clampf(x, -1.0f, 1.0f);
            } else {
                float xs = fm_clampf(x * crush_gain, -1.0f, 1.0f);
                s->crush_hold[ch] = fm_clampf(fm_floorf(xs * crush_levels + 0.5f) / crush_levels, -1.0f, 1.0f);
            }
        }
        wet = s->crush_hold[ch];
    } else {
        wet = fx_dist_shape_driven(dt, x, d_drive);
    }

    /* Post-distortion 1-pole LPF when TONE < 45% */
    if (!is_hp && tone_a > 0.0f) {
        s->dist_lp[ch] += tone_a * (wet - s->dist_lp[ch]);
        wet = s->dist_lp[ch];
    }

    return in * (1.0f - mix) + wet * level * mix;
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
    int i = (int)((1.0f - fm_clampf(k1 * (1.0f / 0.49f), 0.0f, 1.0f)) * (float)(FX_SYNC_N - 1) + 0.5f);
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
        return min_s * fm_exp2f(u * fm_log2f(max_s / min_s));
    }
}
FX_MINSIZE float fx_pp_time_s(float k1, float bpm)
{
    return fx_hybrid_time_s(k1, bpm, 0.010f, (float)(FX_PP_LEN - 4) / 44100.0f);
}
FX_ALWAYS_INLINE float fx_pp_read(const int16_t *buf, uint32_t write, float back)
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
FX_ALWAYS_INLINE int16_t fx_pp_sat(float x)
{
    x = fm_clampf(x, -3.0f, 3.0f);
    x = x * (27.0f + x * x) / (27.0f + 9.0f * x * x); /* tanh, near enough */
    return (int16_t)(x * 32767.0f);
}
static FX_NOINLINE void fx_pingpong(fx_slot_t *s, float target, float fb, float c, float width, float mix,
                        float dry_l, float dry_r, float in_m, float *l_out, float *r_out, float *wet_aud)
{
    int16_t *bl = s->mem.grain_buf, *br = s->mem.grain_buf + FX_PP_LEN;
    float dl, dr;
    s->pp_back += (target - s->pp_back) * 0.0004f; /* a new time glides there (no click), as a tape would */
    dl = fx_pp_read(bl, s->pp_write, s->pp_back);
    dr = fx_pp_read(br, s->pp_write, s->pp_back);
    s->pp_lp[0] += c * (dl - s->pp_lp[0]);
    s->pp_lp[1] += c * (dr - s->pp_lp[1]);
    bl[s->pp_write] = fx_pp_sat(in_m * (0.5f + 0.5f * width) + fb * s->pp_lp[1]);
    br[s->pp_write] = fx_pp_sat(in_m * (0.5f - 0.5f * width) + fb * s->pp_lp[0]);
    if (++s->pp_write >= FX_PP_LEN) s->pp_write = 0;
    *wet_aud = fm_fabsf(s->pp_lp[0]) + fm_fabsf(s->pp_lp[1]);
    *l_out = dry_l + (s->pp_lp[0] - dry_l) * mix;
    *r_out = dry_r + (s->pp_lp[1] - dry_r) * mix;
}

/* ------------------------------------------------------------- granular (Clouds/Beads in spirit) --- */
FX_ALWAYS_INLINE float fx_randf(fx_slot_t *s)
{
    s->grain_rng ^= s->grain_rng << 13; s->grain_rng ^= s->grain_rng >> 17; s->grain_rng ^= s->grain_rng << 5;
    return (float)(s->grain_rng & 0xFFFFFFu) * (1.0f / 16777216.0f);
}

/* One linearly-interpolated sample, `back` samples behind the current write head (wrapping through the ring).
 * Linear interpolation throughout, matching the rest of this plain-C codebase (grain.h's LUT-based windows and
 * AudioBuffer's own interpolation modes are a vendored-engine technique, not reused here). */
FX_ALWAYS_INLINE float fx_grain_read(const fx_slot_t *s, float back)
{
    float read_pos = (float)s->grain_write - back;
    int32_t i0, i1;
    float frac;
    if (read_pos < 0.0f) read_pos += (float)FX_GRAIN_BUF_LEN; /* back < FX_GRAIN_BUF_LEN: one wrap at most */
    i0 = (int32_t)read_pos;
    if (i0 >= FX_GRAIN_BUF_LEN) i0 -= FX_GRAIN_BUF_LEN;
    frac = read_pos - (float)i0;
    if (frac < 0.0f || frac >= 1.0f) frac = 0.0f; /* (only after the wrap just above, at the very edge) */
    i1 = i0 + 1;
    if (i1 == FX_GRAIN_BUF_LEN) i1 = 0; /* not %: an integer division per read, 8 grains a sample */
    return ((float)s->mem.grain_buf[i0] * (1.0f - frac) + (float)s->mem.grain_buf[i1] * frac) * (1.0f / 32767.0f);
}

/* One sample into the 16-bit ring, soft-limited (feedback can push past full scale) */
static void fx_grain_write(fx_slot_t *s, float in)
{
    float x = fm_clampf(in, -3.0f, 3.0f);
    x = x * (27.0f + x * x) / (27.0f + 9.0f * x * x); /* tanh, near enough, to +-1 at +-3 */
    s->mem.grain_buf[s->grain_write] = (int16_t)(x * 32767.0f);
    if (++s->grain_write >= FX_GRAIN_BUF_LEN) s->grain_write = 0;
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
FX_ALWAYS_INLINE float fx_tape_sat(float x)
{
    float b = fm_clampf(x + 0.12f * x * x, -3.0f, 3.0f);
    return b * (27.0f + b * b) / (27.0f + 9.0f * b * b);
}
FX_ALWAYS_INLINE float fx_tape_crunch(float x, float drive, float inv_norm, float wear)
{
    /* Asymmetric magnetic bias saturation + oxide grit on the feedback path */
    float d = x * drive;
    float bias = (0.24f + 0.38f * wear) * d * fm_fabsf(d) * 0.35f;
    float sat = fx_tape_sat(d + bias);
    if (wear > 0.25f) {
        float g = (wear - 0.25f) * (1.0f / 0.75f);
        float steps = 20.0f - 13.0f * g; /* oxide grain -> crunchy lo-fi magnetic grit */
        float q = fm_floorf(sat * steps + 0.5f) / steps;
        sat += (q - sat) * (0.60f * g * g);
    }
    return sat * inv_norm;
}
typedef struct {
    float target, fb_gain, in_drive, fb_drive, inv_fb_norm, wear, c_lp, c_hp, out_g;
} fx_td_p_t;
static FX_NOINLINE FX_MINSIZE void fx_td_prep(fx_td_p_t *p, float k0, float k1, float k2, float k3,
                                              float tone_in, float tempo_bpm)
{
    float fbk = fm_clampf(k1, 0.0f, 1.0f);
    float wear = fm_clampf(k2, 0.0f, 1.0f);
    float drv = fm_clampf(k3, 0.0f, 1.0f);
    float tone = fm_clampf(tone_in, 0.0f, 1.0f);
    float eff_tone = tone * (1.0f - 0.18f * wear);
    float hp_tilt = tone > 0.50f ? ((tone - 0.50f) * 2.0f) : 0.0f;
    float clp, chp, dark_comp;
    p->target = fx_td_time_s(k0, tempo_bpm) * 44100.0f;
    p->fb_gain = fbk * (1.02f + 0.36f * fbk * fbk);
    p->in_drive = fx_td_drive(drv) + 0.35f * wear;
    p->fb_drive = 1.15f + 2.8f * fbk + 12.0f * drv * drv + 4.0f * wear * wear;
    p->inv_fb_norm = 1.0f / (1.0f + 0.70f * (p->fb_drive - 1.0f));
    p->wear = wear;
    /* 2-pole wet LP sweeps ~310 Hz dark dub (0%) -> ~1.4 kHz warm tape (50%) -> open crisp (100%) */
    clp = 0.068f + 0.89f * eff_tone * eff_tone;
    /* 1-pole HP removes rumble below 50% and sweeps up to ~2.1 kHz airy/radio tape past 50% */
    chp = 0.005f + 0.29f * hp_tilt * hp_tilt + 0.014f * wear;
    dark_comp = clp < 0.25f ? ((0.25f - clp) * 3.8f) : 0.0f;
    p->c_lp = clp;
    p->c_hp = chp;
    p->out_g = (1.25f + dark_comp + chp * 1.6f) / (1.0f + 1.35f * drv * drv);
}
static FX_NOINLINE void fx_tape_delay(fx_slot_t *s, const fx_td_p_t *p, float mix, float dry_l, float dry_r,
                          float in_m, float *l_out, float *r_out, float *wet_aud)
{
    float wear = p->wear, c_lp = p->c_lp, c_hp = p->c_hp;
    float mod, back_l, back_r, tl, tr, tl_d, tr_d, wl_f, wr_f, fb_in;
    float hiss = 0.0f, crackle = 0.0f, fb_sig, rec, wl, wr;
    s->td_back += (p->target - s->td_back) * 0.00035f;
    s->td_wow_ph += 1.2471655e-5f; /* ~0.55 Hz wow */
    if (s->td_wow_ph >= 1.0f) s->td_wow_ph -= 1.0f;
    s->td_flut_ph += 1.5419501e-4f; /* ~6.8 Hz flutter */
    if (s->td_flut_ph >= 1.0f) s->td_flut_ph -= 1.0f;

    if (wear > 0.005f) {
        float wow_d = wear * fm_clampf(s->td_back * 0.032f, 18.0f, 750.0f);
        float flut_d = wear * wear * 65.0f;
        float n = fx_randf(s) * 2.0f - 1.0f;
        float act = fm_clampf((s->env_in + s->env_wet) * 4.5f + 0.10f * wear, 0.0f, 1.0f);
        mod = fx_fast_sin01(s->td_wow_ph) * wow_d + fx_fast_sin01(s->td_flut_ph) * flut_d;
        s->td_hiss_lp += 0.38f * (n - s->td_hiss_lp);
        hiss = (n - s->td_hiss_lp) * (wear * wear * 0.042f) * act;
        if (wear > 0.30f && (s->grain_rng & 0xFFFFu) < (uint32_t)(wear * wear * 24.0f))
            crackle = (fx_randf(s) * 2.0f - 1.0f) * (0.16f * wear) * act;
        if (wear > 0.25f && (s->grain_rng & 0xFFFFFu) < (uint32_t)(wear * wear * 55.0f))
            s->td_drop_env *= (1.0f - 0.72f * wear);
        s->td_drop_env += (1.0f - s->td_drop_env) * 0.00055f;
    } else {
        mod = 0.0f;
        s->td_drop_env = 1.0f;
    }

    back_l = fm_clampf(s->td_back + mod, 32.0f, (float)(FX_GRAIN_BUF_LEN - 8));
    back_r = fm_clampf(s->td_back * 0.962f - mod * 0.65f, 32.0f, (float)(FX_GRAIN_BUF_LEN - 8));
    tl = fx_grain_read(s, back_l);
    tr = fx_grain_read(s, back_r);

    tl_d = tl * s->td_drop_env;
    tr_d = tr * s->td_drop_env;

    /* 2-pole LP + 1-pole HP tone stack on wet stereo outputs; gentler 1-pole LP + partial HP on
     * feedback so dark dub & airy radio TONE both color repeat #1 strongly AND sustain self-oscillation.
     * (Reuses inactive Ping-Pong/Ring-Mod filter states inside fx_slot_t: zero extra SRAM.) */
    s->td_lp += c_lp * (tl_d - s->td_lp);
    s->pp_lp[0] += c_lp * (s->td_lp - s->pp_lp[0]);
    s->td_hp += c_hp * (s->pp_lp[0] - s->td_hp);
    wl_f = s->pp_lp[0] - s->td_hp;

    s->rm_lp[0] += c_lp * (tr_d - s->rm_lp[0]);
    s->pp_lp[1] += c_lp * (s->rm_lp[0] - s->pp_lp[1]);
    s->rm_lp[1] += c_hp * (s->pp_lp[1] - s->rm_lp[1]);
    wr_f = s->pp_lp[1] - s->rm_lp[1];

    /* Feedback crunch, hiss, crackle & magnetic head preamp saturation */
    fb_in = s->td_lp - s->td_hp * 0.55f;
    fb_sig = fx_tape_crunch(fb_in, p->fb_drive, p->inv_fb_norm, wear);
    rec = fx_tape_sat(in_m * p->in_drive + p->fb_gain * fb_sig + hiss + crackle);
    s->mem.grain_buf[s->grain_write] = (int16_t)(rec * 32767.0f);
    if (++s->grain_write >= FX_GRAIN_BUF_LEN) s->grain_write = 0;

    wl = wl_f * p->out_g + hiss * 0.72f + crackle * 0.55f;
    wr = wr_f * p->out_g - hiss * 0.72f - crackle * 0.55f;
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
        float sq = fm_clampf(sin_v * 4.5f, -1.0f, 1.0f);
        float diode_v;
        sq = sq * (1.5f - 0.5f * sq * sq);
        car = tri_v + (sq - tri_v) * w;
        ideal = in * car;
        diode_v = 0.65f * (fx_rm_diode(fm_fabsf(in + car)) - fx_rm_diode(fm_fabsf(in - car)));
        return ideal + (diode_v - ideal) * w;
    }
}
static FX_NOINLINE void fx_ring_mod(fx_slot_t *s, float ph_inc, float wave, float spread, float c_lp, float mix,
                        float dry_l, float dry_r, float *l_out, float *r_out, float *wet_aud)
{
    float ph_l = s->rm_phase;
    float ph_r = ph_l + 0.5f * spread;
    float wl, wr;
    if (ph_r >= 1.0f) ph_r -= 1.0f;
    s->rm_phase += ph_inc;
    if (s->rm_phase >= 1.0f) s->rm_phase -= fm_floorf(s->rm_phase);

    wl = fx_rm_ch(dry_l, ph_l, wave);
    wr = fx_rm_ch(dry_r, ph_r, wave);
    if (c_lp < 0.99f) {
        s->rm_lp[0] += c_lp * (wl - s->rm_lp[0]);
        s->rm_lp[1] += c_lp * (wr - s->rm_lp[1]);
        wl = s->rm_lp[0];
        wr = s->rm_lp[1];
    }
    *wet_aud = 0.5f * (fm_fabsf(wl) + fm_fabsf(wr)) * mix;
    *l_out = dry_l + (wl - dry_l) * mix;
    *r_out = dry_r + (wr - dry_r) * mix;
}

/* The grain engine shared by Cloudy Granular (FX_GRAIN_CLOUD) and Beady (FX_GRAIN_BEADS): writes `in` into the
 * capture ring (unless frozen), spawns a new grain at `rate_hz` into whichever pool slot just finished, each one
 * centered `center_back` samples into the past with randomized jitter, and overlap-adds through a Hann window. */
static float fx_grain_common(fx_slot_t *s, float in, float center_back, float size_s, float rate_hz,
                              float pitch, float pitch_spread, float pos_spread_s, int random_rate, float edge,
                              int freeze)
{
    float out = 0.0f, wsum = 0.0f;
    int i;

    if (!freeze) fx_grain_write(s, in);

    s->grain_next_spawn -= 1.0f;
    if (s->grain_next_spawn <= 0.0f && rate_hz > 0.01f) {
        for (i = 0; i < FX_N_GRAINS; i++) {
            fx_grain_t *g = &s->grains[i];
            if (g->len > 0.0f && g->age < g->len) continue; /* still playing: leave it, try the next slot */
            {
                float back = center_back + (fx_randf(s) * 2.0f - 1.0f) * pos_spread_s * 44100.0f;
                if (back < 1.0f) back = 1.0f;
                if (back > (float)(FX_GRAIN_BUF_LEN - 2)) back = (float)(FX_GRAIN_BUF_LEN - 2);
                g->pos = back;
                g->pitch = pitch + (fx_randf(s) * 2.0f - 1.0f) * pitch_spread;
                if (g->pitch < 0.125f) g->pitch = 0.125f;
                g->len = (size_s * (0.85f + fx_randf(s) * 0.3f)) * 44100.0f; /* +-15% random size */
                g->age = 0.0f;
                g->wc = 1.0f; g->ws = 0.0f;
                g->rc = fm_cosf(FM_TWO_PI / g->len); g->rs = fm_sinf(FM_TWO_PI / g->len);
                s->last_grain = (uint8_t)i;
                s->grain_spawn_count++;
            }
            break;
        }
        s->grain_next_spawn = 44100.0f / rate_hz;
        if (random_rate) s->grain_next_spawn *= 2.0f * fx_randf(s); /* the same mean rate, at random times */
    }

    for (i = 0; i < FX_N_GRAINS; i++) {
        fx_grain_t *g = &s->grains[i];
        float window, smp;
        if (g->len <= 0.0f || g->age >= g->len) continue;
        window = 0.5f - 0.5f * g->wc; /* Hann: crossfades every grain in and out */
        if (edge > 1.0f) { window *= edge; if (window > 1.0f) window = 1.0f; } /* CLOUDY TEXTURE: steeper, flat-topped */
        wsum += window;
        {   /* the phasor one step on: 4 multiplies instead of a cosine and a division */
            float c = g->wc * g->rc - g->ws * g->rs;
            g->ws = g->ws * g->rc + g->wc * g->rs;
            g->wc = c;
        }
        smp = fx_grain_read(s, g->pos);
        out += smp * window;
        /* pos is distance behind write head: when live, head advances +1/sample; when frozen, head stays put. */
        g->pos += (freeze ? 0.0f : 1.0f) - g->pitch;
        if (g->pos < 1.0f) g->pos += (float)(FX_GRAIN_BUF_LEN - 2);
        else if (g->pos > (float)(FX_GRAIN_BUF_LEN - 2)) g->pos -= (float)(FX_GRAIN_BUF_LEN - 2);
        g->age += 1.0f;
    }
    {   /* overlapping grains add up: level them by 1/sqrt(the windows' sum), eased (no zipper as grains come and go) */
        float target = wsum > 1.0f ? fm_rsqrtf(wsum) : 1.0f;
        s->grain_gain += (target - s->grain_gain) * 0.001f;
    }
    return out * s->grain_gain;
}

/* Cloudy's diffuser (TEXTURE's top quarter smears the grains into a wash): four allpasses end to end, 16-bit. */
static const uint16_t DIFF_LEN[4] = {113, 162, 241, 399};
static float fx_diffuse(fx_slot_t *s, float x)
{
    int16_t *buf = s->diff_buf;
    int k;
    for (k = 0; k < 4; k++) {
        uint32_t pos = s->diff_pos[k];
        float d = (float)buf[pos] * (1.0f / 32767.0f), w = x + 0.625f * d;
        w = fm_clampf(w, -1.0f, 1.0f);
        buf[pos] = (int16_t)(w * 32767.0f);
        x = d - 0.625f * w;
        if (++pos >= DIFF_LEN[k]) pos = 0;
        s->diff_pos[k] = (uint16_t)pos;
        buf += DIFF_LEN[k];
    }
    return x;
}

/* Cloudy Granular: K1 POSITION, K2 SIZE, K3 DENSITY (bipolar), K4 TEXTURE (window shape + diffuser), ALGORITHM PITCH,
 * OCT- + OCT+ FREEZE. */
FX_MINSIZE float fx_cloud_size_s(float k2) { return 0.02f * fm_exp2f(k2 * 5.75f); }       /* 20 ms .. ~1.07 s */
FX_MINSIZE float fx_density_hz(float k3)
{
    float d = fm_fabsf(k3 - 0.5f) * 2.0f;
    if (d < 0.04f) return 0.0f;
    return 0.5f * fm_exp2f((d - 0.04f) / 0.96f * 8.0f);                        /* 0.5 .. 128 Hz */
}

static float fx_grain_cloud_wet(fx_slot_t *s, float k0, float k2, float tex, uint8_t freeze,
                                float size_s, float rate_hz, float pitch, float in)
{
    float center_back = 100.0f + k0 * (float)(FX_GRAIN_BUF_LEN - 4000); /* near-live .. ~1.0 s ago */
    float wet;
    float edge = tex < 0.75f ? 1.0f + (1.0f - tex * (1.0f / 0.75f)) * 15.0f : 1.0f;
    if (center_back > (float)(FX_GRAIN_BUF_LEN - 4)) center_back = (float)(FX_GRAIN_BUF_LEN - 4);
    wet = fx_grain_common(s, in, center_back, size_s, rate_hz, pitch, 0.02f * pitch,
                          size_s * 0.4f, k2 > 0.5f, edge, freeze) * 0.7f;
    if (tex > 0.75f) {
        float dmix = (tex - 0.75f) * 4.0f;
        wet += (fx_diffuse(s, wet) - wet) * dmix;
    }
    return wet;
}

/* Beady: K1 TIME (hybrid SYNC < noon, FREE >= noon), K2 SIZE (fully clockwise = delay mode), K3 DENSITY (bipolar),
 * K4 FEEDBACK, ALGORITHM PITCH, OCT- + OCT+ FREEZE. */
FX_MINSIZE float fx_beads_time_s(float k1, float bpm) { return fx_hybrid_time_s(k1, bpm, 0.010f, 1.080f); }
FX_MINSIZE float fx_beads_size_s(float k2) { return 0.03f * fm_exp2f(k2 / FX_BEADS_DELAY_K * 5.15f); } /* 30 ms .. ~1.06 s */

static float fx_grain_beads_wet(fx_slot_t *s, float k1, float k2, float k3, uint8_t freeze,
                                float back, float size_s, float rate_hz, float pitch, float in)
{
    float wet;
    if (back > (float)(FX_GRAIN_BUF_LEN - 4)) back = (float)(FX_GRAIN_BUF_LEN - 4);
    if (k1 >= FX_BEADS_DELAY_K) { /* delay mode */
        s->bd_back += (back - s->bd_back) * 0.0002f;
        wet = fx_grain_read(s, s->bd_back);
        if (!freeze) fx_grain_write(s, in + wet * k3);
    } else {
        s->bd_back = back;
        wet = fx_grain_common(s, in + s->grain_fb * k3, back, size_s, rate_hz,
                              pitch, 0.0f, 0.0f, k2 > 0.5f, 1.0f, freeze) * 0.7f;
        s->grain_fb = wet;
    }
    return wet;
}

static inline void fx_env_step(float *env, float mag, float atk, float rel)
{
    float e = *env + (mag - *env) * (mag > *env ? atk : rel);
    if (e < 1e-5f) e = 0.0f;
    *env = e;
}

static FX_NOINLINE FX_MINSIZE void fx_slot_ensure_mode(fx_slot_t *s, uint8_t algo, uint8_t sub_mode, float k0, float bpm)
{
    if (algo == s->last_algo) return;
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
        }
    } else if (algo == FX_RING_MOD) {
        s->rm_phase = 0.0f;
        s->rm_lp[0] = s->rm_lp[1] = 0.0f;
    } else {
        uint32_t j;
        uint32_t *w = (uint32_t *)s->mem.grain_buf;
        for (j = 0; j < FX_GRAIN_BUF_LEN / 2u; j++) w[j] = 0u;
        for (j = 0; j < FX_N_GRAINS; j++) s->grains[j].len = 0.0f;
        for (j = 0; j < FX_DIFF_LEN; j++) s->diff_buf[j] = 0;
        for (j = 0; j < 4u; j++) s->diff_pos[j] = 0;
        s->grain_write = 0;
        s->grain_next_spawn = 0.0f;
        s->grain_fb = 0.0f;
        s->grain_gain = 1.0f;
        s->bd_back = fx_beads_time_s(k0, bpm) * 44100.0f;
        if (s->bd_back > (float)(FX_GRAIN_BUF_LEN - 4)) s->bd_back = (float)(FX_GRAIN_BUF_LEN - 4);
        s->pp_back = fx_pp_time_s(k0, bpm) * 44100.0f;
        s->pp_write = 0;
        s->pp_lp[0] = s->pp_lp[1] = 0.0f;
        s->td_back = fx_td_time_s(k0, bpm) * 44100.0f;
        s->td_wow_ph = 0.0f;
        s->td_flut_ph = 0.0f;
        s->td_lp = 0.0f;
        s->td_hp = 0.0f;
        s->td_hiss_lp = 0.0f;
        s->td_drop_env = 1.0f;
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
                         float *crush_step, float *crush_levels, float *crush_gain)
{
    float fc = fx_dist_tone_hz(k3, is_hp); /* TONE is consistently K4 across all 6 distortion/bitcrush modes */
    *tone_a = fc > 0.0f ? (fc / (fc + 7018.7f)) : 0.0f;
    if (dt == DIST_CRUSH) {
        *d_drive = 1.0f;
        *crush_step = k0 < 0.01f ? 1.0f : (fx_crush_rate_hz(k0) * (1.0f / 44100.0f));
        *crush_levels = k2 < 0.01f ? 0.0f : fm_exp2f(fx_crush_bits(k2) - 1.0f);
        *crush_gain = 1.0f + k2 * 3.0f;
    } else {
        *d_drive = fx_dist_drive(dt, k0);
        *crush_step = 1.0f;
        *crush_levels = 0.0f;
        *crush_gain = 1.0f;
    }
}

typedef struct {
    float c_size, c_rate, c_back, c_pitch;
    float pp_target, pp_fb, pp_c, pp_w;
    fx_td_p_t td;
    float rm_inc, rm_wave, rm_spread, rm_clp;
    int d_hp;
    float d_tone_a, d_drive, d_cstep, d_clevels, d_cgain;
    uint8_t cur_dist;
} fx_prep_t;

static FX_NOINLINE FX_MINSIZE void fx_slot_prep(fx_prep_t *pr, uint8_t fx_algo, uint8_t base_dist, float base_pitch,
                                                float base_width, float tempo_bpm, float track_hz,
                                                const float k[4], float ma)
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
                     &pr->d_hp, &pr->d_tone_a, &pr->d_drive, &pr->d_cstep, &pr->d_clevels, &pr->d_cgain);
    } else if (fx_algo == FX_GRAIN_CLOUD) {
        pr->c_size = fx_cloud_size_s(k[1]);
        pr->c_rate = fx_density_hz(k[2]);
        pr->c_pitch = (pitch_st > -0.01f && pitch_st < 0.01f) ? 1.0f : fm_exp2f(pitch_st * (1.0f / 12.0f));
    } else if (fx_algo == FX_GRAIN_BEADS) {
        pr->c_back = fx_beads_time_s(k[0], tempo_bpm) * 44100.0f;
        pr->c_size = fx_beads_size_s(k[1]);
        pr->c_rate = fx_density_hz(k[2]);
        pr->c_pitch = (pitch_st > -0.01f && pitch_st < 0.01f) ? 1.0f : fm_exp2f(pitch_st * (1.0f / 12.0f));
    } else if (fx_algo == FX_PINGPONG) {
        float tone = fm_clampf(k[3], 0.0f, 1.0f);
        pr->pp_target = fx_pp_time_s(k[0], tempo_bpm) * 44100.0f;
        pr->pp_fb = 0.95f * fm_clampf(k[1], 0.0f, 1.0f);
        pr->pp_c = 0.06f + 0.94f * tone * tone;
        pr->pp_w = fm_clampf(base_width + ma, 0.0f, 1.0f);
    } else if (fx_algo == FX_TAPE_DELAY) {
        fx_td_prep(&pr->td, k[0], k[1], k[2], k[3], fm_clampf(base_width + ma, 0.0f, 1.0f), tempo_bpm);
    } else if (fx_algo == FX_RING_MOD) {
        float hz = (base_dist == RM_TRACK) ? (track_hz * fx_rm_track_ratio(k[0])) : fx_rm_free_hz(k[0]);
        float tone = fm_clampf(k[3], 0.0f, 1.0f);
        pr->rm_inc = fm_clampf(hz, 0.5f, 16000.0f) * (1.0f / 44100.0f);
        pr->rm_wave = fm_clampf(k[1], 0.0f, 1.0f);
        pr->rm_spread = fm_clampf(k[2], 0.0f, 1.0f);
        pr->rm_clp = tone >= 0.98f ? 1.0f : (0.04f + 0.94f * tone * tone);
    }
}

static FX_MINSIZE void fx_slot_process_block(fx_slot_t *s, uint8_t fx_algo, uint8_t base_dist, int8_t pitch_i,
                                  uint8_t fx_freeze, const float base_k[4], float base_mix, float base_width,
                                  float tempo_bpm, float track_hz, float track_note,
                                  float *buf_l, float *buf_r, int mono_in,
                                  const float *lfo, int sl, float dr0, float dr1, int sd, uint32_t n)
{
    float cur_k[4] = {base_k[0], base_k[1], base_k[2], base_k[3]};
    float cur_mix = base_mix;
    float base_pitch = fx_pitch_to_st(pitch_i);
    float dd = (n && sd >= 0) ? (dr1 - dr0) / (float)n : 0.0f;
    uint32_t i;

    if (fx_algo == FX_NONE) {
        s->last_algo = FX_NONE;
        s->env_in = 0.0f;
        s->env_wet = 0.0f;
        return;
    }

    fx_slot_ensure_mode(s, fx_algo, base_dist, base_k[0], tempo_bpm);

    if (fx_algo == FX_REVERB) {
        float mid_lfo = (lfo && sl >= 0) ? lfo[n >> 1] : 0.0f;
        float mid_dr = sd >= 0 ? 0.5f * (dr0 + dr1) : 0.0f;
        float cur_wid = base_width;
        if (sl >= 0 && sl < 4) cur_k[sl] = fm_clampf(cur_k[sl] + mid_lfo, 0.0f, 1.0f);
        else if (sl == 4) cur_mix = fm_clampf(cur_mix + mid_lfo, 0.0f, 1.0f);
        else if (sl == 5) cur_wid = fm_clampf(cur_wid + mid_lfo, 0.0f, 1.0f);
        if (sd >= 0 && sd < 4) cur_k[sd] = fm_clampf(cur_k[sd] + mid_dr, 0.0f, 1.0f);
        else if (sd == 4) cur_mix = fm_clampf(cur_mix + mid_dr, 0.0f, 1.0f);
        else if (sd == 5) cur_wid = fm_clampf(cur_wid + mid_dr, 0.0f, 1.0f);

        for (i = 0; i < n; i += 8u) {
            float mag = mono_in ? fm_fabsf(buf_l[i]) : 0.5f * (fm_fabsf(buf_l[i]) + fm_fabsf(buf_r[i]));
            fx_env_step(&s->env_in, mag, 0.11f, 0.00176f);
        }
        if (cur_mix <= 0.001f) {
            for (i = 0; i < n; i += 8u)
                fx_env_step(&s->env_wet, 0.0f, 0.105f, 0.00112f);
            return;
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
        float wet_l[64], wet_r[64], in_m[64];
        float mid_lfo = (lfo && sl >= 0) ? lfo[n >> 1] : 0.0f;
        float mid_dr = sd >= 0 ? 0.5f * (dr0 + dr1) : 0.0f;
        float ma = (sl == 5 ? mid_lfo : 0.0f) + (sd == 5 ? mid_dr : 0.0f);
        uint8_t cur_freeze = fx_freeze;
        uint32_t off = 0u;
        if (sl >= 0 && sl < 4) cur_k[sl] = fm_clampf(cur_k[sl] + mid_lfo, 0.0f, 1.0f);
        if (sd >= 0 && sd < 4) cur_k[sd] = fm_clampf(cur_k[sd] + mid_dr, 0.0f, 1.0f);
        if (sl == 6 || sd == 6) {
            float mf = (sl == 6 ? mid_lfo : 0.0f) + (sd == 6 ? mid_dr : 0.0f);
            cur_freeze = (uint8_t)(mf >= 0.0f);
        }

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
            for (i = 0; i < chunk; i++) {
                float dl = buf_l[off + i], dr = buf_r[off + i];
                float mix = base_mix;
                float wl = wet_l[i], wr = wet_r[i];
                if (sl == 4 && lfo) mix += lfo[off + i];
                if (sd == 4) mix += dr0 + dd * (float)(off + i);
                mix = fm_clampf(mix, 0.0f, 1.0f);
                if ((i & 7u) == 0u) {
                    float mag = mono_in ? fm_fabsf(dl) : 0.5f * (fm_fabsf(dl) + fm_fabsf(dr));
                    fx_env_step(&s->env_in, mag, 0.11f, 0.00176f);
                    fx_env_step(&s->env_wet, 0.5f * (fm_fabsf(wl) + fm_fabsf(wr)) * mix, 0.105f, 0.00112f);
                }
                buf_l[off + i] = dl + (wl - dl) * mix;
                buf_r[off + i] = dr + (wr - dr) * mix;
            }
            off += chunk;
        }
        return;
    }

    if (fx_algo == FX_DRYAD || fx_algo == FX_TRYAD) {
        /* Chunked stereo coupled resonators (64-sample chunks keep Core-2 stack small). */
        int is_try = (fx_algo == FX_TRYAD);
        float wet_l[64], wet_r[64];
        float mid_lfo = (lfo && sl >= 0) ? lfo[n >> 1] : 0.0f;
        float mid_dr = sd >= 0 ? 0.5f * (dr0 + dr1) : 0.0f;
        float ma = (sl == 5 ? mid_lfo : 0.0f) + (sd == 5 ? mid_dr : 0.0f);
        float cur_morph = fm_clampf(base_width + ma, 0.0f, 1.0f);
        uint8_t cur_freeze = fx_freeze;
        uint32_t off = 0u;
        if (sl >= 0 && sl < 4) cur_k[sl] = fm_clampf(cur_k[sl] + mid_lfo, 0.0f, 1.0f);
        if (sd >= 0 && sd < 4) cur_k[sd] = fm_clampf(cur_k[sd] + mid_dr, 0.0f, 1.0f);
        if (sl == 6 || sd == 6) {
            float mf = (sl == 6 ? mid_lfo : 0.0f) + (sd == 6 ? mid_dr : 0.0f);
            cur_freeze = (uint8_t)(mf >= 0.0f);
        }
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
            if (chunk > 64u) chunk = 64u;
            if (is_try)
                tryad_render_fx((tryad_t *)(void *)s->mem.grain_buf, buf_l + off, mono_in ? 0 : (buf_r + off),
                                wet_l, wet_r, chunk, 44100.0f);
            else
                dryad_render_fx((dryad_t *)(void *)s->mem.grain_buf, buf_l + off, mono_in ? 0 : (buf_r + off),
                                wet_l, wet_r, chunk, 44100.0f);
            for (i = 0; i < chunk; i++) {
                float dl = buf_l[off + i], dr_s = mono_in ? dl : buf_r[off + i];
                float mix = base_mix;
                float wl = wet_l[i], wr = wet_r[i];
                if (sl == 4 && lfo) mix += lfo[off + i];
                if (sd == 4) mix += dr0 + dd * (float)(off + i);
                mix = fm_clampf(mix, 0.0f, 1.0f);
                if ((i & 7u) == 0u) {
                    float mag = mono_in ? fm_fabsf(dl) : 0.5f * (fm_fabsf(dl) + fm_fabsf(dr_s));
                    fx_env_step(&s->env_in, mag, 0.11f, 0.00176f);
                    fx_env_step(&s->env_wet, 0.5f * (fm_fabsf(wl) + fm_fabsf(wr)) * mix, 0.105f, 0.00112f);
                }
                buf_l[off + i] = dl + (wl - dl) * mix;
                buf_r[off + i] = dr_s + (wr - dr_s) * mix;
            }
            off += chunk;
        }
        return;
    }

    if (fx_algo == FX_SAP) {
        /* 5-algorithm SAP stereo phase/chorus hybrid (64-sample chunks keep Core-2 stack small). */
        float wet_l[64], wet_r[64];
        float mid_lfo = (lfo && sl >= 0) ? lfo[n >> 1] : 0.0f;
        float mid_dr = sd >= 0 ? 0.5f * (dr0 + dr1) : 0.0f;
        float ma = (sl == 5 ? mid_lfo : 0.0f) + (sd == 5 ? mid_dr : 0.0f);
        uint8_t smode = base_dist < N_SAP_MODE ? base_dist : SAP_LATEX;
        uint32_t off = 0u;
        if (sl >= 0 && sl < 4) cur_k[sl] = fm_clampf(cur_k[sl] + mid_lfo, 0.0f, 1.0f);
        if (sd >= 0 && sd < 4) cur_k[sd] = fm_clampf(cur_k[sd] + mid_dr, 0.0f, 1.0f);
        if (ma != 0.0f) {
            int sm = (int)smode + (int)fm_floorf(ma * (float)(N_SAP_MODE - 1) + 0.5f);
            if (sm < 0) sm = 0;
            if (sm >= N_SAP_MODE) sm = N_SAP_MODE - 1;
            smode = (uint8_t)sm;
        }
        if (sl < 0 && sd < 0 && base_mix <= 0.001f) {
            for (i = 0; i < n; i += 8u) {
                float mag = mono_in ? fm_fabsf(buf_l[i]) : 0.5f * (fm_fabsf(buf_l[i]) + fm_fabsf(buf_r[i]));
                fx_env_step(&s->env_in, mag, 0.11f, 0.00176f);
                fx_env_step(&s->env_wet, 0.0f, 0.105f, 0.00144f);
            }
            return;
        }
        while (off < n) {
            uint32_t chunk = n - off;
            if (chunk > 64u) chunk = 64u;
            sap_process_chunk((sap_state_t *)(void *)s->mem.grain_buf, smode,
                              buf_l + off, mono_in ? 0 : (buf_r + off),
                              wet_l, wet_r, chunk, cur_k[0], cur_k[1], cur_k[2], cur_k[3]);
            for (i = 0; i < chunk; i++) {
                float dl = buf_l[off + i], dr_s = mono_in ? dl : buf_r[off + i];
                float mix = base_mix;
                float wl = wet_l[i], wr = wet_r[i];
                if (sl == 4 && lfo) mix += lfo[off + i];
                if (sd == 4) mix += dr0 + dd * (float)(off + i);
                mix = fm_clampf(mix, 0.0f, 1.0f);
                if ((i & 7u) == 0u) {
                    float mag = mono_in ? fm_fabsf(dl) : 0.5f * (fm_fabsf(dl) + fm_fabsf(dr_s));
                    fx_env_step(&s->env_in, mag, 0.11f, 0.00176f);
                    fx_env_step(&s->env_wet, 0.5f * (fm_fabsf(wl) + fm_fabsf(wr)) * mix, 0.105f, 0.00128f);
                }
                buf_l[off + i] = dl + (wl - dl) * mix;
                buf_r[off + i] = dr_s + (wr - dr_s) * mix;
            }
            off += chunk;
        }
        return;
    }

    {
        int has_mod = (sl >= 0 || sd >= 0);
        fx_prep_t pr;
        if ((fx_algo == FX_DISTORT || fx_algo == FX_RING_MOD) && !has_mod && base_mix <= 0.001f) {
            /* Zero-CPU fast bypass for Distortion/Ring Mod when MIX == 0 and unmodulated */
            for (i = 0; i < n; i += 8u) {
                float mag = mono_in ? fm_fabsf(buf_l[i]) : 0.5f * (fm_fabsf(buf_l[i]) + fm_fabsf(buf_r[i]));
                fx_env_step(&s->env_in, mag, 0.11f, 0.00176f);
                fx_env_step(&s->env_wet, mag, 0.105f, 0.00144f);
            }
            return;
        }
        fx_slot_prep(&pr, fx_algo, base_dist, base_pitch, base_width, tempo_bpm, track_hz, base_k, 0.0f);
        for (i = 0; i < n; i++) {
            float dl = buf_l[i], dr = buf_r[i];
            float in_m = mono_in ? dl : 0.5f * (dl + dr);
            float ol, or_, wet_aud = 0.0f;
            uint8_t cur_freeze = fx_freeze;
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
                if (sl == 6 || sd == 6) {
                    float mf = (sl == 6 ? lv : 0.0f) + (sd == 6 ? dv : 0.0f);
                    cur_freeze = (uint8_t)(mf >= 0.0f);
                }
                if ((i & 15u) == 0u) {
                    float ma = (sl == 5 ? lv : 0.0f) + (sd == 5 ? dv : 0.0f);
                    fx_slot_prep(&pr, fx_algo, base_dist, base_pitch, base_width, tempo_bpm, track_hz, cur_k, ma);
                }
            }
            switch (fx_algo) {
            case FX_GRAIN_CLOUD: {
                float wet = fx_grain_cloud_wet(s, cur_k[0], cur_k[2], cur_k[3], cur_freeze,
                                               pr.c_size, pr.c_rate, pr.c_pitch, in_m);
                float dry_g = 1.0f - cur_mix;
                wet_aud = wet * cur_mix;
                ol = dl * dry_g + wet_aud;
                or_ = mono_in ? ol : (dr * dry_g + wet_aud);
                if ((i & 7u) == 0u) {
                    fx_env_step(&s->env_in, fm_fabsf(in_m), 0.11f, 0.00176f);
                    fx_env_step(&s->env_wet, fm_fabsf(wet_aud), 0.105f, 0.00128f);
                }
                break;
            }
            case FX_GRAIN_BEADS: {
                float wet = fx_grain_beads_wet(s, cur_k[1], cur_k[2], cur_k[3], cur_freeze,
                                               pr.c_back, pr.c_size, pr.c_rate, pr.c_pitch, in_m);
                float dry_g = 1.0f - cur_mix;
                wet_aud = wet * cur_mix;
                ol = dl * dry_g + wet_aud;
                or_ = mono_in ? ol : (dr * dry_g + wet_aud);
                if ((i & 7u) == 0u) {
                    fx_env_step(&s->env_in, fm_fabsf(in_m), 0.11f, 0.00176f);
                    fx_env_step(&s->env_wet, fm_fabsf(wet_aud), 0.105f, 0.00128f);
                }
                break;
            }
            case FX_PINGPONG:
                fx_pingpong(s, pr.pp_target, pr.pp_fb, pr.pp_c, pr.pp_w, cur_mix, dl, dr, in_m, &ol, &or_, &wet_aud);
                if ((i & 7u) == 0u) {
                    fx_env_step(&s->env_in, fm_fabsf(in_m), 0.11f, 0.00176f);
                    fx_env_step(&s->env_wet, wet_aud, 0.105f, 0.00096f);
                }
                break;
            case FX_TAPE_DELAY:
                fx_tape_delay(s, &pr.td, cur_mix, dl, dr, in_m, &ol, &or_, &wet_aud);
                if ((i & 7u) == 0u) {
                    fx_env_step(&s->env_in, fm_fabsf(in_m), 0.11f, 0.00176f);
                    fx_env_step(&s->env_wet, wet_aud, 0.105f, 0.00096f);
                }
                break;
            case FX_RING_MOD:
                fx_ring_mod(s, pr.rm_inc, pr.rm_wave, pr.rm_spread, pr.rm_clp, cur_mix, dl, dr, &ol, &or_, &wet_aud);
                if ((i & 7u) == 0u) {
                    float mag_in = mono_in ? fm_fabsf(dl) : 0.5f * (fm_fabsf(dl) + fm_fabsf(dr));
                    fx_env_step(&s->env_in, mag_in, 0.11f, 0.00176f);
                    fx_env_step(&s->env_wet, wet_aud, 0.105f, 0.00144f);
                }
                break;
            default:
                ol = fx_distort_ch(s, 0, pr.cur_dist, pr.d_drive, cur_k[1], cur_mix,
                                   pr.d_hp, pr.d_tone_a, pr.d_cstep, pr.d_clevels, pr.d_cgain, dl);
                or_ = mono_in ? ol
                    : fx_distort_ch(s, 1, pr.cur_dist, pr.d_drive, cur_k[1], cur_mix,
                                    pr.d_hp, pr.d_tone_a, pr.d_cstep, pr.d_clevels, pr.d_cgain, dr);
                if ((i & 7u) == 0u) {
                    float mag_in = mono_in ? fm_fabsf(dl) : 0.5f * (fm_fabsf(dl) + fm_fabsf(dr));
                    float mag_out = mono_in ? fm_fabsf(ol) : 0.5f * (fm_fabsf(ol) + fm_fabsf(or_));
                    fx_env_step(&s->env_in, mag_in, 0.11f, 0.00176f);
                    fx_env_step(&s->env_wet, mag_out, 0.105f, 0.00144f);
                }
                break;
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
    float fx2_k[4] = {p_in->rev_decay, p_in->rev_lo_damp, p_in->rev_hi_damp, p_in->rev_width};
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

    if (route == FXROUTE_PARALLEL) {
        int m1_mod = (s0l == 4 && lfo) || (s0d == 4);
        int m2_mod = (s1l == 4 && lfo) || (s1d == 4);
        int run1 = fx1_algo != FX_NONE && (p_in->fx_mix > 0.001f || m1_mod);
        int run2 = fx2_algo != FX_NONE && (p_in->reverb_send > 0.001f || m2_mod);
        for (i = 0; i < n; i++) {
            float d = dry_and_r[i];
            fx->route_dry[i] = d;
            out_l[i] = d;
            fx->route_l[i] = d;
            fx->route_r[i] = d;
        }
        if (run1) {
            fx_slot_process_block(&fx->slot[0], fx1_algo, p_in->fx_dist_type, p_in->fx_pitch, p_in->fx_freeze,
                                  p_in->fx_k, 1.0f, p_in->fx_width, p_in->tempo_bpm, fx->rm_track_hz, fx->rm_track_note,
                                  out_l, dry_and_r, 1,
                                  lfo, s0l == 4 ? -1 : s0l, dr0, dr1, s0d == 4 ? -1 : s0d, n);
        } else if (fx1_algo == FX_NONE) {
            fx->slot[0].last_algo = FX_NONE;
            fx->slot[0].env_in = fx->slot[0].env_wet = 0.0f;
        } else {
            for (i = 0; i < n; i += 8u) {
                fx_env_step(&fx->slot[0].env_in, 0.0f, 0.16f, 0.0040f);
                fx_env_step(&fx->slot[0].env_wet, 0.0f, 0.105f, 0.00112f);
            }
        }
        if (run2) {
            fx_slot_process_block(&fx->slot[1], fx2_algo, p_in->fx2_dist_type, p_in->fx2_pitch, p_in->fx2_freeze,
                                  fx2_k, 1.0f, p_in->fx2_width, p_in->tempo_bpm, fx->rm_track_hz, fx->rm_track_note,
                                  fx->route_l, fx->route_r, 1,
                                  lfo, s1l == 4 ? -1 : s1l, dr0, dr1, s1d == 4 ? -1 : s1d, n);
        } else if (fx2_algo == FX_NONE) {
            fx->slot[1].last_algo = FX_NONE;
            fx->slot[1].env_in = fx->slot[1].env_wet = 0.0f;
        } else {
            for (i = 0; i < n; i += 8u) {
                fx_env_step(&fx->slot[1].env_in, 0.0f, 0.16f, 0.0040f);
                fx_env_step(&fx->slot[1].env_wet, 0.0f, 0.105f, 0.00112f);
            }
        }
        for (i = 0; i < n; i++) {
            float m1 = 0.0f, m2 = 0.0f, dry_g, d = fx->route_dry[i];
            if (run1) {
                m1 = p_in->fx_mix + (s0l == 4 && lfo ? lfo[i] : 0.0f) + (s0d == 4 ? (dr0 + dd * (float)i) : 0.0f);
                m1 = fm_clampf(m1, 0.0f, 1.0f);
            }
            if (run2) {
                m2 = p_in->reverb_send + (s1l == 4 && lfo ? lfo[i] : 0.0f) + (s1d == 4 ? (dr0 + dd * (float)i) : 0.0f);
                m2 = fm_clampf(m2, 0.0f, 1.0f);
            }
            dry_g = 1.0f - (m1 > m2 ? m1 : m2);
            out_l[i]     = d * dry_g + (run1 ? m1 * out_l[i]     : 0.0f) + (run2 ? m2 * fx->route_l[i] : 0.0f);
            dry_and_r[i] = d * dry_g + (run1 ? m1 * dry_and_r[i] : 0.0f) + (run2 ? m2 * fx->route_r[i] : 0.0f);
        }
    } else if (route == FXROUTE_FX2_WET) {
        /* FX2 processes ONLY FX1's pure wet signal; dry bypasses FX2 completely and blends via FX1 MIX. */
        for (i = 0; i < n; i++) {
            float d = dry_and_r[i];
            fx->route_dry[i] = d;
            out_l[i] = d;
        }
        if (fx1_algo != FX_NONE) {
            fx_slot_process_block(&fx->slot[0], fx1_algo, p_in->fx_dist_type, p_in->fx_pitch, p_in->fx_freeze,
                                  p_in->fx_k, 1.0f, p_in->fx_width, p_in->tempo_bpm, fx->rm_track_hz, fx->rm_track_note,
                                  out_l, dry_and_r, 1,
                                  lfo, s0l == 4 ? -1 : s0l, dr0, dr1, s0d == 4 ? -1 : s0d, n);
        } else {
            for (i = 0; i < n; i++) { out_l[i] = 0.0f; dry_and_r[i] = 0.0f; }
            fx->slot[0].last_algo = FX_NONE;
            fx->slot[0].env_in = fx->slot[0].env_wet = 0.0f;
        }
        fx_slot_process_block(&fx->slot[1], fx2_algo, p_in->fx2_dist_type, p_in->fx2_pitch, p_in->fx2_freeze,
                              fx2_k, p_in->reverb_send, p_in->fx2_width, p_in->tempo_bpm, fx->rm_track_hz, fx->rm_track_note,
                              out_l, dry_and_r, 0,
                              lfo, s1l, dr0, dr1, s1d, n);
        for (i = 0; i < n; i++) {
            float d = fx->route_dry[i];
            float m1 = (fx1_algo == FX_NONE) ? 0.0f
                : fm_clampf(p_in->fx_mix + (s0l == 4 && lfo ? lfo[i] : 0.0f) + (s0d == 4 ? (dr0 + dd * (float)i) : 0.0f), 0.0f, 1.0f);
            float dry_g = 1.0f - m1;
            out_l[i]     = d * dry_g + m1 * out_l[i];
            dry_and_r[i] = d * dry_g + m1 * dry_and_r[i];
        }
    } else {
        /* FXROUTE_SERIES (default): mono dry -> FX1 -> FX2. */
        for (i = 0; i < n; i++) out_l[i] = dry_and_r[i];
        fx_slot_process_block(&fx->slot[0], fx1_algo, p_in->fx_dist_type, p_in->fx_pitch, p_in->fx_freeze,
                              p_in->fx_k, p_in->fx_mix, p_in->fx_width, p_in->tempo_bpm, fx->rm_track_hz, fx->rm_track_note,
                              out_l, dry_and_r, 1,
                              lfo, s0l, dr0, dr1, s0d, n);
        fx_slot_process_block(&fx->slot[1], fx2_algo, p_in->fx2_dist_type, p_in->fx2_pitch, p_in->fx2_freeze,
                              fx2_k, p_in->reverb_send, p_in->fx2_width, p_in->tempo_bpm, fx->rm_track_hz, fx->rm_track_note,
                              out_l, dry_and_r, 0,
                              lfo, s1l, dr0, dr1, s1d, n);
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

float fx_process(fx_state_t *fx, const patch_t *p, float in, float sample_rate, float *out_r)
{
    float dr = in, ol = 0.0f;
    (void)sample_rate;
    fx_process_block(fx, p, &dr, &ol, 0, LFODEST_NONE, 0.0f, 0.0f, LFODEST_NONE, 1u);
    *out_r = dr;
    return ol;
}
