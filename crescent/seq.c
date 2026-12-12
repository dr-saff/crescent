/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 the Crescent project */
#include "seq.h"

#if defined(__clang__) && defined(__has_attribute)
#if __has_attribute(minsize)
#define SEQ_MINSIZE __attribute__((minsize))
#endif
#endif
#ifndef SEQ_MINSIZE
#define SEQ_MINSIZE
#endif

/* STEP's RATE in quarter notes: 1/16, 1/8, 1/4, 1/2, 1 bar, 2, 4, 8 bars (4/4) */
const float SEQ_RATE_QN[N_SEQRATE] = {0.25f, 0.5f, 1.0f, 2.0f, 4.0f, 8.0f, 16.0f, 32.0f};
const char *const SEQ_RATE_NAMES[N_SEQRATE] = {"1/16", "1/8", "1/4", "1/2", "1 BAR", "2 BARS", "4 BARS", "8 BARS"};

SEQ_MINSIZE int step_first(const step_t *st)       /* the step's first note, or NOTE_NONE (the tests' seq_cursor_note) */
{
    int i;
    for (i = 0; i < STEP_NOTES; i++) if (st->notes[i] != NOTE_NONE) return st->notes[i];
    return NOTE_NONE;
}

static SEQ_MINSIZE int step_has(const step_t *st, int8_t note)
{
    int i;
    for (i = 0; i < STEP_NOTES; i++) if (st->notes[i] == note) return 1;
    return 0;
}

static SEQ_MINSIZE int step_remove(step_t *st, int8_t note)
{
    int i;
    for (i = 0; i < STEP_NOTES; i++)
        if (st->notes[i] == note) { st->notes[i] = NOTE_NONE; return 1; }
    return 0;
}

/* Add a note to a step (no-op if already present). If full (12 notes), evicts the oldest note into *evicted. */
static SEQ_MINSIZE void step_add_evict(step_t *st, int8_t note, int8_t *evicted)
{
    int i;
    if (evicted) *evicted = NOTE_NONE;
    for (i = 0; i < STEP_NOTES; i++) if (st->notes[i] == note) return;
    for (i = 0; i < STEP_NOTES; i++) if (st->notes[i] == NOTE_NONE) { st->notes[i] = note; return; }
    if (evicted) *evicted = st->notes[0];
    for (i = 1; i < STEP_NOTES; i++) st->notes[i - 1] = st->notes[i];
    st->notes[STEP_NOTES - 1] = note;
}

static SEQ_MINSIZE int playing_has(const seq_t *s, int8_t note)
{
    int i;
    for (i = 0; i < STEP_NOTES; i++) if (s->playing[i] == note) return 1;
    return 0;
}

static SEQ_MINSIZE void playing_add(seq_t *s, int8_t note)
{
    int i;
    for (i = 0; i < STEP_NOTES; i++) if (s->playing[i] == note) return;
    for (i = 0; i < STEP_NOTES; i++) if (s->playing[i] == NOTE_NONE) { s->playing[i] = note; return; }
}

static SEQ_MINSIZE void playing_remove(seq_t *s, int8_t note)
{
    int i;
    for (i = 0; i < STEP_NOTES; i++) if (s->playing[i] == note) { s->playing[i] = NOTE_NONE; return; }
}

static SEQ_MINSIZE void playing_off(seq_t *s, arp_t *a, voice_t v[POLY], uint32_t now_ms)
{
    int i;
    (void)now_ms;
    if (a->mode != ARP_DISABLED) {
        arp_held_set(a, v, 0, 0);
        for (i = 0; i < STEP_NOTES; i++) s->playing[i] = NOTE_NONE;
        return;
    }
    for (i = 0; i < STEP_NOTES; i++)
        if (s->playing[i] != NOTE_NONE) { voice_note_off(v, s->playing[i]); s->playing[i] = NOTE_NONE; }
}

static uint32_t seq_rng_next(seq_t *s)
{
    uint32_t x = s->rng ? s->rng : 0x5EED1234u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    s->rng = x;
    return x;
}

SEQ_MINSIZE int step_lock_find(const step_t *st, uint8_t dest)
{
    int i;
    if (dest == LFODEST_NONE || dest >= N_LFODEST) return -1;
    for (i = 0; i < PLOCK_PER_STEP; i++)
        if (st->locks[i].dest == dest) return i;
    return -1;
}

SEQ_MINSIZE int step_lock_count(const step_t *st)
{
    int i, n = 0;
    for (i = 0; i < PLOCK_PER_STEP; i++)
        if (st->locks[i].dest != LFODEST_NONE && st->locks[i].dest < N_LFODEST) n++;
    return n;
}

SEQ_MINSIZE int step_lock_set(step_t *st, uint8_t dest, uint8_t val)
{
    int i;
    if (dest == LFODEST_NONE || dest >= N_LFODEST) return 0;
    if (val > PLOCK_VAL_MAX) val = (uint8_t)PLOCK_VAL_MAX;
    for (i = 0; i < PLOCK_PER_STEP; i++) {
        if (st->locks[i].dest == dest) { st->locks[i].val = val; return 1; }
    }
    for (i = 0; i < PLOCK_PER_STEP; i++) {
        if (st->locks[i].dest == LFODEST_NONE) {
            st->locks[i].dest = dest;
            st->locks[i].val = val;
            return 1;
        }
    }
    return 0; /* step lock table full */
}

SEQ_MINSIZE int step_lock_clear(step_t *st, uint8_t dest)
{
    int i, j;
    if (dest == LFODEST_NONE) return 0;
    for (i = 0; i < PLOCK_PER_STEP; i++) {
        if (st->locks[i].dest == dest) {
            for (j = i + 1; j < PLOCK_PER_STEP; j++) st->locks[j - 1] = st->locks[j];
            st->locks[PLOCK_PER_STEP - 1].dest = LFODEST_NONE;
            st->locks[PLOCK_PER_STEP - 1].val = 0u;
            return 1;
        }
    }
    return 0;
}

SEQ_MINSIZE void step_locks_clear_all(step_t *st)
{
    int i;
    for (i = 0; i < PLOCK_PER_STEP; i++) {
        st->locks[i].dest = LFODEST_NONE;
        st->locks[i].val = 0u;
    }
}

SEQ_MINSIZE void seq_clear_active_locks(seq_t *s)
{
    int i;
    s->active_n = 0u;
    for (i = 0; i < PLOCK_PER_STEP; i++) {
        s->active_locks[i].dest = LFODEST_NONE;
        s->active_locks[i].val = 0u;
    }
}

SEQ_MINSIZE void seq_latch_step_locks(seq_t *s, uint8_t step_idx)
{
    const step_t *st;
    int i, n = 0;
    if (step_idx >= NSTEPS) { seq_clear_active_locks(s); return; }
    st = &s->steps[step_idx];
    for (i = 0; i < PLOCK_PER_STEP; i++) {
        uint8_t d = st->locks[i].dest;
        if (d != LFODEST_NONE && d < N_LFODEST) {
            s->active_locks[n].dest = d;
            s->active_locks[n].val = st->locks[i].val <= PLOCK_VAL_MAX ? st->locks[i].val : (uint8_t)PLOCK_VAL_MAX;
            n++;
        }
    }
    s->active_n = (uint8_t)n;
    for (i = n; i < PLOCK_PER_STEP; i++) {
        s->active_locks[i].dest = LFODEST_NONE;
        s->active_locks[i].val = 0u;
    }
}

int seq_active_lock_val(const seq_t *s, uint8_t dest)
{
    uint8_t i;
    if (!s || dest == LFODEST_NONE || s->active_n == 0u) return -1;
    for (i = 0u; i < s->active_n; i++)
        if (s->active_locks[i].dest == dest) return (int)s->active_locks[i].val;
    return -1;
}

SEQ_MINSIZE void seq_clear_pattern(seq_t *s)
{
    int i, j;
    s->length = 8;
    s->edit_step = 0;
    s->edit_pinned = 0;
    s->playhead = 0;
    s->rate = SEQRATE_16;
    s->clock_phase = 0.0f;
    s->step_fired = 0u;
    seq_clear_active_locks(s);
    for (i = 0; i < NSTEPS; i++) {
        for (j = 0; j < STEP_NOTES; j++) s->steps[i].notes[j] = NOTE_NONE;
        step_locks_clear_all(&s->steps[i]);
        s->steps[i].prob = 100u;
    }
}

SEQ_MINSIZE void seq_init(seq_t *s)
{
    int i;
    s->mode = SEQ_KEYS;
    s->hold_mode = HOLD_NOTE;
    s->chord_release_note = NOTE_NONE;
    s->held_keys_phys = 0;
    s->phys_n = 0;
    for (i = 0; i < ARP_MAX_HELD; i++) {
        s->phys_notes[i] = NOTE_NONE;
        s->chord_notes[i] = NOTE_NONE;
    }
    s->running = 0;
    s->recording = 0;
    s->lock_dest = LFODEST_CUTOFF;
    s->rng = 0xC4E5CE17u;
    for (i = 0; i < STEP_NOTES; i++) s->playing[i] = NOTE_NONE;
    seq_clear_pattern(s);
}

SEQ_MINSIZE int seq_has_notes(const seq_t *s)
{
    int i, j;
    for (i = 0; i < s->length; i++) {
        for (j = 0; j < STEP_NOTES; j++)
            if (s->steps[i].notes[j] != NOTE_NONE) return 1;
        if (step_lock_count(&s->steps[i]) > 0) return 1;
    }
    return 0;
}

uint8_t seq_target_step(const seq_t *s)
{
    if (s->running && !s->edit_pinned) return s->playhead;
    return s->edit_step;
}

SEQ_MINSIZE void seq_set_mode(seq_t *s, uint8_t mode)
{
    s->mode = mode % N_SEQMODE;
    if (s->mode != SEQ_STEP) {
        s->recording = 0;
        s->edit_pinned = 0;
        seq_clear_active_locks(s);
    }
}

SEQ_MINSIZE void seq_set_length(seq_t *s, uint8_t length)
{
    if (length < 2) length = 2;
    if (length > NSTEPS) length = NSTEPS;
    s->length = length;
    if (s->edit_step >= length) s->edit_step = length - 1;
    if (s->playhead >= length) s->playhead = 0;
}

SEQ_MINSIZE void seq_set_edit_step(seq_t *s, int delta)
{
    int base = (s->running && !s->edit_pinned) ? (int)s->playhead : (int)s->edit_step;
    int v = base + delta;
    while (v < 0) v += s->length;
    s->edit_step = (uint8_t)(v % s->length);
    if (s->running) s->edit_pinned = 1;
}

static SEQ_MINSIZE int phys_has(const seq_t *s, int8_t note)
{
    int i;
    for (i = 0; i < ARP_MAX_HELD; i++) if (s->phys_notes[i] == note) return 1;
    return 0;
}

static SEQ_MINSIZE void phys_add(seq_t *s, int8_t note)
{
    int i;
    for (i = 0; i < ARP_MAX_HELD; i++) if (s->phys_notes[i] == note) return;
    for (i = 0; i < ARP_MAX_HELD; i++) if (s->phys_notes[i] == NOTE_NONE) { s->phys_notes[i] = note; s->phys_n++; return; }
}

static SEQ_MINSIZE void phys_remove(seq_t *s, int8_t note)
{
    int i;
    for (i = 0; i < ARP_MAX_HELD; i++)
        if (s->phys_notes[i] == note) { s->phys_notes[i] = NOTE_NONE; if (s->phys_n) s->phys_n--; return; }
}

static SEQ_MINSIZE int chord_has(const seq_t *s, int8_t note)
{
    int i;
    for (i = 0; i < ARP_MAX_HELD; i++) if (s->chord_notes[i] == note) return 1;
    return 0;
}

static SEQ_MINSIZE int chord_count(const seq_t *s)
{
    int i, n = 0;
    for (i = 0; i < ARP_MAX_HELD; i++) if (s->chord_notes[i] != NOTE_NONE) n++;
    return n;
}

static SEQ_MINSIZE void chord_add(seq_t *s, int8_t note)
{
    int i;
    for (i = 0; i < ARP_MAX_HELD; i++) if (s->chord_notes[i] == note) return;
    for (i = 0; i < ARP_MAX_HELD; i++) if (s->chord_notes[i] == NOTE_NONE) { s->chord_notes[i] = note; return; }
}

static SEQ_MINSIZE void chord_remove(seq_t *s, int8_t note)
{
    int i;
    for (i = 0; i < ARP_MAX_HELD; i++) if (s->chord_notes[i] == note) { s->chord_notes[i] = NOTE_NONE; return; }
}

SEQ_MINSIZE void seq_chord_drop_note(seq_t *s, int8_t note)
{
    if (note == NOTE_NONE) return;
    chord_remove(s, note);
    if (s->chord_release_note == note) s->chord_release_note = NOTE_NONE;
}

static SEQ_MINSIZE void seq_emit_note(arp_t *a, voice_t v[POLY], int8_t note, int on, uint32_t now_ms)
{
    if (a->mode != ARP_DISABLED) {
        if (on) arp_held_add(a, note);
        else arp_held_remove_note(a, v, note);
    } else {
        if (on) voice_note_on(v, note, 1.0f, now_ms);
        else voice_note_off(v, note);
    }
}

static SEQ_MINSIZE void seq_latch_replace(seq_t *s, arp_t *a, voice_t v[POLY], const int8_t *notes, int count, uint32_t now_ms)
{
    int i;
    s->chord_release_note = NOTE_NONE;
    if (a->mode == ARP_DISABLED) {
        for (i = 0; i < ARP_MAX_HELD; i++) {
            if (s->chord_notes[i] != NOTE_NONE) {
                voice_note_off(v, s->chord_notes[i]);
                s->chord_notes[i] = NOTE_NONE;
            }
        }
        for (i = 0; i < count; i++) {
            if (notes[i] != NOTE_NONE) {
                chord_add(s, notes[i]);
                voice_note_on(v, notes[i], 1.0f, now_ms);
            }
        }
    } else {
        for (i = 0; i < ARP_MAX_HELD; i++) s->chord_notes[i] = NOTE_NONE;
        for (i = 0; i < count; i++)
            if (notes[i] != NOTE_NONE) chord_add(s, notes[i]);
        arp_held_set(a, v, notes, count);
    }
}

SEQ_MINSIZE void seq_chord_release(seq_t *s, arp_t *a, voice_t v[POLY], uint32_t now_ms)
{
    seq_latch_replace(s, a, v, 0, 0, now_ms);
}

SEQ_MINSIZE void seq_set_hold_mode(seq_t *s, arp_t *a, voice_t v[POLY], uint8_t mode, uint32_t now_ms)
{
    int i;
    (void)now_ms;
    s->hold_mode = mode % N_HOLDMODE;
    s->chord_release_note = NOTE_NONE;
    if (s->hold_mode == HOLD_OFF) {
        /* Drop any latched notes that are not currently physically held down. */
        for (i = 0; i < ARP_MAX_HELD; i++) {
            int8_t n = s->chord_notes[i];
            if (n != NOTE_NONE && !phys_has(s, n)) {
                s->chord_notes[i] = NOTE_NONE;
                seq_emit_note(a, v, n, 0, now_ms);
            }
        }
    }
}

/* STEP (stopped, REC OFF): turning K1 holds the newly selected step's notes and latches its P-Locks for audition. */
SEQ_MINSIZE void seq_hold_step(seq_t *s, arp_t *a, voice_t v[POLY], uint32_t now_ms)
{
    if (s->mode != SEQ_STEP || s->running || s->recording) return;
    seq_latch_step_locks(s, s->edit_step);
    seq_latch_replace(s, a, v, s->steps[s->edit_step].notes, STEP_NOTES, now_ms);
}

/* Switch ARP mode while preserving the unified SEQ held/playing pool across DISABLED <-> ARP_* transitions. */
SEQ_MINSIZE void seq_sync_arp_mode(seq_t *s, arp_t *a, voice_t v[POLY], uint8_t next_mode, uint32_t now_ms)
{
    uint8_t prev = a->mode;
    const int8_t *src;
    int cnt, i;
    next_mode %= N_ARPMODE;
    if (next_mode == prev) return;
    if (prev == ARP_DISABLED) {
        src = (s->mode == SEQ_STEP && s->running) ? s->playing : s->chord_notes;
        cnt = (s->mode == SEQ_STEP && s->running) ? STEP_NOTES : ARP_MAX_HELD;
        for (i = 0; i < cnt; i++)
            if (src[i] != NOTE_NONE) voice_note_off(v, src[i]);
    }
    arp_set_mode(a, v, next_mode);
    src = (s->mode == SEQ_STEP && s->running) ? s->playing : s->chord_notes;
    cnt = (s->mode == SEQ_STEP && s->running) ? STEP_NOTES : ARP_MAX_HELD;
    if (next_mode != ARP_DISABLED) {
        arp_held_set(a, v, src, cnt);
    } else {
        for (i = 0; i < cnt; i++)
            if (src[i] != NOTE_NONE) voice_note_on(v, src[i], 1.0f, now_ms);
    }
}

static SEQ_MINSIZE void seq_live_hold_event(seq_t *s, arp_t *a, voice_t v[POLY], int8_t note, int on, uint8_t eff_hold, uint32_t now_ms)
{
    int was_empty = (s->phys_n == 0);
    if (on) phys_add(s, note);
    else    phys_remove(s, note);

    if (eff_hold == HOLD_OFF) {
        s->chord_release_note = NOTE_NONE;
        if (on) {
            chord_add(s, note);
            seq_emit_note(a, v, note, 1, now_ms);
        } else {
            chord_remove(s, note);
            seq_emit_note(a, v, note, 0, now_ms);
        }
        return;
    }

    if (eff_hold == HOLD_NOTE) {
        /* Note Hold: every key press independently toggles that note on/off in the held pool. */
        s->chord_release_note = NOTE_NONE;
        if (on) {
            if (chord_has(s, note)) {
                chord_remove(s, note);
                seq_emit_note(a, v, note, 0, now_ms);
            } else {
                chord_add(s, note);
                seq_emit_note(a, v, note, 1, now_ms);
            }
        }
        return;
    }

    /* HOLD_CHORD (smart chord hold):
     * - When all keys were up:
     *   - If the pressed key is the ONLY currently latched note, arm chord_release_note so tapping it
     *     alone releases it on key-up (stopping playback without stopping the sequencer), while pressing
     *     another key before release keeps it and builds a chord.
     *   - Otherwise, release all previously latched notes first and hold the newly pressed key.
     * - While holding another key (within the chord-entry hold): pressing an already-selected note
     *   deselects it; otherwise adds it. */
    if (on) {
        if (was_empty) {
            if (chord_count(s) == 1 && chord_has(s, note)) {
                s->chord_release_note = note;
            } else {
                s->chord_release_note = NOTE_NONE;
                seq_chord_release(s, a, v, now_ms);
                chord_add(s, note);
                seq_emit_note(a, v, note, 1, now_ms);
            }
        } else {
            s->chord_release_note = NOTE_NONE;
            if (chord_has(s, note)) {
                chord_remove(s, note);
                seq_emit_note(a, v, note, 0, now_ms);
            } else {
                chord_add(s, note);
                seq_emit_note(a, v, note, 1, now_ms);
            }
        }
    } else if (s->chord_release_note == note && s->phys_n == 0) {
        seq_chord_release(s, a, v, now_ms);
    }
}

SEQ_MINSIZE void seq_midi_note(seq_t *s, arp_t *a, voice_t v[POLY], int8_t note, int on, uint32_t now_ms)
{
    uint8_t eff_hold = (s->mode == SEQ_STEP) ? HOLD_NOTE : s->hold_mode;
    seq_live_hold_event(s, a, v, note, on, eff_hold, now_ms);
}

SEQ_MINSIZE void seq_key_event(seq_t *s, arp_t *a, voice_t v[POLY], int8_t note, int on, uint32_t phys_keys, int can_edit_step, uint32_t now_ms)
{
    s->held_keys_phys = phys_keys;
    (void)can_edit_step;

    if (s->mode == SEQ_KEYS) {
        seq_live_hold_event(s, a, v, note, on, s->hold_mode, now_ms);
        return;
    }

    /* STEP mode:
     * - REC ON:  edits target = seq_target_step(s) (currently playing step, or K1's pinned edit_step even while
     *            PLAY is running). Pressing an unlit note adds it to the step (and live arp input if active);
     *            pressing a lit note removes it from the step (and from the live arp input).
     * - REC OFF: never alters any sequencer step. While PLAY is running, playing keys adds them to the live
     *            input for the remainder of the current step only; returning to the step later plays only its
     *            stored notes. While stopped, plays live using NOTE hold (and K1 STEP holds the new step). */
    if (s->recording) {
        uint8_t tgt = seq_target_step(s);
        step_t *st = &s->steps[tgt];
        int live_step = s->running && (tgt == s->playhead);
        if (on) {
            if (step_has(st, note)) {
                step_remove(st, note);
                if (live_step) {
                    playing_remove(s, note);
                    if (a->mode != ARP_DISABLED) arp_held_remove_note(a, v, note);
                    else voice_note_off(v, note);
                } else if (!s->running) {
                    if (a->mode != ARP_DISABLED) arp_held_remove_note(a, v, note);
                    else voice_note_off(v, note);
                }
            } else {
                int8_t evicted = NOTE_NONE;
                step_add_evict(st, note, &evicted);
                if (live_step) {
                    if (evicted != NOTE_NONE) {
                        playing_remove(s, evicted);
                        if (a->mode != ARP_DISABLED) arp_held_remove_note(a, v, evicted);
                        else voice_note_off(v, evicted);
                    }
                    playing_add(s, note);
                    if (a->mode != ARP_DISABLED) arp_held_add(a, note);
                    else voice_note_on(v, note, 1.0f, now_ms);
                } else if (!s->running) {
                    /* Stopped + REC ON: audition the newly added note with this step's P-Locks while held. */
                    seq_latch_step_locks(s, tgt);
                    voice_note_on(v, note, 1.0f, now_ms);
                }
            }
        } else {
            if (!s->running)
                voice_note_off(v, note);
        }
        return;
    }

    /* REC OFF */
    if (s->running) {
        if (on) {
            if (a->mode != ARP_DISABLED) {
                arp_held_add(a, note);
            } else if (!playing_has(s, note)) {
                voice_note_on(v, note, 1.0f, now_ms);
            }
        } else {
            if (a->mode == ARP_DISABLED) {
                if (!playing_has(s, note)) voice_note_off(v, note);
            }
        }
        return;
    }

    /* Stopped + REC OFF: live playing uses NOTE hold, never touching stored sequencer steps. */
    seq_live_hold_event(s, a, v, note, on, HOLD_NOTE, now_ms);
}

SEQ_MINSIZE void seq_play(seq_t *s, arp_t *a, voice_t v[POLY], int on)
{
    s->running = on ? 1 : 0;
    s->edit_pinned = 0;
    s->step_fired = 0u;
    seq_clear_active_locks(s);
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

SEQ_MINSIZE void seq_toggle_rec(seq_t *s)
{
    s->recording = (uint8_t)!s->recording;
    if (!s->recording) s->edit_pinned = 0;
}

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

SEQ_MINSIZE void seq_tick_sample(seq_t *s, arp_t *a, voice_t v[POLY], const patch_t *p, uint32_t now_ms, const mod_t *m)
{
    int rate_i, pv;
    if (s->mode != SEQ_STEP || !s->running)
        return;

    pv = seq_active_lock_val(s, LFODEST_SEQ_RATE);
    rate_i = pv >= 0 ? ((pv * (N_SEQRATE - 1) + (int)(PLOCK_VAL_MAX / 2u)) / (int)PLOCK_VAL_MAX) : (int)s->rate;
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
        int eff_len, lv;
        int i, has_note, has_lock, fire;
        const step_t *st;
        s->clock_phase -= 1.0f;
        lv = seq_active_lock_val(s, LFODEST_SEQ_LEN);
        eff_len = lv >= 0 ? (2 + (lv * (NSTEPS - 2) + (int)(PLOCK_VAL_MAX / 2u)) / (int)PLOCK_VAL_MAX) : (int)s->length;
        if (m) {
            float ml = mod_at(m, LFODEST_SEQ_LEN);
            if (ml != 0.0f) {
                eff_len += (int)(ml * 8.0f + (ml >= 0.0f ? 0.5f : -0.5f));
                if (eff_len < 2) eff_len = 2;
                if (eff_len > NSTEPS) eff_len = NSTEPS;
            }
        }
        s->playhead = (uint8_t)((s->playhead + 1) % eff_len);
        if (!s->edit_pinned) s->edit_step = s->playhead;
        st = &s->steps[s->playhead];
        has_note = (step_first(st) != NOTE_NONE);
        has_lock = (step_lock_count(st) > 0);
        if (!has_note && !has_lock) {
            /* Pure empty rest: release sounding notes while keeping previous trig's P-Locks latched
             * through its release tail and FX until the next active trig or STOP. */
            if (a->mode != ARP_DISABLED) {
                for (i = 0; i < STEP_NOTES; i++) s->playing[i] = NOTE_NONE;
                arp_held_set(a, v, st->notes, STEP_NOTES);
            } else {
                playing_off(s, a, v, now_ms);
            }
            return;
        }
        /* Per-step trig probability (0..100%). */
        fire = (st->prob >= 100u) ? 1 : (st->prob == 0u ? 0 : ((seq_rng_next(s) % 100u) < (uint32_t)st->prob));
        if (has_note) {
            if (!fire) {
                /* Skipped Note Trig: release previous step's notes cleanly without overwriting P-Locks. */
                if (a->mode != ARP_DISABLED) {
                    for (i = 0; i < STEP_NOTES; i++) s->playing[i] = NOTE_NONE;
                    arp_held_set(a, v, 0, 0);
                } else {
                    playing_off(s, a, v, now_ms);
                }
                return;
            }
            /* Note Trig fired: latch this step's P-Locks (resetting unlocked targets to base) BEFORE note-on. */
            seq_latch_step_locks(s, s->playhead);
            s->step_fired = 1u;
            if (a->mode != ARP_DISABLED) {
                for (i = 0; i < STEP_NOTES; i++) s->playing[i] = st->notes[i];
                arp_held_set(a, v, st->notes, STEP_NOTES);
            } else {
                playing_off(s, a, v, now_ms);
                for (i = 0; i < STEP_NOTES; i++) {
                    int8_t n = st->notes[i];
                    if (n == NOTE_NONE) continue;
                    voice_note_on(v, n, 1.0f, now_ms);
                    s->playing[i] = n;
                }
            }
        } else {
            /* Trigless Lock Trig (0 notes, >= 1 P-Lock): Elektron sustain — keep currently sounding notes
             * (and ARP held pool) sustaining without retriggering, updating P-Locks in place if PROB passes. */
            if (fire) {
                seq_latch_step_locks(s, s->playhead);
                s->step_fired = 1u;
            }
        }
    }
}
