/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 the Crescent project */
/* SEQ: KEYS mode plays the keyboard (with an optional held-chord latch); STEP mode is a simple step sequencer,
 * clocked sample-accurately off the shared tempo. Both feed note events into ARP (arp.h), which either passes
 * them straight through to the voice engine or arpeggiates/generates from them -- see arp.h. */
#pragma once
#include "state.h"
#include "arp.h"

void seq_init(seq_t *s);

/* A physical key edge, press and release. KEYS mode uses s->hold_mode (OFF / NOTE / CHORD). STEP mode:
 *   - REC OFF: uses NOTE hold while stopped (K1 STEP switches held notes to the newly selected step); while
 *     running, live keys toggle into the current step's live pool without altering stored steps.
 *   - REC ON:  edits seq_target_step(s) (the currently playing step, or K1's pinned edit_step even while
 *     PLAY is running) -- unlit notes are added to the step (and arp input if active), lit notes are removed. */
void seq_key_event(seq_t *s, arp_t *a, voice_t v[POLY], int8_t note, int on, uint32_t phys_keys, int can_edit_step, uint32_t now_ms);
/* External MIDI note edge: routed through the same unified hold layer as live KEYS playing. */
void seq_midi_note(seq_t *s, arp_t *a, voice_t v[POLY], int8_t note, int on, uint32_t now_ms);

void seq_set_mode(seq_t *s, uint8_t mode);
void seq_set_hold_mode(seq_t *s, arp_t *a, voice_t v[POLY], uint8_t mode, uint32_t now_ms);
void seq_hold_step(seq_t *s, arp_t *a, voice_t v[POLY], uint32_t now_ms);
void seq_sync_arp_mode(seq_t *s, arp_t *a, voice_t v[POLY], uint8_t next_mode, uint32_t now_ms);
void seq_set_length(seq_t *s, uint8_t length);     /* STEP: 2..64 */
void seq_set_edit_step(seq_t *s, int delta);       /* STEP: K1 turned (pins edit_step if running) */
uint8_t seq_target_step(const seq_t *s);           /* STEP: active edit target (playhead unless stopped or K1-pinned) */
void seq_play(seq_t *s, arp_t *a, voice_t v[POLY], int on);
void seq_toggle_rec(seq_t *s);
void seq_chord_release(seq_t *s, arp_t *a, voice_t v[POLY], uint32_t now_ms);
void seq_chord_drop_note(seq_t *s, int8_t note);
int seq_has_notes(const seq_t *s);
void seq_clear_pattern(seq_t *s);

/* Per-step absolute parameter locks (Elektron-style P-Locks). */
int step_lock_find(const step_t *st, uint8_t dest);
int step_lock_count(const step_t *st);
int step_lock_set(step_t *st, uint8_t dest, uint8_t val);
int step_lock_clear(step_t *st, uint8_t dest);
void step_locks_clear_all(step_t *st);
void seq_latch_step_locks(seq_t *s, uint8_t step_idx);
void seq_clear_active_locks(seq_t *s);
int seq_active_lock_val(const seq_t *s, uint8_t dest);

/* TAPE: live unquantized loop recorder helpers (mode == SEQ_TAPE). */
void tape_init_storage(seq_t *s);
void tape_set_length(seq_t *s, uint8_t len_16);
void tape_record_param(seq_t *s, uint8_t dest, uint8_t val);
void tape_set_erase_notes(seq_t *s, arp_t *a, voice_t v[POLY], int on);
void tape_set_erase_params(seq_t *s, int on);
void tape_set_erase_all(seq_t *s, arp_t *a, voice_t v[POLY], int on);
void tape_ui_tick(seq_t *s);
void tape_tick_block(seq_t *s, arp_t *a, voice_t v[POLY], const patch_t *p, uint32_t now_ms, uint32_t n_samples);
int  tape_has_active_params(const seq_t *s);
void tape_count_events(const seq_t *s, int *out_notes, int *out_params);

/* COSTER'S DREAM: 2D bacterial-colony cellular automaton sequencer (mode == SEQ_COSTER). */
int  seq_coster_zone(float grow01); /* 0=SHRINK, 1=STAY, 2=ROAM, 3=GROW */
int  seq_coster_active_blobs(const seq_t *s);
int  seq_coster_total_cells(const seq_t *s);
int  seq_coster_find_blob(const seq_t *s, int8_t note); /* slot 0..POLY-1 of living blob, or -1 */
int  seq_coster_selected_blob(const seq_t *s); /* currently selected living slot 0..POLY-1, or -1 */
void seq_coster_release_all(seq_t *s, arp_t *a, voice_t v[POLY]);
void seq_coster_tick(seq_t *s, arp_t *a, voice_t v[POLY], const patch_t *p, uint32_t now_ms, const mod_t *m, uint32_t n_samples);

/* Advances the STEP playhead by n_samples (or 1 sample); seq_try_advance_block fast-forwards quiet blocks. */
extern const float SEQ_RATE_QN[N_SEQRATE];
extern const char *const SEQ_RATE_NAMES[N_SEQRATE];
int step_first(const step_t *st);
int seq_try_advance_block(seq_t *s, const patch_t *p, const mod_t *m, uint32_t n_samples);
void seq_tick_n(seq_t *s, arp_t *a, voice_t v[POLY], const patch_t *p, uint32_t now_ms, const mod_t *m, uint32_t n_samples);
void seq_tick_sample(seq_t *s, arp_t *a, voice_t v[POLY], const patch_t *p, uint32_t now_ms, const mod_t *m);
