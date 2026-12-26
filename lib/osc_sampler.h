/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 the Crescent project */
/* Flash-backed single- & multi-sample sustaining sampler oscillator (freestanding C99, zero RAM audio buffers).
 *
 * Reads sample data directly in place from a CRSB ("Crescent Sample Bank") binary blob in XIP flash -- either
 * a user-uploaded bank in PLAT_DATA (0x9D000..0xDFFFF, 268 KiB) or the built-in factory bank in .rodata.
 *
 * Key features:
 *  - Unified zone model: 1 zone = single-sample repitched; N zones = multi-sampled across the keyboard.
 *  - Static per-zone tuning (root_note + fine_cents + native sample_rate) baked into the bank header.
 *  - Supports 16-bit signed PCM and 8-bit G.711-style mu-law (~12-bit dynamic range, 2x duration in flash).
 *  - Default rising zero-crossing snapping on START, LOOP START, and LOOP END to eliminate splice clicks.
 *  - Clickless self-loop smoothstep crossfade (K4 XFADE) that works even when LOOP START is at frame 0.
 *  - 4-point Hermite cubic interpolation for clean repitching across multiple octaves. */
#pragma once
#include <stdint.h>
#include "fastmath.h"

#define SAMPLER_BANK_MAGIC 0x42535243u /* "CRSB" little-endian */
#define SAMPLER_BANK_VER   1u
#define SAMPLER_BANK_ADDR  0x9D000u    /* in PLAT_DATA (0x9D000..0xBAFFF = 120 KiB user bank; 0xBB000..0xDFFFF = factory res) */
#define SAMPLER_BANK_MAX   (0xBB000u - 0x9D000u)

#define SAMPLER_FMT_PCM16  0u          /* signed 16-bit little-endian mono PCM */
#define SAMPLER_FMT_ULAW8  1u          /* 8-bit standard ITU G.711 mu-law mono */

#define SAMPLER_FLAG_ZC_SNAP 1u        /* snap START / LOOP START / LOOP END to rising zero crossings */
#define SAMPLER_MAX_INST     16u
#define SAMPLER_MIN_LOOP     32u       /* minimum loop length in frames (~1.45 ms @ 22.05 kHz) */

typedef struct {
    uint32_t magic;       /* SAMPLER_BANK_MAGIC */
    uint16_t version;     /* SAMPLER_BANK_VER */
    uint16_t n_inst;      /* number of instruments (1..SAMPLER_MAX_INST) */
    uint16_t n_zones;     /* total number of keyzones across all instruments */
    uint16_t reserved;
    uint32_t total_bytes; /* total byte length of the bank blob */
} sampler_bank_hdr_t;

typedef struct {
    char     name[12];    /* NUL-terminated uppercase ASCII label (e.g. "E.PIANO") */
    uint16_t zone_first;  /* index into zone array */
    uint16_t zone_count;  /* 1 = single-sample, >1 = multi-sampled */
    uint16_t def_start;   /* default K1 START (0..65535 -> 0..1) */
    uint16_t def_lstart;  /* default K2 LOOP START (0..65535 -> 0..1) */
    uint16_t def_lend;    /* default K3 LOOP END (0..65535 -> 0..1) */
    uint16_t def_xfade;   /* default K4 XFADE (0..65535 -> 0..1) */
} sampler_inst_t;

typedef struct {
    uint8_t  lo_note;     /* lowest MIDI note for this zone (0..127) */
    uint8_t  hi_note;     /* highest MIDI note for this zone (0..127) */
    uint8_t  root_note;   /* static root MIDI note of the sample */
    uint8_t  format;      /* SAMPLER_FMT_PCM16 or SAMPLER_FMT_ULAW8 */
    int16_t  fine_cents;  /* static fine tuning in cents (-1200..+1200) */
    uint16_t sample_rate; /* native sample rate in Hz (e.g. 22050 or 44100) */
    uint32_t data_offset; /* byte offset from bank start (4-byte aligned) */
    uint32_t num_frames;  /* mono frame count */
    uint32_t loop_start;  /* metadata loop start frame (for web editor / reference) */
    uint32_t loop_end;    /* metadata loop end frame */
    int16_t  gain_q12;    /* static per-zone trim gain (4096 = 1.0x) */
    uint16_t flags;       /* SAMPLER_FLAG_* */
} sampler_zone_t;

#define SAMPLER_MODE_CLASSIC 0u        /* Classic sustaining sampler (START, L.START, L.LEN, XFADE) */
#define SAMPLER_MODE_SCAN    1u        /* Scan Grains: time-stretch / scrub cursor (SPEED, SIZE, DENS, CHAOS) */
#define SAMPLER_MODE_CLOUD   2u        /* Cloud Grains: ambient droplet scatter (POS, SIZE, DENS, SPRAY) */
#define SAMPLER_MODE_HIT     3u        /* Hit Grains: percussive impact bursts (POS, DECAY, RATE, RAND) */
#define N_SAMPLER_MODE       4u
#define SAMPLER_MAX_GRAINS   6u

typedef struct {
    float    pos;         /* fractional read position in zone frames */
    float    step;        /* signed frames per output sample (negative = reverse) */
    float    phase;       /* 0..1 grain window phase */
    float    inv_len;     /* 1 / grain_length_in_output_samples */
    float    gain;        /* per-grain amplitude */
    uint8_t  active;      /* 1 while sounding */
    uint8_t  perc;        /* 0 = smooth Hann bell (SCAN/CLOUD), 1 = sharp percussive decay (HIT) */
    uint8_t  _pad[2];
} sampler_grain_t;

/* Per-voice sampler state (classic + 4-grain granular engine) */
typedef struct {
    const uint8_t *bank;       /* pointer to active CRSB bank blob (in Flash XIP) */
    const sampler_zone_t *zone;/* active keyzone for the current note (NULL if none) */
    const uint8_t *zdata;      /* active zone byte pointer (SRAM cache if <=12 KiB, else bank + data_offset) */
    uint8_t  inst_idx;         /* selected instrument index in bank */
    uint8_t  mode;             /* SAMPLER_MODE_* (0=CLASSIC, 1=SCAN, 2=CLOUD, 3=HIT) */
    uint8_t  zc_snap;          /* 1 = snap loop/start to rising zero crossings (default ON) */
    uint8_t  active;           /* 1 while playing a valid zone */
    float    k_start;          /* 0..1 (K1: START / SPEED / POS / POS) */
    float    k_lstart;         /* 0..1 (K2: L.START / SIZE / SIZE / DECAY) */
    float    k_lend;           /* 0..1 (K3: L.END / DENS / DENS / RATE) */
    float    k_xfade;          /* 0..1 (K4: XFADE / CHAOS / SPRAY / RAND) */
    uint32_t start_f;          /* resolved (snapped) start frame */
    uint32_t lstart_f;         /* resolved (snapped) loop start frame */
    uint32_t lend_f;           /* resolved (snapped) loop end frame */
    float    xfade_f;          /* resolved crossfade length in frames (0 .. 0.45 * loop_len) */
    float    pos;              /* fractional playhead frame position (classic) */
    float    step;             /* frames per output sample */
    float    gain;             /* resolved zone gain */
    float    out_sr;           /* output sample rate (44100 Hz) */
    float    tempo_bpm;        /* global tempo for HIT mode synced subdivisions */
    float    last_out;         /* previous rendered sample (for click-free voice stealing) */
    float    steal_dc;         /* decaying de-click residual on voice steal (~1.5 ms tau) */
    float    scan_pos;         /* SCAN mode moving cursor in zone frames */
    float    spawn_acc;        /* countdown in output samples until next grain spawn */
    uint32_t rng;              /* xorshift32 per-voice grain PRNG */
    sampler_grain_t grains[SAMPLER_MAX_GRAINS];
} osc_sampler_t;

/* Standard ITU G.711 mu-law byte -> linear float in [-1, 1] (branch-light, zero RAM table) */
static inline float sampler_ulaw_decode(uint8_t u)
{
    uint32_t inv = (uint32_t)(~u) & 0xFFu;
    uint32_t exp = (inv >> 4) & 7u;
    uint32_t man = inv & 0x0Fu;
    int32_t val = (int32_t)(((man << 3) + 0x84u) << exp) - 0x84;
    if (inv & 0x80u) val = -val;
    return (float)val * (1.0f / 32768.0f);
}

static inline float sampler_read_ptr(const uint8_t *p, uint8_t fmt, uint32_t nframes, uint32_t idx)
{
    if (idx >= nframes) idx = nframes - 1u;
    if (fmt == SAMPLER_FMT_ULAW8)
        return sampler_ulaw_decode(p[idx]);
    {
        uint32_t b = idx << 1;
        int16_t s = (int16_t)((uint16_t)p[b] | ((uint16_t)p[b + 1u] << 8));
        return (float)s * (1.0f / 32768.0f);
    }
}

static inline float sampler_read_raw(const uint8_t *bank, const sampler_zone_t *z, uint32_t idx)
{
    return sampler_read_ptr(bank + z->data_offset, z->format, z->num_frames, idx);
}

/* Fast 2-point linear interpolation directly from zdata (SRAM cache or Flash XIP) for granular voices */
static inline float sampler_read_lin(const uint8_t *p, uint8_t fmt, uint32_t n, float pos)
{
    uint32_t i0, i1;
    float f, y0, y1;
    if (pos < 0.0f) pos = 0.0f;
    i0 = (uint32_t)pos;
    if (i0 >= n - 1u) return sampler_read_ptr(p, fmt, n, n - 1u);
    f = pos - (float)i0;
    i1 = i0 + 1u;
    y0 = sampler_read_ptr(p, fmt, n, i0);
    y1 = sampler_read_ptr(p, fmt, n, i1);
    return y0 + (y1 - y0) * f;
}

/* 4-point Hermite cubic interpolation at fractional frame position `pos` */
static __attribute__((noinline)) float sampler_read_cubic(const uint8_t *bank, const sampler_zone_t *z, float pos)
{
    uint32_t n = z->num_frames;
    uint32_t i1;
    float f, y0, y1, y2, y3, c0, c1, c2, c3;
    if (pos < 0.0f) pos = 0.0f;
    i1 = (uint32_t)pos;
    if (i1 >= n) { i1 = n - 1u; f = 0.0f; }
    else f = pos - (float)i1;
    y0 = sampler_read_raw(bank, z, i1 > 0u ? i1 - 1u : 0u);
    y1 = sampler_read_raw(bank, z, i1);
    y2 = sampler_read_raw(bank, z, i1 + 1u < n ? i1 + 1u : n - 1u);
    y3 = sampler_read_raw(bank, z, i1 + 2u < n ? i1 + 2u : n - 1u);
    c0 = y1;
    c1 = 0.5f * (y2 - y0);
    c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
    c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
    return ((c3 * f + c2) * f + c1) * f + c0;
}

/* Validate a CRSB bank blob (header, tables, and every zone's data range). Returns 1 if safe to read. */
#if defined(__clang__) && defined(__has_attribute)
#if __has_attribute(minsize)
#define SAMPLER_MINSIZE __attribute__((minsize))
#endif
#endif
#ifndef SAMPLER_MINSIZE
#define SAMPLER_MINSIZE
#endif

static inline SAMPLER_MINSIZE int sampler_bank_valid(const uint8_t *bank, uint32_t max_bytes)
{
    const sampler_bank_hdr_t *h;
    const sampler_inst_t *insts;
    const sampler_zone_t *zones;
    uint32_t tbl_bytes, i;
    if (!bank || ((uintptr_t)bank & 3u) != 0u || max_bytes < sizeof(sampler_bank_hdr_t)) return 0;
    h = (const sampler_bank_hdr_t *)bank;
    if (h->magic != SAMPLER_BANK_MAGIC || h->version != SAMPLER_BANK_VER) return 0;
    if (h->n_inst == 0u || h->n_inst > SAMPLER_MAX_INST || h->n_zones == 0u) return 0;
    if (h->total_bytes > max_bytes) return 0;
    tbl_bytes = (uint32_t)sizeof(sampler_bank_hdr_t)
              + (uint32_t)h->n_inst * (uint32_t)sizeof(sampler_inst_t)
              + (uint32_t)h->n_zones * (uint32_t)sizeof(sampler_zone_t);
    if (tbl_bytes > h->total_bytes) return 0;
    insts = (const sampler_inst_t *)(bank + sizeof(sampler_bank_hdr_t));
    zones = (const sampler_zone_t *)(insts + h->n_inst);
    for (i = 0u; i < h->n_inst; i++) {
        if (insts[i].zone_count == 0u) return 0;
        if ((uint32_t)insts[i].zone_first + (uint32_t)insts[i].zone_count > h->n_zones) return 0;
    }
    for (i = 0u; i < h->n_zones; i++) {
        uint32_t bps = zones[i].format == SAMPLER_FMT_ULAW8 ? 1u : 2u;
        uint32_t need;
        if (zones[i].format > SAMPLER_FMT_ULAW8) return 0;
        if (zones[i].num_frames < SAMPLER_MIN_LOOP + 4u || zones[i].sample_rate < 4000u) return 0;
        if (zones[i].data_offset < tbl_bytes || zones[i].data_offset > h->total_bytes) return 0;
        need = zones[i].num_frames * bps;
        if (need > h->total_bytes - zones[i].data_offset) return 0;
    }
    return 1;
}

static inline uint32_t sampler_bank_n_inst(const uint8_t *bank)
{
    if (!bank) return 0u;
    return ((const sampler_bank_hdr_t *)bank)->n_inst;
}

static inline const sampler_inst_t *sampler_bank_inst(const uint8_t *bank, uint32_t idx)
{
    const sampler_bank_hdr_t *h;
    const sampler_inst_t *insts;
    if (!bank) return 0;
    h = (const sampler_bank_hdr_t *)bank;
    if (h->n_inst == 0u) return 0;
    insts = (const sampler_inst_t *)(bank + sizeof(sampler_bank_hdr_t));
    if (idx >= h->n_inst) idx %= h->n_inst;
    return &insts[idx];
}

static inline const sampler_zone_t *sampler_bank_zone(const uint8_t *bank, uint32_t zidx)
{
    const sampler_bank_hdr_t *h;
    const sampler_inst_t *insts;
    const sampler_zone_t *zones;
    if (!bank) return 0;
    h = (const sampler_bank_hdr_t *)bank;
    if (zidx >= h->n_zones) return 0;
    insts = (const sampler_inst_t *)(bank + sizeof(sampler_bank_hdr_t));
    zones = (const sampler_zone_t *)(insts + h->n_inst);
    return &zones[zidx];
}

/* Pick the best keyzone of instrument `inst_idx` for MIDI note `note` (exact range hit, else closest root) */
static inline SAMPLER_MINSIZE const sampler_zone_t *sampler_bank_find_zone(const uint8_t *bank, uint32_t inst_idx, int note)
{
    const sampler_inst_t *inst = sampler_bank_inst(bank, inst_idx);
    const sampler_zone_t *best = 0;
    int best_dist = 1000;
    uint32_t i;
    if (!inst) return 0;
    for (i = 0u; i < inst->zone_count; i++) {
        const sampler_zone_t *z = sampler_bank_zone(bank, (uint32_t)inst->zone_first + i);
        int d;
        if (!z) continue;
        if (note >= (int)z->lo_note && note <= (int)z->hi_note)
            return z;
        d = note - (int)z->root_note;
        if (d < 0) d = -d;
        if (d < best_dist) { best_dist = d; best = z; }
    }
    return best;
}

/* Snap frame index `target` to the nearest rising zero crossing (s[j-1] <= 0 && s[j] > 0) within
 * [lo, hi] and +-max_search frames. Matches both amplitude AND upward slope for click-free splices. */
static inline SAMPLER_MINSIZE uint32_t sampler_snap_zc(const uint8_t *bank, const sampler_zone_t *z,
                                       uint32_t target, uint32_t lo, uint32_t hi, uint32_t max_search)
{
    uint32_t d;
    if (lo < 1u) lo = 1u;
    if (hi >= z->num_frames) hi = z->num_frames - 1u;
    if (lo >= hi) return target;
    if (target < lo) target = lo;
    if (target > hi) target = hi;
    for (d = 0u; d <= max_search; d++) {
        if (target + d <= hi) {
            uint32_t j = target + d;
            if (sampler_read_raw(bank, z, j - 1u) <= 0.0f && sampler_read_raw(bank, z, j) > 0.0f)
                return j;
        }
        if (d > 0u && target >= lo + d) {
            uint32_t j = target - d;
            if (sampler_read_raw(bank, z, j - 1u) <= 0.0f && sampler_read_raw(bank, z, j) > 0.0f)
                return j;
        }
    }
    return target;
}

/* Resolve K1..K4 (0..1) into snapped frame bounds and safe self-loop crossfade length for `z`.
 * K2 = L.START, K3 = L.LEN (loop length), so moving L.START slides the end point along with it. */
static inline SAMPLER_MINSIZE void sampler_resolve_points(const uint8_t *bank, const sampler_zone_t *z,
                                          float k_start, float k_lstart, float k_llen, float k_xfade,
                                          int zc_snap,
                                          uint32_t *out_start, uint32_t *out_lstart,
                                          uint32_t *out_lend, float *out_xfade)
{
    uint32_t n = z->num_frames;
    uint32_t max_ls = n > SAMPLER_MIN_LOOP + 2u ? n - SAMPLER_MIN_LOOP - 2u : 0u;
    uint32_t max_len = n > SAMPLER_MIN_LOOP + 1u ? n - 1u - SAMPLER_MIN_LOOP : 0u;
    uint32_t sf = (uint32_t)fm_floorf(fm_clampf(k_start, 0.0f, 1.0f) * (float)(n - SAMPLER_MIN_LOOP - 1u) + 0.5f);
    uint32_t ls = (uint32_t)fm_floorf(fm_clampf(k_lstart, 0.0f, 1.0f) * (float)max_ls + 0.5f);
    uint32_t want_len = SAMPLER_MIN_LOOP + (uint32_t)fm_floorf(fm_clampf(k_llen, 0.0f, 1.0f) * (float)max_len + 0.5f);
    uint32_t le = ls + want_len;
    uint32_t loop_len;
    if (le >= n) le = n - 1u;
    if (le < ls + SAMPLER_MIN_LOOP) {
        le = n - 1u;
        ls = le > SAMPLER_MIN_LOOP ? le - SAMPLER_MIN_LOOP : 0u;
    }
    if (zc_snap) {
        uint32_t win = (le - ls) / 4u;
        if (win > 256u) win = 256u;
        if (sf > 0u)
            sf = sampler_snap_zc(bank, z, sf, 1u, n - 2u, 64u);
        ls = sampler_snap_zc(bank, z, ls, 1u, le > SAMPLER_MIN_LOOP ? le - SAMPLER_MIN_LOOP : 1u, win);
        le = sampler_snap_zc(bank, z, le, ls + SAMPLER_MIN_LOOP, n - 1u, win);
    }
    if (sf >= le) sf = ls;
    loop_len = le - ls;
    *out_start = sf;
    *out_lstart = ls;
    *out_lend = le;
    *out_xfade = fm_clampf(k_xfade, 0.0f, 1.0f) * 0.45f * (float)loop_len;
}

static inline SAMPLER_MINSIZE void osc_sampler_init(osc_sampler_t *s, const uint8_t *bank)
{
    uint32_t i;
    s->bank = bank;
    s->zone = 0;
    s->zdata = 0;
    s->inst_idx = 0;
    s->mode = SAMPLER_MODE_CLASSIC;
    s->zc_snap = 1;
    s->active = 0;
    s->k_start = 0.0f;
    s->k_lstart = 0.25f;
    s->k_lend = 0.90f;
    s->k_xfade = 0.25f;
    s->start_f = 0;
    s->lstart_f = 0;
    s->lend_f = SAMPLER_MIN_LOOP;
    s->xfade_f = 0.0f;
    s->pos = 0.0f;
    s->step = 0.5f;
    s->gain = 1.0f;
    s->out_sr = 44100.0f;
    s->tempo_bpm = 120.0f;
    s->last_out = 0.0f;
    s->steal_dc = 0.0f;
    s->scan_pos = 0.0f;
    s->spawn_acc = 0.0f;
    s->rng = 0x5A17C3E1u;
    for (i = 0u; i < SAMPLER_MAX_GRAINS; i++) s->grains[i].active = 0u;
}

static inline SAMPLER_MINSIZE void osc_sampler_set_mode(osc_sampler_t *s, uint8_t mode)
{
    if (mode >= N_SAMPLER_MODE) mode = SAMPLER_MODE_CLASSIC;
    if (s->mode != mode) {
        uint32_t i;
        s->mode = mode;
        s->spawn_acc = 0.0f;
        for (i = 0u; i < SAMPLER_MAX_GRAINS; i++) s->grains[i].active = 0u;
    }
}

static inline SAMPLER_MINSIZE void osc_sampler_update_loop(osc_sampler_t *s)
{
    if (!s->bank || !s->zone) return;
    if (s->mode != SAMPLER_MODE_CLASSIC) return;
    sampler_resolve_points(s->bank, s->zone, s->k_start, s->k_lstart, s->k_lend, s->k_xfade,
                           s->zc_snap, &s->start_f, &s->lstart_f, &s->lend_f, &s->xfade_f);
    if (s->pos >= (float)s->lend_f) s->pos = (float)s->lstart_f;
}

static inline SAMPLER_MINSIZE void osc_sampler_set_params(osc_sampler_t *s, uint8_t inst_idx,
                                          float k_start, float k_lstart, float k_lend, float k_xfade)
{
    s->inst_idx = inst_idx;
    s->k_start = fm_clampf(k_start, 0.0f, 1.0f);
    s->k_lstart = fm_clampf(k_lstart, 0.0f, 1.0f);
    s->k_lend = fm_clampf(k_lend, 0.0f, 1.0f);
    s->k_xfade = fm_clampf(k_xfade, 0.0f, 1.0f);
    if (s->mode == SAMPLER_MODE_HIT && s->spawn_acc > 1e8f && (s->k_lend < 0.485f || s->k_lend >= 0.515f))
        s->spawn_acc = 0.0f;
    osc_sampler_update_loop(s);
}

static inline void osc_sampler_set_pitch(osc_sampler_t *s, float note_f, float out_sr)
{
    float semi, ratio, old_step;
    if (!s->zone) return;
    s->out_sr = out_sr;
    old_step = s->step;
    semi = (note_f - (float)s->zone->root_note) + (float)s->zone->fine_cents * 0.01f;
    ratio = ((float)s->zone->sample_rate / out_sr) * fm_exp2f(semi * (1.0f / 12.0f));
    s->step = fm_clampf(ratio, 0.03125f, 8.0f);
    /* Glide all live grains smoothly during portamento, pitch bend & LFO pitch mod (preserving rev/shimmer ratios) */
    if (s->mode != SAMPLER_MODE_CLASSIC && old_step > 1e-6f) {
        float scale = s->step / old_step;
        uint32_t i;
        for (i = 0u; i < SAMPLER_MAX_GRAINS; i++)
            if (s->grains[i].active) s->grains[i].step *= scale;
    }
}

/* Bipolar SCAN speed curve: 50% (±4% deadzone) = FRZ (0x), 0..100% -> -4.0x .. +4.0x (~1.0x at 75%). */
static inline float sampler_scan_speed(float k_start)
{
    float sp = (k_start - 0.5f) * 2.0f;
    float a, u;
    if (sp > -0.04f && sp < 0.04f) return 0.0f;
    a = (sp > 0.0f ? (sp - 0.04f) : (-sp - 0.04f)) * (1.0f / 0.96f);
    u = a * (0.25f + 3.75f * a);
    return sp < 0.0f ? -u : u;
}

/* Dual-zone HIT rate knob (slow/0 near noon, high rates away from noon):
 * Left half (<0.485): tempo-synced subdivisions 1/64 (7 o'clock) -> 1 BAR (near noon);
 * Noon (0.485..0.515): 1SHOT (returns 0.0f); right half (>=0.515): free 1.5 Hz (near noon) -> 32 Hz (5 o'clock). */
#define SAMPLER_HIT_SYNC_N 12
static inline int sampler_hit_sync_idx(float k)
{
    int i = (int)(fm_clampf(k * (1.0f / 0.48f), 0.0f, 1.0f) * (float)(SAMPLER_HIT_SYNC_N - 1) + 0.5f);
    return i < 0 ? 0 : (i >= SAMPLER_HIT_SYNC_N ? SAMPLER_HIT_SYNC_N - 1 : i);
}
static inline float sampler_hit_period_s(float k, float bpm)
{
    static const float QN[SAMPLER_HIT_SYNC_N] = {
        0.0625f, 0.125f, 1.0f / 6.0f, 0.25f, 1.0f / 3.0f, 0.375f,
        0.5f, 2.0f / 3.0f, 0.75f, 1.0f, 2.0f, 4.0f
    };
    if (k < 0.485f) {
        float b = bpm > 20.0f ? bpm : 20.0f;
        return QN[sampler_hit_sync_idx(k)] * (60.0f / b);
    }
    if (k < 0.515f) return 0.0f; /* 1SHOT */
    {
        float u = fm_clampf((k - 0.515f) * (1.0f / 0.485f), 0.0f, 1.0f);
        return 1.0f / (1.5f + u * u * 30.5f);
    }
}

static inline float osc_sampler_rng_f(osc_sampler_t *s)
{
    uint32_t x = s->rng;
    if (x == 0u) x = 0x5A17C3E1u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    s->rng = x;
    return (float)(x & 0xFFFFu) * (1.0f / 65536.0f);
}

static __attribute__((noinline)) void osc_sampler_spawn_grain(osc_sampler_t *s)
{
    uint32_t i, slot = SAMPLER_MAX_GRAINS;
    float nf, sr, len_ms, len_samp, gpos, gstep, span, r1, r2, r3;
    sampler_grain_t *g;
    if (!s->zone) return;
    /* Never hard-steal a mid-envelope grain (prevents cutoff clicks); 6 slots cover high density cleanly */
    for (i = 0u; i < SAMPLER_MAX_GRAINS; i++) {
        if (!s->grains[i].active) { slot = i; break; }
    }
    if (slot >= SAMPLER_MAX_GRAINS) return;
    g = &s->grains[slot];
    nf = (float)s->zone->num_frames;
    sr = s->out_sr > 1000.0f ? s->out_sr : 44100.0f;
    r1 = osc_sampler_rng_f(s);
    r2 = osc_sampler_rng_f(s);
    r3 = osc_sampler_rng_f(s);

    gstep = s->step;
    if (s->mode == SAMPLER_MODE_SCAN) {
        len_ms = 14.0f + s->k_lstart * s->k_lstart * 206.0f;
        gpos = s->scan_pos + (r1 - 0.5f) * 2.0f * s->k_xfade * 0.25f * nf;
        if (s->k_xfade > 0.35f && r2 < (s->k_xfade - 0.35f) * 0.70f) gstep = -gstep;
        g->perc = 0u;
    } else if (s->mode == SAMPLER_MODE_CLOUD) {
        len_ms = 16.0f + s->k_lstart * s->k_lstart * 204.0f;
        gpos = s->k_start * (nf - 2.0f) + (r1 + r2 - 1.0f) * s->k_xfade * 0.45f * nf;
        gstep *= 1.0f + (r3 - 0.5f) * 0.022f * s->k_xfade;
        if (s->k_xfade > 0.65f) {
            float sh = (s->k_xfade - 0.65f) * (1.0f / 0.35f);
            float r4 = osc_sampler_rng_f(s);
            if (r4 < sh * 0.25f) gstep *= 2.0f;
            else if (r4 < sh * 0.50f) gstep = -gstep;
        }
        g->perc = 0u;
    } else {
        /* SAMPLER_MODE_HIT: crisp percussive impact grains */
        len_ms = 8.0f + s->k_lstart * s->k_lstart * 132.0f;
        gpos = s->k_start * (nf - 2.0f) + (r1 - 0.5f) * 2.0f * s->k_xfade * 0.50f * nf;
        gstep *= 1.0f + (r2 - 0.5f) * 0.14f * s->k_xfade;
        g->perc = 1u;
    }
    /* Reflect & clamp scattered positions at sample edges so low/high POS never wraps to the opposite end */
    if (gpos < 0.0f) gpos = -gpos;
    if (gpos > nf - 2.0f) gpos = (nf - 2.0f) - (gpos - (nf - 2.0f));
    gpos = fm_clampf(gpos, 0.0f, nf - 2.0f);
    len_samp = len_ms * (sr * 0.001f);
    if (len_samp < 64.0f) len_samp = 64.0f;
    /* Keep the grain inside [0, nf-2] for its full envelope so it never wraps tail->attack mid-grain */
    span = len_samp * (gstep < 0.0f ? -gstep : gstep);
    if (span < nf - 4.0f) {
        if (gstep >= 0.0f && gpos > nf - 2.0f - span) gpos = nf - 2.0f - span;
        else if (gstep < 0.0f && gpos < span) gpos = span;
    }
    g->pos = gpos;
    g->step = gstep;
    g->phase = 0.0f;
    g->inv_len = 1.0f / len_samp;
    g->gain = 1.0f;
    g->active = 1u;
}

static inline SAMPLER_MINSIZE void osc_sampler_note_on_glide(osc_sampler_t *s, float zone_note_f, float pitch_note_f, float out_sr)
{
    int note_i = (int)fm_floorf(zone_note_f + 0.5f);
    const sampler_zone_t *z;
    uint32_t i;
    if (!s->bank) { s->active = 0; s->zone = 0; s->zdata = 0; return; }
    z = sampler_bank_find_zone(s->bank, s->inst_idx, note_i);
    if (!z) { s->active = 0; s->zone = 0; s->zdata = 0; return; }
    int same_zone = (s->active && s->zone == z && s->mode != SAMPLER_MODE_CLASSIC && s->mode != SAMPLER_MODE_HIT);
    s->zone = z;
    s->zdata = s->bank + z->data_offset;
    s->zc_snap = (z->flags & SAMPLER_FLAG_ZC_SNAP) ? 1u : 0u;
    s->gain = (float)z->gain_q12 * (1.0f / 4096.0f);
    if (s->mode == SAMPLER_MODE_CLASSIC) {
        sampler_resolve_points(s->bank, z, s->k_start, s->k_lstart, s->k_lend, s->k_xfade,
                               s->zc_snap, &s->start_f, &s->lstart_f, &s->lend_f, &s->xfade_f);
    }
    osc_sampler_set_pitch(s, pitch_note_f, out_sr);
    s->pos = (float)s->start_f;
    if (s->mode == SAMPLER_MODE_SCAN) {
        float sp = sampler_scan_speed(s->k_start);
        if (sp == 0.0f) s->scan_pos = 0.25f * (float)(z->num_frames - 2u);      /* frozen: start inside sustain body */
        else if (sp < 0.0f) s->scan_pos = 0.90f * (float)(z->num_frames - 2u);  /* reverse: start near tail */
        else s->scan_pos = 0.0f;                                                /* forward: start at attack */
    } else {
        s->scan_pos = 0.0f;
    }
    s->spawn_acc = 0.0f;
    s->rng ^= (uint32_t)(note_i * 2654435761u) ^ 0x9E3779B9u;
    if (!same_zone) {
        for (i = 0u; i < SAMPLER_MAX_GRAINS; i++) s->grains[i].active = 0u;
        if (s->active) s->steal_dc = s->last_out;
    }
    s->active = 1;
    if (s->mode != SAMPLER_MODE_CLASSIC) {
        osc_sampler_spawn_grain(s);
        if (s->mode == SAMPLER_MODE_HIT) {
            float ps = sampler_hit_period_s(s->k_lend, s->tempo_bpm);
            s->spawn_acc = ps <= 0.0f ? 1e9f : (ps * out_sr);
        } else {
            float rate = 3.0f + s->k_lend * s->k_lend * 33.0f;
            s->spawn_acc = out_sr / rate;
        }
    }
}

static inline void osc_sampler_note_on(osc_sampler_t *s, float note_f, float out_sr)
{
    osc_sampler_note_on_glide(s, note_f, note_f, out_sr);
}

static __attribute__((noinline)) float osc_sampler_process_granular(osc_sampler_t *s)
{
    const sampler_zone_t *z = s->zone;
    const uint8_t *p = s->zdata ? s->zdata : (s->bank + z->data_offset);
    uint8_t fmt = z->format;
    uint32_t nf_u = z->num_frames;
    float nf = (float)nf_u;
    float sr = s->out_sr > 1000.0f ? s->out_sr : 44100.0f;
    float sum = 0.0f, w_sum = 0.0f;
    uint32_t i;

    /* SCAN mode: advance scan cursor at bipolar SPEED (-4x .. FRZ .. +4x) */
    if (s->mode == SAMPLER_MODE_SCAN) {
        float sp = sampler_scan_speed(s->k_start);
        s->scan_pos += sp * ((float)z->sample_rate / sr);
        if (s->scan_pos < 0.0f) s->scan_pos += (nf - 1.0f);
        else if (s->scan_pos >= nf - 1.0f) s->scan_pos -= (nf - 1.0f);
    }

    /* Grain scheduler */
    s->spawn_acc -= 1.0f;
    if (s->spawn_acc <= 0.0f) {
        if (s->mode == SAMPLER_MODE_HIT) {
            float ps = sampler_hit_period_s(s->k_lend, s->tempo_bpm);
            if (ps <= 0.0f) {
                s->spawn_acc = 1e9f;
            } else {
                float period = ps * sr;
                if (s->k_xfade > 0.1f)
                    period *= 1.0f + (osc_sampler_rng_f(s) - 0.5f) * 0.35f * s->k_xfade;
                osc_sampler_spawn_grain(s);
                s->spawn_acc = period > 64.0f ? period : 64.0f;
            }
        } else {
            float rate = 3.0f + s->k_lend * s->k_lend * 33.0f;
            float period = sr / rate;
            if (s->mode == SAMPLER_MODE_CLOUD)
                period *= 0.80f + 0.40f * osc_sampler_rng_f(s);
            osc_sampler_spawn_grain(s);
            s->spawn_acc = period > 64.0f ? period : 64.0f;
        }
    }

    for (i = 0u; i < SAMPLER_MAX_GRAINS; i++) {
        sampler_grain_t *g = &s->grains[i];
        float ph, w, smp;
        if (!g->active) continue;
        ph = g->phase;
        if (g->perc) {
            /* Snappy percussive hit with >=1.5 ms (~66 samples) smooth ramp to eliminate sample-edge clicks */
            float atk = 66.0f * g->inv_len;
            if (atk < 0.04f) atk = 0.04f;
            if (atk > 0.25f) atk = 0.25f;
            if (ph < atk) w = ph / atk;
            else { float d = 1.0f - (ph - atk) / (1.0f - atk); w = d * d * d; }
        } else {
            float om = 1.0f - ph;
            w = 16.0f * ph * ph * om * om; /* C1 Hann-like bell, peak 1.0, 0 trig calls */
        }
        smp = sampler_read_lin(p, fmt, nf_u, g->pos);
        sum += smp * w * g->gain;
        w_sum += w;

        g->pos += g->step;
        if (g->pos < 0.0f) { g->pos = 0.0f; g->step = -g->step; }
        else if (g->pos >= nf - 1.0f) { g->pos = nf - 1.001f; g->step = -g->step; }
        ph += g->inv_len;
        if (ph >= 1.0f) g->active = 0u;
        else g->phase = ph;
    }
    /* C1-continuous RMS-like normalization from window weights: zero step clicks on grain birth/death */
    return sum * (1.0f / fm_sqrtf(0.5f + 0.5f * w_sum)) * s->gain;
}

/* Render one mono sample: classic Hermite cubic self-loop OR granular (SCAN / CLOUD / HIT). */
static inline float osc_sampler_process(osc_sampler_t *s)
{
    float out, pos, le, ls, xf, fade_start;
    if (!s->active || !s->bank || !s->zone) { s->last_out = 0.0f; return 0.0f; }
    if (s->mode != SAMPLER_MODE_CLASSIC) {
        out = osc_sampler_process_granular(s);
    } else {
        pos = s->pos;
        ls = (float)s->lstart_f;
        le = (float)s->lend_f;
        xf = s->xfade_f;
        fade_start = le - xf;

        if (xf >= 1.0f && pos >= fade_start && pos < le) {
            /* Self-loop smoothstep crossfade: blends [le - xf, le) into [ls, ls + xf), then wraps to ls + xf.
             * C1-continuous at both entry and wrap, works even when ls == 0. */
            float u = pos - fade_start;
            float t = fm_clampf(u / xf, 0.0f, 1.0f);
            float w = t * t * (3.0f - 2.0f * t); /* smoothstep (raised-cosine-like, 0 trig calls) */
            float a = sampler_read_cubic(s->bank, s->zone, pos);
            float b = sampler_read_cubic(s->bank, s->zone, ls + u);
            out = a + (b - a) * w;
        } else {
            out = sampler_read_cubic(s->bank, s->zone, pos);
        }

        pos += s->step;
        if (pos >= le) {
            float wrap_to = ls + xf;
            float eff_len = le - wrap_to;
            if (eff_len < 1.0f) {
                pos = ls;
            } else {
                pos = wrap_to + (pos - le);
                while (pos >= le) pos -= eff_len;
            }
        }
        s->pos = pos;
        out *= s->gain;
    }
    if (s->steal_dc != 0.0f) {
        out += s->steal_dc;
        s->steal_dc *= 0.994f;
        if (s->steal_dc > -1e-5f && s->steal_dc < 1e-5f) s->steal_dc = 0.0f;
    }
    s->last_out = out;
    return out;
}
