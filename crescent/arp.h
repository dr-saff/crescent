/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 the Crescent project */
/* ARP: sits between SEQ's note output and the voice engine. DISABLED passes notes straight through. ARP
 * arpeggiates the current held-note set (up/down/as-played/random) at a selectable subdivision. TURING plays a
 * Turing-Machine-style generative sequence (lib/turing_machine.h) that indexes into the held-note set as its
 * pitch pool, at the same subdivision clock. MARBLES plays a mono Marbles-style Cluster-gate + Beta-pitch
 * sequencer (lib/marbles_seq.h) across up to +-2 octaves of the held-note set. */
#pragma once
#include "state.h"
#include "voice.h"

void arp_init(arp_t *a);

/* Switch ARP sub-mode cleanly: releases any currently sounding arp/Raintree note and syncs held[] to phys[]
 * when entering a non-holding mode so stale latched notes never bleed across modes. */
void arp_set_mode(arp_t *a, voice_t v[POLY], uint8_t mode);

/* Toggle smart hold in ARP_ARPEGGIATE; turning it off immediately drops any notes no longer physically down. */
void arp_hold_set(arp_t *a, uint8_t on);
int arp_is_holding(const arp_t *a);

/* A note from SEQ/MIDI turned on/off: arp_note_key is for live keyboard/MIDI input (hitting an already-selected
 * note while holding another note deselects it); arp_note_in is for programmatic step playback (always replaces). */
void arp_note_in(arp_t *a, voice_t v[POLY], int8_t note, int on, uint32_t now_ms);
void arp_note_key(arp_t *a, voice_t v[POLY], int8_t note, int on, uint32_t now_ms);
void arp_held_add(arp_t *a, int8_t note);
void arp_held_remove(arp_t *a, int8_t note);
void arp_held_remove_note(arp_t *a, voice_t v[POLY], int8_t note);
void arp_held_set(arp_t *a, voice_t v[POLY], const int8_t *notes, int count);

/* Advances the arp/Turing/Marbles/Raintree clock by one sample; plays or releases notes on v as needed.
 * Call once per sample, every sample, regardless of mode (a no-op in DISABLED). */
void arp_tick_sample(arp_t *a, voice_t v[POLY], const patch_t *p, uint32_t now_ms, const mod_t *m);

/* Panic: stop whatever arp.c currently has sounding and clear held/physical note sets. */
void arp_panic(arp_t *a, voice_t v[POLY]);

/* RAINTREE (docs/raintree_midi_arpeggiator_specification.md): (re)grows one of the N_RT_TOPOLOGY starter trees
 * via Space Colonization, filling a->rt_branches[0..rt_n_branches-1]. Control-task only (app.c's input, never
 * the audio ISR): a one-shot, not sample-rate work -- see plat.h's "control task only" convention. */
void arp_raintree_grow(arp_t *a, int topology);
extern const char *const RT_TOPOLOGY_NAMES[N_RT_TOPOLOGY];

/* Held/latched notes compacted and sorted ascending into out[]; returns count (0..ARP_MAX_HELD). */
int arp_held_sorted(const arp_t *a, int8_t out[ARP_MAX_HELD]);
