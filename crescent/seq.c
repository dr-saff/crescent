/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 the Crescent project */
#include "seq.h"

/* STEP's RATE in quarter notes: 1/16, 1/8, 1/4, 1/2, 1 bar, 2, 4, 8 bars (4/4) */
const float SEQ_RATE_QN[N_SEQRATE] = {0.25f, 0.5f, 1.0f, 2.0f, 4.0f, 8.0f, 16.0f, 32.0f};
const char *const SEQ_RATE_NAMES[N_SEQRATE] = {"1/16", "1/8", "1/4", "1/2", "1 BAR", "2 BARS", "4 BARS", "8 BARS"};

int step_first(const step_t *st)       /* the step's first note, or NOTE_NONE (the tests' seq_cursor_note) */
{
    int i;
    for (i = 0; i < STEP_NOTES; i++) if (st->notes[i] != NOTE_NONE) return st->notes[i];
    return NOTE_NONE;
}

/* a note into the step, or out of it if there: a chord is entered a key at a time; full, the oldest goes */
static void step_toggle(step_t *st, int8_t note)
{
    int i;
    for (i = 0; i < STEP_NOTES; i++) if (st->notes[i] == note) { st->notes[i] = NOTE_NONE; return; }
    for (i = 0; i < STEP_NOTES; i++) if (st->notes[i] == NOTE_NONE) { st->notes[i] = note; return; }
    for (i = 1; i < STEP_NOTES; i++) st->notes[i - 1] = st->notes[i];
    st->notes[STEP_NOTES - 1] = note;
}
static void step_add(step_t *st, int8_t note)  /* REC: in, never out */
{
    int i;
    for (i = 0; i < STEP_NOTES; i++) if (st->notes[i] == note) return;
    step_toggle(st, note);
}

static void playing_off(seq_t *s, arp_t *a, voice_t v[POLY], uint32_t now_ms)
{
    int i;
    for (i = 0; i < STEP_NOTES; i++)
        if (s->playing[i] != NOTE_NONE) { arp_note_in(a, v, s->playing[i], 0, now_ms); s->playing[i] = NOTE_NONE; }
}

void seq_init(seq_t *s)
{
    int i;
    s->mode = SEQ_STEP;
    s->chord_hold = 0;
    s->chord_release_note = NOTE_NONE;
    s->held_keys_phys = 0;
    for (i = 0; i < ARP_MAX_HELD; i++) s->chord_notes[i] = NOTE_NONE;
    s->length = 8;
    s->edit_step = 0;
    s->playhead = 0;
    s->running = 0;
    s->recording = 0;
    for (i = 0; i < STEP_NOTES; i++) s->playing[i] = NOTE_NONE;
    s->rate = SEQRATE_16;
    s->clock_phase = 0.0f;
    for (i = 0; i < NSTEPS; i++) { int j; for (j = 0; j < STEP_NOTES; j++) s->steps[i].notes[j] = NOTE_NONE; }
}

int seq_has_notes(const seq_t *s)
{
    int i, j;
    for (i = 0; i < s->length; i++)
        for (j = 0; j < STEP_NOTES; j++)
            if (s->steps[i].notes[j] != NOTE_NONE) return 1;
    return 0;
}

void seq_set_mode(seq_t *s, uint8_t mode) { s->mode = mode % N_SEQMODE; }
void seq_set_length(seq_t *s, uint8_t length)
{
    if (length < 2) length = 2;
    if (length > NSTEPS) length = NSTEPS;
    s->length = length;
    if (s->edit_step >= length) s->edit_step = length - 1;
}
void seq_set_edit_step(seq_t *s, int delta)
{
    int v = (int)s->edit_step + delta;
    while (v < 0) v += s->length;
    s->edit_step = (uint8_t)(v % s->length);
}

static int chord_has(const seq_t *s, int8_t note)
{
    int i;
    for (i = 0; i < ARP_MAX_HELD; i++) if (s->chord_notes[i] == note) return 1;
    return 0;
}

static int chord_count(const seq_t *s)
{
    int i, n = 0;
    for (i = 0; i < ARP_MAX_HELD; i++) if (s->chord_notes[i] != NOTE_NONE) n++;
    return n;
}

static void chord_add(seq_t *s, int8_t note)
{
    int i;
    for (i = 0; i < ARP_MAX_HELD; i++) if (s->chord_notes[i] == note) return;
    for (i = 0; i < ARP_MAX_HELD; i++) if (s->chord_notes[i] == NOTE_NONE) { s->chord_notes[i] = note; return; }
}

static void chord_remove(seq_t *s, int8_t note)
{
    int i;
    for (i = 0; i < ARP_MAX_HELD; i++) if (s->chord_notes[i] == note) { s->chord_notes[i] = NOTE_NONE; return; }
}

void seq_chord_release(seq_t *s, arp_t *a, voice_t v[POLY], uint32_t now_ms)
{
    int i;
    s->chord_release_note = NOTE_NONE;
    for (i = 0; i < ARP_MAX_HELD; i++) {
        if (s->chord_notes[i] != NOTE_NONE) {
            arp_held_remove(a, s->chord_notes[i]);
            arp_note_in(a, v, s->chord_notes[i], 0, now_ms);
            s->chord_notes[i] = NOTE_NONE;
        }
    }
}

void seq_key_event(seq_t *s, arp_t *a, voice_t v[POLY], int8_t note, int on, uint32_t phys_keys, int can_edit_step, uint32_t now_ms)
{
    uint32_t prev_phys = s->held_keys_phys;
    s->held_keys_phys = phys_keys;

    if (s->mode == SEQ_KEYS) {
        if (!s->chord_hold) {
            arp_note_key(a, v, note, on, now_ms);
            return;
        }
        /* Smart chord-hold latch:
         * - When all keys were up:
         *   - If the pressed key is the ONLY currently latched note, arm chord_release_note so tapping it
         *     alone releases it on key-up (stopping playback without stopping the sequencer), while pressing
         *     another key before release keeps it and builds a chord.
         *   - Otherwise, release all previously latched notes first and hold the newly pressed key.
         * - While holding another key (within the chord-entry hold): pressing an already-selected note
         *   deselects it; otherwise adds it. */
        if (on) {
            if (prev_phys == 0u) {
                if (chord_count(s) == 1 && chord_has(s, note)) {
                    s->chord_release_note = note;
                } else {
                    s->chord_release_note = NOTE_NONE;
                    seq_chord_release(s, a, v, now_ms);
                    chord_add(s, note);
                    arp_note_in(a, v, note, 1, now_ms);
                }
            } else {
                s->chord_release_note = NOTE_NONE;
                if (chord_has(s, note)) {
                    chord_remove(s, note);
                    arp_held_remove(a, note);
                    arp_note_in(a, v, note, 0, now_ms);
                } else {
                    chord_add(s, note);
                    arp_note_in(a, v, note, 1, now_ms);
                }
            }
        } else if (s->chord_release_note == note && phys_keys == 0u) {
            seq_chord_release(s, a, v, now_ms);
        }
        return;
    }

    /* STEP mode. Every key sounds while held (through the arp, as KEYS mode would), so entering and recording
     * steps is heard, and playing along over a running pattern works. Then, on the press:
     *   stopped + SEQ screen: the note goes into the step under the cursor (K1), or out of it if it was there
     *   running + REC:        the note joins the nearest step: this one in its first half, the next one in its
     *                         second half (quantized, no micro-timing)
     *   other screens / play: just played live, nothing written into the step sequence */
    arp_note_key(a, v, note, on, now_ms);
    if (!on)
        return;
    if (!s->running) {
        if (can_edit_step)
            step_toggle(&s->steps[s->edit_step], note);
    } else if (s->recording) {
        uint8_t q = s->clock_phase < 0.5f ? s->playhead : (uint8_t)((s->playhead + 1) % s->length);
        int i;
        step_add(&s->steps[q], note);
        if (q == s->playhead) /* the held key is this note's sound now: the step's own note-off must not cut it */
            for (i = 0; i < STEP_NOTES; i++) if (s->playing[i] == note) s->playing[i] = NOTE_NONE;
    }
}

void seq_play(seq_t *s, arp_t *a, voice_t v[POLY], int on)
{
    s->running = on ? 1 : 0;
    if (on) {
        /* the first sample's tick lands on step 1 at once (it used to wait a whole step, then start on step 2) */
        s->playhead = (uint8_t)(s->length - 1);
        s->clock_phase = 1.0f;
    } else {
        playing_off(s, a, v, 0);
        s->clock_phase = 0.0f;
        s->playhead = 0;
    }
}

void seq_toggle_rec(seq_t *s) { s->recording = (uint8_t)!s->recording; }

/* Precomputed 1 / (SEQ_RATE_QN[i] * 60 * 44100): turns two per-sample float divides into one multiply */
static const float SEQ_RATE_INV_S[N_SEQRATE] = {
    1.0f / (0.25f * 60.0f * 44100.0f),
    1.0f / (0.50f * 60.0f * 44100.0f),
    1.0f / (1.00f * 60.0f * 44100.0f),
    1.0f / (2.00f * 60.0f * 44100.0f),
    1.0f / (4.00f * 60.0f * 44100.0f),
    1.0f / (8.00f * 60.0f * 44100.0f),
    1.0f / (16.0f * 60.0f * 44100.0f),
    1.0f / (32.0f * 60.0f * 44100.0f)
};

void seq_tick_sample(seq_t *s, arp_t *a, voice_t v[POLY], const patch_t *p, uint32_t now_ms, const mod_t *m)
{
    int rate_i;
    if (s->mode != SEQ_STEP || !s->running)
        return;

    rate_i = (int)s->rate;
    if (m) {
        float mr = mod_at(m, LFODEST_SEQ_RATE);
        if (mr != 0.0f) {
            rate_i += (int)(mr * 4.0f + (mr >= 0.0f ? 0.5f : -0.5f));
            if (rate_i < 0) rate_i = 0;
            if (rate_i >= N_SEQRATE) rate_i = N_SEQRATE - 1;
        }
    }

    s->clock_phase += p->tempo_bpm * SEQ_RATE_INV_S[rate_i % N_SEQRATE];
    if (s->clock_phase >= 1.0f) {
        int eff_len = (int)s->length;
        int i;
        s->clock_phase -= 1.0f;
        if (m) {
            float ml = mod_at(m, LFODEST_SEQ_LEN);
            if (ml != 0.0f) {
                eff_len += (int)(ml * 8.0f + (ml >= 0.0f ? 0.5f : -0.5f));
                if (eff_len < 2) eff_len = 2;
                if (eff_len > NSTEPS) eff_len = NSTEPS;
            }
        }
        playing_off(s, a, v, now_ms);
        s->playhead = (uint8_t)((s->playhead + 1) % eff_len);
        for (i = 0; i < STEP_NOTES; i++) { /* the step's chord, held through the step: the arp's input */
            int8_t n = s->steps[s->playhead].notes[i];
            if (n == NOTE_NONE) continue;
            arp_note_in(a, v, n, 1, now_ms);
            s->playing[i] = n;
        }
    }
}
