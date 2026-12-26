/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 the Crescent project */
#include "fastmath.h"

#if defined(__GNUC__) || defined(__clang__)
#define V_NOINLINE __attribute__((noinline))
#else
#define V_NOINLINE
#endif
#if defined(__clang__) && defined(__has_attribute)
#if __has_attribute(minsize)
#define V_MINSIZE __attribute__((minsize))
#endif
#endif
#ifndef V_MINSIZE
#define V_MINSIZE
#endif
V_NOINLINE float cr_exp2f(float x) { return fm_exp2f(x); }
V_NOINLINE float cr_log2f(float x) { return fm_log2f(x); }
V_NOINLINE float cr_sinf(float x)  { return fm_sinf(x); }
V_NOINLINE float cr_cosf(float x)  { return fm_cosf(x); }
V_NOINLINE float cr_tanhf(float x) { return fm_tanhf(x); }
V_NOINLINE float cr_powf(float a, float b) { return fm_powf(a, b); }
#define fm_exp2f cr_exp2f
#define fm_log2f cr_log2f
#define fm_sinf  cr_sinf
#define fm_cosf  cr_cosf
#define fm_tanhf cr_tanhf
#define fm_powf  cr_powf
#include "voice.h"
#include "osc_riftia.h"
#include "osc_swarmz.h"
#include "osc_rains.h"
typedef char osc_rains_fits_storage_[(sizeof(osc_rains_t) <= PLAITS_VOICE_BYTES) ? 1 : -1];
#define OSC_DRYAD_EXTERN
#define OSC_DRYAD_IMPL
#include "osc_dryad.h"
#include "osc_tryad.h"
typedef char osc_dryad_fits_storage_[(sizeof(dryad_t) <= PLAITS_VOICE_BYTES) ? 1 : -1];
typedef char osc_tryad_fits_storage_[(sizeof(tryad_t) <= PLAITS_VOICE_BYTES) ? 1 : -1];
static V_NOINLINE V_MINSIZE float v_clampf(float x, float lo, float hi)
{
    return x < lo ? lo : (x > hi ? hi : x);
}
static V_NOINLINE V_MINSIZE float v_clamp01(float x)
{
    return v_clampf(x, 0.0f, 1.0f);
}
#define fm_clampf(x, lo, hi) \
    ((__builtin_constant_p(lo) && __builtin_constant_p(hi) && (lo) == 0.0f && (hi) == 1.0f) \
        ? v_clamp01(x) : v_clampf((x), (lo), (hi)))

V_NOINLINE float mod_at(const mod_t *m, uint8_t dest)
{
    float s = 0.0f;
    int i;
    for (i = 0; i < MOD_SOURCES; i++)
        if (m->dest[i] == dest) s += m->v[i];
    return s;
}

V_MINSIZE int mod_targets(const mod_t *m, uint8_t dest)
{
    int i;
    for (i = 0; i < MOD_SOURCES; i++)
        if (m->dest[i] == dest) return 1;
    return 0;
}

uint32_t voice_attacks;
uint32_t voice_note_events;
uint32_t voice_phrase_starts;
static uint8_t env_legato = 0;
static uint8_t cur_poly_cap = POLY;
static uint8_t fx_poly_cap = POLY;
static uint8_t osc_ka_cap = POLY;
static uint8_t arena_slots = POLY;
static uint8_t cur_osc_algo = OSC_PLAITS_VIRTUAL_ANALOG;
static uint8_t cur_rings_model = RINGS_MODEL_MODAL;
static uint8_t cur_env_mode = ENVMODE_ADSR;
enum { STOR_PLAITS = 0, STOR_RINGS = 1, STOR_RIFTIA = 2, STOR_RAINS = 3, STOR_DRYAD = 4, STOR_TRYAD = 5, STOR_SWARMZ = 6 };
static volatile uint8_t storage_kind = STOR_PLAITS;

static inline int voice_eff_poly_cap(void)
{
    int c = cur_poly_cap < fx_poly_cap ? (int)cur_poly_cap : (int)fx_poly_cap;
    if ((int)osc_ka_cap < c) c = (int)osc_ka_cap;
    if ((int)arena_slots < c) c = (int)arena_slots;
    return c < 1 ? 1 : (c > POLY ? POLY : c);
}

static inline uint32_t voice_arena_stride(int slots)
{
    return VOICE_ARENA_BYTES / (uint32_t)(slots < 1 ? 1 : (slots > POLY ? POLY : slots));
}

static V_MINSIZE void voice_slice_arena(voice_t v[POLY], int slots)
{
    int i;
    uint32_t stride;
    if (slots < 2) slots = 2;
    if (slots > POLY) slots = POLY;
    stride = voice_arena_stride(slots);
    for (i = 0; i < POLY; i++)
        v[i].eng = (i < slots) ? (voice_arena.bytes + (uint32_t)i * stride) : 0;
    arena_slots = (uint8_t)slots;
}

const uint8_t PLAITS_ORDER[N_PLAITS_ALGOS] = {
    OSC_PLAITS_ADDITIVE, OSC_PLAITS_BASS_DRUM, OSC_PLAITS_CHIPTUNE, OSC_PLAITS_CHORD,
    OSC_PLAITS_FM, OSC_PLAITS_GRAIN, OSC_PLAITS_HI_HAT, OSC_PLAITS_MODAL,
    OSC_PLAITS_NOISE, OSC_PLAITS_PARTICLE, OSC_PLAITS_PHASE_DISTORTION,
    OSC_PLAITS_SIX_OP_1, OSC_PLAITS_SIX_OP_2, OSC_PLAITS_SIX_OP_3,
    OSC_PLAITS_SNARE_DRUM, OSC_PLAITS_SPEECH, OSC_PLAITS_STRING_MACHINE,
    OSC_PLAITS_STRING, OSC_PLAITS_SWARM, OSC_PLAITS_WAVE_TERRAIN,
    OSC_PLAITS_VIRTUAL_ANALOG_VCF, OSC_PLAITS_VIRTUAL_ANALOG,
    OSC_PLAITS_WAVESHAPING, OSC_PLAITS_WAVETABLE
};

V_MINSIZE int32_t plaits_order_pos(uint8_t algo)
{
    int32_t i;
    for (i = 0; i < N_PLAITS_ALGOS; i++) if (PLAITS_ORDER[i] == algo) return i;
    return 0;
}

V_MINSIZE int voice_max_poly(int osc_algo)
{
    if (osc_algo == OSC_PLAITS_PARTICLE)
        return 2;
    if (osc_algo == OSC_PLAITS_STRING || osc_algo == OSC_PLAITS_SPEECH ||
        osc_algo == OSC_PLAITS_MODAL || osc_algo == OSC_PLAITS_ADDITIVE ||
        osc_algo == OSC_PLAITS_STRING_MACHINE ||
        osc_algo == OSC_PLAITS_BASS_DRUM || osc_algo == OSC_PLAITS_SNARE_DRUM ||
        osc_algo == OSC_RINGS || osc_algo == OSC_DRYAD || osc_algo == OSC_TRYAD ||
        (osc_algo >= OSC_PLAITS_SIX_OP_1 && osc_algo <= OSC_PLAITS_SIX_OP_3))
        return 3;
    return POLY;
}

V_MINSIZE void voice_set_fx_poly_cap(voice_t v[POLY], uint8_t cap)
{
    int i, eff;
    if (cap < 1u) cap = 1u;
    if (cap > (uint8_t)POLY) cap = (uint8_t)POLY;
    if (cap == fx_poly_cap) return;
    fx_poly_cap = cap;
    eff = voice_eff_poly_cap();
    for (i = eff; i < POLY; i++) {
        if (v[i].gate_on) {
            v[i].gate_on = 0;
            if (!v[i].engine_busy && v[i].eng && osc_is_plaits(cur_osc_algo) && storage_kind == STOR_PLAITS)
                plaits_voice_note_off(v[i].eng);
            envelope_adsr_gate_off(&v[i].env);
        }
    }
}

V_MINSIZE int voice_cur_poly_cap(void) { return voice_eff_poly_cap(); }
V_MINSIZE int voice_cur_arena_slots(void) { return (int)arena_slots; }

static float porta_amt = 0.0f;
static float last_played_note = -1.0f;

V_MINSIZE float voice_porta_time_s(float p01)
{
    if (p01 <= 0.001f) return 0.0f;
    return 0.005f * fm_exp2f(fm_clampf(p01, 0.0f, 1.0f) * 8.23f); /* ~5 ms .. ~1.50 s */
}

V_MINSIZE void voice_apply_portamento(const patch_t *p)
{
    porta_amt = fm_clampf(p->portamento, 0.0f, 1.0f);
}

static uint8_t cur_scale = SCALE_12TET;
static uint8_t cur_scale_root = 0u;
static float pitch_off_st = 0.0f;
static float pitch_last_mod_st = 0.0f;

V_MINSIZE void voice_init_all(voice_t v[POLY])
{
    int i;
    cur_poly_cap = POLY;
    fx_poly_cap = POLY;
    osc_ka_cap = POLY;
    cur_osc_algo = OSC_PLAITS_VIRTUAL_ANALOG;
    cur_rings_model = RINGS_MODEL_MODAL;
    cur_env_mode = ENVMODE_ADSR;
    storage_kind = STOR_PLAITS;
    porta_amt = 0.0f;
    last_played_note = -1.0f;
    voice_slice_arena(v, POLY);
    cur_scale = SCALE_12TET;
    cur_scale_root = 0u;
    pitch_off_st = 0.0f;
    pitch_last_mod_st = 0.0f;
    for (i = 0; i < POLY; i++) {
        v[i].note = NOTE_NONE;
        v[i].gate_on = 0;
        v[i].age = 0;
        v[i].vel = 1.0f;
        v[i].accent = 0.0f;
        v[i].kt_mul = 0.0f;
        v[i].kt_amt = 0.0f;
        v[i].pitch_cur = -1.0f;
        v[i].pitch_target = -1.0f;
        v[i].kt_note = 60;
        v[i].filter_div = 0;
        v[i].osc_was_mod = 0;
        v[i].env_was_mod = 0;
        v[i].sampler_mod_div = 0;
        v[i].gate_stage = 0;
        v[i].pitch_was_mod = 0;
        v[i].gate_vca = 0.0f;
        v[i].gate_flt = 0.0f;
        osc_sampler_init(&v[i].sampler, 0);
        plaits_voice_init(v[i].eng, voice_arena_stride(POLY));
        v[i].plaits_block_pos = PLAITS_RENDER_BLOCK; /* empty: the first render() call refills it */
        v[i].engine_busy = 0;
        filter_multi_init(&v[i].filter, v[i].comb_mem);
        envelope_adsr_init(&v[i].env);
    }
}

V_MINSIZE void voice_set_sampler_bank(voice_t v[POLY], const uint8_t *bank)
{
    int i;
    for (i = 0; i < POLY; i++) {
        v[i].sampler.bank = bank;
        v[i].sampler.zone = 0;
        v[i].sampler.active = 0;
    }
}

V_MINSIZE float voice_sampler_read_raw(const uint8_t *bank, const sampler_zone_t *z, uint32_t frame)
{
    return sampler_read_raw(bank, z, frame);
}

V_MINSIZE void voice_sampler_resolve(const uint8_t *bank, const sampler_zone_t *z,
                                     float k_start, float k_lstart, float k_lend, float k_xfade,
                                     int zc_snap, uint32_t *out_start, uint32_t *out_lstart,
                                     uint32_t *out_lend, float *out_xfade)
{
    sampler_resolve_points(bank, z, k_start, k_lstart, k_lend, k_xfade, zc_snap,
                           out_start, out_lstart, out_lend, out_xfade);
}

V_MINSIZE void voice_sampler_preview(const uint8_t *bank, uint8_t inst,
                                     float k0, float k1, float k2, float k3,
                                     float *out, int n)
{
    osc_sampler_t prev_s;
    int si;
    osc_sampler_init(&prev_s, bank);
    osc_sampler_set_params(&prev_s, inst, k0, k1, k2, k3);
    osc_sampler_note_on(&prev_s, 60.0f, 44100.0f);
    /* Jump into the sustain loop body so EDIT's filtered-wave preview shows the sustaining timbre */
    prev_s.pos = (float)prev_s.lstart_f;
    for (si = 0; si < n; si++) out[si] = osc_sampler_process(&prev_s);
}

V_MINSIZE void voice_riftia_spectrum(float k0, float k1, float k2, float k3, float bumps,
                                     float out_ratio[16], float out_amp[16])
{
    riftia_eval_spectrum(k0, k1, k2, k3, bumps, out_ratio, out_amp);
}

V_MINSIZE void voice_custom_preview(uint8_t algo, void *storage, float k0, float k1, float k2, float k3,
                                    float ks, float ka, float *out, int n)
{
    union { osc_riftia_t r; osc_swarmz_t sw; osc_rains_t rn; } u;
    float dummy[PLAITS_RENDER_BLOCK];
    int pos = 0, w = 0, warm = 0;
    if (algo == OSC_RIFTIA) {
        osc_riftia_init(&u.r);
        osc_riftia_set_params(&u.r, k0, k1, k2, k3, ks, ka);
        osc_riftia_note_on(&u.r, 48.0f);
        warm = 2;
    } else if (algo == OSC_SWARMZ) {
        osc_swarmz_init(&u.sw);
        osc_swarmz_set_params(&u.sw, k0, k1, k2, k3, ks, ka);
        osc_swarmz_note_on(&u.sw, 48.0f);
        warm = 2;
    } else if (algo == OSC_DRYAD) {
        dryad_init((dryad_t *)storage, 0x44525941u);
        dryad_set_params((dryad_t *)storage, k0, k1, k2, k3, ks, ka);
        dryad_trigger((dryad_t *)storage, 57.0f, 1.0f);
        warm = 10;
    } else if (algo == OSC_TRYAD) {
        tryad_init((tryad_t *)storage, 0x54525941u);
        tryad_set_params((tryad_t *)storage, k0, k1, k2, k3, ks, ka);
        tryad_trigger((tryad_t *)storage, 57.0f, 1.0f);
        warm = 10;
    } else {
        osc_rains_init(&u.rn, 0x5241494Eu);
        osc_rains_set_params(&u.rn, k0, k1, k2, k3, ks, ka);
        osc_rains_trigger(&u.rn, 60.0f);
    }
    while (pos < n) {
        int chunk = (w < warm) ? PLAITS_RENDER_BLOCK : (n - pos);
        float *dst = (w < warm) ? dummy : (out + pos);
        if (chunk > PLAITS_RENDER_BLOCK) chunk = PLAITS_RENDER_BLOCK;
        if (algo == OSC_RIFTIA) osc_riftia_render(&u.r, dst, chunk, 44100.0f);
        else if (algo == OSC_SWARMZ) osc_swarmz_render(&u.sw, dst, chunk, 44100.0f);
        else if (algo == OSC_DRYAD) dryad_render_osc((dryad_t *)storage, dst, (uint32_t)chunk, 44100.0f);
        else if (algo == OSC_TRYAD) tryad_render_osc((tryad_t *)storage, dst, (uint32_t)chunk, 44100.0f);
        else osc_rains_render(&u.rn, dst, chunk, 44100.0f);
        if (w < warm) w++;
        else pos += chunk;
    }
}

V_MINSIZE int voice_rains_pop_events(const voice_t v[POLY], uint32_t last_seq[POLY],
                                     voice_rains_ev_t *out, int max_out)
{
    int i, count = 0;
    if (storage_kind != STOR_RAINS) return 0;
    for (i = 0; i < POLY; i++) {
        if (!v[i].engine_busy && v[i].eng) {
            const osc_rains_t *rn = (const osc_rains_t *)(const void *)v[i].eng;
            uint32_t seq = rn->ev_seq;
            uint32_t cur = last_seq[i];
            if (seq == cur) continue;
            if (seq - cur > RAINS_EV_LEN) cur = seq - RAINS_EV_LEN;
            while (cur != seq && count < max_out) {
                const rains_ev_t *ev = &rn->ev_ring[cur & (RAINS_EV_LEN - 1u)];
                out[count].u = ev->u;
                out[count].tonal = ev->tonal;
                out[count].rel = ev->rel;
                out[count].lead_s = ev->lead_s;
                count++;
                cur++;
            }
            last_seq[i] = seq;
        }
    }
    return count;
}

V_MINSIZE void voice_set_rings_model(voice_t v[POLY], uint8_t model)
{
    int i;
    uint8_t next = model < N_RINGS_MODEL ? model : RINGS_MODEL_MODAL;
    if (next == cur_rings_model) return;
    cur_rings_model = next;
    if (cur_osc_algo != OSC_RINGS) return;
    for (i = 0; i < POLY; i++) v[i].engine_busy = 1;
    __asm__ volatile("" ::: "memory");
    for (i = 0; i < (int)arena_slots; i++) {
        if (v[i].eng) rings_voice_set_model(v[i].eng, cur_rings_model);
        v[i].plaits_block_pos = PLAITS_RENDER_BLOCK;
    }
    __asm__ volatile("" ::: "memory");
    for (i = 0; i < POLY; i++) v[i].engine_busy = 0;
}

static V_MINSIZE int voice_expected_storage(int algo)
{
    if (algo == OSC_RINGS) return STOR_RINGS;
    if (algo == OSC_RIFTIA) return STOR_RIFTIA;
    if (osc_is_rains(algo)) return STOR_RAINS;
    if (algo == OSC_DRYAD) return STOR_DRYAD;
    if (algo == OSC_TRYAD) return STOR_TRYAD;
    if (algo == OSC_SWARMZ) return STOR_SWARMZ;
    if (osc_is_plaits(algo)) return STOR_PLAITS;
    return -1;
}

/* 24 KiB immutable SRAM cache for the entire active sampler instrument (holds ALL zones of
 * every factory acoustic instrument simultaneously — max 21,016 B for 3-zone E.PIANO — and
 * falls back seamlessly to XIP Flash for >24 KiB user instruments). Loaded once on instrument
 * selection so all 4 voices x 4 granular grains across both cores read from 1-cycle SRAM with
 * zero race conditions and zero SPI Flash stalls. */
#define SAMPLER_ICACHE_BYTES 24576u
static uint8_t sampler_icache[SAMPLER_ICACHE_BYTES];
static const uint8_t *sampler_icache_bank = 0;
static uint8_t sampler_icache_inst = 0xFFu;
static uint32_t sampler_icache_base = 0u;
static uint32_t sampler_icache_end = 0u;

static V_NOINLINE V_MINSIZE void sampler_cache_inst(const uint8_t *bank, uint8_t inst_idx)
{
    const sampler_inst_t *inst;
    const sampler_zone_t *z0, *z1;
    uint32_t base_off, end_off, len, i;
    if (!bank) { sampler_icache_bank = 0; sampler_icache_inst = 0xFFu; sampler_icache_end = 0u; return; }
    if (sampler_icache_bank == bank && sampler_icache_inst == inst_idx) return;
    inst = sampler_bank_inst(bank, inst_idx);
    if (!inst || inst->zone_count == 0u) return;
    z0 = sampler_bank_zone(bank, inst->zone_first);
    z1 = sampler_bank_zone(bank, (uint32_t)inst->zone_first + (uint32_t)inst->zone_count - 1u);
    if (!z0 || !z1) return;
    base_off = z0->data_offset;
    end_off = z1->data_offset + z1->num_frames * (z1->format == SAMPLER_FMT_ULAW8 ? 1u : 2u);
    if (end_off <= base_off || (end_off - base_off) > SAMPLER_ICACHE_BYTES) {
        sampler_icache_bank = bank;
        sampler_icache_inst = inst_idx;
        sampler_icache_base = 0u;
        sampler_icache_end = 0u;
        return;
    }
    len = end_off - base_off;
    for (i = 0u; i < len; i++) sampler_icache[i] = bank[base_off + i];
    sampler_icache_base = base_off;
    sampler_icache_end = end_off;
    sampler_icache_inst = inst_idx;
    sampler_icache_bank = bank;
}

static V_NOINLINE V_MINSIZE void sampler_attach_cache(osc_sampler_t *s)
{
    const sampler_zone_t *z = s->zone;
    uint32_t nb;
    if (!s->bank || !z) return;
    nb = z->num_frames * (z->format == SAMPLER_FMT_ULAW8 ? 1u : 2u);
    if (s->bank == sampler_icache_bank && sampler_icache_end > sampler_icache_base &&
        z->data_offset >= sampler_icache_base && z->data_offset + nb <= sampler_icache_end) {
        s->zdata = sampler_icache + (z->data_offset - sampler_icache_base);
    } else {
        s->zdata = s->bank + z->data_offset;
    }
}

static V_NOINLINE V_MINSIZE void voice_eng_trigger_ex(voice_t *vv, float start_f, float target_f)
{
    if (cur_osc_algo == OSC_SAMPLER) {
        sampler_cache_inst(vv->sampler.bank, vv->sampler.inst_idx);
        osc_sampler_note_on_glide(&vv->sampler, target_f, start_f, 44100.0f);
        sampler_attach_cache(&vv->sampler);
        return;
    }
    if (!vv->eng) return;
    if (cur_osc_algo == OSC_RINGS && storage_kind == STOR_RINGS)
        rings_voice_note_on(vv->eng, start_f, vv->vel);
    else if (cur_osc_algo == OSC_RIFTIA && storage_kind == STOR_RIFTIA)
        osc_riftia_note_on((osc_riftia_t *)(void *)vv->eng, start_f);
    else if (osc_is_rains(cur_osc_algo) && storage_kind == STOR_RAINS)
        osc_rains_trigger((osc_rains_t *)(void *)vv->eng, start_f);
    else if (cur_osc_algo == OSC_DRYAD && storage_kind == STOR_DRYAD)
        dryad_trigger((dryad_t *)(void *)vv->eng, start_f, vv->vel);
    else if (cur_osc_algo == OSC_TRYAD && storage_kind == STOR_TRYAD)
        tryad_trigger((tryad_t *)(void *)vv->eng, start_f, vv->vel);
    else if (cur_osc_algo == OSC_SWARMZ && storage_kind == STOR_SWARMZ)
        osc_swarmz_note_on((osc_swarmz_t *)(void *)vv->eng, start_f);
    else if (osc_is_plaits(cur_osc_algo) && storage_kind == STOR_PLAITS)
        plaits_voice_note_on(vv->eng, start_f);
}

static V_MINSIZE void voice_rebuild_algo(voice_t v[POLY], int algo, int force)
{
    int i;
    int norm_algo = osc_is_rains(algo) ? OSC_RAINS : algo;
    int exp_stor = voice_expected_storage(norm_algo);
    int want_slots = (osc_is_plaits(algo) && osc_ka_cap < POLY) ? 2 : voice_max_poly(algo);
    int slots_changed;
    if (!force && (uint8_t)norm_algo == cur_osc_algo &&
        (exp_stor < 0 || storage_kind == (uint8_t)exp_stor) &&
        (int)arena_slots == want_slots)
        return;
    /* Main loop, the audio ISR able to interrupt at any point: mark EVERY voice busy up front BEFORE changing
     * storage_kind, cur_osc_algo, or any voice's storage so no ISR tick can ever misinterpret a voice's union
     * while slow engines like SIX-OP unpack DX7 banks across voices. */
    for (i = 0; i < POLY; i++) v[i].engine_busy = 1;
    __asm__ volatile("" ::: "memory");

    slots_changed = ((int)arena_slots != want_slots);
    cur_poly_cap = (uint8_t)voice_max_poly(algo);
    voice_slice_arena(v, want_slots);
    for (i = voice_eff_poly_cap(); i < POLY; i++) {
        v[i].note = NOTE_NONE;
        v[i].gate_on = 0;
        v[i].gate_stage = 0;
        v[i].gate_vca = 0.0f;
        v[i].gate_flt = 0.0f;
        v[i].sampler.active = 0;
        envelope_adsr_silence(&v[i].env);
    }
    if (exp_stor >= 0) {
        int peng = osc_is_plaits(algo) ? osc_to_plaits_engine(algo) : 0;
        uint32_t stride = voice_arena_stride(want_slots);
        for (i = 0; i < want_slots; i++) {
            uint32_t seed_off = (uint32_t)i * 0x9E3779B1u;
            if (algo == OSC_RINGS)
                rings_voice_init(v[i].eng, cur_rings_model);
            else if (algo == OSC_RIFTIA)
                osc_riftia_init((osc_riftia_t *)(void *)v[i].eng);
            else if (osc_is_rains(algo))
                osc_rains_init((osc_rains_t *)(void *)v[i].eng, 0x5241494Eu + seed_off);
            else if (algo == OSC_DRYAD)
                dryad_init((dryad_t *)(void *)v[i].eng, 0x44525941u + seed_off);
            else if (algo == OSC_TRYAD)
                tryad_init((tryad_t *)(void *)v[i].eng, 0x54525941u + seed_off);
            else if (algo == OSC_SWARMZ)
                osc_swarmz_init((osc_swarmz_t *)(void *)v[i].eng);
            else {
                if (storage_kind != STOR_PLAITS || slots_changed) plaits_voice_init(v[i].eng, stride);
                plaits_voice_set_engine(v[i].eng, peng);
            }
        }
        storage_kind = (uint8_t)exp_stor;
    }
    cur_osc_algo = (uint8_t)norm_algo;
    if (cur_osc_algo != OSC_SAMPLER) {
        for (i = 0; i < want_slots; i++) {
            v[i].plaits_block_pos = PLAITS_RENDER_BLOCK;
            if (v[i].gate_on && v[i].note >= 0) {
                float nf = fm_clampf((v[i].pitch_cur >= 0.0f ? v[i].pitch_cur : (float)v[i].note) + pitch_off_st, 12.0f, 115.0f);
                voice_eng_trigger_ex(&v[i], nf, nf);
            }
        }
    }
    __asm__ volatile("" ::: "memory");
    for (i = 0; i < POLY; i++) v[i].engine_busy = 0;
}

V_MINSIZE void voice_set_algo(voice_t v[POLY], int algo)
{
    voice_rebuild_algo(v, algo, 0);
}

V_MINSIZE void voice_set_osc_ka_mod(voice_t v[POLY], int on)
{
    uint8_t want = on ? 2u : (uint8_t)POLY;
    if (want == osc_ka_cap) return;
    osc_ka_cap = want;
    if (osc_is_plaits(cur_osc_algo))
        voice_rebuild_algo(v, (int)cur_osc_algo, 1);
}

static V_NOINLINE V_MINSIZE void voice_eng_set_params(voice_t *vv, const patch_t *p)
{
    if (p->osc_algo == OSC_SAMPLER) {
        osc_sampler_set_mode(&vv->sampler, p->sampler_mode);
        vv->sampler.tempo_bpm = p->tempo_bpm;
        osc_sampler_set_params(&vv->sampler, p->sampler_inst,
                               p->osc_k[0], p->osc_k[1], p->osc_k[2], p->osc_k[3]);
        sampler_cache_inst(vv->sampler.bank, p->sampler_inst);
        return;
    }
    if (vv->engine_busy || !vv->eng) return;
    if (osc_is_plaits(p->osc_algo)) {
        if (storage_kind == STOR_PLAITS)
            plaits_voice_set_params(vv->eng, p->osc_k[0], p->osc_k[1], p->osc_k[2]);
    } else if (p->osc_algo == OSC_RINGS) {
        if (storage_kind == STOR_RINGS)
            rings_voice_set_params(vv->eng, p->osc_k[0], p->osc_k[1], p->osc_k[2], p->osc_k[3]);
    } else if (p->osc_algo == OSC_RIFTIA) {
        if (storage_kind == STOR_RIFTIA)
            osc_riftia_set_params((osc_riftia_t *)(void *)vv->eng,
                                  p->osc_k[0], p->osc_k[1], p->osc_k[2], p->osc_k[3],
                                  p->osc_aux_mix, (float)p->riftia_twist * 0.01f);
    } else if (osc_is_rains(p->osc_algo)) {
        if (storage_kind == STOR_RAINS)
            osc_rains_set_params((osc_rains_t *)(void *)vv->eng,
                                 p->osc_k[0], p->osc_k[1], p->osc_k[2], p->osc_k[3],
                                 p->osc_aux_mix, (float)p->rains_body * 0.01f);
    } else if (p->osc_algo == OSC_DRYAD) {
        if (storage_kind == STOR_DRYAD)
            dryad_set_params((dryad_t *)(void *)vv->eng,
                             p->osc_k[0], p->osc_k[1], p->osc_k[2], p->osc_k[3],
                             p->osc_aux_mix, (float)p->dryad_morph * 0.01f);
    } else if (p->osc_algo == OSC_TRYAD) {
        if (storage_kind == STOR_TRYAD)
            tryad_set_params((tryad_t *)(void *)vv->eng,
                             p->osc_k[0], p->osc_k[1], p->osc_k[2], p->osc_k[3],
                             p->osc_aux_mix, (float)p->tryad_morph * 0.01f);
    } else if (p->osc_algo == OSC_SWARMZ) {
        if (storage_kind == STOR_SWARMZ)
            osc_swarmz_set_params((osc_swarmz_t *)(void *)vv->eng,
                                  p->osc_k[0], p->osc_k[1], p->osc_k[2], p->osc_k[3],
                                  p->osc_aux_mix, (float)p->swarmz_mod * 0.01f);
    }
}

V_MINSIZE void voice_apply_osc_k(voice_t v[POLY], const patch_t *p)
{
    int i;
    for (i = 0; i < POLY; i++)
        voice_eng_set_params(&v[i], p);
}

V_MINSIZE void voice_apply_env_times(voice_t v[POLY], const patch_t *p, float sample_rate)
{
    int i;
    envelope_adsr_set(&v[0].env, p->env_a, p->env_d, p->env_s, p->env_r, sample_rate);
    for (i = 1; i < POLY; i++) {
        v[i].env.attack_inc = v[0].env.attack_inc;
        v[i].env.decay_inc = v[0].env.decay_inc;
        v[i].env.release_inc = v[0].env.release_inc;
        v[i].env.sustain_level = v[0].env.sustain_level;
        v[i].env.sh_rem = 0;
    }
}

V_MINSIZE void voice_apply_env_shape(voice_t v[POLY], const patch_t *p)
{
    int i;
    for (i = 0; i < POLY; i++) envelope_adsr_set_shape(&v[i].env, p->env_shape);
}

V_MINSIZE void voice_apply_plock_sync(voice_t v[POLY], const patch_t *p, float sample_rate, uint8_t mask)
{
    int i;
    if (mask & 4u) {
        if (osc_is_plaits(p->osc_algo) && storage_kind == STOR_PLAITS) {
            int want = osc_to_plaits_engine(p->osc_algo);
            for (i = 0; i < POLY; i++) {
                if (!v[i].engine_busy && v[i].eng && plaits_voice_get_engine(v[i].eng) != want) {
                    plaits_voice_set_engine(v[i].eng, want);
                    v[i].plaits_block_pos = PLAITS_RENDER_BLOCK;
                }
            }
        } else if (p->osc_algo == OSC_RINGS && storage_kind == STOR_RINGS) {
            if (p->rings_model != cur_rings_model)
                voice_set_rings_model(v, p->rings_model);
        }
    }
    if (mask & 1u)
        voice_apply_osc_k(v, p);
    if (mask & 2u) {
        voice_apply_env_times(v, p, sample_rate);
        voice_apply_env_shape(v, p);
    }
}

V_MINSIZE void voice_apply_env_mode(voice_t v[POLY], const patch_t *p)
{
    int i;
    uint8_t mode = p->env_mode < N_ENVMODE ? p->env_mode : ENVMODE_ADSR;
    if (mode == cur_env_mode) return;
    cur_env_mode = mode;
    for (i = 0; i < POLY; i++) {
        if (v[i].note < 0) {
            v[i].gate_stage = 0;
            v[i].gate_vca = 0.0f;
            v[i].gate_flt = 0.0f;
            continue;
        }
        if (mode == ENVMODE_GATE) {
            v[i].gate_vca = v[i].env.value;
            v[i].gate_flt = v[i].env.value;
            v[i].gate_stage = (v[i].gate_on || v[i].env.value > 0.001f) ? 2u : 0u;
        } else {
            v[i].env.value = v[i].gate_vca;
            if (!v[i].gate_on) {
                if (v[i].gate_vca > 0.001f) envelope_adsr_gate_off(&v[i].env);
                else { envelope_adsr_silence(&v[i].env); v[i].note = NOTE_NONE; }
            }
        }
    }
}

V_MINSIZE void voice_set_filter_type(voice_t v[POLY], uint8_t type)
{
    int i;
    for (i = 0; i < POLY; i++) filter_multi_set_type(&v[i].filter, type);
}

static V_MINSIZE void voice_freq(voice_t *vv, float note_f, float sample_rate)
{
    osc_sampler_set_pitch(&vv->sampler, note_f, sample_rate);
}

/* ------------------------------------------------------------ mono / unison --- */
#define VOICE_CLAIMED (NOTE_NONE - 1) /* app.c's SEL preview has borrowed this idle voice: leave it alone */
#define MONO_STACK 8
static uint8_t vmode = VMODE_POLY;
static int8_t mono_stack[MONO_STACK]; /* notes held, oldest first: the top is the one sounding */
static uint8_t mono_n;
static int8_t mono_cur = NOTE_NONE;
static float mono_vel = 1.0f;
/* the accent the next note-on or glide takes (voice_set_accent: TURING sets it around its own, else 0) */
static float next_accent;
V_MINSIZE void voice_set_accent(float a) { next_accent = fm_clampf(a, 0.0f, 1.0f); }

static V_MINSIZE int mono_voices(void) { return vmode == VMODE_MONO ? 1 : vmode == VMODE_UNI2 ? 2 : 3; }

static V_MINSIZE void mono_stack_remove(int8_t note)
{
    int i, j = 0;
    for (i = 0; i < mono_n; i++)
        if (mono_stack[i] != note) mono_stack[j++] = mono_stack[i];
    mono_n = (uint8_t)j;
}

static V_MINSIZE void mono_stack_push(int8_t note)
{
    mono_stack_remove(note);
    if (mono_n == MONO_STACK) { int i; for (i = 1; i < MONO_STACK; i++) mono_stack[i - 1] = mono_stack[i]; mono_n--; }
    mono_stack[mono_n++] = note;
}

/* Every unison voice to `note`: a fresh attack, or (retrigger 0) a glide that keeps the envelopes going. Detuned
 * symmetrically, and scaled down so 2 or 3 voices land near one voice's level. */
static int8_t voice_micro_note[POLY];
static float voice_micro_st[POLY];
static uint8_t voice_micro_n;
static uint8_t voice_micro_had;

static V_NOINLINE V_MINSIZE void voice_apply_note(voice_t *vv, int algo, int plaits, float note_f, float sr);

/* Microtonal & non-tempered scales (GLO SCALE): deci-cent (0.1c) tables for periodic scales,
 * plus equal-step intervals for non-12-EDO / non-octave scales. Anchored at C4 + root (MIDI 60..71). */
V_MINSIZE float voice_scale_note_f(int8_t note)
{
    static const float STEP_ST[5] = {
        12.0f / 19.0f,         /* SCALE_19EDO */
        0.5f,                  /* SCALE_24EDO */
        12.0f / 31.0f,         /* SCALE_31EDO */
        19.0195500f / 13.0f,   /* SCALE_BOHLEN_P: 12 * log2(3) / 13 */
        0.78f,                 /* SCALE_CARLOS_A */
    };
    static const int16_t TBL12[6][12] = {
        { 0, 1050, 2039, 2975, 3863, 4708, 5513, 7020, 8405, 9059,  9688, 10883 }, /* HARMONIC */
        { 0, 1117, 2039, 3156, 3863, 4980, 5902, 7020, 8137, 8844, 10176, 10883 }, /* JUST */
        { 0, 1500, 2000, 3000, 3500, 5000, 6000, 7000, 8000, 8500, 10000, 10500 }, /* MAQAM */
        { 0,  760, 1932, 3103, 3863, 5034, 5795, 6966, 7726, 8897, 10068, 10829 }, /* MEANTONE */
        { 0,  902, 2039, 2941, 4078, 4980, 6117, 7020, 7922, 9059,  9961, 11098 }, /* PYTHAG */
        { 0,  902, 1922, 2941, 3902, 4980, 5883, 6961, 7922, 8883,  9961, 10922 }, /* WERCK3 */
    };
    static const int16_t TBL_PELOG[7]   = { 0, 1200, 2700, 5400, 6700, 7850, 9500 };
    static const int16_t TBL_SLENDRO[5] = { 0, 2400, 4850, 7250, 9650 };
    const int16_t *tbl;
    int period = 12, ref, rel, oct, deg;
    float span_c = 1200.0f;

    if (cur_scale == SCALE_12TET || note < 0) return (float)note;
    ref = 60 + (int)(cur_scale_root % 12u);
    rel = (int)note - ref;
    if (cur_scale <= SCALE_CARLOS_A)
        return (float)ref + (float)rel * STEP_ST[cur_scale - 1u];
    if (cur_scale == SCALE_PELOG) {
        tbl = TBL_PELOG;
        period = 7;
    } else if (cur_scale == SCALE_SLENDRO) {
        tbl = TBL_SLENDRO;
        period = 5;
        span_c = 1210.0f;
    } else if (cur_scale <= SCALE_WERCK3) {
        int ti = (int)cur_scale - SCALE_HARMONIC;
        if (cur_scale > SCALE_PELOG) ti--;
        if (cur_scale > SCALE_SLENDRO) ti--;
        tbl = TBL12[ti];
    } else {
        return (float)note;
    }
    oct = rel >= 0 ? (rel / period) : ((rel - period + 1) / period);
    deg = rel - oct * period;
    return (float)ref + ((float)oct * span_c + (float)tbl[deg] * 0.1f) * 0.01f;
}

/* LFODEST_PITCH depth/modulation curves: symmetric fine-cent stops around 0
 * (±5c, ±12c, ±25c, ±50c, ±1 ST), reaching ±12 ST at noon and ±24 ST at max. */
V_MINSIZE float voice_pitch_depth_st(float d01)
{
    static const float K[6] = {0.0f, 0.05f, 0.12f, 0.25f, 0.50f, 1.00f};
    float d = fm_clampf(d01, 0.0f, 1.0f);
    if (d <= 0.025f) {
        float u = d * 200.0f; /* 0.005 per step_fine_low click -> 0..5 */
        int idx = (int)u;
        if (idx >= 5) return 1.0f;
        return K[idx] + (K[idx + 1] - K[idx]) * (u - (float)idx);
    }
    if (d <= 0.50f)
        return 1.0f + (d - 0.025f) * (11.0f / 0.475f);
    return 12.0f + (d - 0.50f) * 24.0f;
}

V_MINSIZE float voice_pitch_mod_st(float mv)
{
    float s = mv < 0.0f ? -1.0f : 1.0f;
    float a = mv < 0.0f ? -mv : mv;
    return s * voice_pitch_depth_st(a);
}

static V_MINSIZE float voice_pitch_stop_st(int idx)
{
    static const float FINE[4] = {0.05f, 0.12f, 0.25f, 0.50f};
    if (idx <= 0) return -24.0f;
    if (idx >= 56) return 24.0f;
    if (idx < 24) return (float)(idx - 24);
    if (idx < 28) return -FINE[27 - idx];
    if (idx == 28) return 0.0f;
    if (idx <= 32) return FINE[idx - 29];
    return (float)(idx - 32);
}

V_MINSIZE float voice_pitch_plock_st(float u)
{
    float pos = fm_clampf(u, 0.0f, 1.0f) * 56.0f;
    int i0 = (int)pos;
    float f = pos - (float)i0;
    if (i0 >= 56) return 24.0f;
    return voice_pitch_stop_st(i0) + (voice_pitch_stop_st(i0 + 1) - voice_pitch_stop_st(i0)) * f;
}

V_MINSIZE void voice_set_pitch_offset(float st)
{
    pitch_off_st = fm_clampf(st, -24.0f, 24.0f);
}

V_MINSIZE float voice_pitch_last_mod_st(void)
{
    return pitch_last_mod_st;
}

static V_NOINLINE V_MINSIZE float voice_micro_offset_st(int8_t note)
{
    int i, best = -1, best_d = 999;
    if (!voice_micro_n || note < 0) return 0.0f;
    for (i = 0; i < (int)voice_micro_n; i++) {
        int d = (int)voice_micro_note[i] - (int)note;
        if (d < 0) d = -d;
        if (d == 0) return voice_micro_st[i];
        if (d < best_d && (d % 12) == 0) { best_d = d; best = i; }
    }
    return best >= 0 ? voice_micro_st[best] : 0.0f;
}

static const float MONO_DETUNE[3][3] = {{0.0f, 0.0f, 0.0f}, {-0.07f, 0.07f, 0.0f}, {-0.11f, 0.0f, 0.11f}};

static V_NOINLINE V_MINSIZE float voice_note_pitch_f(int8_t note, float cents)
{
    return fm_clampf(voice_scale_note_f(note) + cents * 0.01f + voice_micro_offset_st(note), 12.0f, 115.0f);
}

static V_NOINLINE V_MINSIZE void voice_resync_pitches(voice_t v[POLY], int force_apply)
{
    int i, nv = (vmode != VMODE_POLY) ? mono_voices() : POLY;
    int plaits = osc_is_plaits(cur_osc_algo);
    for (i = 0; i < nv; i++) {
        voice_t *vv = &v[i];
        float pf;
        if (vv->note < 0) continue;
        pf = voice_note_pitch_f(vv->note, (float)vv->base_bend_c)
             + (vmode != VMODE_POLY ? MONO_DETUNE[nv - 1][i] : 0.0f);
        vv->pitch_target = pf;
        if (force_apply || (porta_amt <= 0.001f && fm_fabsf(vv->pitch_cur - pf) > 0.004f)) {
            vv->pitch_cur = pf;
            voice_apply_note(vv, cur_osc_algo, plaits, fm_clampf(pf + pitch_off_st, 12.0f, 115.0f), 44100.0f);
        }
    }
}

V_MINSIZE void voice_set_scale(voice_t v[POLY], uint8_t scale, uint8_t root)
{
    uint8_t ns = scale < N_SCALE ? scale : SCALE_12TET;
    uint8_t nr = (uint8_t)(root % 12u);
    int i;
    if (ns == cur_scale && nr == cur_scale_root) return;
    cur_scale = ns;
    cur_scale_root = nr;
    if (!v) return;
    for (i = 0; i < POLY; i++) v[i].kt_note = -1;
    voice_resync_pitches(v, 1);
}

static V_NOINLINE V_MINSIZE void voice_trigger_env_osc(voice_t *vv, uint32_t now_ms)
{
    float start_f = fm_clampf(vv->pitch_cur + pitch_off_st, 12.0f, 115.0f);
    vv->gate_on = 1;
    vv->age = now_ms;
    vv->filter_div = 0;
    vv->pitch_was_mod = (uint8_t)(fm_fabsf(pitch_off_st) > 1e-4f);
    voice_freq(vv, start_f, 44100.0f);
    if (!vv->engine_busy)
        voice_eng_trigger_ex(vv, start_f, fm_clampf(vv->pitch_target + pitch_off_st, 12.0f, 115.0f));
    envelope_adsr_gate_on(&vv->env);
    vv->gate_stage = 1u;
}

static V_MINSIZE void mono_play(voice_t v[POLY], int8_t note, float cents, float vel, int retrigger, uint32_t now_ms)
{
    static const float GAIN[3] = {1.0f, 0.71f, 0.58f};
    int n = mono_voices(), cap = voice_eff_poly_cap(), j;
    int glide = (porta_amt > 0.001f && last_played_note >= 0.0f);
    int16_t base_c = (int16_t)(cents >= 0.0f ? cents + 0.5f : cents - 0.5f);
    float base_f = voice_note_pitch_f(note, cents);
    if (n > cap) n = cap;
    for (j = 0; j < n; j++) {
        voice_t *vv = &v[j];
        float det = MONO_DETUNE[n - 1][j];
        float note_f = base_f + det;
        if (vv->note == VOICE_CLAIMED) continue;
        vv->note = note;
        vv->base_bend_c = base_c;
        vv->vel = fm_clampf(vel, 0.0f, 1.0f) * GAIN[n - 1];
        vv->accent = next_accent;
        vv->pitch_target = note_f;
        if (!glide)
            vv->pitch_cur = note_f;
        else if (vv->pitch_cur < 0.0f)
            vv->pitch_cur = last_played_note + det;
        if (retrigger || !vv->gate_on) {
            voice_trigger_env_osc(vv, now_ms);
        } else if (!glide) {
            voice_apply_note(vv, cur_osc_algo, osc_is_plaits(cur_osc_algo),
                             fm_clampf(vv->pitch_cur + pitch_off_st, 12.0f, 115.0f), 44100.0f);
        }
    }
    if (retrigger) voice_attacks++;
    last_played_note = base_f;
    mono_cur = note;
    mono_vel = vel;
}

V_MINSIZE void voice_set_mode(voice_t v[POLY], uint8_t mode)
{
    uint8_t next = (uint8_t)(mode < N_VMODE ? mode : VMODE_POLY);
    if (next == vmode) return;
    voice_all_off(v);
    vmode = next;
}

V_MINSIZE void voice_set_legato(uint8_t on)
{
    env_legato = on ? 1u : 0u;
}

V_MINSIZE int voice_note_on(voice_t v[POLY], int8_t note, float velocity01, uint32_t now_ms)
{
    return voice_note_on_bend(v, note, 0.0f, velocity01, now_ms);
}

/* Same as voice_note_on, with a fine-tune offset in cents (100 cents = 1 semitone) applied to the actual pitch
 * -- Raintree's Bend (docs/raintree_midi_arpeggiator_specification.md section 3, applied to this engine's own
 * oscillators directly rather than as an outgoing MIDI Pitch Bend message, per docs/ALPHA.md). Note identity
 * (voice stealing, voice_note_off's matching, key tracking) stays the nearest integer semitone; only the
 * oscillators' actual frequency sees the offset. */
V_MINSIZE int voice_note_on_bend(voice_t v[POLY], int8_t note, float cents, float velocity01, uint32_t now_ms)
{
    int i, free_i = -1, rel_i = -1, oldest_i = 0, lim = voice_eff_poly_cap();
    uint32_t oldest_age = 0xFFFFFFFFu;
    float rel_env = 2.0f;
    int16_t base_c = (int16_t)(cents >= 0.0f ? cents + 0.5f : cents - 0.5f);
    float note_f = voice_note_pitch_f(note, cents);
    int was_active, any_held = 0;
    if (vmode != VMODE_POLY) {
        any_held = (mono_n > 0 && v[0].gate_on);
        mono_stack_push(note);
        mono_play(v, note, cents, velocity01, !(env_legato && any_held), now_ms);
        voice_note_events++;
        if (!any_held) voice_phrase_starts++;
        return 0;
    }
    for (i = 0; i < lim; i++) {
        if (v[i].note == VOICE_CLAIMED) continue;
        if (v[i].gate_on) any_held = 1;
        if (v[i].note == NOTE_NONE && free_i < 0)
            free_i = i;
        if (!v[i].gate_on && v[i].note != NOTE_NONE) {
            float ev = v[i].env.value > v[i].gate_vca ? v[i].env.value : v[i].gate_vca;
            if (rel_i < 0 || ev < rel_env) { rel_env = ev; rel_i = i; }
        }
        if (v[i].age < oldest_age) { oldest_age = v[i].age; oldest_i = i; }
    }
    i = free_i >= 0 ? free_i : (rel_i >= 0 ? rel_i : oldest_i);
    was_active = (v[i].note != NOTE_NONE && v[i].pitch_cur >= 0.0f);
    v[i].note = note;
    v[i].base_bend_c = base_c;
    v[i].vel = fm_clampf(velocity01, 0.0f, 1.0f);
    v[i].accent = next_accent;
    v[i].pitch_target = note_f;
    if (porta_amt > 0.001f && last_played_note >= 0.0f) {
        if (!was_active) v[i].pitch_cur = last_played_note;
    } else {
        v[i].pitch_cur = note_f;
    }
    last_played_note = note_f;
    voice_attacks++;
    voice_note_events++;
    if (!any_held) voice_phrase_starts++;
    voice_trigger_env_osc(&v[i], now_ms);
    return i;
}

V_MINSIZE void voice_note_off(voice_t v[POLY], int8_t note)
{
    int i;
    if (vmode != VMODE_POLY) {
        mono_stack_remove(note);
        if (note != mono_cur) return;          /* a note under the sounding one: just off the stack */
        if (mono_n) {                          /* back to the newest note still held, no new attack */
            mono_play(v, mono_stack[mono_n - 1], 0.0f, mono_vel, 0, 0);
            return;
        }
        mono_cur = NOTE_NONE;                  /* the last one: release (below, on every unison voice) */
    }
    for (i = 0; i < POLY; i++)
        if (v[i].note == note && v[i].gate_on) {
            v[i].gate_on = 0;
            if (!v[i].engine_busy && v[i].eng && osc_is_plaits(cur_osc_algo) && storage_kind == STOR_PLAITS)
                plaits_voice_note_off(v[i].eng);
            envelope_adsr_gate_off(&v[i].env);
        }
}

V_MINSIZE int voice_glide(voice_t v[POLY], int8_t from, int8_t to, float velocity01)
{
    int i;
    if (vmode != VMODE_POLY) {
        if (from != mono_cur || !v[0].gate_on) return 0;
        mono_stack_remove(from);
        mono_stack_push(to);
        mono_play(v, to, 0.0f, velocity01, 0, 0);
        voice_note_events++;
        return 1;
    }
    for (i = 0; i < POLY; i++)
        if (v[i].note == from && v[i].gate_on) {
            float to_f = voice_note_pitch_f(to, 0.0f);
            v[i].note = to;
            v[i].base_bend_c = 0;
            v[i].vel = fm_clampf(velocity01, 0.0f, 1.0f);
            v[i].accent = next_accent;
            v[i].pitch_target = to_f;
            if (porta_amt <= 0.001f) {
                v[i].pitch_cur = to_f;
                voice_apply_note(&v[i], cur_osc_algo, osc_is_plaits(cur_osc_algo),
                                 fm_clampf(to_f + pitch_off_st, 12.0f, 115.0f), 44100.0f);
            }
            last_played_note = to_f;
            voice_note_events++;
            return 1;
        }
    return 0;
}

V_MINSIZE void voice_all_off(voice_t v[POLY])
{
    int i;
    mono_n = 0;
    mono_cur = NOTE_NONE;
    last_played_note = -1.0f;
    for (i = 0; i < POLY; i++) {
        v[i].note = NOTE_NONE;
        v[i].gate_on = 0;
        v[i].gate_stage = 0;
        v[i].pitch_was_mod = 0;
        v[i].gate_vca = 0.0f;
        v[i].gate_flt = 0.0f;
        v[i].pitch_cur = -1.0f;
        v[i].pitch_target = -1.0f;
        v[i].sampler.active = 0;
        if (!v[i].engine_busy && v[i].eng && osc_is_plaits(cur_osc_algo) && storage_kind == STOR_PLAITS)
            plaits_voice_note_off(v[i].eng);
        filter_multi_reset(&v[i].filter);
        envelope_adsr_silence(&v[i].env); /* not envelope_adsr_init: that also zeroes the coefficients this
            voice's envelope needs for every future note, not just this one's running state -- see the comment
            on envelope_adsr_silence */
    }
}

V_MINSIZE int voice_any_active(const voice_t v[POLY])
{
    int i;
    for (i = 0; i < POLY; i++)
        if (v[i].note != NOTE_NONE && v[i].note != VOICE_CLAIMED)
            return 1;
    return 0;
}

static V_NOINLINE V_MINSIZE void voice_osc_block(voice_t *vv, int algo, float aux_mix, float r_twist, float sr, const float *mk)
{
    if (algo == OSC_RINGS) {
        if (mk) rings_voice_set_params(vv->eng, mk[0], mk[1], mk[2], mk[3]);
        rings_voice_render(vv->eng, vv->plaits_block, PLAITS_RENDER_BLOCK);
    } else if (algo == OSC_RIFTIA) {
        osc_riftia_t *r = (osc_riftia_t *)(void *)vv->eng;
        if (mk) osc_riftia_set_params(r, mk[0], mk[1], mk[2], mk[3], aux_mix, r_twist);
        osc_riftia_render(r, vv->plaits_block, PLAITS_RENDER_BLOCK, sr);
    } else if (algo == OSC_SWARMZ) {
        osc_swarmz_t *sw = (osc_swarmz_t *)(void *)vv->eng;
        if (mk) osc_swarmz_set_params(sw, mk[0], mk[1], mk[2], mk[3], aux_mix, r_twist);
        osc_swarmz_render(sw, vv->plaits_block, PLAITS_RENDER_BLOCK, sr);
    } else if (osc_is_rains(algo)) {
        osc_rains_t *rn = (osc_rains_t *)(void *)vv->eng;
        if (mk) osc_rains_set_params(rn, mk[0], mk[1], mk[2], mk[3], aux_mix, r_twist);
        osc_rains_render(rn, vv->plaits_block, PLAITS_RENDER_BLOCK, sr);
    } else {
        if (mk) plaits_voice_set_params(vv->eng, mk[0], mk[1], mk[2]); /* the LFO on OSC K1-3,
            once a Plaits block (24 samples); voice_apply_osc_k puts the knobs back when it leaves */
        plaits_voice_render(vv->eng, vv->plaits_block, PLAITS_RENDER_BLOCK, aux_mix);
    }
    vv->plaits_block_pos = 0;
}

static V_NOINLINE V_MINSIZE void voice_osc_render_direct(voice_t *vv, int algo, float aux_mix, float r_twist, float sr,
                                                         const float *mk, float *dst, uint32_t len)
{
    if (algo == OSC_DRYAD) {
        dryad_t *dr = (dryad_t *)(void *)vv->eng;
        if (mk) dryad_set_params(dr, mk[0], mk[1], mk[2], mk[3], aux_mix, r_twist);
        dryad_render_osc(dr, dst, len, sr);
    } else {
        tryad_t *tr = (tryad_t *)(void *)vv->eng;
        if (mk) tryad_set_params(tr, mk[0], mk[1], mk[2], mk[3], aux_mix, r_twist);
        tryad_render_osc(tr, dst, len, sr);
    }
}

static inline int voice_algo_is_direct(int algo)
{
    return algo == OSC_DRYAD || algo == OSC_TRYAD;
}

static inline void voice_osc_fill_sub(voice_t *vv, int algo, float aux_mix, float r_twist, float sr,
                                      const float *mk, int stor_ok, float *dst, uint32_t sub)
{
    uint32_t k;
    if (algo == OSC_SAMPLER) {
        for (k = 0u; k < sub; k++) dst[k] = osc_sampler_process(&vv->sampler);
        return;
    }
    if (vv->engine_busy || !stor_ok || !vv->eng) {
        for (k = 0u; k < sub; k++) dst[k] = 0.0f;
        return;
    }
    if (vv->plaits_block_pos + sub <= PLAITS_RENDER_BLOCK) {
        uint8_t pos = vv->plaits_block_pos;
        for (k = 0u; k < sub; k++) dst[k] = vv->plaits_block[pos + k];
        vv->plaits_block_pos = (uint8_t)(pos + sub);
        return;
    }
    for (k = 0u; k < sub; k++) {
        if (vv->plaits_block_pos >= PLAITS_RENDER_BLOCK)
            voice_osc_block(vv, algo, aux_mix, r_twist, sr, mk);
        dst[k] = vv->plaits_block[vv->plaits_block_pos++];
    }
}

static V_NOINLINE V_MINSIZE void voice_filter_set_wrap(filter_multi_t *f, uint8_t type, float cutoff, float reso, float sr)
{
    filter_multi_set(f, type, cutoff, reso, sr);
}

static V_NOINLINE void voice_filter_proc_block(filter_multi_t *f, float *buf, uint32_t n)
{
    filter_multi_process_block(f, buf, n);
}

static inline float voice_tanh(float x)
{
    return filter_fast_tanh(x);
}

static V_NOINLINE V_MINSIZE void voice_env_set_wrap(envelope_adsr_t *e, float a, float d, float s, float r, float sr, float shp)
{
    envelope_adsr_set(e, a, d, s, r, sr);
    envelope_adsr_set_shape(e, shp);
}

static V_NOINLINE V_MINSIZE float voice_kt_mul(voice_t *vv, float eff_keytrack)
{
    if (vv->kt_note != vv->note || fm_fabsf(vv->kt_amt - eff_keytrack) > 1e-4f) {
        vv->kt_note = vv->note;
        vv->kt_amt = eff_keytrack;
        vv->kt_mul = fm_exp2f(eff_keytrack * (voice_scale_note_f(vv->note) - 60.0f) * (1.0f / 12.0f)) - 1.0f;
    }
    return vv->kt_mul;
}

static inline int osc_k_dest(uint8_t d) { return d >= LFODEST_OSCK1 && d <= LFODEST_OSCK4; }
static inline int osc_dest(uint8_t d) { return d >= LFODEST_OSCK1 && d <= LFODEST_OSCKA; }
static inline int env_dest(uint8_t d) { return d >= LFODEST_ENV_ATK && d <= LFODEST_ENV_SHP; }
static inline int voice_sub_mod_dest(uint8_t d)
{
    return d == LFODEST_CUTOFF || d == LFODEST_PITCH || env_dest(d) || (d >= LFODEST_FLT_RESO && d <= LFODEST_FLT_ENV);
}
static inline int voice_mod_dest(uint8_t d)
{
    return osc_dest(d) || voice_sub_mod_dest(d);
}

static V_NOINLINE V_MINSIZE void voice_gate_step(voice_t *vv, float a_rise, float a_fall, float hold, float ring,
                                                 float eff_rise, float *vca_out, float *flt_out)
{
    if (vv->gate_stage == 1u) {
        float a_flt_r = a_rise * 1.25f;
        if (a_flt_r > 0.98f) a_flt_r = 0.98f;
        vv->gate_vca += (1.0f - vv->gate_vca) * a_rise;
        vv->gate_flt += (1.0f - vv->gate_flt) * a_flt_r;
        if (vv->gate_vca >= 0.96f || (!vv->gate_on && hold > 0.01f && eff_rise > 0.04f))
            vv->gate_stage = 2u;
    } else if (vv->gate_stage == 2u) {
        float tgt = vv->gate_on ? hold : 0.0f;
        float v = vv->gate_vca, f = vv->gate_flt;
        if (v > tgt) {
            float iv = 1.0f - v;
            float sp = 1.0f - ring * 0.88f * iv * iv;
            v += (tgt - v) * (a_fall * sp);
        } else if (v < tgt) {
            v += (tgt - v) * a_rise;
        }
        if (f > tgt) {
            float inf = 1.0f - f;
            float sp = 1.0f - ring * 0.85f * inf * inf;
            float af = a_fall * (1.0f + 0.85f * ring) * sp;
            if (af > 0.95f) af = 0.95f;
            f += (tgt - f) * af;
        } else if (f < tgt) {
            f += (tgt - f) * a_rise;
        }
        if (tgt <= 0.0005f && v < 0.0005f) {
            v = 0.0f;
            f = 0.0f;
            if (!vv->gate_on) vv->gate_stage = 0u;
        }
        vv->gate_vca = fm_flush(v);
        vv->gate_flt = fm_flush(f);
    } else {
        vv->gate_vca = 0.0f;
        vv->gate_flt = 0.0f;
    }
    *vca_out = vv->gate_vca;
    *flt_out = vv->gate_flt;
}

static V_NOINLINE V_MINSIZE int voice_block_prep(voice_t v[POLY], int v0, int v1, const patch_t *p, float sr,
                                                 int plaits, int osc_mod, int osc_algo_mod, int env_mod,
                                                 const float *lfo_buf, uint8_t lfo_dest, float dr0, uint8_t dr_dest,
                                                 uint8_t *want_inst_out)
{
    int i, active_mask = 0;
    int algo = p->osc_algo;
    int want_eng = plaits ? osc_to_plaits_engine(algo) : 0;
    int want_rm = p->rings_model < N_RINGS_MODEL ? (int)p->rings_model : RINGS_MODEL_MODAL;
    uint8_t want_inst = p->sampler_inst;

    if (osc_algo_mod) {
        mod_t m0;
        m0.dest[0] = lfo_dest;
        m0.v[0] = lfo_buf ? lfo_buf[0] : 0.0f;
        m0.dest[1] = dr_dest;
        m0.v[1] = dr0;
        m0.dest[2] = LFODEST_NONE;
        m0.v[2] = 0.0f;
        if (plaits) {
            want_eng = osc_to_plaits_engine(plaits_mod_algo((uint8_t)algo, mod_at(&m0, LFODEST_OSCKA)));
        } else if (algo == OSC_RINGS) {
            float mv = mod_at(&m0, LFODEST_OSCKA) + mod_at(&m0, LFODEST_OSCKS);
            want_rm = osc_mod_index(want_rm, mv, N_RINGS_MODEL);
        } else if (algo == OSC_SAMPLER && v0 < v1) {
            uint32_t n_inst = sampler_bank_n_inst(v[v0].sampler.bank);
            if (n_inst > 1u) {
                float mv = mod_at(&m0, LFODEST_OSCKA) + mod_at(&m0, LFODEST_OSCKS);
                want_inst = (uint8_t)osc_mod_index((int)p->sampler_inst, mv, (int)n_inst);
            }
        }
    }

    for (i = v0; i < v1; i++) {
        if (!env_mod && v[i].env_was_mod) {
            envelope_adsr_set(&v[i].env, p->env_a, p->env_d, p->env_s, p->env_r, sr);
            envelope_adsr_set_shape(&v[i].env, p->env_shape);
            v[i].env_was_mod = 0;
        }
        if (!plaits && !osc_mod && !osc_algo_mod && v[i].osc_was_mod) {
            if (algo == OSC_RINGS && !v[i].engine_busy && v[i].eng && storage_kind == STOR_RINGS)
                rings_voice_set_model(v[i].eng, want_rm);
            voice_eng_set_params(&v[i], p);
            v[i].osc_was_mod = 0;
        }
        if (v[i].note != NOTE_NONE && v[i].note != VOICE_CLAIMED) {
            active_mask |= (1 << i);
            if (plaits && (osc_algo_mod || v[i].osc_was_mod) && !v[i].engine_busy && v[i].eng && storage_kind == STOR_PLAITS) {
                if (plaits_voice_get_engine(v[i].eng) != want_eng) {
                    plaits_voice_set_engine(v[i].eng, want_eng);
                    plaits_voice_set_params(v[i].eng, p->osc_k[0], p->osc_k[1], p->osc_k[2]);
                    if (v[i].gate_on)
                        plaits_voice_note_on(v[i].eng,
                                             v[i].pitch_cur >= 0.0f ? v[i].pitch_cur : (float)v[i].note);
                    v[i].plaits_block_pos = PLAITS_RENDER_BLOCK;
                }
                v[i].osc_was_mod = (uint8_t)(osc_algo_mod != 0);
            } else if (algo == OSC_RINGS && (osc_algo_mod || v[i].osc_was_mod) && !v[i].engine_busy && v[i].eng && storage_kind == STOR_RINGS) {
                rings_voice_set_model(v[i].eng, want_rm);
                v[i].osc_was_mod = (uint8_t)(osc_algo_mod != 0);
            } else if ((algo == OSC_RIFTIA || osc_is_rains(algo) || algo == OSC_DRYAD || algo == OSC_TRYAD || algo == OSC_SWARMZ) && (osc_mod || osc_algo_mod)) {
                v[i].osc_was_mod = 1;
            } else if (algo == OSC_SAMPLER && v[i].sampler.inst_idx != want_inst) {
                osc_sampler_set_params(&v[i].sampler, want_inst,
                                       p->osc_k[0], p->osc_k[1], p->osc_k[2], p->osc_k[3]);
                if (v[i].gate_on)
                    osc_sampler_note_on_glide(&v[i].sampler, v[i].pitch_target, v[i].pitch_cur, sr);
                if (osc_algo_mod) v[i].osc_was_mod = 1;
            }
        }
    }
    *want_inst_out = want_inst;
    return active_mask;
}

typedef struct {
    uint8_t type;
    float pre_g, pre_a, pre_dc, pre_dry, pre_fld;
    float post_g, post_a, post_dc, post_dry, post_fld, post_norm;
} voice_drive_t;

static inline float voice_tri_fold(float xf)
{
    float af;
    if (!(xf > -16.0f && xf < 16.0f))
        xf = (xf >= 16.0f) ? 16.0f : ((xf <= -16.0f) ? -16.0f : 0.0f);
    af = fm_fabsf(xf);
    if (af > 1.0f) {
        int k = (int)((af + 1.0f) * 0.5f);
        float m = af - 2.0f * (float)k;
        float tri = (xf >= 0.0f ? m : -m);
        return (k & 1) ? -tri : tri;
    }
    return xf;
}

static V_NOINLINE V_MINSIZE void voice_drive_coeffs(float drive, uint8_t type, voice_drive_t *d)
{
    static const float DRV_C[N_FDRV][12] = {
        /* pre_g1, pre_g2, pre_a, pf1, pf2, hd0, hd1, post_g1, post_g2, post_a, pn1, pn_dc */
        { 2.2f, 2.0f, 0.34f, 0.14f, 0.60f, 1.00f, 0.48f, 1.6f, 2.0f, 0.28f, 0.20f, 0.35f }, /* DRYAD */
        { 2.2f, 1.4f, 0.22f, 0.00f, 0.00f, 1.00f, 0.35f, 2.6f, 4.2f, 0.32f, 0.12f, 0.00f }, /* FOLD  */
        { 2.8f, 2.8f, 0.28f, 0.00f, 0.00f, 1.00f, 0.60f, 1.4f, 1.0f, 0.20f, 0.22f, 0.30f }, /* TUBE  */
        { 4.5f, 0.0f, 0.16f, 0.00f, 0.00f, 0.58f, 0.00f, 0.0f, 0.0f, 0.28f, 0.00f, 0.00f }, /* FUZZ  */
    };
    const float *c;
    float d2 = drive * drive, pf, head, qf;
    uint8_t t = type < N_FDRV ? type : FDRV_DRYAD;
    c = DRV_C[t];
    d->type = t;
    d->pre_g = 1.0f + c[0] * drive + c[1] * d2;
    d->pre_a = c[2] * drive;
    d->pre_dc = drive > 0.0f ? voice_tanh(d->pre_a) : 0.0f;
    pf = c[3] * drive + c[4] * d2;
    if (pf > 0.85f) pf = 0.85f;
    head = c[5] + c[6] * drive;
    d->pre_dry = (1.0f - 0.56f * pf) * head;
    d->pre_fld = 0.72f * pf * head;
    d->post_g = (t == FDRV_FUZZ) ? (drive > 0.0f ? fm_exp2f(drive * 4.5f) : 1.0f)
                                 : (1.0f + c[7] * drive + c[8] * d2);
    d->post_a = c[9] * drive;
    d->post_dc = drive > 0.0f ? voice_tanh(d->post_a) : 0.0f;
    qf = (t == FDRV_FOLD) ? (0.16f * drive + 0.64f * d2) : 0.0f;
    if (qf > 0.86f) qf = 0.86f;
    d->post_dry = (t == FDRV_FOLD) ? ((1.0f - 0.58f * qf) / (1.0f + 0.16f * drive)) : 1.0f;
    d->post_fld = 0.72f * qf;
    d->post_norm = (t == FDRV_FUZZ) ? ((1.0f + 0.35f * drive) / (1.0f + d->post_dc))
                                    : (1.0f / (1.0f + c[10] * drive + c[11] * d->post_dc));
}

static V_NOINLINE void voice_sat_stage(float *__restrict vb, float *__restrict dst, const float *__restrict env,
                                       uint32_t sub, float g, float a, float dc, float dry, float fld, float pg,
                                       int final_tanh)
{
    uint32_t k;
    if (fld <= 0.001f) {
        if (dst) {
            float sc = dry * pg;
            for (k = 0u; k < sub; k++)
                dst[k] += (voice_tanh(vb[k] * g + a) - dc) * sc * env[k];
        } else {
            for (k = 0u; k < sub; k++)
                vb[k] = (voice_tanh(vb[k] * g + a) - dc) * dry;
        }
    } else {
        for (k = 0u; k < sub; k++) {
            float dr = vb[k] * g;
            float s = (voice_tanh(dr + a) - dc) * dry
                    + voice_tanh(voice_tri_fold(dr * 0.52f) * 1.45f) * fld;
            if (final_tanh) s = voice_tanh(s);
            if (dst) dst[k] += s * pg * env[k];
            else vb[k] = s;
        }
    }
}

static V_NOINLINE V_MINSIZE void voice_apply_note(voice_t *vv, int algo, int plaits, float note_f, float sr)
{
    if (!vv->engine_busy) {
        if (algo == OSC_SAMPLER)
            osc_sampler_set_pitch(&vv->sampler, note_f, sr);
        else if (vv->eng) {
            if (plaits && storage_kind == STOR_PLAITS)
                plaits_voice_set_note(vv->eng, note_f);
            else if (algo == OSC_RINGS && storage_kind == STOR_RINGS)
                rings_voice_set_note(vv->eng, note_f);
            else if (algo == OSC_RIFTIA && storage_kind == STOR_RIFTIA)
                osc_riftia_set_note((osc_riftia_t *)(void *)vv->eng, note_f);
            else if (osc_is_rains(algo) && storage_kind == STOR_RAINS)
                osc_rains_set_note((osc_rains_t *)(void *)vv->eng, note_f);
            else if (algo == OSC_DRYAD && storage_kind == STOR_DRYAD)
                dryad_set_note((dryad_t *)(void *)vv->eng, note_f);
            else if (algo == OSC_TRYAD && storage_kind == STOR_TRYAD)
                tryad_set_note((tryad_t *)(void *)vv->eng, note_f);
            else if (algo == OSC_SWARMZ && storage_kind == STOR_SWARMZ)
                osc_swarmz_set_note((osc_swarmz_t *)(void *)vv->eng, note_f);
        }
    }
}

/* Update Costeria's active microtonal pitch table and continuously track all gated voices (direct Costeria drones
 * AND ARP/Marbly/Turing/Drone/Raintree notes, including octave-transposed pitch classes). Preserves Raintree
 * base_bend_c, portamento, and UNI2/UNI3 detune. Pass v=0, n=0 outside SEQ_COSTERIA to clear the table. */
V_MINSIZE void voice_sync_micro(voice_t v[POLY], const int8_t *notes, const float *offsets_st, int n)
{
    int i;
    if (!notes || !offsets_st || n <= 0) {
        voice_micro_n = 0u;
    } else {
        if (n > POLY) n = POLY;
        for (i = 0; i < n; i++) {
            voice_micro_note[i] = notes[i];
            voice_micro_st[i] = offsets_st[i];
        }
        voice_micro_n = (uint8_t)n;
    }
    if (!v || (!voice_micro_n && !voice_micro_had)) {
        if (!v) voice_micro_had = 0u;
        return;
    }
    voice_micro_had = voice_micro_n;
    voice_resync_pitches(v, 0);
}

static V_NOINLINE V_MINSIZE void voice_filter_update(voice_t *vv, const patch_t *p, float eff_reso, float eff_keytrack,
                                                   float eff_env_amt, float flt_env, float lfo_cutoff_hz,
                                                   int is_gate, float eff_g_ring, uint8_t ftype, float sr)
{
    float f_reso = eff_reso;
    float base_cutoff = p->filter_cutoff_hz;
    float cutoff = voice_filter_cutoff_hz(p->env_mode, base_cutoff, eff_env_amt, flt_env, lfo_cutoff_hz);
    if (eff_keytrack > 0.001f || eff_keytrack < -0.001f)
        cutoff += base_cutoff * voice_kt_mul(vv, eff_keytrack);
    if (vv->accent > 0.0f) /* an accent opens the filter, with the envelope (as a 303's): up to 2 octaves + 4 kHz */
        cutoff = cutoff * (1.0f + 3.0f * vv->accent * flt_env) + 4000.0f * vv->accent * flt_env;
    cutoff = fm_clampf(cutoff, 5.0f, 18000.0f);
    if (is_gate && eff_g_ring > 0.02f && fm_fabsf(eff_env_amt) > 0.02f &&
        ftype != FILTER_COMB && ftype != FILTER_NOTCH) {
        /* Subtle organic Buchla vactrol knock/resonance bloom at low filter RESO */
        f_reso = fm_clampf(f_reso + 0.18f * eff_g_ring * fm_fabsf(eff_env_amt) * (1.0f - f_reso), 0.0f, 0.85f);
    }
    voice_filter_set_wrap(&vv->filter, ftype, cutoff, f_reso, sr);
}

typedef struct {
    float lfo_cutoff_hz, eff_reso, eff_drive, eff_keytrack, eff_env_amt;
    float pitch_mod_st;
    voice_drive_t dc;
    float eff_g_rise, eff_g_hold, eff_g_ring, eff_a_rise, eff_a_fall;
    float mk[4], aux_mix, r_twist;
    const float *pmk;
    mod_t m;
} voice_smod_t;

#define VMF_PLAITS   1u
#define VMF_SUB      2u
#define VMF_OSC      4u
#define VMF_OSCA     8u
#define VMF_ENV      16u
#define VMF_GATE     32u
#define VMF_PITCH    64u

static V_NOINLINE V_MINSIZE void voice_gate_alphas(float rise, float fall, float sr, float *a_rise, float *a_fall)
{
    *a_rise = fm_clampf(3.22f / (rise * sr + 3.22f), 1e-5f, 0.95f);
    *a_fall = fm_clampf(3.0f / (fall * sr + 3.0f), 1e-6f, 0.5f);
}

static V_NOINLINE V_MINSIZE float voice_eval_pitch_st(uint8_t lfo_dest, float lfo_v, uint8_t dr_dest, float dr_v)
{
    float lfo_pm = (lfo_dest == LFODEST_PITCH) ? voice_pitch_mod_st(lfo_v) : 0.0f;
    float dr_pm  = (dr_dest == LFODEST_PITCH)  ? voice_pitch_mod_st(dr_v)  : 0.0f;
    return fm_clampf(pitch_off_st + lfo_pm + dr_pm, -48.0f, 48.0f);
}

static V_NOINLINE V_MINSIZE void voice_sync_pitch_mod(voice_t *vv, int algo, int plaits, int pitch_mod, float pm_st, float sr)
{
    if (pitch_mod || vv->pitch_was_mod) {
        voice_apply_note(vv, algo, plaits, fm_clampf(vv->pitch_cur + pm_st, 12.0f, 115.0f), sr);
        vv->pitch_was_mod = (uint8_t)(pitch_mod != 0);
    }
}

static V_NOINLINE V_MINSIZE void voice_mod_eval(const patch_t *p, float sr, int algo, uint8_t flags,
                                                uint8_t ftype, float base_g_fall,
                                                uint8_t lfo_dest, float lfo_v, uint8_t dr_dest, float dr_v,
                                                voice_smod_t *sm)
{
    int j;
    sm->m.dest[0] = lfo_dest;
    sm->m.v[0] = lfo_v;
    sm->m.dest[1] = dr_dest;
    sm->m.v[1] = dr_v;
    sm->m.dest[2] = LFODEST_NONE;
    sm->m.v[2] = 0.0f;
    if (flags & VMF_PITCH)
        sm->pitch_mod_st = voice_eval_pitch_st(lfo_dest, lfo_v, dr_dest, dr_v);
    if (flags & VMF_SUB) {
        float reso_lo = (ftype == FILTER_COMB || ftype == FILTER_NOTCH) ? -1.0f : 0.0f;
        float md;
        sm->lfo_cutoff_hz = mod_at(&sm->m, LFODEST_CUTOFF) * 6000.0f;
        sm->eff_reso = fm_clampf(sm->eff_reso + mod_at(&sm->m, LFODEST_FLT_RESO), reso_lo, 1.0f);
        md = mod_at(&sm->m, LFODEST_FLT_DRIVE);
        if (md != 0.0f) {
            sm->eff_drive = fm_clampf(sm->eff_drive + md, 0.0f, 1.0f);
            voice_drive_coeffs(sm->eff_drive, p->filter_drive_type, &sm->dc);
        }
        sm->eff_keytrack = fm_clampf(sm->eff_keytrack + mod_at(&sm->m, LFODEST_FLT_KEY), 0.0f, 1.0f);
        sm->eff_env_amt = fm_clampf(sm->eff_env_amt + mod_at(&sm->m, LFODEST_FLT_ENV) +
                                    ((flags & VMF_GATE) ? mod_at(&sm->m, LFODEST_ENV_SHP) : 0.0f), -1.0f, 1.0f);
        if ((flags & (VMF_GATE | VMF_ENV)) == (VMF_GATE | VMF_ENV)) {
            float gf = fm_clampf(base_g_fall + mod_at(&sm->m, LFODEST_ENV_DCY) * 2.0f, 0.015f, 4.0f);
            sm->eff_g_rise = fm_clampf(sm->eff_g_rise + mod_at(&sm->m, LFODEST_ENV_ATK) * 0.5f, 0.001f, 1.0f);
            sm->eff_g_hold = fm_clampf(sm->eff_g_hold + mod_at(&sm->m, LFODEST_ENV_SUS), 0.0f, 1.0f);
            sm->eff_g_ring = fm_clampf(sm->eff_g_ring + mod_at(&sm->m, LFODEST_ENV_REL), 0.0f, 1.0f);
            voice_gate_alphas(sm->eff_g_rise, gf, sr, &sm->eff_a_rise, &sm->eff_a_fall);
        }
    }
    if ((flags & VMF_OSC) || ((algo == OSC_RIFTIA || osc_is_rains(algo) || algo == OSC_DRYAD || algo == OSC_TRYAD || algo == OSC_SWARMZ) && (flags & VMF_OSCA))) {
        sm->mk[0] = p->osc_k[0]; sm->mk[1] = p->osc_k[1]; sm->mk[2] = p->osc_k[2];
        sm->mk[3] = (flags & VMF_PLAITS) ? p->osc_aux_mix : p->osc_k[3];
        for (j = 0; j < 4; j++) sm->mk[j] = fm_clampf(sm->mk[j] + mod_at(&sm->m, (uint8_t)(LFODEST_OSCK1 + j)), 0.0f, 1.0f);
        if ((flags & VMF_PLAITS) || algo == OSC_RINGS) { sm->aux_mix = sm->mk[3]; sm->pmk = sm->mk; }
        else if (algo == OSC_RIFTIA || osc_is_rains(algo) || algo == OSC_DRYAD || algo == OSC_TRYAD || algo == OSC_SWARMZ) {
            float ka = (float)(osc_is_rains(algo) ? p->rains_body
                             : (algo == OSC_DRYAD ? p->dryad_morph
                             : (algo == OSC_TRYAD ? p->tryad_morph
                             : (algo == OSC_SWARMZ ? p->swarmz_mod : p->riftia_twist)))) * 0.01f;
            sm->aux_mix = fm_clampf(p->osc_aux_mix + mod_at(&sm->m, LFODEST_OSCKS), 0.0f, 1.0f);
            sm->r_twist = fm_clampf(ka + mod_at(&sm->m, LFODEST_OSCKA), 0.0f, 1.0f);
            sm->pmk = sm->mk;
        }
    }
}

static V_NOINLINE V_MINSIZE void voice_env_mod_update(voice_t *vv, const patch_t *p, const mod_t *m, float sr)
{
    float ea = fm_clampf(p->env_a + mod_at(m, LFODEST_ENV_ATK) * 2.0f, 0.001f, 4.0f);
    float ed = fm_clampf(p->env_d + mod_at(m, LFODEST_ENV_DCY) * 2.0f, 0.001f, 4.0f);
    float es = fm_clampf(p->env_s + mod_at(m, LFODEST_ENV_SUS), 0.0f, 1.0f);
    float er = fm_clampf(p->env_r + mod_at(m, LFODEST_ENV_REL) * 2.0f, 0.001f, 4.0f);
    float eshp = fm_clampf(p->env_shape + mod_at(m, LFODEST_ENV_SHP), 0.0f, 1.0f);
    voice_env_set_wrap(&vv->env, ea, ed, es, er, sr, eshp);
    vv->env_was_mod = 1;
}

static V_NOINLINE void voice_render_sub(voice_t *__restrict vv, const patch_t *__restrict p, const voice_smod_t *__restrict sm,
                                        int algo, int plaits, int env_mod, int is_gate, uint8_t ftype,
                                        float porta_alpha, float sr, float *__restrict vb, float *__restrict dst, uint32_t sub)
{
    float env_buf[8], flt_env = 0.0f;
    float vgain = vv->vel * 0.5f;
    int do_filter = (vv->filter_div == 0u);
    uint32_t k;

    vv->filter_div = (uint8_t)((vv->filter_div + sub) & 7u);
    if (do_filter && vv->pitch_cur != vv->pitch_target) {
        float diff = vv->pitch_target - vv->pitch_cur;
        if (porta_alpha >= 0.999f || fm_fabsf(diff) < 0.002f)
            vv->pitch_cur = vv->pitch_target;
        else
            vv->pitch_cur += diff * porta_alpha;
        voice_apply_note(vv, algo, plaits, fm_clampf(vv->pitch_cur + sm->pitch_mod_st, 12.0f, 115.0f), sr);
    }
    if (do_filter && env_mod && !is_gate)
        voice_env_mod_update(vv, p, &sm->m, sr);

    if (is_gate) {
        for (k = 0u; k < sub; k++) {
            float ev, fe;
            voice_gate_step(vv, sm->eff_a_rise, sm->eff_a_fall, sm->eff_g_hold, sm->eff_g_ring, sm->eff_g_rise, &ev, &fe);
            env_buf[k] = ev;
            if (k == 0u) flt_env = fe;
        }
        if (!vv->gate_on && vv->gate_stage == 0u) vv->note = NOTE_NONE;
    } else {
        for (k = 0u; k < sub; k++) {
            float ev = envelope_adsr_process(&vv->env);
            env_buf[k] = ev;
            if (k == 0u) flt_env = ev;
        }
        if (!vv->gate_on && !envelope_adsr_active(&vv->env)) vv->note = NOTE_NONE;
    }

    {
        voice_drive_t acc_dc;
        const voice_drive_t *dc = &sm->dc;
        int has_drv = (sm->eff_drive > 0.0f || vv->accent > 0.0f);
        if (has_drv && vv->accent > 0.0f) {
            float ad = fm_clampf(sm->eff_drive + 0.45f * vv->accent, 0.0f, 1.0f);
            voice_drive_coeffs(ad, p->filter_drive_type, &acc_dc);
            dc = &acc_dc;
        }
        if (has_drv)
            voice_sat_stage(vb, 0, 0, sub, dc->pre_g, dc->pre_a, dc->pre_dc, dc->pre_dry, dc->pre_fld, 1.0f, 0);

        if (do_filter)
            voice_filter_update(vv, p, sm->eff_reso, sm->eff_keytrack, sm->eff_env_amt, flt_env, sm->lfo_cutoff_hz,
                                is_gate, sm->eff_g_ring, ftype, sr);
        voice_filter_proc_block(&vv->filter, vb, sub);

        if (has_drv) {
            float pg = dc->post_norm * vgain;
            voice_sat_stage(vb, dst, env_buf, sub, dc->post_g, dc->post_a, dc->post_dc, dc->post_dry, dc->post_fld,
                            pg, dc->post_fld > 0.001f);
        } else if (fm_fabsf(sm->eff_reso) > 0.70f) {
            float rg = 1.25f * vgain;
            for (k = 0u; k < sub; k++)
                dst[k] += voice_tanh(vb[k] * 0.8f) * rg * env_buf[k];
        } else {
            for (k = 0u; k < sub; k++)
                dst[k] += vb[k] * vgain * env_buf[k];
        }
    }
}

V_MINSIZE void voice_render_range(voice_t v[POLY], int v0, int v1, const patch_t *p, float sample_rate, float *out, uint32_t n,
                                  const float *lfo_buf, uint8_t lfo_dest, float dr0, float dr1, uint8_t dr_dest)
{
    int i;
    int plaits = osc_is_plaits(p->osc_algo);
    int osc_mod = osc_k_dest(lfo_dest) || osc_k_dest(dr_dest);
    int osc_algo_mod = (lfo_dest == LFODEST_OSCKA || dr_dest == LFODEST_OSCKA ||
                        (!plaits && (lfo_dest == LFODEST_OSCKS || dr_dest == LFODEST_OSCKS)));
    int env_mod = env_dest(lfo_dest) || env_dest(dr_dest);
    int pitch_mod = (lfo_dest == LFODEST_PITCH || dr_dest == LFODEST_PITCH || fm_fabsf(pitch_off_st) > 1e-4f);
    int sub_vmod = voice_sub_mod_dest(lfo_dest) || voice_sub_mod_dest(dr_dest);
    int any_vmod = sub_vmod || osc_mod || osc_algo_mod || pitch_mod;
    int is_gate = (p->env_mode == ENVMODE_GATE);
    uint8_t vm_flags = (uint8_t)((plaits ? VMF_PLAITS : 0u) | (sub_vmod ? VMF_SUB : 0u) |
                                 (osc_mod ? VMF_OSC : 0u) | (osc_algo_mod ? VMF_OSCA : 0u) |
                                 (env_mod ? VMF_ENV : 0u) | (is_gate ? VMF_GATE : 0u) |
                                 (pitch_mod ? VMF_PITCH : 0u));
    int active_mask = 0;
    float dd = (n && voice_mod_dest(dr_dest)) ? (dr1 - dr0) / (float)n : 0.0f;
    float sr = sample_rate > 1.0f ? sample_rate : 44100.0f;
    float base_g_fall = 0.0f;
    float porta_alpha = 1.0f;
    uint8_t ftype = p->filter_type;
    int algo = p->osc_algo;
    int exp_stor = voice_expected_storage(algo);
    int stor_ok = (exp_stor >= 0 && storage_kind == (uint8_t)exp_stor);
    uint8_t want_inst = p->sampler_inst;
    voice_smod_t base_sm, sm;
    uint32_t s;

    if (n == 0u) return;
    base_sm.lfo_cutoff_hz = 0.0f;
    base_sm.pitch_mod_st = pitch_off_st;
    base_sm.eff_reso = p->filter_reso;
    base_sm.eff_drive = p->filter_drive;
    base_sm.eff_keytrack = p->filter_keytrack;
    base_sm.eff_env_amt = p->filter_env_amt;
    voice_drive_coeffs(base_sm.eff_drive, p->filter_drive_type, &base_sm.dc);
    if (is_gate) {
        base_g_fall = fm_clampf(p->gate_fall, 0.015f, 4.0f);
        base_sm.eff_g_rise = fm_clampf(p->gate_rise, 0.001f, 1.0f);
        base_sm.eff_g_hold = fm_clampf(p->gate_hold, 0.0f, 1.0f);
        base_sm.eff_g_ring = fm_clampf(p->gate_ring, 0.0f, 1.0f);
        voice_gate_alphas(base_sm.eff_g_rise, base_g_fall, sr, &base_sm.eff_a_rise, &base_sm.eff_a_fall);
    } else {
        base_sm.eff_g_rise = base_sm.eff_g_hold = base_sm.eff_g_ring = 0.0f;
        base_sm.eff_a_rise = base_sm.eff_a_fall = 0.0f;
    }
    base_sm.aux_mix = p->osc_aux_mix;
    base_sm.r_twist = (float)(osc_is_rains(algo) ? p->rains_body
                            : (algo == OSC_DRYAD ? p->dryad_morph
                            : (algo == OSC_TRYAD ? p->tryad_morph
                            : (algo == OSC_SWARMZ ? p->swarmz_mod : p->riftia_twist)))) * 0.01f;
    base_sm.pmk = 0;

    if (plaits && v0 == 0) plaits_voice_set_tempo(p->tempo_bpm);
    if (algo == OSC_SAMPLER) {
        int vi;
        for (vi = v0 < 0 ? 0 : v0; vi < (v1 > POLY ? POLY : v1); vi++)
            v[vi].sampler.tempo_bpm = p->tempo_bpm;
    }
    if (p->portamento > 0.001f) {
        float tau = voice_porta_time_s(p->portamento) * 0.35f;
        float dt = 8.0f / sr;
        porta_alpha = fm_clampf(dt / (tau + dt), 0.0001f, 1.0f);
    }
    if (v0 < 0) v0 = 0;
    if (v1 > POLY) v1 = POLY;

    active_mask = voice_block_prep(v, v0, v1, p, sr, plaits, osc_mod, osc_algo_mod, env_mod,
                                   lfo_buf, lfo_dest, dr0, dr_dest, &want_inst);
    if (!active_mask) {
        if (v0 == 0)
            pitch_last_mod_st = pitch_mod ? voice_eval_pitch_st(lfo_dest, lfo_buf ? lfo_buf[(n - 1u) >> 3] : 0.0f, dr_dest, dr1) : 0.0f;
        for (s = 0; s < n; s++) out[s] = 0.0f;
        return;
    }

    for (s = 0u; s < n; s++) out[s] = 0.0f;

    if (voice_algo_is_direct(algo) && stor_ok) {
        float osc_buf[128];
        uint32_t blk_step = pitch_mod ? 32u : 128u;
        sm = base_sm;
        for (i = v0; i < v1; i++) {
            voice_t *vv = &v[i];
            uint32_t blk_off;
            if (vv->note == NOTE_NONE || vv->note == VOICE_CLAIMED) continue;
            for (blk_off = 0u; blk_off < n; blk_off += blk_step) {
                uint32_t blk_len = n - blk_off;
                uint32_t sub_off;
                if (blk_len > blk_step) blk_len = blk_step;
                if (vv->note == NOTE_NONE || vv->note == VOICE_CLAIMED) break;
                sm = base_sm;
                if (any_vmod)
                    voice_mod_eval(p, sr, algo, vm_flags, ftype, base_g_fall,
                                   lfo_dest, lfo_buf ? lfo_buf[blk_off >> 3] : 0.0f, dr_dest, dr0 + dd * (float)blk_off, &sm);
                voice_sync_pitch_mod(vv, algo, plaits, pitch_mod, sm.pitch_mod_st, sr);
                if (vv->engine_busy || !vv->eng) {
                    uint32_t z;
                    for (z = 0u; z < blk_len; z++) osc_buf[z] = 0.0f;
                } else {
                    voice_osc_render_direct(vv, algo, sm.aux_mix, sm.r_twist, sr, sm.pmk, osc_buf, blk_len);
                }
                for (sub_off = 0u; sub_off < blk_len; sub_off += 8u) {
                    uint32_t sub = blk_len - sub_off;
                    uint32_t g_off = blk_off + sub_off;
                    if (sub > 8u) sub = 8u;
                    if (vv->note == NOTE_NONE || vv->note == VOICE_CLAIMED) break;
                    if (sub_vmod && sub_off > 0u) {
                        sm = base_sm;
                        voice_mod_eval(p, sr, algo, (uint8_t)(vm_flags & (uint8_t)~(VMF_OSC | VMF_OSCA)), ftype, base_g_fall,
                                       lfo_dest, lfo_buf ? lfo_buf[g_off >> 3] : 0.0f, dr_dest, dr0 + dd * (float)g_off, &sm);
                    }
                    voice_render_sub(vv, p, &sm, algo, plaits, env_mod, is_gate, ftype, porta_alpha, sr,
                                     osc_buf + sub_off, out + g_off, sub);
                }
            }
        }
        if (v0 == 0) pitch_last_mod_st = pitch_mod ? sm.pitch_mod_st : 0.0f;
        return;
    }

    sm = base_sm;
    for (s = 0u; s < n; s += 8u) {
        uint32_t sub = n - s;
        if (sub > 8u) sub = 8u;

        if (sub_vmod || pitch_mod || (any_vmod && (s == 0u || (s & 15u) == 0u))) {
            sm = base_sm;
            voice_mod_eval(p, sr, algo, vm_flags, ftype, base_g_fall,
                           lfo_dest, lfo_buf ? lfo_buf[s >> 3] : 0.0f, dr_dest, dr0 + dd * (float)s, &sm);
        }

        for (i = v0; i < v1; i++) {
            voice_t *vv = &v[i];
            float vb[8];
            if (vv->note == NOTE_NONE || vv->note == VOICE_CLAIMED)
                continue;
            voice_sync_pitch_mod(vv, algo, plaits, pitch_mod, sm.pitch_mod_st, sr);
            if (!plaits && osc_mod && algo == OSC_SAMPLER) {
                vv->osc_was_mod = 1;
                vv->sampler_mod_div = (uint8_t)(vv->sampler_mod_div + sub);
                if (vv->sampler_mod_div >= 32u) {
                    vv->sampler_mod_div = 0;
                    osc_sampler_set_params(&vv->sampler, want_inst, sm.mk[0], sm.mk[1], sm.mk[2], sm.mk[3]);
                }
            }
            voice_osc_fill_sub(vv, algo, sm.aux_mix, sm.r_twist, sr, sm.pmk, stor_ok, vb, sub);
            voice_render_sub(vv, p, &sm, algo, plaits, env_mod, is_gate, ftype, porta_alpha, sr, vb, out + s, sub);
        }
    }
    if (v0 == 0) pitch_last_mod_st = pitch_mod ? sm.pitch_mod_st : 0.0f;
}

V_MINSIZE void voice_render_block(voice_t v[POLY], const patch_t *p, float sample_rate, float *out, uint32_t n,
                                  const float *lfo_buf, uint8_t lfo_dest, float dr0, float dr1, uint8_t dr_dest)
{
    voice_render_range(v, 0, POLY, p, sample_rate, out, n, lfo_buf, lfo_dest, dr0, dr1, dr_dest);
}

/* m: this sample's modulation (the LFO, DRONE's modulator), depth in (app.c); each adds to its destination */
V_MINSIZE float voice_render_sample(voice_t v[POLY], const patch_t *p, float sample_rate, const mod_t *m)
{
    float s = 0.0f, lv = m ? m->v[0] : 0.0f;
    voice_render_block(v, p, sample_rate, &s, 1u, &lv, m ? m->dest[0] : LFODEST_NONE,
                       m ? m->v[1] : 0.0f, m ? m->v[1] : 0.0f, m ? m->dest[1] : LFODEST_NONE);
    return s;
}
