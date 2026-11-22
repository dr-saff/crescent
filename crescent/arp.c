/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 the Crescent project */
#include "arp.h"
#include "fastmath.h"

/* Quarter-note fractions for ARP's K1 (time subdivision): 1/4, 1/8, 1/16, 1/8 triplet. */
static const float SUBDIV_QN[N_ARPSUBDIV] = {1.0f, 0.5f, 0.25f, 1.0f / 3.0f};

void arp_init(arp_t *a)
{
    int i;
    a->mode = ARP_DISABLED;
    a->direction = ARPDIR_UP;
    a->subdiv = 2; /* 1/16 */
    a->octaves = 1;
    a->gate_len = 0.6f;
    a->hold = 0;
    a->tm_length = 8;
    tm_init(&a->tm, 1);
    for (i = 0; i < POLY; i++) a->held[i] = NOTE_NONE;
    a->held_n = 0;
    a->step_idx = 0;
    a->sounding_note = NOTE_NONE;
    a->clock_phase = 0.0f;
    a->gate_open = 0;
}

static void held_add(arp_t *a, int8_t note)
{
    int i;
    for (i = 0; i < POLY; i++)
        if (a->held[i] == note) return; /* already held */
    for (i = 0; i < POLY; i++)
        if (a->held[i] == NOTE_NONE) { a->held[i] = note; a->held_n++; return; }
}

static void held_remove(arp_t *a, int8_t note)
{
    int i;
    for (i = 0; i < POLY; i++)
        if (a->held[i] == note) { a->held[i] = NOTE_NONE; if (a->held_n) a->held_n--; return; }
}

/* held[], compacted and sorted ascending, into out[]; returns the count. */
static int held_sorted(const arp_t *a, int8_t out[POLY])
{
    int i, j, n = 0;
    for (i = 0; i < POLY; i++)
        if (a->held[i] != NOTE_NONE) out[n++] = a->held[i];
    for (i = 1; i < n; i++) {
        int8_t key = out[i];
        j = i - 1;
        while (j >= 0 && out[j] > key) { out[j + 1] = out[j]; j--; }
        out[j + 1] = key;
    }
    return n;
}

void arp_note_in(arp_t *a, voice_t v[POLY], int8_t note, int on, uint32_t now_ms)
{
    if (a->mode == ARP_DISABLED) {
        if (on) voice_note_on(v, note, 1.0f, now_ms);
        else voice_note_off(v, note);
        return;
    }
    if (on) held_add(a, note);
    else if (!a->hold) held_remove(a, note);
    /* with hold on, a release doesn't shrink the held set: it keeps arpeggiating until a fresh press, which
     * replaces the latched set (the first new press after every key is up starts a new one). */
    if (on && a->hold && a->held_n == 1) {
        /* this is the first key of a fresh press after a fully-released hold: drop whatever was latched before */
        int i;
        for (i = 0; i < POLY; i++)
            if (a->held[i] != NOTE_NONE && a->held[i] != note) { a->held[i] = NOTE_NONE; a->held_n--; }
        held_add(a, note);
    }
}

void arp_panic(arp_t *a, voice_t v[POLY])
{
    int i;
    if (a->sounding_note != NOTE_NONE) { voice_note_off(v, a->sounding_note); a->sounding_note = NOTE_NONE; }
    for (i = 0; i < POLY; i++) a->held[i] = NOTE_NONE;
    a->held_n = 0;
    a->gate_open = 0;
    a->clock_phase = 0.0f;
}

static int8_t pick_arp_note(arp_t *a, const int8_t sorted[], int n)
{
    int idx;
    if (n == 0) return NOTE_NONE;
    switch (a->direction) {
    case ARPDIR_DOWN: idx = n - 1 - (int)(a->step_idx % (uint8_t)n); break;
    case ARPDIR_RANDOM: idx = (int)(tm__xorshift32(&a->tm.rng_state) % (uint32_t)n); break;
    case ARPDIR_ASPLAYED: /* fall through: without separate press-order bookkeeping, as-played reads as up */
    case ARPDIR_UP:
    default: idx = (int)(a->step_idx % (uint8_t)n); break;
    }
    a->step_idx++;
    return (int8_t)(sorted[idx] + 12 * (int)(a->step_idx / (uint8_t)n % (unsigned)a->octaves));
}

void arp_tick_sample(arp_t *a, voice_t v[POLY], const patch_t *p, uint32_t now_ms)
{
    float samples_per_tick;
    if (a->mode == ARP_DISABLED)
        return;
    samples_per_tick = SUBDIV_QN[a->subdiv] * 60.0f / p->tempo_bpm * 44100.0f;
    if (samples_per_tick < 1.0f) samples_per_tick = 1.0f;

    if (a->gate_open && a->clock_phase >= a->gate_len) {
        if (a->sounding_note != NOTE_NONE) { voice_note_off(v, a->sounding_note); a->sounding_note = NOTE_NONE; }
        a->gate_open = 0;
    }

    a->clock_phase += 1.0f / samples_per_tick;
    if (a->clock_phase >= 1.0f) {
        a->clock_phase -= 1.0f;
        if (a->sounding_note != NOTE_NONE) { voice_note_off(v, a->sounding_note); a->sounding_note = NOTE_NONE; a->gate_open = 0; }

        if (a->mode == ARP_ARPEGGIATE) {
            int8_t sorted[POLY];
            int n = held_sorted(a, sorted);
            int8_t note = pick_arp_note(a, sorted, n);
            if (note != NOTE_NONE) {
                voice_note_on(v, note, 1.0f, now_ms);
                a->sounding_note = note;
                a->gate_open = 1;
            }
        } else if (a->mode == ARP_TURING) {
            int8_t sorted[POLY];
            int n = held_sorted(a, sorted);
            tm_set_length(&a->tm, a->tm_length);
            tm_clock(&a->tm);
            if (n > 0 && tm_gate(&a->tm)) {
                uint8_t degree = tm_degree(&a->tm, (uint8_t)n);
                voice_note_on(v, sorted[degree], 1.0f, now_ms);
                a->sounding_note = sorted[degree];
                a->gate_open = 1;
            }
        }
    }
}
