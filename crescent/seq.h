/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 the Crescent project */
/* SEQ: KEYS mode plays the keyboard (with an optional held-chord latch); STEP mode is a simple step sequencer,
 * clocked sample-accurately off the shared tempo. Both feed note events into ARP (arp.h), which either passes
 * them straight through to the voice engine or arpeggiates/generates from them -- see arp.h. */
#pragma once
#include "state.h"
#include "arp.h"

void seq_init(seq_t *s);

/* A physical or MIDI key edge, press and release. KEYS mode: played live (through a, straight through or
 * chord-held per s->chord_hold). STEP mode:
 *   - REC OFF: never alters steps. While running, playing keys adds them to the arp input for the current
 *     step only (returning to the step later plays only its stored notes); while stopped, plays live.
 *   - REC ON:  edits seq_target_step(s) (the currently playing step, or K1's pinned edit_step even while
 *     PLAY is running) -- unlit notes are added to the step (and arp input if active), lit notes are removed
 *     from the step (and from the arp input). */
void seq_key_event(seq_t *s, arp_t *a, voice_t v[POLY], int8_t note, int on, uint32_t phys_keys, int can_edit_step, uint32_t now_ms);

void seq_set_mode(seq_t *s, uint8_t mode);
void seq_set_length(seq_t *s, uint8_t length);     /* STEP: 2..16 */
void seq_set_edit_step(seq_t *s, int delta);       /* STEP: K1 turned (pins edit_step if running) */
uint8_t seq_target_step(const seq_t *s);           /* STEP: active edit target (playhead unless stopped or K1-pinned) */
void seq_play(seq_t *s, arp_t *a, voice_t v[POLY], int on);
void seq_toggle_rec(seq_t *s);
void seq_chord_release(seq_t *s, arp_t *a, voice_t v[POLY], uint32_t now_ms);
int seq_has_notes(const seq_t *s);

/* Advances the STEP playhead by one sample (a no-op unless running). Call once per sample, every sample. */
extern const float SEQ_RATE_QN[N_SEQRATE];
extern const char *const SEQ_RATE_NAMES[N_SEQRATE];
int step_first(const step_t *st);
void seq_tick_sample(seq_t *s, arp_t *a, voice_t v[POLY], const patch_t *p, uint32_t now_ms, const mod_t *m);
