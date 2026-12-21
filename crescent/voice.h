/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 the Crescent project */
/* The voice engine: POLY (4) voices, each oscillator -> 12 dB low-pass filter -> amp (VCA), summed. One ADSR
 * per voice drives both the amp and (scaled by the patch's filter env amount) the cutoff. A single shared LFO
 * (app.c owns its phase) modulates either the cutoff or the active oscillator algorithm's own K-parameter,
 * applied identically to every voice (see state.h's LFODEST_*). */
#pragma once
#include <stdint.h>
#include "state.h"

void voice_init_all(voice_t v[POLY]);

/* VMODE_* (state.h): hard-stops every voice, then plays POLY (independent voices, oldest stolen) or MONO/UNISON
 * (every note on 1/2/3 detuned voices together; a released note returns to one still held, without a new attack). */
void voice_set_mode(voice_t v[POLY], uint8_t mode);
void voice_set_legato(uint8_t on); /* GLO LEGATO: skip envelope retrigger on overlapping notes in MONO/UNI2/UNI3 */

extern uint32_t voice_attacks;       /* envelope attacks so far (a legato glide/overlap is not one) */
extern uint32_t voice_note_events;   /* every note played, including overlapping keys and legato glides */
extern uint32_t voice_phrase_starts; /* non-legato phrase starts (no voice was gated on beforehand) */

/* Alphabetical display & ALGORITHM-scroll order for the 24 Plaity engines (OSC_* IDs stay stable for presets). */
#define N_PLAITS_ALGOS 24
extern const uint8_t PLAITS_ORDER[N_PLAITS_ALGOS];
int32_t plaits_order_pos(uint8_t algo);
static inline int osc_mod_index(int base, float mv, int count)
{
    int idx;
    if (count <= 1) return 0;
    idx = base + (int)fm_floorf(mv * (float)(count - 1) + 0.5f);
    if (idx < 0) idx = 0;
    if (idx >= count) idx = count - 1;
    return idx;
}
static inline uint8_t plaits_mod_algo(uint8_t base_algo, float mv)
{
    return PLAITS_ORDER[osc_mod_index((int)plaits_order_pos(base_algo), mv, N_PLAITS_ALGOS)];
}

/* Call whenever the SEL screen's ALGORITHM changes: (re)selects the active Plaits engine on every voice
 * (harmless/cheap for the three non-Plaits stand-ins). Follow with voice_apply_osc_k to push the current K1-4. */
void voice_set_algo(voice_t v[POLY], int algo);
void voice_set_rings_model(voice_t v[POLY], uint8_t model);

/* Recomputes every voice's filter target and oscillator K-parameters from the patch (call whenever a knob that
 * affects them changes, and once at init/load). sample_rate: 44100.0f. */
void voice_apply_osc_k(voice_t v[POLY], const patch_t *p);
void voice_apply_plock_sync(voice_t v[POLY], const patch_t *p, float sample_rate, uint8_t mask);
void voice_apply_env_times(voice_t v[POLY], const patch_t *p, float sample_rate);
void voice_apply_env_shape(voice_t v[POLY], const patch_t *p);
void voice_apply_env_mode(voice_t v[POLY], const patch_t *p);
void voice_apply_portamento(const patch_t *p);
float voice_porta_time_s(float p01);
void voice_set_filter_type(voice_t v[POLY], uint8_t type);
void voice_set_sampler_bank(voice_t v[POLY], const uint8_t *bank);
float voice_sampler_read_raw(const uint8_t *bank, const sampler_zone_t *z, uint32_t frame);
void voice_sampler_resolve(const uint8_t *bank, const sampler_zone_t *z,
                           float k_start, float k_lstart, float k_lend, float k_xfade,
                           int zc_snap, uint32_t *out_start, uint32_t *out_lstart,
                           uint32_t *out_lend, float *out_xfade);
void voice_sampler_preview(const uint8_t *bank, uint8_t inst,
                           float k0, float k1, float k2, float k3,
                           float *out, int n);
void voice_riftia_preview(float k0, float k1, float k2, float k3,
                          float bumps, float twist, float *out, int n);
void voice_riftia_spectrum(float k0, float k1, float k2, float k3, float bumps,
                           float out_ratio[16], float out_amp[16]);
void voice_swarmz_preview(float k0, float k1, float k2, float k3,
                          float tilt, float mod, float *out, int n);
void voice_rains_preview(float k0, float k1, float k2, float k3,
                         float attack, float body01, float *out, int n);
void voice_dryad_preview(void *storage, float k0, float k1, float k2, float k3,
                         float cycle, float morph, float *out, int n);
void voice_tryad_preview(void *storage, float k0, float k1, float k2, float k3,
                         float cycle, float morph, float *out, int n);
typedef struct {
    float u, tonal, rel, lead_s;
} voice_rains_ev_t;
int voice_rains_pop_events(const voice_t v[POLY], uint32_t last_seq[POLY],
                           voice_rains_ev_t *out, int max_out);

/* Shared ADSR / GATE filter-cutoff modulation formula used by both voice.c and EDIT's live curve. */
static inline float voice_filter_cutoff_hz(uint8_t env_mode, float base_cutoff, float eff_env_amt,
                                           float flt_env, float lfo_cutoff_hz)
{
    if (eff_env_amt == 0.0f) return base_cutoff + lfo_cutoff_hz;
    if (env_mode == ENVMODE_GATE) {
        return eff_env_amt >= 0.0f
            ? (base_cutoff * fm_exp2f(-eff_env_amt * (1.0f - flt_env) * 7.0f) + lfo_cutoff_hz)
            : (base_cutoff * fm_exp2f(eff_env_amt * flt_env * 6.0f) + lfo_cutoff_hz);
    }
    return eff_env_amt < 0.0f
        ? (base_cutoff * fm_exp2f(eff_env_amt * flt_env * 6.0f) + lfo_cutoff_hz)
        : (base_cutoff * fm_exp2f(eff_env_amt * flt_env * 11.5f) + lfo_cutoff_hz);
}

/* note: MIDI note number. velocity01: 0..1. Steals the oldest active voice past POLY simultaneous notes.
 * Returns the voice index used. */
int voice_note_on(voice_t v[POLY], int8_t note, float velocity01, uint32_t now_ms);
int voice_note_on_bend(voice_t v[POLY], int8_t note, float cents, float velocity01, uint32_t now_ms);
void voice_note_off(voice_t v[POLY], int8_t note);
/* Legato: the gated voice playing `from` moves to `to` (and velocity01) without retriggering its envelope.
 * Returns 0, doing nothing, when no gated voice plays `from`. */
/* the accent (0..1) the following note-ons and glides take, until set again: TURING's (0 for every other source) */
void voice_set_accent(float a);
int voice_glide(voice_t v[POLY], int8_t from, int8_t to, float velocity01);
void voice_sync_micro(voice_t v[POLY], const int8_t *notes, const float *offsets_st, int n);
void voice_set_scale(voice_t v[POLY], uint8_t scale, uint8_t root);
float voice_scale_note_f(int8_t note);
void voice_set_pitch_offset(float st); /* per-block STEP/TAPE/Costeria LFODEST_PITCH offset (semitones) */
float voice_pitch_depth_st(float d01); /* 0..1 -> 0..24 ST with fine cents (5/12/25/50c, 1/12/24 ST) */
float voice_pitch_mod_st(float mv);    /* -1..+1 -> -24..+24 ST symmetric fine-around-0 curve */
float voice_pitch_plock_st(float u);   /* 0..1 -> -24..+24 ST continuous through 57 fine-around-0 stops (noon=0) */
float voice_pitch_last_mod_st(void);   /* latest active pitch mod offset in semitones (for UI / host tests) */
void voice_all_off(voice_t v[POLY]);       /* panic: hard-stop every voice, no release tail */

/* 1: at least one voice is sounding (for the HOME screen / tests). */
int voice_any_active(const voice_t v[POLY]);

/* Max active polyphony for an oscillator engine: 4 for light/medium engines, 3 for heavy physical-modelling /
 * additive / dual-circuit drum engines, and 2 for Particle, to protect Core 1 headroom. */
int voice_max_poly(int osc_algo);
/* Dynamic polyphony cap lowered to 2 when a heavy oscillator pairs with a heavy Core-2 FX chain (restored to POLY otherwise). */
void voice_set_fx_poly_cap(voice_t v[POLY], uint8_t cap);
void voice_set_osc_ka_mod(voice_t v[POLY], int on);
int voice_cur_poly_cap(void);
int voice_cur_arena_slots(void);

/* One sample, mixed across every active voice, roughly -1..1 before the master/FX stage.
 * lfo_value: the shared LFO's current output, its depth already in (-depth..depth); p->lfo_dest says where it goes. */
float voice_render_sample(voice_t v[POLY], const patch_t *p, float sample_rate, const mod_t *m);

/* Block voice render: hoists per-sample loop invariants and amortizes filter/env/keytrack updates across n samples.
 * voice_render_range renders voices [v0, v1) with zero shared mutable state so Core 1 and Core 2 can run
 * disjoint voice ranges concurrently (e.g. voices [0..3) on Core 1 and voice [3..4) on Core 2). */
void voice_render_range(voice_t v[POLY], int v0, int v1, const patch_t *p, float sample_rate, float *out, uint32_t n,
                        const float *lfo_buf, uint8_t lfo_dest, float dr0, float dr1, uint8_t dr_dest);
void voice_render_block(voice_t v[POLY], const patch_t *p, float sample_rate, float *out, uint32_t n,
                        const float *lfo_buf, uint8_t lfo_dest, float dr0, float dr1, uint8_t dr_dest);
