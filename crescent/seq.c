/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 the Crescent project */
#include "seq.h"
#include "fastmath.h"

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
    s->tape.erase_n_on = 0u;
    s->tape.erase_p_on = 0u;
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
    s->step_cycle = 0u;
    seq_clear_active_locks(s);
    for (i = 0; i < NSTEPS; i++) {
        for (j = 0; j < STEP_NOTES; j++) s->steps[i].notes[j] = NOTE_NONE;
        step_locks_clear_all(&s->steps[i]);
        s->steps[i].prob = 100u;
    }
}

static void costeria_init_work(seq_t *s);

SEQ_MINSIZE void seq_costeria_reset_defaults(seq_t *s)
{
    int i;
    if (!s) return;
    for (i = 0; i < POLY; i++) {
        s->cs_slot_dx[i] = LFODEST_OSCK1;
        s->cs_slot_dy[i] = LFODEST_NONE; /* PITCH by default */
    }
    s->cs_rate = 0.45f;
    s->cs_grow = 0.55f; /* ROAM (0.45..0.65) by default when creating a new colony */
    s->cs_slew = 0.55f;
    s->cs_depth = 0.50f;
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
    seq_costeria_reset_defaults(s);
    for (i = 0; i < STEP_NOTES; i++) s->playing[i] = NOTE_NONE;
    seq_clear_pattern(s);
}

SEQ_MINSIZE int seq_has_notes(const seq_t *s)
{
    int i, j;
    if (s->mode == SEQ_TAPE)
        return (s->store_kind == 1u && s->tape.n_ev > 0u) ? 1 : 0;
    if (s->mode == SEQ_COSTERIA)
        return seq_costeria_active_blobs(s) > 0 ? 1 : 0;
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
    } else if (s->mode == SEQ_COSTERIA && s->store_kind != 2u) {
        costeria_init_work(s);
    } else if (s->mode == SEQ_STEP && s->store_kind != 0u) {
        seq_clear_pattern(s);
    }
    if (s->mode == SEQ_KEYS || s->mode == SEQ_COSTERIA) {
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
    if (s->mode == SEQ_COSTERIA) {
        seq_costeria_release_all(s, a, v);
        return;
    }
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
    int8_t cs_notes[POLY];
    int cnt, i;
    next_mode %= N_ARPMODE;
    if (next_mode == prev) return;
    if (s->mode == SEQ_COSTERIA) {
        cnt = 0;
        if (s->store_kind == 2u && s->cs.init_done) {
            for (i = 0; i < POLY; i++) {
                int8_t n = s->cs.blobs[i].note;
                if (n != NOTE_NONE && s->cs.blobs[i].n_cells > 0u)
                    cs_notes[cnt++] = n;
            }
        }
        src = cs_notes;
    } else {
        src = (s->mode == SEQ_STEP && s->running) ? s->playing : s->chord_notes;
        cnt = (s->mode == SEQ_STEP && s->running) ? STEP_NOTES : ARP_MAX_HELD;
    }
    if (prev == ARP_DISABLED) {
        for (i = 0; i < cnt; i++)
            if (src[i] != NOTE_NONE) voice_note_off(v, src[i]);
    }
    arp_set_mode(a, v, next_mode);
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

static inline int tape_in_arc(uint16_t p, uint16_t prev, uint16_t cur, uint32_t loop_ticks)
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

static SEQ_MINSIZE void tape_clear_fresh(tape_state_t *tp, int notes, int params)
{
    uint16_t i;
    for (i = 0u; i < tp->n_ev; i++) {
        uint8_t t = tp->ev[i].type;
        if ((notes && t != TAPE_EV_PARAM) || (params && t == TAPE_EV_PARAM))
            tp->ev[i].flags &= (uint8_t)~TAPE_FLAG_FRESH;
    }
}

static SEQ_MINSIZE void tape_recompute_param_presence(seq_t *s, uint8_t dest);

static SEQ_MINSIZE void tape_ev_append(seq_t *s, uint16_t pos, uint8_t type, uint8_t a, uint8_t b)
{
    tape_state_t *tp = &s->tape;
    uint32_t lt = tape_loop_ticks(tp);
    uint8_t fl = (uint8_t)(TAPE_FLAG_LIVE | 16u |
                           ((type == TAPE_EV_PARAM ? tp->erase_p_on : tp->erase_n_on) ? TAPE_FLAG_FRESH : 0u));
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
                    e->flags = fl;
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
            uint8_t ed = tp->ev[evict_param].a;
            tape_ev_delete_at(tp, (uint16_t)evict_param);
            tape_recompute_param_presence(s, ed);
        } else if (tp->n_ev > 0u && tp->ev[0].type == TAPE_EV_NOTE_ON) {
            int8_t en = (int8_t)tp->ev[0].a;
            int off_idx = tape_find_matching_off(tp, 0u);
            if (off_idx >= 0) tape_ev_delete_at(tp, (uint16_t)off_idx);
            tape_ev_delete_at(tp, 0u);
            if (playing_has(s, en)) playing_remove(s, en);
        } else if (tp->n_ev > 0u) {
            uint8_t et = tp->ev[0].type, ea = tp->ev[0].a;
            tape_ev_delete_at(tp, 0u);
            if (et == TAPE_EV_PARAM) tape_recompute_param_presence(s, ea);
        }
    }
    {
        tape_ev_t *e = &tp->ev[tp->n_ev++];
        e->pos = pos;
        e->type = type;
        e->a = a;
        e->b = b;
        e->flags = fl;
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

static SEQ_MINSIZE void tape_close_open_notes(seq_t *s)
{
    tape_state_t *tp = &s->tape;
    uint16_t i, pos;
    if (s->store_kind != 1u) return;
    pos = tp->pos_u16;
    for (i = 0u; i < tp->n_ev; i++) {
        if (tp->ev[i].type == TAPE_EV_NOTE_ON && (tp->ev[i].flags & TAPE_FLAG_LIVE) != 0u &&
            tape_find_matching_off(tp, i) < 0) {
            uint8_t note = tp->ev[i].a;
            tape_ev_append(s, pos, TAPE_EV_NOTE_OFF, note, 0u);
        }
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
        /* Never erase freshly recorded events laid down while erase is active (supports punch-overdub!) */
        if ((e->flags & (TAPE_FLAG_FRESH | TAPE_FLAG_LIVE)) != 0u) { i++; continue; }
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
    uint8_t d;
    if (s->store_kind != 1u) return;
    if (len_16 < TAPE_MIN_LEN) len_16 = TAPE_MIN_LEN;
    if (len_16 > TAPE_MAX_LEN) len_16 = (uint8_t)TAPE_MAX_LEN;
    s->tape.len_16 = len_16;
    lt = (uint32_t)len_16 * TAPE_TICKS_PER_16;
    while (s->clock_phase >= (float)len_16) s->clock_phase -= (float)len_16;
    if (s->clock_phase < 0.0f) s->clock_phase = 0.0f;
    s->tape.pos_u16 = (uint16_t)(s->clock_phase * (float)TAPE_TICKS_PER_16);
    if ((uint32_t)s->tape.prev_u16 >= lt)
        s->tape.prev_u16 = s->tape.pos_u16;
    /* Release any automated param whose events now all lie beyond the shortened loop length */
    for (d = 1u; d < N_LFODEST; d++) {
        if ((s->tape.param_mask[d >> 5] & (1u << (d & 31u))) != 0u)
            tape_recompute_param_presence(s, d);
    }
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

SEQ_MINSIZE void tape_set_erase_notes(seq_t *s, arp_t *a, voice_t v[POLY], int on)
{
    tape_state_t *tp = &s->tape;
    if (s->store_kind != 1u) return;
    if (s->running) {
        uint8_t next = on ? 1u : 0u;
        int rising = (next && !tp->erase_n_on);
        tp->erase_n_on = next;
        if (!next) {
            tape_clear_fresh(tp, 1, 0);
        } else if (rising) {
            uint32_t lt = tape_loop_ticks(tp);
            tape_erase_window(s, a, v, tape_sub_mod(tp->pos_u16, 64u, lt),
                              tape_add_mod(tp->pos_u16, 64u, lt), 1, 0);
        }
    } else {
        uint16_t i = 0u, dst = 0u;
        tp->erase_n_on = 0u;
        for (i = 0u; i < tp->n_ev; i++) {
            if (tp->ev[i].type == TAPE_EV_PARAM) tp->ev[dst++] = tp->ev[i];
        }
        tp->n_ev = dst;
    }
}

SEQ_MINSIZE void tape_set_erase_params(seq_t *s, int on)
{
    tape_state_t *tp = &s->tape;
    int k;
    if (s->store_kind != 1u) return;
    if (s->running) {
        uint8_t next = on ? 1u : 0u;
        int rising = (next && !tp->erase_p_on);
        tp->erase_p_on = next;
        if (!next) {
            tape_clear_fresh(tp, 0, 1);
        } else if (rising) {
            uint32_t lt = tape_loop_ticks(tp);
            tape_erase_window(s, 0, 0, tape_sub_mod(tp->pos_u16, 64u, lt),
                              tape_add_mod(tp->pos_u16, 64u, lt), 0, 1);
        }
    } else {
        uint16_t i = 0u, dst = 0u;
        tp->erase_p_on = 0u;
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

SEQ_MINSIZE void tape_set_erase_all(seq_t *s, arp_t *a, voice_t v[POLY], int on)
{
    tape_set_erase_notes(s, a, v, on);
    tape_set_erase_params(s, on);
}

SEQ_MINSIZE void tape_ui_tick(seq_t *s)
{
    uint16_t i;
    if (s->mode != SEQ_TAPE || s->store_kind != 1u) return;
    for (i = 0u; i < s->tape.n_ev; i++) {
        uint8_t fl = s->tape.ev[i].flags;
        if ((fl & TAPE_FLAG_UI_MSK) > 0u) s->tape.ev[i].flags = (uint8_t)(fl - 1u);
    }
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
            uint16_t i = 0u, n_ons = 0u;
            /* Replace any older recorded instance of the exact same pitch overlapping pos */
            while (i < tp->n_ev) {
                if (tp->ev[i].type == TAPE_EV_NOTE_ON) {
                    if (tp->ev[i].a == (uint8_t)note && tape_note_covers_pos(tp, i, pos)) {
                        tape_delete_note_instance(s, a, v, i);
                        continue;
                    }
                    n_ons++;
                }
                i++;
            }
            /* Cap overlapping polyphony at TAPE_MAX_POLY (8): only scan if >= TAPE_MAX_POLY notes exist */
            if (n_ons >= TAPE_MAX_POLY)
                tape_enforce_poly_at(s, a, v, pos, (uint8_t)(TAPE_MAX_POLY - 1u), -1);
            tape_ev_append(s, pos, TAPE_EV_NOTE_ON, (uint8_t)note, 127u);
        }
    } else {
        phys_remove(s, note);
        if (s->running && s->store_kind == 1u) {
            tape_state_t *tp = &s->tape;
            uint32_t lt = tape_loop_ticks(tp);
            uint16_t pos = tp->pos_u16;
            int on_idx = -1;
            uint16_t i, n_ons = 0u;
            for (i = tp->n_ev; i > 0u; i--) {
                if (tp->ev[i - 1u].type == TAPE_EV_NOTE_ON) n_ons++;
                if (on_idx < 0 && tp->ev[i - 1u].a == (uint8_t)note) {
                    if (tp->ev[i - 1u].type == TAPE_EV_NOTE_ON) {
                        if (s->recording || (tp->ev[i - 1u].flags & TAPE_FLAG_LIVE) != 0u)
                            on_idx = (int)(i - 1u);
                        else
                            on_idx = -2;
                    } else if (tp->ev[i - 1u].type == TAPE_EV_NOTE_OFF) {
                        on_idx = -2;
                    }
                }
            }
            if (on_idx >= 0) {
                uint16_t on_p = tp->ev[on_idx].pos;
                tape_ev_append(s, pos, TAPE_EV_NOTE_OFF, (uint8_t)note, 0u);
                /* Only run multi-onset polyphony enforcement if > TAPE_MAX_POLY total NOTE_ONs exist! */
                if (n_ons > TAPE_MAX_POLY && pos != on_p && (uint32_t)on_p < lt) {
                    uint32_t span = tape_dist_mod(on_p, pos, lt);
                    /* Re-locate on_idx in case tape_ev_append evicted from front */
                    on_idx = -1;
                    for (i = tp->n_ev; i > 0u; i--) {
                        if (tp->ev[i - 1u].type == TAPE_EV_NOTE_ON && tp->ev[i - 1u].a == (uint8_t)note &&
                            tp->ev[i - 1u].pos == on_p) {
                            on_idx = (int)(i - 1u);
                            break;
                        }
                    }
                    i = 0u;
                    while (on_idx >= 0 && i < tp->n_ev) {
                        if (tp->ev[i].type == TAPE_EV_NOTE_ON && (int)i != on_idx &&
                            (uint32_t)tp->ev[i].pos < lt &&
                            tape_dist_mod(on_p, tp->ev[i].pos, lt) < span) {
                            uint16_t check_pos = tp->ev[i].pos;
                            uint16_t before = tp->n_ev;
                            tape_enforce_poly_at(s, a, v, check_pos, (uint8_t)TAPE_MAX_POLY, on_idx);
                            if (tp->n_ev != before) {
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

static SEQ_MINSIZE void costeria_key_event(seq_t *s, int8_t note, int on)
{
    int existing;
    if (!on || note == NOTE_NONE) return;
    existing = seq_costeria_find_blob(s, note);
    if (existing >= 0) {
        s->cs.sel_slot = (int8_t)existing;
        return;
    }
    if (!chord_has(s, note) && chord_count(s) < POLY)
        chord_add(s, note);
}

SEQ_MINSIZE void seq_midi_note(seq_t *s, arp_t *a, voice_t v[POLY], int8_t note, int on, uint32_t now_ms)
{
    if (s->mode == SEQ_COSTERIA) {
        costeria_key_event(s, note, on);
        return;
    }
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

    if (s->mode == SEQ_COSTERIA) {
        costeria_key_event(s, note, on);
        return;
    }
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
    int was_running = s->running;
    s->running = on ? 1 : 0;
    s->edit_pinned = 0;
    s->step_fired = 0u;
    seq_clear_active_locks(s);
    if (s->mode == SEQ_TAPE && s->store_kind == 1u) {
        uint32_t lt = tape_loop_ticks(&s->tape);
        if (!on && was_running) tape_close_open_notes(s);
        for (k = 0; k < N_LFODEST; k++) s->tape.param_val[k] = 0xFFu;
        s->tape.param_mask[0] = 0u;
        s->tape.param_mask[1] = 0u;
        s->tape.param_dirty = 1u;
        s->tape.erase_n_on = 0u;
        s->tape.erase_p_on = 0u;
        s->tape.last_rec_dest = LFODEST_NONE;
        {
            uint16_t j;
            for (j = 0u; j < s->tape.n_ev; j++)
                s->tape.ev[j].flags &= (uint8_t)~(TAPE_FLAG_FRESH | TAPE_FLAG_LIVE);
        }
        s->clock_phase = 0.0f;
        s->tape.pos_u16 = 0u;
        s->tape.prev_u16 = on ? (uint16_t)(lt - 1u) : 0u;
        if (!on) playing_off(s, a, v, 0);
        return;
    }
    if (on) {
        /* the first sample's tick lands on step 1 at once (it used to wait a whole step, then start on step 2) */
        s->playhead = (uint8_t)(s->length - 1);
        s->step_cycle = 0xFFFFu; /* wraps to 0 on first advance to step 0 (Pass 1) */
        s->clock_phase = 1.0f;
    } else {
        playing_off(s, a, v, 0);
        s->clock_phase = 0.0f;
        s->playhead = 0;
        s->step_cycle = 0u;
    }
}

SEQ_MINSIZE void seq_toggle_rec(seq_t *s)
{
    s->recording = (uint8_t)!s->recording;
    if (!s->recording) {
        s->edit_pinned = 0;
        if (s->store_kind == 1u) {
            if (s->running) tape_close_open_notes(s);
            tape_clear_fresh(&s->tape, 1, 1);
        }
    }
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
        /* Continuous playhead erase (skips TAPE_FLAG_FRESH|TAPE_FLAG_LIVE so newly recorded notes/params survive!) */
        if (tp->erase_n_on || tp->erase_p_on) {
            tape_erase_window(s, a, v, prev, cur, tp->erase_n_on != 0u, tp->erase_p_on != 0u);
        }
        {
            int any_live = 0;
            for (i = 0u; i < tp->n_ev; i++) {
                tape_ev_t *e = &tp->ev[i];
                if ((e->flags & TAPE_FLAG_LIVE) != 0u) { any_live = 1; continue; }
                if (!tape_in_arc(e->pos, prev, cur, lt)) continue;
                if (e->type == TAPE_EV_NOTE_ON) {
                    int8_t note = (int8_t)e->a;
                    tape_playing_add_cap(s, a, v, note);
                    if (a->mode != ARP_DISABLED) arp_held_add(a, note);
                    else voice_note_on(v, note, (float)e->b * (1.0f / 127.0f), now_ms);
                    e->flags = (uint8_t)((e->flags & TAPE_FLAG_FRESH) | 16u);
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
                    e->flags = (uint8_t)((e->flags & TAPE_FLAG_FRESH) | 16u);
                }
            }
            /* Retire TAPE_FLAG_LIVE once playhead cleanly moves past newly recorded events (so they play on next loop) */
            if (any_live) {
                for (i = 0u; i < tp->n_ev; i++) {
                    tape_ev_t *e = &tp->ev[i];
                    if ((e->flags & TAPE_FLAG_LIVE) == 0u) continue;
                    if (e->type == TAPE_EV_NOTE_ON) {
                        if (!phys_has(s, (int8_t)e->a) && tape_find_matching_off(tp, i) >= 0 &&
                            !tape_note_covers_pos(tp, i, cur) && e->pos != cur)
                            e->flags &= (uint8_t)~TAPE_FLAG_LIVE;
                    } else {
                        if (e->pos != cur && !tape_in_arc(e->pos, prev, cur, lt))
                            e->flags &= (uint8_t)~TAPE_FLAG_LIVE;
                    }
                }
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

static SEQ_MINSIZE int seq_eff_rate_idx(const seq_t *s, const mod_t *m)
{
    int pv = seq_active_lock_val(s, LFODEST_SEQ_RATE);
    int rate_i = pv >= 0 ? ((pv * (N_SEQRATE - 1) + (int)(PLOCK_VAL_MAX / 2u)) / (int)PLOCK_VAL_MAX) : (int)s->rate;
    if (m) {
        float mr = mod_at(m, LFODEST_SEQ_RATE);
        if (mr != 0.0f) {
            rate_i += (int)(mr * 4.0f + (mr >= 0.0f ? 0.5f : -0.5f));
            if (rate_i < 0) rate_i = 0;
            if (rate_i >= N_SEQRATE) rate_i = N_SEQRATE - 1;
        }
    }
    return rate_i % N_SEQRATE;
}

SEQ_MINSIZE void seq_tick_n(seq_t *s, arp_t *a, voice_t v[POLY], const patch_t *p, uint32_t now_ms, const mod_t *m, uint32_t n_samples)
{
    int rate_i;
    if (!s->running || s->mode != SEQ_STEP)
        return;

    rate_i = seq_eff_rate_idx(s, m);
    s->clock_phase += p->tempo_bpm * SEQ_RATE_INV_S[rate_i] * (float)n_samples;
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
        {
            uint8_t next_ph = (uint8_t)((s->playhead + 1) % eff_len);
            if (next_ph == 0u)
                s->step_cycle = (s->step_cycle == 0xFFFFu || s->step_cycle >= 839u) ? 0u : (uint16_t)(s->step_cycle + 1u);
            s->playhead = next_ph;
        }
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
        /* Per-step trig probability (0..100%) or Elektron A:B condition (101..135: 1:2..8:8). */
        if (st->prob == 100u) {
            fire = 1;
        } else if (st->prob > 100u && st->prob <= STEP_PROB_MAX) {
            uint8_t ca, cb;
            step_cond_ab(st->prob, &ca, &cb);
            fire = ((uint32_t)(s->step_cycle % cb) == (uint32_t)(ca - 1u)) ? 1 : 0;
        } else {
            fire = (st->prob == 0u) ? 0 : ((seq_rng_next(s) % 100u) < (uint32_t)st->prob);
        }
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

SEQ_MINSIZE void seq_tick_sample(seq_t *s, arp_t *a, voice_t v[POLY], const patch_t *p, uint32_t now_ms, const mod_t *m)
{
    seq_tick_n(s, a, v, p, now_ms, m, 1u);
}

/* ========================================================= COSTERIA === */
/* 2D bacterial-colony cellular automaton sequencer (Eden dendritic branching + perimeter lysis +
 * Brownian chemotaxis). Lives in seq_t's 1.6 KiB step union (0 B extra SRAM) and runs at -O2 with
 * tight per-blob bounding boxes, zero integer divides in inner loops, and a hard per-block mutation
 * budget (<= 2 cell mutations per 5.8 ms audio block) so audio stays crackle-free at max RATE & GROW. */
#define CS_OWN(c) ((uint8_t)((c) & 7u))
#define CS_DIR(c) ((uint8_t)(((c) >> 3) & 7u))
#define CS_AGE(c) ((uint8_t)(((c) >> 6) & 3u))
#define CS_PACK(o, d, ag) ((uint8_t)(((o) & 7u) | (((d) & 7u) << 3) | (((ag) & 3u) << 6)))

static const int8_t CS_DX[8] = {-1,  1,  0,  0, -1,  1, -1,  1};
static const int8_t CS_DY[8] = { 0,  0, -1,  1, -1, -1,  1,  1};

static inline uint32_t cs_rng_next(uint32_t *st)
{
    uint32_t x = *st ? *st : 0xC057E21Du;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *st = x;
    return x;
}

static inline float cs_rand01(uint32_t *st)
{
    return (float)(cs_rng_next(st) & 0xFFFFu) * (1.0f / 65536.0f);
}

SEQ_MINSIZE int seq_costeria_zone(float grow01)
{
    if (grow01 < 0.30f) return 0; /* SHRINK */
    if (grow01 < 0.45f) return 1; /* STAY */
    if (grow01 < 0.65f) return 2; /* ROAM */
    return 3;                     /* GROW */
}

SEQ_MINSIZE int seq_costeria_active_blobs(const seq_t *s)
{
    int i, n = 0;
    if (s->mode != SEQ_COSTERIA || s->store_kind != 2u || !s->cs.init_done) return 0;
    for (i = 0; i < POLY; i++)
        if (s->cs.blobs[i].note != NOTE_NONE && s->cs.blobs[i].n_cells > 0u) n++;
    return n;
}

SEQ_MINSIZE int seq_costeria_total_cells(const seq_t *s)
{
    int i, sum = 0;
    if (s->mode != SEQ_COSTERIA || s->store_kind != 2u || !s->cs.init_done) return 0;
    for (i = 0; i < POLY; i++)
        if (s->cs.blobs[i].note != NOTE_NONE) sum += (int)s->cs.blobs[i].n_cells;
    return sum;
}

static SEQ_MINSIZE void cs_fix_sel(costeria_work_t *cs)
{
    int i;
    if (cs->sel_slot >= 0 && cs->sel_slot < POLY &&
        cs->blobs[cs->sel_slot].note != NOTE_NONE && cs->blobs[cs->sel_slot].n_cells > 0u)
        return;
    for (i = 0; i < POLY; i++)
        if (cs->blobs[i].note != NOTE_NONE && cs->blobs[i].n_cells > 0u) { cs->sel_slot = (int8_t)i; return; }
    cs->sel_slot = -1;
}

SEQ_MINSIZE int seq_costeria_find_blob(const seq_t *s, int8_t note)
{
    int i;
    if (s->mode != SEQ_COSTERIA || s->store_kind != 2u || !s->cs.init_done || note == NOTE_NONE) return -1;
    for (i = 0; i < POLY; i++)
        if (s->cs.blobs[i].note == note && s->cs.blobs[i].n_cells > 0u)
            return i;
    return -1;
}

SEQ_MINSIZE int seq_costeria_selected_blob(const seq_t *s)
{
    int i;
    if (s->mode != SEQ_COSTERIA || s->store_kind != 2u || !s->cs.init_done) return -1;
    i = (int)s->cs.sel_slot;
    if (i >= 0 && i < POLY && s->cs.blobs[i].note != NOTE_NONE && s->cs.blobs[i].n_cells > 0u)
        return i;
    for (i = 0; i < POLY; i++)
        if (s->cs.blobs[i].note != NOTE_NONE && s->cs.blobs[i].n_cells > 0u)
            return i;
    return -1;
}

static SEQ_MINSIZE void costeria_init_work(seq_t *s)
{
    int i;
    costeria_work_t *cs = &s->cs;
    s->store_kind = 2u;
    for (i = 0; i < CS_CELLS; i++) cs->grid[i] = 0u;
    for (i = 0; i < POLY; i++) {
        cs->blobs[i].note = NOTE_NONE;
        cs->blobs[i].dest_x = s->cs_slot_dx[i];
        cs->blobs[i].dest_y = s->cs_slot_dy[i];
        cs->blobs[i].n_cells = 0u;
        cs->blobs[i].min_x = CS_W - 1; cs->blobs[i].max_x = 0u;
        cs->blobs[i].min_y = CS_H - 1; cs->blobs[i].max_y = 0u;
        cs->blobs[i].samp_flash = 0.0f;
        cs->blobs[i].act_acc = 0.0f;
        cs->blobs[i].sample_wait_s = 0.0f;
        cs->blobs[i].metab = 1.0f;
        cs->blobs[i].burst_rem = 0u;
    }
    cs->rng = s->rng ? (s->rng ^ 0xC057E21Du) : 0xC057E21Du;
    cs->sel_slot = -1;
    cs->init_done = 1u;
    cs->last_vmode = 0xFFu;
    cs->tick_rr = 0u;
    cs->vis_dirty = 1u;
}

static SEQ_MINSIZE void cs_clear_blob_cells(costeria_work_t *cs, int slot)
{
    uint8_t bid = (uint8_t)(slot + 1);
    costeria_blob_t *b = &cs->blobs[slot];
    int x, y;
    if (b->n_cells > 0u) {
        int y0 = b->min_y, y1 = b->max_y, x0 = b->min_x, x1 = b->max_x;
        if (y1 >= CS_H) y1 = CS_H - 1;
        if (x1 >= CS_W) x1 = CS_W - 1;
        for (y = y0; y <= y1; y++)
            for (x = x0; x <= x1; x++)
                if (CS_OWN(cs->grid[y * CS_W + x]) == bid) cs->grid[y * CS_W + x] = 0u;
    }
    b->n_cells = 0u;
    b->min_x = CS_W - 1; b->max_x = 0u;
    b->min_y = CS_H - 1; b->max_y = 0u;
}

static SEQ_MINSIZE __attribute__((noinline)) void cs_kill_slot_now(seq_t *s, arp_t *a, voice_t v[POLY], int slot)
{
    costeria_blob_t *b = &s->cs.blobs[slot];
    if (b->note != NOTE_NONE) {
        int8_t n = b->note;
        if (a && a->mode != ARP_DISABLED) arp_held_remove_note(a, v, n);
        else voice_note_off(v, n);
        chord_remove(s, n);
        b->note = NOTE_NONE;
    }
    b->samp_flash = 0.0f;
    b->act_acc = 0.0f;
    cs_clear_blob_cells(&s->cs, slot);
    cs_fix_sel(&s->cs);
    s->cs.vis_dirty = 1u;
}

SEQ_MINSIZE void seq_costeria_release_all(seq_t *s, arp_t *a, voice_t v[POLY])
{
    int i;
    for (i = 0; i < ARP_MAX_HELD; i++) s->chord_notes[i] = NOTE_NONE;
    if (s->store_kind == 2u && s->cs.init_done) {
        for (i = 0; i < POLY; i++) cs_kill_slot_now(s, a, v, i);
        s->cs.sel_slot = -1;
        s->cs.vis_dirty = 1u;
    }
    voice_sync_micro(0, 0, 0, 0);
    if (a && a->mode != ARP_DISABLED) arp_panic(a, v);
}

static SEQ_MINSIZE __attribute__((noinline)) void cs_bbox_add(costeria_blob_t *b, int x, int y)
{
    if ((uint8_t)x < b->min_x) b->min_x = (uint8_t)x;
    if ((uint8_t)x > b->max_x) b->max_x = (uint8_t)x;
    if ((uint8_t)y < b->min_y) b->min_y = (uint8_t)y;
    if ((uint8_t)y > b->max_y) b->max_y = (uint8_t)y;
}

static SEQ_MINSIZE __attribute__((noinline)) void cs_rand_pt(uint32_t *rng, int x0, int sx, int y0, int sy, int *ox, int *oy)
{
    uint32_t r = cs_rng_next(rng);
    *ox = x0 + (int)(((r & 0xFFFFu) * (uint32_t)sx) >> 16);
    *oy = y0 + (int)(((r >> 16) * (uint32_t)sy) >> 16);
}

/* Inline 8-neighbor inspection: returns count of neighbors owned by `bid`,
 * sets *foreign=1 if any 8-neighbor belongs to a different colony, and optionally picks a matching dir. */
static SEQ_MINSIZE __attribute__((noinline)) int cs_nb_info(const uint8_t *grid, int x, int y, uint8_t bid,
                                                            uint32_t *rng, int *pdir, int *foreign)
{
    int d, same = 0, pd = -1, fr = 0;
    for (d = 0; d < 8; d++) {
        int nx = x + (int)CS_DX[d], ny = y + (int)CS_DY[d];
        if ((unsigned)nx < (unsigned)CS_W && (unsigned)ny < (unsigned)CS_H) {
            uint8_t o = CS_OWN(grid[ny * CS_W + nx]);
            if (o == bid) {
                same++;
                if (pdir && (pd < 0 || (cs_rng_next(rng) & 3u) == 0u)) pd = d;
            } else if (o != 0u) {
                fr = 1;
            }
        }
    }
    if (pdir) *pdir = pd;
    if (foreign) *foreign = fr;
    return same;
}

static SEQ_MINSIZE int cs_can_occupy(const uint8_t *grid, int x, int y, uint8_t bid)
{
    int fr = 0;
    if ((unsigned)x >= (unsigned)CS_W || (unsigned)y >= (unsigned)CS_H || grid[y * CS_W + x] != 0u) return 0;
    cs_nb_info(grid, x, y, bid, 0, 0, &fr);
    return !fr;
}

/* Grow 1 dendritic Eden cell via O(1) bounded integer-only probes (<= 14 probes + 24 fallback, 0 floats/divides). */
static SEQ_MINSIZE __attribute__((noinline)) int cs_grow_one(costeria_work_t *cs, int slot, int bias, int dx, int dy)
{
    static const uint8_t GW[4] = {0u, 9u, 7u, 3u};
    uint8_t bid = (uint8_t)(slot + 1);
    costeria_blob_t *b = &cs->blobs[slot];
    int x0, x1, y0, y1, sx, sy, t, x, y, best_x = -1, best_y = -1, best_pdir = 0;
    uint32_t best_score = 0u;
    if (b->n_cells == 0u || b->n_cells >= CS_MAX_BLOB_CELLS) return 0;

    x0 = (int)b->min_x - 1; if (x0 < 0) x0 = 0;
    x1 = (int)b->max_x + 1; if (x1 >= CS_W) x1 = CS_W - 1;
    y0 = (int)b->min_y - 1; if (y0 < 0) y0 = 0;
    y1 = (int)b->max_y + 1; if (y1 >= CS_H) y1 = CS_H - 1;
    sx = x1 - x0 + 1;
    sy = y1 - y0 + 1;

    for (t = 0; t < 14; t++) {
        int pdir = -1, foreign = 0, same_n;
        uint32_t w, score;
        cs_rand_pt(&cs->rng, x0, sx, y0, sy, &x, &y);
        if (cs->grid[y * CS_W + x] != 0u) continue;
        same_n = cs_nb_info(cs->grid, x, y, bid, &cs->rng, &pdir, &foreign);
        if (foreign || same_n == 0) continue;
        w = (same_n <= 3) ? (uint32_t)GW[same_n] : (b->n_cells < 12u ? 1u : 0u);
        if (w == 0u) continue;
        if (bias) {
            int dot = -(int)CS_DX[pdir] * dx - (int)CS_DY[pdir] * dy;
            w = dot > 4 ? w * 5u : (dot > -2 ? w * 2u : 1u);
        }
        score = ((cs_rng_next(&cs->rng) & 0xFFFFu) + 1u) * w;
        if (score > best_score) { best_score = score; best_x = x; best_y = y; best_pdir = pdir; }
    }
    if (best_x < 0) {
        cs_rand_pt(&cs->rng, x0, sx, y0, sy, &x, &y);
        for (t = 0; t < 24; t++) {
            int pdir = -1, foreign = 0, same_n;
            if (cs->grid[y * CS_W + x] == 0u) {
                same_n = cs_nb_info(cs->grid, x, y, bid, &cs->rng, &pdir, &foreign);
                if (!foreign && same_n > 0 && (same_n <= 3 || b->n_cells < 12u)) {
                    best_x = x; best_y = y; best_pdir = pdir; break;
                }
            }
            if (++x > x1) { x = x0; if (++y > y1) y = y0; }
        }
    }
    if (best_x < 0) return 0;
    cs->grid[best_y * CS_W + best_x] = CS_PACK(bid, (uint8_t)best_pdir, 0u);
    cs_bbox_add(b, best_x, best_y);
    {
        int px = best_x + (int)CS_DX[best_pdir], py = best_y + (int)CS_DY[best_pdir];
        if ((unsigned)px < (unsigned)CS_W && (unsigned)py < (unsigned)CS_H) {
            uint8_t pc = cs->grid[py * CS_W + px];
            if (CS_OWN(pc) == bid && CS_AGE(pc) < 3u)
                cs->grid[py * CS_W + px] = CS_PACK(bid, CS_DIR(pc), (uint8_t)(CS_AGE(pc) + 1u));
        }
    }
    b->n_cells++;
    cs->vis_dirty = 1u;
    return 1;
}

/* Lyse 1 perimeter cell via O(1) bounded integer-only probes (<= 14 probes + O(1) samp hit + tight bbox fallback). */
static SEQ_MINSIZE __attribute__((noinline)) int cs_shrink_one(seq_t *s, arp_t *a, voice_t v[POLY], int slot, int bias, int dx, int dy)
{
    static const uint8_t SW[4] = {14u, 14u, 5u, 2u};
    costeria_work_t *cs = &s->cs;
    uint8_t bid = (uint8_t)(slot + 1);
    costeria_blob_t *b = &cs->blobs[slot];
    int x0 = b->min_x, x1 = b->max_x, y0 = b->min_y, y1 = b->max_y;
    int sx, sy, t, x, y, best_x = -1, best_y = -1;
    int cx2 = x0 + x1, cy2 = y0 + y1;
    uint32_t best_score = 0u;

    if (b->n_cells == 0u) return 1;
    sx = x1 - x0 + 1; if (sx < 1) sx = 1;
    sy = y1 - y0 + 1; if (sy < 1) sy = 1;

    for (t = 0; t < 14; t++) {
        int px, py, same_n;
        uint32_t w, score;
        cs_rand_pt(&cs->rng, x0, sx, y0, sy, &px, &py);
        if (CS_OWN(cs->grid[py * CS_W + px]) != bid) continue;
        same_n = cs_nb_info(cs->grid, px, py, bid, 0, 0, 0);
        w = (same_n <= 3) ? (uint32_t)SW[same_n] : 1u;
        if (bias) {
            int dot = (2 * px - cx2) * dx + (2 * py - cy2) * dy;
            w = dot > 16 ? w * 6u : (dot > -16 ? w * 2u : 1u);
        }
        score = ((cs_rng_next(&cs->rng) & 0xFFFFu) + 1u) * w;
        if (score > best_score) { best_score = score; best_x = px; best_y = py; }
    }
    if (best_x < 0 && b->samp_x < CS_W && b->samp_y < CS_H &&
        CS_OWN(cs->grid[(int)b->samp_y * CS_W + (int)b->samp_x]) == bid) {
        best_x = (int)b->samp_x; best_y = (int)b->samp_y;
    }
    if (best_x < 0) {
        /* Sparse fallback: find first live cell & re-tighten bbox so future probes stay dense. */
        b->min_x = CS_W - 1; b->max_x = 0u; b->min_y = CS_H - 1; b->max_y = 0u;
        for (y = y0; y <= y1; y++) {
            int row = y * CS_W;
            for (x = x0; x <= x1; x++) {
                if (CS_OWN(cs->grid[row + x]) == bid) {
                    if (best_x < 0) { best_x = x; best_y = y; }
                    else cs_bbox_add(b, x, y);
                }
            }
        }
    }
    if (best_x < 0) b->n_cells = 0u;
    else { cs->grid[best_y * CS_W + best_x] = 0u; b->n_cells--; }
    cs->vis_dirty = 1u;
    if (b->n_cells == 0u) {
        int8_t dead = b->note;
        if (dead != NOTE_NONE) {
            if (a && a->mode != ARP_DISABLED) arp_held_remove_note(a, v, dead);
            else voice_note_off(v, dead);
            chord_remove(s, dead);
        }
        b->note = NOTE_NONE; b->samp_flash = 0.0f; b->act_acc = 0.0f;
        cs_clear_blob_cells(cs, slot);
        cs_fix_sel(cs);
        return 1;
    }
    return 0;
}

/* Exact uniform O(1) rejection sampling inside blob's bounding box (zero divides; <= 12 probes + 32 fallback). */
static SEQ_MINSIZE __attribute__((noinline)) void cs_sample_blob(costeria_work_t *cs, int slot)
{
    uint8_t bid = (uint8_t)(slot + 1);
    costeria_blob_t *b = &cs->blobs[slot];
    int x0 = b->min_x, x1 = b->max_x, y0 = b->min_y, y1 = b->max_y;
    int sx, sy, t, x, y, pick_x = (int)b->samp_x, pick_y = (int)b->samp_y, found = 0;
    if (b->n_cells == 0u || x0 > x1 || y0 > y1) return;
    sx = x1 - x0 + 1;
    sy = y1 - y0 + 1;
    for (t = 0; t < 12; t++) {
        cs_rand_pt(&cs->rng, x0, sx, y0, sy, &x, &y);
        if (CS_OWN(cs->grid[y * CS_W + x]) == bid) {
            pick_x = x; pick_y = y; found = 1; break;
        }
    }
    if (!found) {
        cs_rand_pt(&cs->rng, x0, sx, y0, sy, &x, &y);
        for (t = 0; t < 32; t++) {
            if (CS_OWN(cs->grid[y * CS_W + x]) == bid) {
                pick_x = x; pick_y = y; found = 1; break;
            }
            if (++x > x1) { x = x0; if (++y > y1) y = y0; }
        }
    }
    if (found) {
        b->samp_x = (uint8_t)pick_x; b->samp_y = (uint8_t)pick_y;
        b->tgt_x = ((float)pick_x + cs_rand01(&cs->rng)) * (1.0f / (float)CS_W);
        b->tgt_y = ((float)pick_y + cs_rand01(&cs->rng)) * (1.0f / (float)CS_H);
        b->samp_flash = 1.0f;
        cs->vis_dirty = 1u;
    }
}

/* Organic Cox/Poisson + bacterial run-and-tumble burst inter-sample interval (seconds).
 * Preserves bit 7 of b->burst_rem (used as ROAM grow/shrink alternation toggle). */
static SEQ_MINSIZE __attribute__((noinline)) float cs_next_wait(costeria_work_t *cs, costeria_blob_t *b, float eff_rate)
{
    uint8_t rbit = (uint8_t)(b->burst_rem & 0x80u);
    uint8_t brem = (uint8_t)(b->burst_rem & 0x7Fu);
    float mean_s;
    b->metab = fm_clampf(b->metab + (cs_rand01(&cs->rng) - 0.5f) * 0.36f, 0.45f, 1.75f);
    mean_s = 1.0f / (0.30f * fm_exp2f(eff_rate * 5.2f) * b->metab);
    if (brem > 0u) {
        b->burst_rem = (uint8_t)(rbit | (brem - 1u));
        return mean_s * (0.14f + 0.18f * cs_rand01(&cs->rng));
    }
    {
        float u = 0.025f + 0.975f * cs_rand01(&cs->rng);
        float exp_mul = fm_clampf(-fm_log2f(u) * 0.693147f, 0.18f, 3.6f);
        if ((cs_rng_next(&cs->rng) & 3u) == 0u)
            b->burst_rem = (uint8_t)(rbit | (uint8_t)(1u + (cs_rng_next(&cs->rng) & 1u)));
        return mean_s * exp_mul;
    }
}

static SEQ_MINSIZE __attribute__((noinline)) void cs_seed_blob(seq_t *s, arp_t *a, voice_t v[POLY], int slot, int8_t note, uint32_t now_ms)
{
    costeria_work_t *cs = &s->cs;
    costeria_blob_t *b = &cs->blobs[slot];
    uint8_t bid = (uint8_t)(slot + 1);
    int sy, sx = -1, t, x, y;

    cs_clear_blob_cells(cs, slot);
    sy = ((int)note - 36) * (CS_H - 4) / 48 + 2;
    if (sy < 2) sy = 2;
    if (sy > CS_H - 3) sy = CS_H - 3;

    for (t = 0; t < 24; t++) {
        int cand_x, cand_y;
        cs_rand_pt(&cs->rng, 3, CS_W - 6, t >= 12 ? sy - 2 : sy, t >= 12 ? 5 : 1, &cand_x, &cand_y);
        if (cand_y < 2) cand_y = 2;
        if (cand_y > CS_H - 3) cand_y = CS_H - 3;
        if (cs_can_occupy(cs->grid, cand_x, cand_y, bid)) { sx = cand_x; sy = cand_y; break; }
    }
    if (sx < 0) {
        for (y = 2; y < CS_H - 2 && sx < 0; y += 2)
            for (x = 2; x < CS_W - 2; x += 2)
                if (cs_can_occupy(cs->grid, x, y, bid)) { sx = x; sy = y; break; }
    }
    if (sx < 0) { sx = CS_W / 2; sy = CS_H / 2; }

    b->note = note;
    b->dest_x = s->cs_slot_dx[slot];
    b->dest_y = s->cs_slot_dy[slot];
    b->seed_x = b->samp_x = b->min_x = b->max_x = (uint8_t)sx;
    b->seed_y = b->samp_y = b->min_y = b->max_y = (uint8_t)sy;
    b->drift_ang = cs_rand01(&cs->rng) * 6.2831853f;
    b->cur_x = b->tgt_x = ((float)sx + 0.5f) * (1.0f / (float)CS_W);
    b->cur_y = b->tgt_y = ((float)sy + 0.5f) * (1.0f / (float)CS_H);
    b->samp_flash = 1.0f; b->act_acc = 0.0f;
    b->rate = s->cs_rate; b->grow = s->cs_grow; b->slew = s->cs_slew; b->depth = s->cs_depth;
    b->metab = 0.75f + 0.50f * cs_rand01(&cs->rng);
    b->burst_rem = 0u;
    b->sample_wait_s = cs_next_wait(cs, b, b->rate) * 0.45f;

    cs->grid[sy * CS_W + sx] = CS_PACK(bid, 0u, 2u);
    b->n_cells = 1u;
    /* Plant up to 3 direct neighbors in O(1) so new blobs appear immediately without a bbox scan. */
    {
        uint32_t d0 = cs_rng_next(&cs->rng) & 7u;
        for (t = 0; t < 8 && b->n_cells < 4u; t++) {
            int d = (int)((d0 + (uint32_t)t) & 7u);
            int nx = sx + (int)CS_DX[d], ny = sy + (int)CS_DY[d];
            if (cs_can_occupy(cs->grid, nx, ny, bid)) {
                int rev = (d < 4) ? (d ^ 1) : (d ^ 3);
                cs->grid[ny * CS_W + nx] = CS_PACK(bid, (uint8_t)rev, 0u);
                cs_bbox_add(b, nx, ny);
                b->n_cells++;
            }
        }
    }
    cs->sel_slot = (int8_t)slot;
    cs->vis_dirty = 1u;
    if (a && a->mode != ARP_DISABLED) arp_held_add(a, note);
    else voice_note_on(v, note, 1.0f, now_ms);
}

SEQ_MINSIZE void seq_costeria_tick(seq_t *s, arp_t *a, voice_t v[POLY], const patch_t *p, uint32_t now_ms, const mod_t *mod, uint32_t n_samples)
{
    static const int8_t COS16[16] = {
        16, 15, 11, 6, 0, -6, -11, -15, -16, -15, -11, -6, 0, 6, 11, 15
    };
    costeria_work_t *cs = &s->cs;
    int max_blobs = (p->voice_mode == VMODE_POLY) ? voice_cur_poly_cap() : 1;
    float dt = (float)n_samples * (1.0f / 44100.0f);
    float m_rate = mod ? mod_at(mod, LFODEST_SEQ_RATE) : 0.0f;
    int8_t micro_notes[POLY];
    float micro_st[POLY];
    int micro_n = 0;
    int i, j, mut_budget = 1, start_slot;

    if (s->mode != SEQ_COSTERIA) return;
    if (s->store_kind != 2u || !cs->init_done) costeria_init_work(s);
    if (max_blobs < 1) max_blobs = 1;
    if (max_blobs > POLY) max_blobs = POLY;

    if (cs->last_vmode != p->voice_mode) {
        if (cs->last_vmode != 0xFFu)
            for (i = 0; i < POLY; i++) cs_kill_slot_now(s, a, v, i);
        cs->last_vmode = p->voice_mode;
    }
    for (i = max_blobs; i < POLY; i++) {
        if (cs->blobs[i].note != NOTE_NONE || cs->blobs[i].n_cells > 0u)
            cs_kill_slot_now(s, a, v, i);
    }

    /* Seed newly pressed notes into free slots only; once max_blobs are active, extra notes fail cleanly. */
    for (i = 0; i < ARP_MAX_HELD; i++) {
        int8_t hn = s->chord_notes[i];
        int found = -1, free_s = -1;
        if (hn == NOTE_NONE) continue;
        for (j = 0; j < max_blobs; j++) {
            if (cs->blobs[j].note == hn && cs->blobs[j].n_cells > 0u) { found = j; break; }
            if ((cs->blobs[j].note == NOTE_NONE || cs->blobs[j].n_cells == 0u) && free_s < 0) free_s = j;
        }
        if (found >= 0) continue;
        if (free_s >= 0) cs_seed_blob(s, a, v, free_s, hn, now_ms);
        else s->chord_notes[i] = NOTE_NONE; /* all slots full: reject new note until an old blob shrinks to death */
    }

    start_slot = (int)(cs->tick_rr & 3u);
    cs->tick_rr = (uint8_t)((start_slot + 1) & 3);

    for (j = 0; j < POLY; j++) {
        int slot = (start_slot + j) & 3;
        costeria_blob_t *b = &cs->blobs[slot];
        float er, eg, es, dcx, dcy;
        int zone;
        if (b->note == NOTE_NONE || b->n_cells == 0u) continue;
        if (b->samp_flash > 0.0f) {
            b->samp_flash -= dt * 3.5f;
            if (b->samp_flash < 0.0f) b->samp_flash = 0.0f;
            cs->vis_dirty = 1u;
        }

        er = fm_clampf(b->rate + m_rate, 0.0f, 1.0f);
        eg = b->grow;
        es = b->slew;
        zone = seq_costeria_zone(eg);

        if (zone == 1) {
            b->act_acc = 0.0f;
        } else {
            float bio_base = 1.6f * fm_exp2f(er * 4.2f);
            float rate;
            if (zone == 0) rate = bio_base * (0.15f + 4.5f * (0.30f - eg));
            else if (zone == 2) rate = bio_base * (0.40f + 11.5f * (eg - 0.45f)); /* 2x cadence: alternates 1 grow / 1 shrink */
            else rate = bio_base * (0.15f + 4.14f * (eg - 0.65f));
            /* Organic jitter on cell-division cadence so buds sprout in natural irregular spurts. */
            b->act_acc += rate * (0.65f + 0.70f * cs_rand01(&cs->rng)) * dt;
            if (b->act_acc > 2.0f) b->act_acc = 2.0f;
            if (b->act_acc >= 1.0f && mut_budget > 0) {
                b->act_acc -= 1.0f;
                mut_budget--;
                if (zone == 0) {
                    cs_shrink_one(s, a, v, slot, 0, 0, 0);
                } else if (zone == 2) {
                    int do_grow = ((b->burst_rem & 0x80u) == 0u);
                    int ai, dx, dy;
                    if (do_grow) b->drift_ang += (cs_rand01(&cs->rng) - 0.5f) * 1.15f;
                    ai = (int)(b->drift_ang * 2.546479f) & 15;
                    dx = (int)COS16[ai]; dy = (int)COS16[(ai + 12) & 15];
                    if (do_grow) {
                        if (cs_grow_one(cs, slot, 1, dx, dy)) {
                            if (b->n_cells > 3u) b->burst_rem |= 0x80u;
                        } else {
                            b->drift_ang += 1.57f + (cs_rand01(&cs->rng) - 0.5f) * 1.2f;
                        }
                    } else {
                        b->burst_rem &= 0x7Fu;
                        if (b->n_cells > 3u) cs_shrink_one(s, a, v, slot, 1, -dx, -dy);
                    }
                } else {
                    cs_grow_one(cs, slot, 0, 0, 0);
                }
            }
        }
        if (b->note == NOTE_NONE || b->n_cells == 0u) continue;

        /* Per-blob independent Cox/Poisson + run-and-tumble spatial sampling. */
        b->sample_wait_s -= dt;
        if (b->sample_wait_s <= 0.0f) {
            cs_sample_blob(cs, slot);
            b->sample_wait_s = cs_next_wait(cs, b, er);
        }

        dcx = b->tgt_x - b->cur_x;
        dcy = b->tgt_y - b->cur_y;
        if (fm_fabsf(dcx) > 1e-4f || fm_fabsf(dcy) > 1e-4f) {
            float slew_tau = 0.020f * fm_exp2f(es * 7.0f);
            float slew_a = dt / (slew_tau + dt);
            float ox = b->cur_x, oy = b->cur_y;
            b->cur_x += dcx * slew_a;
            b->cur_y += dcy * slew_a;
            if (fm_fabsf(b->cur_x - ox) > 0.0015f || fm_fabsf(b->cur_y - oy) > 0.0015f)
                cs->vis_dirty = 1u;
        } else {
            b->cur_x = b->tgt_x;
            b->cur_y = b->tgt_y;
        }
        if (b->dest_y == LFODEST_NONE && micro_n < POLY) {
            float dy_cells = b->cur_y * (float)CS_H - ((float)b->seed_y + 0.5f);
            micro_notes[micro_n] = b->note;
            micro_st[micro_n] = dy_cells * 1.5f;
            micro_n++;
        }
    }
    voice_sync_micro(v, micro_notes, micro_st, micro_n);
    cs_fix_sel(cs);
}

