/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 the Crescent project */
#include "seq.h"

void seq_init(seq_t *s)
{
    int i;
    s->mode = SEQ_KEYS;
    s->chord_hold = 0;
    s->held_keys_phys = 0;
    for (i = 0; i < ARP_MAX_HELD; i++) s->chord_notes[i] = NOTE_NONE;
    s->length = 8;
    s->edit_step = 0;
    s->playhead = 0;
    s->running = 0;
    s->recording = 0;
    s->playing_note = NOTE_NONE;
    s->clock_phase = 0.0f;
    for (i = 0; i < NSTEPS; i++) s->steps[i].note = NOTE_NONE;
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

static void chord_add(seq_t *s, int8_t note)
{
    int i;
    for (i = 0; i < ARP_MAX_HELD; i++) if (s->chord_notes[i] == note) return;
    for (i = 0; i < ARP_MAX_HELD; i++) if (s->chord_notes[i] == NOTE_NONE) { s->chord_notes[i] = note; return; }
}

void seq_chord_release(seq_t *s, arp_t *a, voice_t v[POLY], uint32_t now_ms)
{
    int i;
    for (i = 0; i < ARP_MAX_HELD; i++) {
        if (s->chord_notes[i] != NOTE_NONE) {
            arp_note_in(a, v, s->chord_notes[i], 0, now_ms);
            s->chord_notes[i] = NOTE_NONE;
        }
    }
}

void seq_key_event(seq_t *s, arp_t *a, voice_t v[POLY], int8_t note, int on, uint32_t phys_keys, uint32_t now_ms)
{
    uint32_t prev_phys = s->held_keys_phys;
    s->held_keys_phys = phys_keys;

    if (s->mode == SEQ_KEYS) {
        if (!s->chord_hold) {
            arp_note_in(a, v, note, on, now_ms);
            return;
        }
        /* Smart chord-hold latch: overlapping presses accumulate up to ARP_MAX_HELD notes and stay latched after
         * every physical key is released; the first fresh press once all keys were up replaces the latched chord. */
        if (on) {
            if (prev_phys == 0u)
                seq_chord_release(s, a, v, now_ms);
            chord_add(s, note);
            arp_note_in(a, v, note, 1, now_ms);
        }
        return;
    }

    /* STEP mode. Every key sounds while held (through the arp, as KEYS mode would), so entering and recording
     * steps is heard, and playing along over a running pattern works. Then, on the press:
     *   stopped:        the step under the cursor (SELECT) gets this note -- or is cleared, if it already had it
     *   running + REC:  the nearest step gets it: this one in its first half, the next one in its second half
     *                   (quantized, no micro-timing); a note written to the step now sounding is the one heard
     *   running only:   just played along, nothing written */
    arp_note_in(a, v, note, on, now_ms);
    if (!on)
        return;
    if (!s->running) {
        step_t *st = &s->steps[s->edit_step];
        st->note = st->note == note ? NOTE_NONE : note;
    } else if (s->recording) {
        uint8_t q = s->clock_phase < 0.5f ? s->playhead : (uint8_t)((s->playhead + 1) % s->length);
        s->steps[q].note = note;
        if (q == s->playhead) s->playing_note = NOTE_NONE; /* the held key is this step's sound: the step's own
            note-off must not cut it, the key's release does */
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
        if (s->playing_note != NOTE_NONE) { arp_note_in(a, v, s->playing_note, 0, 0); s->playing_note = NOTE_NONE; }
        s->clock_phase = 0.0f;
        s->playhead = 0;
    }
}

void seq_toggle_rec(seq_t *s) { s->recording = (uint8_t)!s->recording; }

void seq_tick_sample(seq_t *s, arp_t *a, voice_t v[POLY], const patch_t *p, uint32_t now_ms)
{
    float samples_per_step;
    if (s->mode != SEQ_STEP || !s->running)
        return;
    samples_per_step = 0.25f * 60.0f / p->tempo_bpm * 44100.0f; /* 1/16-note steps */
    if (samples_per_step < 1.0f) samples_per_step = 1.0f;

    s->clock_phase += 1.0f / samples_per_step;
    if (s->clock_phase >= 1.0f) {
        s->clock_phase -= 1.0f;
        if (s->playing_note != NOTE_NONE) { arp_note_in(a, v, s->playing_note, 0, now_ms); s->playing_note = NOTE_NONE; }
        s->playhead = (uint8_t)((s->playhead + 1) % s->length);
        if (s->steps[s->playhead].note != NOTE_NONE) {
            arp_note_in(a, v, s->steps[s->playhead].note, 1, now_ms);
            s->playing_note = s->steps[s->playhead].note;
        }
    }
}
