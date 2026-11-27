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
        v[i].accent = 0.0f;
        osc_bass_init(&v[i].bass, (uint32_t)(i + 1));
        osc_harm_init(&v[i].harm);
        osc_sawx_init(&v[i].sawx, (uint32_t)(i + 101));
        osc_sampler_init(&v[i].sampler, 0);
        plaits_voice_init(v[i].plaits_storage.bytes);
        v[i].plaits_block_pos = PLAITS_RENDER_BLOCK; /* empty: the first render() call refills it */
        v[i].engine_busy = 0;
        filter_multi_init(&v[i].filter, v[i].comb_mem);
        envelope_adsr_init(&v[i].env);
    }
}

void voice_set_sampler_bank(voice_t v[POLY], const uint8_t *bank)
{
    int i;
    for (i = 0; i < POLY; i++) {
        v[i].sampler.bank = bank;
        v[i].sampler.zone = 0;
        v[i].sampler.active = 0;
    }
}

void voice_set_algo(voice_t v[POLY], int algo)
{
    int i;
    if (!osc_is_plaits(algo))
        return;
    /* Main loop, the audio render able to interrupt it at any point: an engine is freed, placement-new'd, Init,
     * Reset and given its data (SIX-OP: a DX7 bank) -- rendered half way through, it is garbage. Each voice is
     * marked busy meanwhile (the render plays it silent), rather than holding the lock through a slow init */
    for (i = 0; i < POLY; i++) {
        v[i].engine_busy = 1;
        __asm__ volatile("" ::: "memory");
        plaits_voice_set_engine(v[i].plaits_storage.bytes, osc_to_plaits_engine(algo));
        v[i].plaits_block_pos = PLAITS_RENDER_BLOCK;
        __asm__ volatile("" ::: "memory");
        v[i].engine_busy = 0;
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
        if (p->osc_algo == OSC_SAMPLER) {
            osc_sampler_set_params(&v[i].sampler, p->sampler_inst,
                                   p->osc_k[0], p->osc_k[1], p->osc_k[2], p->osc_k[3]);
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

void voice_set_filter_type(voice_t v[POLY], uint8_t type)
{
    int i;
    for (i = 0; i < POLY; i++) filter_multi_set_type(&v[i].filter, type);
}

static void voice_freq(voice_t *vv, float note_f, float sample_rate)
{
    float hz = 440.0f * fm_exp2f((note_f - 69.0f) / 12.0f);
    osc_bass_set_freq(&vv->bass, hz, sample_rate);
    osc_harm_set_freq(&vv->harm, hz, sample_rate);
    osc_sawx_set_freq(&vv->sawx, hz, sample_rate);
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
void voice_set_accent(float a) { next_accent = fm_clampf(a, 0.0f, 1.0f); }

static int mono_voices(void) { return vmode == VMODE_MONO ? 1 : vmode == VMODE_UNI2 ? 2 : 3; }

static void mono_stack_remove(int8_t note)
{
    int i, j = 0;
    for (i = 0; i < mono_n; i++)
        if (mono_stack[i] != note) mono_stack[j++] = mono_stack[i];
    mono_n = (uint8_t)j;
}

static void mono_stack_push(int8_t note)
{
    mono_stack_remove(note);
    if (mono_n == MONO_STACK) { int i; for (i = 1; i < MONO_STACK; i++) mono_stack[i - 1] = mono_stack[i]; mono_n--; }
    mono_stack[mono_n++] = note;
}

/* Every unison voice to `note`: a fresh attack, or (retrigger 0) a glide that keeps the envelopes going. Detuned
 * symmetrically, and scaled down so 2 or 3 voices land near one voice's level. */
static void mono_play(voice_t v[POLY], int8_t note, float cents, float vel, int retrigger, uint32_t now_ms)
{
    static const float DETUNE[3][3] = {{0.0f, 0.0f, 0.0f}, {-7.0f, 7.0f, 0.0f}, {-11.0f, 0.0f, 11.0f}};
    static const float GAIN[3] = {1.0f, 0.71f, 0.58f};
    int n = mono_voices(), j;
    for (j = 0; j < n; j++) {
        voice_t *vv = &v[j];
        float note_f = (float)note + (cents + DETUNE[n - 1][j]) * 0.01f;
        if (vv->note == VOICE_CLAIMED) continue;
        vv->note = note;
        vv->vel = fm_clampf(vel, 0.0f, 1.0f) * GAIN[n - 1];
        vv->accent = next_accent;
        voice_freq(vv, note_f, 44100.0f);
        if (retrigger || !vv->gate_on) {
            vv->gate_on = 1;
            vv->age = now_ms;
            plaits_voice_note_on(vv->plaits_storage.bytes, note_f);
            osc_sampler_note_on(&vv->sampler, note_f, 44100.0f);
            envelope_adsr_gate_on(&vv->env);
        } else {
            plaits_voice_set_note(vv->plaits_storage.bytes, note_f);
        }
    }
    if (retrigger) voice_attacks++;
    mono_cur = note;
    mono_vel = vel;
}

void voice_set_mode(voice_t v[POLY], uint8_t mode)
{
    voice_all_off(v);
    vmode = (uint8_t)(mode < N_VMODE ? mode : VMODE_POLY);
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
    if (vmode != VMODE_POLY) {
        mono_stack_push(note);
        mono_play(v, note, cents, velocity01, 1, now_ms);
        return 0;
    }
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
    v[i].accent = next_accent;
    voice_attacks++;
    voice_freq(&v[i], note_f, 44100.0f);
    plaits_voice_note_on(v[i].plaits_storage.bytes, note_f);
    osc_sampler_note_on(&v[i].sampler, note_f, 44100.0f);
    envelope_adsr_gate_on(&v[i].env);
    return i;
}

void voice_note_off(voice_t v[POLY], int8_t note)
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
            plaits_voice_note_off(v[i].plaits_storage.bytes);
            envelope_adsr_gate_off(&v[i].env);
        }
}

int voice_glide(voice_t v[POLY], int8_t from, int8_t to, float velocity01)
{
    int i;
    if (vmode != VMODE_POLY) {
        if (from != mono_cur || !v[0].gate_on) return 0;
        mono_stack_remove(from);
        mono_stack_push(to);
        mono_play(v, to, 0.0f, velocity01, 0, 0);
        return 1;
    }
    for (i = 0; i < POLY; i++)
        if (v[i].note == from && v[i].gate_on) {
            v[i].note = to;
            v[i].vel = fm_clampf(velocity01, 0.0f, 1.0f);
            v[i].accent = next_accent;
            voice_freq(&v[i], (float)to, 44100.0f);
            plaits_voice_set_note(v[i].plaits_storage.bytes, (float)to);
            return 1;
        }
    return 0;
}

void voice_all_off(voice_t v[POLY])
{
    int i;
    mono_n = 0;
    mono_cur = NOTE_NONE;
    for (i = 0; i < POLY; i++) {
        v[i].note = NOTE_NONE;
        v[i].gate_on = 0;
        v[i].sampler.active = 0;
        plaits_voice_note_off(v[i].plaits_storage.bytes);
        filter_multi_reset(&v[i].filter);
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

static float voice_osc_sample(voice_t *vv, int algo, float aux_mix, const float *mk)
{
    if (algo == OSC_BASS) return osc_bass_process(&vv->bass);
    if (algo == OSC_HARM) return osc_harm_process(&vv->harm);
    if (algo == OSC_SAWX) return osc_sawx_process(&vv->sawx);
    if (algo == OSC_SAMPLER) return osc_sampler_process(&vv->sampler);
    if (vv->engine_busy) return 0.0f; /* its engine half rebuilt (voice_set_algo, interrupted): not rendered */
    if (vv->plaits_block_pos >= PLAITS_RENDER_BLOCK) {
        if (mk) plaits_voice_set_params(vv->plaits_storage.bytes, mk[0], mk[1], mk[2]); /* the LFO on OSC K1-3,
            once a Plaits block (24 samples); voice_apply_osc_k puts the knobs back when it leaves */
        plaits_voice_render(vv->plaits_storage.bytes, vv->plaits_block, PLAITS_RENDER_BLOCK, aux_mix);
        vv->plaits_block_pos = 0;
    }
    return vv->plaits_block[vv->plaits_block_pos++];
}

static int osc_dest(uint8_t d) { return d >= LFODEST_OSCK1 && d <= LFODEST_OSCK4; }

/* m: this sample's modulation (the LFO, DRONE's modulator), depth in (app.c); each adds to its destination */
float voice_render_sample(voice_t v[POLY], const patch_t *p, float sample_rate, const mod_t *m)
{
    static uint8_t osc_was_mod; /* the stand-ins' knobs back to the patch's once nothing modulates them */
    static uint8_t sampler_mod_div;
    int i, j;
    float sum = 0.0f;
    float lfo_cutoff_hz = mod_at(m, LFODEST_CUTOFF) * 6000.0f;
    float mk[4], aux_mix = p->osc_aux_mix;
    const float *pmk = 0;
    int plaits = osc_is_plaits(p->osc_algo);
    int osc_mod = osc_dest(m->dest[0]) || osc_dest(m->dest[1]);
    if (osc_mod) {
        /* Plaits: K1-3 TIMBRE/MORPH/HARMONICS, K4 its AUX mix; stand-ins & sampler: K1-K4 */
        mk[0] = p->osc_k[0]; mk[1] = p->osc_k[1]; mk[2] = p->osc_k[2];
        mk[3] = plaits ? p->osc_aux_mix : p->osc_k[3];
        for (j = 0; j < 4; j++) mk[j] = fm_clampf(mk[j] + mod_at(m, (uint8_t)(LFODEST_OSCK1 + j)), 0.0f, 1.0f);
        if (plaits) { aux_mix = mk[3]; pmk = mk; }
    }
    for (i = 0; i < POLY; i++) {
        voice_t *vv = &v[i];
        float raw, env_val, cutoff, filtered;
        if (vv->note == NOTE_NONE)
            continue;

        raw = voice_osc_sample(vv, p->osc_algo, aux_mix, pmk); /* osc_aux_mix only does anything for the six
            Plaits engines (plaits_voice_render blends it in); the three stand-ins ignore the extra argument */

        env_val = envelope_adsr_process(&vv->env);
        if (!vv->gate_on && !envelope_adsr_active(&vv->env))
            vv->note = NOTE_NONE; /* released and settled: free for the next steal */

        if (p->filter_drive > 0.0f || vv->accent > 0.0f) { /* EDIT's K3: pre-filter overdrive, a real soft clip
            ahead of the filter stage, not cosmetic -- gated so drive=0 (the default) is an exact passthrough. An
            accented note (TURING) adds up to 4x more */
            float drive_amt = 1.0f + p->filter_drive * 11.0f + vv->accent * 3.0f; /* 1x .. 15x pre-filter gain */
            raw = fm_tanhf(raw * drive_amt);
        }

        cutoff = p->filter_cutoff_hz + p->filter_env_amt * env_val * 8000.0f
               + lfo_cutoff_hz
               + p->filter_cutoff_hz * (fm_exp2f(p->filter_keytrack * (float)(vv->note - 60) / 12.0f) - 1.0f);
        if (vv->accent > 0.0f) /* an accent opens the filter, with the envelope (as a 303's): up to 2 octaves + 4 kHz */
            cutoff = cutoff * (1.0f + 3.0f * vv->accent * env_val) + 4000.0f * vv->accent * env_val;
        filter_multi_set(&vv->filter, p->filter_type, cutoff, p->filter_reso, sample_rate);
        filtered = filter_multi_process(&vv->filter, raw);
        sum += filtered * env_val * vv->vel;
    }

    if (!plaits && !osc_mod && osc_was_mod) voice_apply_osc_k(v, p);
    osc_was_mod = (uint8_t)osc_mod;
    if (!plaits && osc_mod) {
        float *k = mk;
        if (p->osc_algo == OSC_SAMPLER) {
            /* Update loop points at control rate (~1.4 kHz) so zero-crossing snap never runs per sample */
            if (++sampler_mod_div >= 32u) {
                sampler_mod_div = 0;
                for (i = 0; i < POLY; i++)
                    osc_sampler_set_params(&v[i].sampler, p->sampler_inst, k[0], k[1], k[2], k[3]);
            }
        } else {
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
    }
    return sum * 0.5f; /* headroom across up to POLY voices */
}
