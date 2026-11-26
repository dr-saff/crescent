/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 the Crescent project */
#include "voice.h"
#include "fastmath.h"

uint32_t voice_attacks;

void voice_init_all(voice_t v[POLY])
{
    int i;
    for (i = 0; i < POLY; i++) {
        v[i].note = NOTE_NONE;
        v[i].gate_on = 0;
        v[i].age = 0;
        v[i].vel = 1.0f;
        osc_bass_init(&v[i].bass, (uint32_t)(i + 1));
        osc_harm_init(&v[i].harm);
        osc_sawx_init(&v[i].sawx, (uint32_t)(i + 101));
        plaits_voice_init(v[i].plaits_storage.bytes);
        v[i].plaits_block_pos = PLAITS_RENDER_BLOCK; /* empty: the first render() call refills it */
        filter_lp12_init(&v[i].filter);
        envelope_adsr_init(&v[i].env);
    }
}

void voice_set_algo(voice_t v[POLY], int algo)
{
    int i;
    if (!osc_is_plaits(algo))
        return;
    for (i = 0; i < POLY; i++) {
        plaits_voice_set_engine(v[i].plaits_storage.bytes, osc_to_plaits_engine(algo));
        v[i].plaits_block_pos = PLAITS_RENDER_BLOCK;
    }
}

void voice_apply_osc_k(voice_t v[POLY], const patch_t *p)
{
    int i;
    for (i = 0; i < POLY; i++) {
        if (osc_is_plaits(p->osc_algo)) {
            plaits_voice_set_params(v[i].plaits_storage.bytes, p->osc_k[0], p->osc_k[1], p->osc_k[2]);
            continue;
        }
        osc_bass_set_saturate(&v[i].bass, p->osc_k[0]);
        osc_bass_set_fold(&v[i].bass, p->osc_k[1]);
        osc_bass_set_noise(&v[i].bass, p->osc_k[2]);
        osc_harm_set_brightness(&v[i].harm, p->osc_k[0]);
        osc_harm_set_rectify(&v[i].harm, p->osc_k[1]);
        osc_sawx_set_shape(&v[i].sawx, p->osc_k[0]);
        osc_sawx_set_saw_mod(&v[i].sawx, p->osc_k[1]);
        osc_sawx_set_noise(&v[i].sawx, p->osc_k[2]);
    }
}

void voice_apply_env_times(voice_t v[POLY], const patch_t *p, float sample_rate)
{
    int i;
    for (i = 0; i < POLY; i++) {
        envelope_adsr_set(&v[i].env, p->env_a, p->env_d, p->env_s, p->env_r, sample_rate);
    }
}

void voice_apply_env_shape(voice_t v[POLY], const patch_t *p)
{
    int i;
    for (i = 0; i < POLY; i++) envelope_adsr_set_shape(&v[i].env, p->env_shape);
}

static void voice_freq(voice_t *vv, float note_f, float sample_rate)
{
    float hz = 440.0f * fm_exp2f((note_f - 69.0f) / 12.0f);
    osc_bass_set_freq(&vv->bass, hz, sample_rate);
    osc_harm_set_freq(&vv->harm, hz, sample_rate);
    osc_sawx_set_freq(&vv->sawx, hz, sample_rate);
}

int voice_note_on(voice_t v[POLY], int8_t note, float velocity01, uint32_t now_ms)
{
    return voice_note_on_bend(v, note, 0.0f, velocity01, now_ms);
}

/* Same as voice_note_on, with a fine-tune offset in cents (100 cents = 1 semitone) applied to the actual pitch
 * -- Raintree's Bend (docs/raintree_midi_arpeggiator_specification.md section 3, applied to this engine's own
 * oscillators directly rather than as an outgoing MIDI Pitch Bend message, per docs/ALPHA.md). Note identity
 * (voice stealing, voice_note_off's matching, key tracking) stays the nearest integer semitone; only the
 * oscillators' actual frequency sees the offset. */
int voice_note_on_bend(voice_t v[POLY], int8_t note, float cents, float velocity01, uint32_t now_ms)
{
    int i, free_i = -1, oldest_i = 0;
    uint32_t oldest_age = 0xFFFFFFFFu;
    float note_f = (float)note + cents * 0.01f;
    for (i = 0; i < POLY; i++) {
        if (v[i].note == NOTE_NONE && free_i < 0)
            free_i = i;
        if (v[i].age < oldest_age) { oldest_age = v[i].age; oldest_i = i; }
    }
    i = free_i >= 0 ? free_i : oldest_i;
    v[i].note = note;
    v[i].gate_on = 1;
    v[i].age = now_ms;
    v[i].vel = fm_clampf(velocity01, 0.0f, 1.0f);
    voice_attacks++;
    voice_freq(&v[i], note_f, 44100.0f);
    plaits_voice_note_on(v[i].plaits_storage.bytes, note_f);
    envelope_adsr_gate_on(&v[i].env);
    return i;
}

void voice_note_off(voice_t v[POLY], int8_t note)
{
    int i;
    for (i = 0; i < POLY; i++)
        if (v[i].note == note && v[i].gate_on) {
            v[i].gate_on = 0;
            plaits_voice_note_off(v[i].plaits_storage.bytes);
            envelope_adsr_gate_off(&v[i].env);
        }
}

int voice_glide(voice_t v[POLY], int8_t from, int8_t to, float velocity01)
{
    int i;
    for (i = 0; i < POLY; i++)
        if (v[i].note == from && v[i].gate_on) {
            v[i].note = to;
            v[i].vel = fm_clampf(velocity01, 0.0f, 1.0f);
            voice_freq(&v[i], (float)to, 44100.0f);
            plaits_voice_set_note(v[i].plaits_storage.bytes, (float)to);
            return 1;
        }
    return 0;
}

void voice_all_off(voice_t v[POLY])
{
    int i;
    for (i = 0; i < POLY; i++) {
        v[i].note = NOTE_NONE;
        v[i].gate_on = 0;
        plaits_voice_note_off(v[i].plaits_storage.bytes);
        envelope_adsr_silence(&v[i].env); /* not envelope_adsr_init: that also zeroes the coefficients this
            voice's envelope needs for every future note, not just this one's running state -- see the comment
            on envelope_adsr_silence */
    }
}

int voice_any_active(const voice_t v[POLY])
{
    int i;
    for (i = 0; i < POLY; i++)
        if (v[i].note != NOTE_NONE)
            return 1;
    return 0;
}

static float voice_osc_sample(voice_t *vv, int algo, float aux_mix)
{
    if (algo == OSC_BASS) return osc_bass_process(&vv->bass);
    if (algo == OSC_HARM) return osc_harm_process(&vv->harm);
    if (algo == OSC_SAWX) return osc_sawx_process(&vv->sawx);
    if (vv->plaits_block_pos >= PLAITS_RENDER_BLOCK) {
        plaits_voice_render(vv->plaits_storage.bytes, vv->plaits_block, PLAITS_RENDER_BLOCK, aux_mix);
        vv->plaits_block_pos = 0;
    }
    return vv->plaits_block[vv->plaits_block_pos++];
}

float voice_render_sample(voice_t v[POLY], const patch_t *p, float sample_rate, float lfo_value)
{
    int i;
    float sum = 0.0f;
    float lfo_cutoff_hz = p->lfo_dest == LFODEST_CUTOFF ? lfo_value * p->lfo_depth * 6000.0f : 0.0f;
    for (i = 0; i < POLY; i++) {
        voice_t *vv = &v[i];
        float raw, env_val, cutoff, filtered;
        if (vv->note == NOTE_NONE)
            continue;

        raw = voice_osc_sample(vv, p->osc_algo, p->osc_aux_mix); /* osc_aux_mix only does anything for the six
            Plaits engines (plaits_voice_render blends it in); the three stand-ins ignore the extra argument */

        env_val = envelope_adsr_process(&vv->env);
        if (!vv->gate_on && !envelope_adsr_active(&vv->env))
            vv->note = NOTE_NONE; /* released and settled: free for the next steal */

        if (p->filter_drive > 0.0f) { /* EDIT's K3: pre-filter overdrive, a real soft clip ahead of the filter
            stage, not cosmetic -- gated so drive=0 (the default) is an exact passthrough */
            float drive_amt = 1.0f + p->filter_drive * 11.0f; /* 1x (no drive) .. 12x pre-filter gain */
            raw = fm_tanhf(raw * drive_amt);
        }

        cutoff = p->filter_cutoff_hz + p->filter_env_amt * env_val * 8000.0f
               + lfo_cutoff_hz
               + p->filter_cutoff_hz * (fm_exp2f(p->filter_keytrack * (float)(vv->note - 60) / 12.0f) - 1.0f);
        filter_lp12_set(&vv->filter, cutoff, p->filter_reso, sample_rate);
        filtered = filter_lp12_process(&vv->filter, raw);
        sum += filtered * env_val * vv->vel;
    }

    if (!osc_is_plaits(p->osc_algo) && p->lfo_dest >= LFODEST_OSCK1 && p->lfo_dest <= LFODEST_OSCK4) {
        int slot = p->lfo_dest - LFODEST_OSCK1;
        float k[4];
        int j;
        for (j = 0; j < 4; j++) k[j] = p->osc_k[j];
        k[slot] = fm_clampf(k[slot] + lfo_value * p->lfo_depth, 0.0f, 1.0f);
        for (i = 0; i < POLY; i++) {
            if (p->osc_algo == OSC_BASS) {
                osc_bass_set_saturate(&v[i].bass, k[0]);
                osc_bass_set_fold(&v[i].bass, k[1]);
                osc_bass_set_noise(&v[i].bass, k[2]);
            } else if (p->osc_algo == OSC_HARM) {
                osc_harm_set_brightness(&v[i].harm, k[0]);
                osc_harm_set_rectify(&v[i].harm, k[1]);
            } else {
                osc_sawx_set_shape(&v[i].sawx, k[0]);
                osc_sawx_set_saw_mod(&v[i].sawx, k[1]);
                osc_sawx_set_noise(&v[i].sawx, k[2]);
            }
        }
    }
    return sum * 0.5f; /* headroom across up to POLY voices */
}
