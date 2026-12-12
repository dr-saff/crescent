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

/* Switch ARP sub-mode cleanly: releases any currently sounding arp/Raintree/Drone note. */
void arp_set_mode(arp_t *a, voice_t v[POLY], uint8_t mode);

/* Active pitch-pool management driven by SEQ (KEYS hold modes and STEP sequencer). */
void arp_held_add(arp_t *a, int8_t note);
void arp_held_remove(arp_t *a, int8_t note);
void arp_held_remove_note(arp_t *a, voice_t v[POLY], int8_t note);
void arp_held_set(arp_t *a, voice_t v[POLY], const int8_t *notes, int count);

/* OP-1 style rhythmic patterns for ARP_ARPEGGIATE (SELECT). */
extern const char *const ARP_PAT_NAMES[N_ARPPAT];
uint8_t arp_pat_len(uint8_t pat);
uint8_t arp_pat_bit(uint8_t pat, uint8_t step);

/* Advances the arp/Turing/Marbles/Raintree clock by one sample; plays or releases notes on v as needed.
 * Call once per sample, every sample, regardless of mode (a no-op in DISABLED). */
void arp_tick_sample(arp_t *a, voice_t v[POLY], const patch_t *p, uint32_t now_ms, const mod_t *m);

/* Block-rate tick for stochastic/latched modes (ARP_RAINTREE, ARP_DRONE): advances n_samples in one call
 * at block start so Core 1 avoids 256 per-sample calls and Core 2 can offload a voice in parallel. */
void arp_tick_block(arp_t *a, voice_t v[POLY], const patch_t *p, uint32_t now_ms, const mod_t *m, uint32_t n_samples);

/* Panic: stop whatever arp.c currently has sounding and clear held note set. */
void arp_panic(arp_t *a, voice_t v[POLY]);

/* RAINTREE (docs/raintree_midi_arpeggiator_specification.md): (re)grows one of the N_RT_TOPOLOGY starter trees
 * via Space Colonization, filling a->rt_branches[0..rt_n_branches-1]. Control-task only (app.c's input, never
 * the audio ISR): a one-shot, not sample-rate work -- see plat.h's "control task only" convention. */
void arp_raintree_grow(arp_t *a, int topology);
extern const char *const RT_TOPOLOGY_NAMES[N_RT_TOPOLOGY];

/* Held/latched notes compacted and sorted ascending into out[]; returns count (0..ARP_MAX_HELD). */
int arp_held_sorted(const arp_t *a, int8_t out[ARP_MAX_HELD]);
uint8_t arp_marbles_step_subdiv(float g, uint8_t step_pos, float gates01);

/* COSTER'S DREAM: pop naturally-died notes (shrunk to 0 cells) so SEQ can clear its latched key LEDs,
 * and query living blob count / growth zone for UI & host tests. */
int8_t arp_coster_pop_dead(arp_t *a);
int    arp_coster_active_blobs(const arp_t *a);
int    arp_coster_total_cells(const arp_t *a);
int    arp_coster_zone(float grow01); /* 0=SHRINK, 1=STAY, 2=ROAM, 3=GROW */
