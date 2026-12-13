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

SEQ_MINSIZE void tape_init_storage(seq_t *s)
{
    int i;
    s->store_kind = 1u;
    s->tape.n_ev = 0u;
    s->tape.pos_u16 = 0u;
    s->tape.prev_u16 = 0u;
    s->tape.last_rec_pos = 0u;
    s->tape.len_16 = 16u;
    s->tape.param_dirty = 1u;
    s->tape.last_rec_dest = LFODEST_NONE;
    s->tape.erase_n_ticks = 0u;
    s->tape.erase_p_ticks = 0u;
    s->tape.param_mask[0] = 0u;
    s->tape.param_mask[1] = 0u;
    for (i = 0; i < N_LFODEST; i++) s->tape.param_val[i] = 0xFFu;
}

SEQ_MINSIZE void seq_clear_pattern(seq_t *s)
{
    int i, j;
    s->store_kind = 0u;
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
    s->store_kind = 0u;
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
    if (s->mode == SEQ_TAPE)
        return (s->store_kind == 1u && s->tape.n_ev > 0u) ? 1 : 0;
    if (s->store_kind != 0u) return 0;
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
    if (s->mode == SEQ_TAPE && s->store_kind != 1u) {
        tape_init_storage(s);
    } else if (s->mode == SEQ_STEP && s->store_kind != 0u) {
        seq_clear_pattern(s);
    }
    if (s->mode == SEQ_KEYS) {
        s->recording = 0;
        s->edit_pinned = 0;
        seq_clear_active_locks(s);
    } else if (s->mode == SEQ_TAPE) {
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

/* ================================================================ TAPE ENGINE === */
static inline uint32_t tape_loop_ticks(const tape_state_t *tp)
{
    uint8_t l = tp->len_16 >= TAPE_MIN_LEN ? tp->len_16 : 16u;
    if (l > TAPE_MAX_LEN) l = (uint8_t)TAPE_MAX_LEN;
    return (uint32_t)l * TAPE_TICKS_PER_16; /* 1024..65536 */
}

static inline uint32_t tape_dist_mod(uint16_t from, uint16_t to, uint32_t loop_ticks)
{
    int32_t d = (int32_t)to - (int32_t)from;
    if (d < 0) d += (int32_t)loop_ticks;
    return (uint32_t)d;
}

static inline uint16_t tape_sub_mod(uint16_t pos, uint32_t delta, uint32_t loop_ticks)
{
    int32_t v = (int32_t)pos - (int32_t)(delta % loop_ticks);
    if (v < 0) v += (int32_t)loop_ticks;
    return (uint16_t)v;
}

static inline uint16_t tape_add_mod(uint16_t pos, uint32_t delta, uint32_t loop_ticks)
{
    return (uint16_t)(((uint32_t)pos + delta) % loop_ticks);
}

static SEQ_MINSIZE int tape_in_arc(uint16_t p, uint16_t prev, uint16_t cur, uint32_t loop_ticks)
{
    if ((uint32_t)p >= loop_ticks) return 0;
    if (cur >= prev) return (p > prev && p <= cur);
    return (p > prev || p <= cur);
}

static SEQ_MINSIZE void tape_ev_delete_at(tape_state_t *tp, uint16_t idx)
{
    uint16_t i;
    if (idx >= tp->n_ev) return;
    for (i = idx + 1u; i < tp->n_ev; i++) tp->ev[i - 1u] = tp->ev[i];
    tp->n_ev--;
}

/* Find the matching TAPE_EV_NOTE_OFF recorded after on_idx for the same pitch, or -1 if unclosed. */
static SEQ_MINSIZE int tape_find_matching_off(const tape_state_t *tp, uint16_t on_idx)
{
    uint16_t i;
    uint8_t note;
    if (on_idx >= tp->n_ev || tp->ev[on_idx].type != TAPE_EV_NOTE_ON) return -1;
    note = tp->ev[on_idx].a;
    for (i = (uint16_t)(on_idx + 1u); i < tp->n_ev; i++) {
        if (tp->ev[i].a != note) continue;
        if (tp->ev[i].type == TAPE_EV_NOTE_OFF) return (int)i;
        if (tp->ev[i].type == TAPE_EV_NOTE_ON) return -1;
    }
    return -1;
}

/* True if the recorded note starting at on_idx spans playhead tick pos within current loop_ticks. */
static SEQ_MINSIZE int tape_note_covers_pos(const tape_state_t *tp, uint16_t on_idx, uint16_t pos)
{
    uint32_t lt = tape_loop_ticks(tp);
    int off_idx;
    uint16_t on_p, off_p;
    if (on_idx >= tp->n_ev || tp->ev[on_idx].type != TAPE_EV_NOTE_ON) return 0;
    on_p = tp->ev[on_idx].pos;
    if ((uint32_t)on_p >= lt || (uint32_t)pos >= lt) return 0;
    off_idx = tape_find_matching_off(tp, on_idx);
    if (off_idx < 0) return 1; /* still held / unclosed */
    off_p = tp->ev[off_idx].pos;
    if ((uint32_t)off_p >= lt) return (pos >= on_p); /* release lies past shortened loop end */
    if (on_p == off_p) return (pos == on_p);
    return tape_dist_mod(on_p, pos, lt) < tape_dist_mod(on_p, off_p, lt);
}

/* Delete a recorded note (its NOTE_ON and paired NOTE_OFF) and stop it if currently sounding. */
static SEQ_MINSIZE void tape_delete_note_instance(seq_t *s, arp_t *a, voice_t v[POLY], uint16_t on_idx)
{
    tape_state_t *tp = &s->tape;
    int off_idx;
    int8_t note;
    if (on_idx >= tp->n_ev || tp->ev[on_idx].type != TAPE_EV_NOTE_ON) return;
    note = (int8_t)tp->ev[on_idx].a;
    off_idx = tape_find_matching_off(tp, on_idx);
    if (off_idx >= 0) tape_ev_delete_at(tp, (uint16_t)off_idx);
    tape_ev_delete_at(tp, on_idx);
    if (playing_has(s, note)) {
        playing_remove(s, note);
        if (!phys_has(s, note) && a && v) {
            if (a->mode != ARP_DISABLED) arp_held_remove_note(a, v, note);
            else voice_note_off(v, note);
        }
    }
}

/* Enforce at most max_notes overlapping recorded notes at tick pos by erasing the oldest ones first.
 * If protect_on_idx >= 0, never erase that note index (used to keep the newly recorded note). */
static SEQ_MINSIZE void tape_enforce_poly_at(seq_t *s, arp_t *a, voice_t v[POLY],
                                             uint16_t pos, uint8_t max_notes, int protect_on_idx)
{
    tape_state_t *tp = &s->tape;
    for (;;) {
        uint16_t i;
        uint8_t cnt = 0u;
        int oldest = -1;
        for (i = 0u; i < tp->n_ev; i++) {
            if (tp->ev[i].type != TAPE_EV_NOTE_ON) continue;
            if (!tape_note_covers_pos(tp, i, pos)) continue;
            cnt++;
            if (oldest < 0 && (int)i != protect_on_idx) oldest = (int)i;
        }
        if (cnt <= max_notes || oldest < 0) break;
        /* Deleting an earlier index shifts protect_on_idx left by 1 or 2. */
        {
            int off_idx = tape_find_matching_off(tp, (uint16_t)oldest);
            int shift = 0;
            if (protect_on_idx >= 0) {
                if (oldest < protect_on_idx) shift++;
                if (off_idx >= 0 && off_idx < protect_on_idx) shift++;
            }
            tape_delete_note_instance(s, a, v, (uint16_t)oldest);
            if (protect_on_idx >= 0) protect_on_idx -= shift;
        }
    }
}

/* Keep s->playing[] in FIFO order capped to TAPE_MAX_POLY (8) simultaneous notes. */
static SEQ_MINSIZE void tape_playing_add_cap(seq_t *s, arp_t *a, voice_t v[POLY], int8_t note)
{
    int i, n = 0;
    /* Remove if already present so it moves to newest slot */
    for (i = 0; i < STEP_NOTES; i++) {
        if (s->playing[i] != NOTE_NONE && s->playing[i] != note)
            s->playing[n++] = s->playing[i];
    }
    while (n >= (int)TAPE_MAX_POLY) {
        int8_t evict = s->playing[0];
        for (i = 1; i < n; i++) s->playing[i - 1] = s->playing[i];
        n--;
        if (!phys_has(s, evict) && a && v) {
            if (a->mode != ARP_DISABLED) arp_held_remove_note(a, v, evict);
            else voice_note_off(v, evict);
        }
    }
    s->playing[n++] = note;
    for (i = n; i < STEP_NOTES; i++) s->playing[i] = NOTE_NONE;
}

static inline void tape_mask_set(tape_state_t *tp, uint8_t d)
{
    if (d < N_LFODEST) tp->param_mask[d >> 5] |= (1u << (d & 31u));
}

static inline void tape_mask_clr(tape_state_t *tp, uint8_t d)
{
    if (d < N_LFODEST) tp->param_mask[d >> 5] &= ~(1u << (d & 31u));
}

static SEQ_MINSIZE void tape_ev_append(seq_t *s, uint16_t pos, uint8_t type, uint8_t a, uint8_t b)
{
    tape_state_t *tp = &s->tape;
    uint32_t lt = tape_loop_ticks(tp);
    uint16_t i;
    if (s->store_kind != 1u) return;
    if (type == TAPE_EV_PARAM) {
        /* Overwrite any existing point for the same dest within +-64 ticks (~1/8 of 1/16 step = ~15 ms at 120 BPM)
         * so sweeps stay smooth independent of loop length and overdubbing replaces cleanly! */
        for (i = tp->n_ev; i > 0u; i--) {
            tape_ev_t *e = &tp->ev[i - 1u];
            if (e->type == TAPE_EV_PARAM && e->a == a && (uint32_t)e->pos < lt) {
                uint32_t df = tape_dist_mod(e->pos, pos, lt);
                uint32_t db = tape_dist_mod(pos, e->pos, lt);
                if (df <= 64u || db <= 64u) {
                    e->pos = pos;
                    e->b = b;
                    e->flags = 16u;
                    tp->last_rec_dest = a;
                    tp->last_rec_pos = pos;
                    return;
                }
            }
        }
        tp->last_rec_dest = a;
        tp->last_rec_pos = pos;
    }
    if (tp->n_ev >= TAPE_MAX_EV) {
        /* If recording notes when full, evict oldest param first; otherwise evict oldest full note pair */
        int evict_param = -1;
        if (type != TAPE_EV_PARAM) {
            for (i = 0u; i < tp->n_ev; i++) {
                if (tp->ev[i].type == TAPE_EV_PARAM) { evict_param = (int)i; break; }
            }
        }
        if (evict_param >= 0) {
            tape_ev_delete_at(tp, (uint16_t)evict_param);
        } else if (tp->n_ev > 0u && tp->ev[0].type == TAPE_EV_NOTE_ON) {
            int off_idx = tape_find_matching_off(tp, 0u);
            if (off_idx >= 0) tape_ev_delete_at(tp, (uint16_t)off_idx);
            tape_ev_delete_at(tp, 0u);
        } else {
            tape_ev_delete_at(tp, 0u);
        }
    }
    {
        tape_ev_t *e = &tp->ev[tp->n_ev++];
        e->pos = pos;
        e->type = type;
        e->a = a;
        e->b = b;
        e->flags = 16u;
    }
}

static SEQ_MINSIZE void tape_recompute_param_presence(seq_t *s, uint8_t dest)
{
    uint32_t lt = tape_loop_ticks(&s->tape);
    uint16_t i;
    if (dest >= N_LFODEST) return;
    for (i = 0u; i < s->tape.n_ev; i++)
        if (s->tape.ev[i].type == TAPE_EV_PARAM && s->tape.ev[i].a == dest &&
            (uint32_t)s->tape.ev[i].pos < lt) return;
    if (s->tape.param_val[dest] != 0xFFu) {
        s->tape.param_val[dest] = 0xFFu;
        tape_mask_clr(&s->tape, dest);
        s->tape.param_dirty = 1u;
        s->step_fired = 1u;
    }
}

static SEQ_MINSIZE void tape_erase_window(seq_t *s, arp_t *a, voice_t v[POLY],
                                          uint16_t lo, uint16_t hi, int do_notes, int do_params)
{
    tape_state_t *tp = &s->tape;
    uint32_t lt = tape_loop_ticks(tp);
    uint16_t i = 0u;
    if (s->store_kind != 1u) return;
    while (i < tp->n_ev) {
        tape_ev_t *e = &tp->ev[i];
        if (do_notes && e->type == TAPE_EV_NOTE_ON && (uint32_t)e->pos < lt) {
            int hit = tape_in_arc(e->pos, lo, hi, lt) || tape_note_covers_pos(tp, i, hi);
            if (!hit) {
                int oi = tape_find_matching_off(tp, i);
                if (oi >= 0 && tape_in_arc(tp->ev[oi].pos, lo, hi, lt)) hit = 1;
            }
            if (hit) {
                tape_delete_note_instance(s, a, v, i);
                continue;
            }
        }
        if (do_notes && e->type == TAPE_EV_NOTE_OFF && tape_in_arc(e->pos, lo, hi, lt)) {
            int8_t note = (int8_t)e->a;
            tape_ev_delete_at(tp, i);
            if (playing_has(s, note)) {
                playing_remove(s, note);
                if (!phys_has(s, note) && a && v) {
                    if (a->mode != ARP_DISABLED) arp_held_remove_note(a, v, note);
                    else voice_note_off(v, note);
                }
            }
            continue;
        }
        if (do_params && e->type == TAPE_EV_PARAM && tape_in_arc(e->pos, lo, hi, lt)) {
            uint8_t ea = e->a;
            tape_ev_delete_at(tp, i);
            tape_recompute_param_presence(s, ea);
            continue;
        }
        i++;
    }
}

SEQ_MINSIZE void tape_set_length(seq_t *s, uint8_t len_16)
{
    uint32_t lt;
    if (s->store_kind != 1u) return;
    if (len_16 < TAPE_MIN_LEN) len_16 = TAPE_MIN_LEN;
    if (len_16 > TAPE_MAX_LEN) len_16 = TAPE_MAX_LEN;
    s->tape.len_16 = len_16;
    lt = (uint32_t)len_16 * TAPE_TICKS_PER_16;
    while (s->clock_phase >= (float)len_16) s->clock_phase -= (float)len_16;
    if (s->clock_phase < 0.0f) s->clock_phase = 0.0f;
    s->tape.pos_u16 = (uint16_t)(s->clock_phase * (float)TAPE_TICKS_PER_16);
    if ((uint32_t)s->tape.prev_u16 >= lt)
        s->tape.prev_u16 = s->tape.pos_u16;
}

SEQ_MINSIZE void tape_record_param(seq_t *s, uint8_t dest, uint8_t val)
{
    if (s->mode != SEQ_TAPE || s->store_kind != 1u || !s->running || !s->recording) return;
    if (dest == LFODEST_NONE || dest >= N_LFODEST || dest == LFODEST_SEQ_LEN || dest == LFODEST_SEQ_RATE) return;
    if (val > PLOCK_VAL_MAX) val = (uint8_t)PLOCK_VAL_MAX;
    tape_ev_append(s, s->tape.pos_u16, TAPE_EV_PARAM, dest, val);
    s->tape.param_val[dest] = val;
    s->tape.param_smooth[dest] = (uint16_t)((uint16_t)val << 8);
    tape_mask_set(&s->tape, dest);
    s->tape.param_dirty = 1u;
    s->step_fired = 1u;
}

SEQ_MINSIZE void tape_erase_notes(seq_t *s, arp_t *a, voice_t v[POLY])
{
    tape_state_t *tp = &s->tape;
    if (s->store_kind != 1u) return;
    if (s->running) {
        uint32_t lt = tape_loop_ticks(tp);
        tp->erase_n_ticks = 14u;
        tape_erase_window(s, a, v, tape_sub_mod(tp->pos_u16, 128u, lt),
                          tape_add_mod(tp->pos_u16, 192u, lt), 1, 0);
    } else {
        uint16_t i = 0u, dst = 0u;
        for (i = 0u; i < tp->n_ev; i++) {
            if (tp->ev[i].type == TAPE_EV_PARAM) tp->ev[dst++] = tp->ev[i];
        }
        tp->n_ev = dst;
    }
}

SEQ_MINSIZE void tape_erase_params(seq_t *s)
{
    tape_state_t *tp = &s->tape;
    int k;
    if (s->store_kind != 1u) return;
    if (s->running) {
        uint32_t lt = tape_loop_ticks(tp);
        tp->erase_p_ticks = 14u;
        tape_erase_window(s, 0, 0, tape_sub_mod(tp->pos_u16, 128u, lt),
                          tape_add_mod(tp->pos_u16, 192u, lt), 0, 1);
    } else {
        uint16_t i = 0u, dst = 0u;
        for (i = 0u; i < tp->n_ev; i++) {
            if (tp->ev[i].type != TAPE_EV_PARAM) tp->ev[dst++] = tp->ev[i];
        }
        tp->n_ev = dst;
        for (k = 0; k < N_LFODEST; k++) tp->param_val[k] = 0xFFu;
        tp->param_mask[0] = 0u;
        tp->param_mask[1] = 0u;
        tp->param_dirty = 1u;
        s->step_fired = 1u;
    }
}

SEQ_MINSIZE void tape_erase_all(seq_t *s, arp_t *a, voice_t v[POLY])
{
    tape_erase_notes(s, a, v);
    tape_erase_params(s);
}

SEQ_MINSIZE void tape_ui_tick(seq_t *s)
{
    uint16_t i;
    if (s->mode != SEQ_TAPE || s->store_kind != 1u) return;
    if (s->tape.erase_n_ticks > 0u) s->tape.erase_n_ticks--;
    if (s->tape.erase_p_ticks > 0u) s->tape.erase_p_ticks--;
    for (i = 0u; i < s->tape.n_ev; i++)
        if (s->tape.ev[i].flags > 0u) s->tape.ev[i].flags--;
}

SEQ_MINSIZE int tape_has_active_params(const seq_t *s)
{
    if (s->mode != SEQ_TAPE || s->store_kind != 1u) return 0;
    return (s->tape.param_mask[0] | s->tape.param_mask[1]) != 0u;
}

SEQ_MINSIZE void tape_count_events(const seq_t *s, int *out_notes, int *out_params)
{
    int nn = 0, np = 0;
    uint16_t i;
    if (s->store_kind == 1u) {
        uint32_t lt = tape_loop_ticks(&s->tape);
        for (i = 0u; i < s->tape.n_ev; i++) {
            if ((uint32_t)s->tape.ev[i].pos >= lt) continue;
            if (s->tape.ev[i].type == TAPE_EV_NOTE_ON) nn++;
            else if (s->tape.ev[i].type == TAPE_EV_PARAM) np++;
        }
    }
    if (out_notes) *out_notes = nn;
    if (out_params) *out_params = np;
}

static SEQ_MINSIZE void tape_live_note(seq_t *s, arp_t *a, voice_t v[POLY], int8_t note, int on, uint32_t now_ms)
{
    if (on) {
        phys_add(s, note);
        if (a->mode != ARP_DISABLED) arp_held_add(a, note);
        else voice_note_on(v, note, 1.0f, now_ms);
        if (s->running && s->recording && s->store_kind == 1u) {
            tape_state_t *tp = &s->tape;
            uint16_t pos = tp->pos_u16;
            uint16_t i = 0u;
            /* Replace any older recorded instance of the exact same pitch overlapping pos */
            while (i < tp->n_ev) {
                if (tp->ev[i].type == TAPE_EV_NOTE_ON && tp->ev[i].a == (uint8_t)note &&
                    tape_note_covers_pos(tp, i, pos)) {
                    tape_delete_note_instance(s, a, v, i);
                    continue;
                }
                i++;
            }
            /* Cap overlapping polyphony at TAPE_MAX_POLY (8): erase oldest overlapping notes */
            tape_enforce_poly_at(s, a, v, pos, (uint8_t)(TAPE_MAX_POLY - 1u), -1);
            tape_ev_append(s, pos, TAPE_EV_NOTE_ON, (uint8_t)note, 127u);
        }
    } else {
        phys_remove(s, note);
        if (s->running && s->recording && s->store_kind == 1u) {
            tape_state_t *tp = &s->tape;
            uint32_t lt = tape_loop_ticks(tp);
            uint16_t pos = tp->pos_u16;
            int on_idx = -1;
            uint16_t i;
            for (i = tp->n_ev; i > 0u; i--) {
                if (tp->ev[i - 1u].a != (uint8_t)note) continue;
                if (tp->ev[i - 1u].type == TAPE_EV_NOTE_ON) { on_idx = (int)(i - 1u); break; }
                if (tp->ev[i - 1u].type == TAPE_EV_NOTE_OFF) break;
            }
            if (on_idx >= 0) {
                uint16_t on_p = tp->ev[on_idx].pos;
                tape_ev_append(s, pos, TAPE_EV_NOTE_OFF, (uint8_t)note, 0u);
                /* Re-locate on_idx in case tape_ev_append evicted from front */
                on_idx = -1;
                for (i = tp->n_ev; i > 0u; i--) {
                    if (tp->ev[i - 1u].type == TAPE_EV_NOTE_ON && tp->ev[i - 1u].a == (uint8_t)note &&
                        tp->ev[i - 1u].pos == on_p) {
                        on_idx = (int)(i - 1u);
                        break;
                    }
                }
                /* If this sustained note overlapped existing chords, enforce <= 8 at every onset inside its span */
                if (on_idx >= 0 && pos != on_p && (uint32_t)on_p < lt) {
                    uint32_t span = tape_dist_mod(on_p, pos, lt);
                    i = 0u;
                    while (i < tp->n_ev) {
                        if (tp->ev[i].type == TAPE_EV_NOTE_ON && (int)i != on_idx &&
                            (uint32_t)tp->ev[i].pos < lt &&
                            tape_dist_mod(on_p, tp->ev[i].pos, lt) < span) {
                            uint16_t check_pos = tp->ev[i].pos;
                            uint16_t before = tp->n_ev;
                            tape_enforce_poly_at(s, a, v, check_pos, (uint8_t)TAPE_MAX_POLY, on_idx);
                            if (tp->n_ev != before) {
                                /* Refresh on_idx & restart scan cleanly */
                                on_idx = -1;
                                for (uint16_t k = tp->n_ev; k > 0u; k--) {
                                    if (tp->ev[k - 1u].type == TAPE_EV_NOTE_ON &&
                                        tp->ev[k - 1u].a == (uint8_t)note &&
                                        tp->ev[k - 1u].pos == on_p) {
                                        on_idx = (int)(k - 1u);
                                        break;
                                    }
                                }
                                i = 0u;
                                continue;
                            }
                        }
                        i++;
                    }
                }
            }
        }
        if (!playing_has(s, note)) {
            if (a->mode != ARP_DISABLED) arp_held_remove_note(a, v, note);
            else voice_note_off(v, note);
        }
    }
}

SEQ_MINSIZE void seq_midi_note(seq_t *s, arp_t *a, voice_t v[POLY], int8_t note, int on, uint32_t now_ms)
{
    if (s->mode == SEQ_TAPE) {
        tape_live_note(s, a, v, note, on, now_ms);
        return;
    }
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
    if (s->mode == SEQ_TAPE) {
        tape_live_note(s, a, v, note, on, now_ms);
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
    int k;
    s->running = on ? 1 : 0;
    s->edit_pinned = 0;
    s->step_fired = 0u;
    seq_clear_active_locks(s);
    if (s->mode == SEQ_TAPE && s->store_kind == 1u) {
        uint32_t lt = tape_loop_ticks(&s->tape);
        for (k = 0; k < N_LFODEST; k++) s->tape.param_val[k] = 0xFFu;
        s->tape.param_mask[0] = 0u;
        s->tape.param_mask[1] = 0u;
        s->tape.param_dirty = 1u;
        s->tape.erase_n_ticks = 0u;
        s->tape.erase_p_ticks = 0u;
        s->tape.last_rec_dest = LFODEST_NONE;
        s->clock_phase = 0.0f;
        s->tape.pos_u16 = 0u;
        s->tape.prev_u16 = on ? (uint16_t)(lt - 1u) : 0u;
        if (!on) playing_off(s, a, v, 0);
        return;
    }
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

static inline int tape_dest_is_discrete(uint8_t d)
{
    return (d == LFODEST_FX1_FRZ || d == LFODEST_FX2_FRZ ||
            d == LFODEST_FXKA || d == LFODEST_FX2_KA ||
            d == LFODEST_OSCKA || d == LFODEST_LFOKA);
}

/* Block-rate PARCH (SEQ_TAPE) tick: runs ONCE per 256-sample audio block (~5.8 ms / 172 Hz)
 * at constant musical tempo (512 absolute ticks = 1/16 step), keeping Core 1 + Core 2 on the
 * fast dual-core path and gliding continuous recorded automation smoothly via Q8.8 one-pole slew! */
SEQ_MINSIZE void tape_tick_block(seq_t *s, arp_t *a, voice_t v[POLY], const patch_t *p, uint32_t now_ms, uint32_t n_samples)
{
    tape_state_t *tp = &s->tape;
    uint16_t prev, cur, i;
    uint32_t lt;
    uint8_t len16;
    if (!s->running || s->mode != SEQ_TAPE || s->store_kind != 1u) return;
    len16 = tp->len_16 >= TAPE_MIN_LEN ? tp->len_16 : 16u;
    if (len16 > TAPE_MAX_LEN) len16 = (uint8_t)TAPE_MAX_LEN;
    lt = (uint32_t)len16 * TAPE_TICKS_PER_16;
    s->clock_phase += (float)n_samples * p->tempo_bpm * SEQ_RATE_INV_S[SEQRATE_16];
    while (s->clock_phase >= (float)len16) s->clock_phase -= (float)len16;
    cur = (uint16_t)(s->clock_phase * (float)TAPE_TICKS_PER_16);
    if ((uint32_t)cur >= lt) cur = (uint16_t)(lt - 1u);
    prev = tp->prev_u16;
    if ((uint32_t)prev >= lt) prev = (uint16_t)(lt - 1u);
    tp->pos_u16 = cur;
    if (cur != prev) {
        int wrapped = (cur < prev);
        tp->prev_u16 = cur;
        if (wrapped) {
            /* Release any sounding note whose NOTE_OFF was clipped past a shortened loop length */
            int pi;
            for (pi = 0; pi < STEP_NOTES; pi++) {
                int8_t pn = s->playing[pi];
                int has_wrap_off = 0;
                if (pn == NOTE_NONE) continue;
                for (i = 0u; i < tp->n_ev; i++) {
                    if (tp->ev[i].type == TAPE_EV_NOTE_ON && tp->ev[i].a == (uint8_t)pn &&
                        (uint32_t)tp->ev[i].pos < lt) {
                        int oi = tape_find_matching_off(tp, i);
                        if (oi >= 0 && (uint32_t)tp->ev[oi].pos < lt && tp->ev[oi].pos < tp->ev[i].pos) {
                            has_wrap_off = 1;
                            break;
                        }
                    }
                }
                if (!has_wrap_off) {
                    s->playing[pi] = NOTE_NONE;
                    if (!phys_has(s, pn)) {
                        if (a->mode != ARP_DISABLED) arp_held_remove_note(a, v, pn);
                        else voice_note_off(v, pn);
                    }
                }
            }
        }
        if (tp->erase_n_ticks > 0u || tp->erase_p_ticks > 0u) {
            tape_erase_window(s, a, v, prev, tape_add_mod(cur, 192u, lt),
                              tp->erase_n_ticks > 0u, tp->erase_p_ticks > 0u);
        }
        for (i = 0u; i < tp->n_ev; i++) {
            tape_ev_t *e = &tp->ev[i];
            if (!tape_in_arc(e->pos, prev, cur, lt)) continue;
            if (e->type == TAPE_EV_NOTE_ON) {
                int8_t note = (int8_t)e->a;
                tape_playing_add_cap(s, a, v, note);
                if (a->mode != ARP_DISABLED) arp_held_add(a, note);
                else voice_note_on(v, note, (float)e->b * (1.0f / 127.0f), now_ms);
                e->flags = 16u;
            } else if (e->type == TAPE_EV_NOTE_OFF) {
                int8_t note = (int8_t)e->a;
                playing_remove(s, note);
                if (!phys_has(s, note)) {
                    if (a->mode != ARP_DISABLED) arp_held_remove_note(a, v, note);
                    else voice_note_off(v, note);
                }
            } else if (e->type == TAPE_EV_PARAM && e->a > 0u && e->a < N_LFODEST) {
                uint8_t d = e->a;
                uint8_t val = e->b <= PLOCK_VAL_MAX ? e->b : (uint8_t)PLOCK_VAL_MAX;
                int was_active = (tp->param_mask[d >> 5] & (1u << (d & 31u))) != 0u;
                tp->param_val[d] = val;
                if (!was_active || tape_dest_is_discrete(d))
                    tp->param_smooth[d] = (uint16_t)((uint16_t)val << 8);
                tape_mask_set(tp, d);
                tp->param_dirty = 1u;
                e->flags = 16u;
            }
        }
    }
    /* Smooth active automated parameters in Q8.8 (~24 ms one-pole glide at 172 Hz; zero zipper ticks!) */
    {
        int widx;
        for (widx = 0; widx < 2; widx++) {
            uint32_t w = tp->param_mask[widx];
            while (w) {
                uint8_t d = (uint8_t)((uint32_t)(widx << 5) + (uint32_t)__builtin_ctz(w));
                w &= w - 1u;
                if (d > 0u && d < N_LFODEST && tp->param_val[d] <= PLOCK_VAL_MAX) {
                    int32_t tgt = (int32_t)((uint32_t)tp->param_val[d] << 8);
                    int32_t cur_s = (int32_t)tp->param_smooth[d];
                    int32_t diff = tgt - cur_s;
                    if (diff != 0) {
                        if (tape_dest_is_discrete(d) || (diff > -4 && diff < 4))
                            tp->param_smooth[d] = (uint16_t)tgt;
                        else
                            tp->param_smooth[d] = (uint16_t)(cur_s + (diff >> 2));
                    }
                }
            }
        }
    }
}

SEQ_MINSIZE void seq_tick_sample(seq_t *s, arp_t *a, voice_t v[POLY], const patch_t *p, uint32_t now_ms, const mod_t *m)
{
    int rate_i, pv;
    if (!s->running || s->mode != SEQ_STEP)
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
