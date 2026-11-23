/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 the Crescent project */
/* ARP: sits between SEQ's note output and the voice engine. DISABLED passes notes straight through. ARP
 * arpeggiates the current held-note set (up/down/as-played/random) at a selectable subdivision. TURING plays a
 * Turing-Machine-style generative sequence (lib/turing_machine.h) that indexes into the held-note set as its
 * pitch pool, at the same subdivision clock. */
#pragma once
#include "state.h"
#include "voice.h"

void arp_init(arp_t *a);

/* A note from SEQ turned on/off (a physical/MIDI key in KEYS mode, or a step boundary in STEP mode). Updates the
 * held-note set; in DISABLED mode also plays or releases it directly on v. */
void arp_note_in(arp_t *a, voice_t v[POLY], int8_t note, int on, uint32_t now_ms);

/* Advances the arp/Turing clock by one sample; internally divides down to its own subdivision rate and plays or
 * releases notes on v as needed. Call once per sample, every sample, regardless of mode (a no-op in DISABLED). */
void arp_tick_sample(arp_t *a, voice_t v[POLY], const patch_t *p, uint32_t now_ms);

/* All physical keys released and the arp isn't holding (K4): stop whatever arp.c currently has sounding. */
void arp_panic(arp_t *a, voice_t v[POLY]);

/* RAINTREE (docs/raintree_midi_arpeggiator_specification.md): (re)grows one of the N_RT_TOPOLOGY starter trees
 * via Space Colonization, filling a->rt_branches[0..rt_n_branches-1]. Control-task only (app.c's input, never
 * the audio ISR): a one-shot, not sample-rate work -- see plat.h's "control task only" convention. */
void arp_raintree_grow(arp_t *a, int topology);
extern const char *const RT_TOPOLOGY_NAMES[N_RT_TOPOLOGY];
