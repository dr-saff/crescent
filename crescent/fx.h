/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 the Crescent project */
/* FX: two full generic stereo master-bus effect slots in series — FX1 (FX) -> FX2 (HOME) -> 10 Hz DC blocker.
 * Both slots can run all 8 algorithms (Distortion/Bitcrush, Cloudy Granular/Stretch/Loop/Spectral, Beady,
 * stereo Ping Pong delay, and Cloudy stereo Reverb), with Cloudy Spectral limited to at most one slot at a time. */
#pragma once
#include "state.h"
#include "cloudy_fx.h"

void fx_init(fx_state_t *fx);

/* Block-level dual master FX (FX1 -> FX2 -> stereo 10 Hz DC blocker, called on Core 2).
 * dry_and_r[n]: mono dry input in, stereo R output written back in place; out_l[n]: stereo L output.
 * Handles LFO and DRONE modulation of both FX1 (FXK1..FXKA) and FX2 (REV_MIX..REV_WID, FX2_KA). */
void fx_process_block(fx_state_t *fx, const patch_t *p, float *dry_and_r, float *out_l,
                      const float *lfo, uint8_t lfo_dest, float dr0, float dr1, uint8_t dr_dest, uint32_t n);
/* in: one mono sample (the mixed voices). Returns L; writes R to *out_r. */
float fx_process(fx_state_t *fx, const patch_t *p, float in, float sample_rate, float *out_r); /* returns L */
/* FX_PINGPONG's TIME: K1 picks a note value (at the tempo, up to the ring's 0.54 s) */
#define FX_PP_N_TIMES 11
extern const char *const FX_PP_TIME_NAMES[FX_PP_N_TIMES];
int fx_pp_time_idx(float k1);
float fx_pp_time_s(float k1, float bpm);
/* FX_TAPE_DELAY's TIME: FREE (30 ms .. 1000 ms) or SYNC (1/32 .. 1/1, up to 1.0 s) */
#define FX_TD_N_TIMES 12
extern const char *const FX_TD_TIME_NAMES[FX_TD_N_TIMES];
int fx_td_time_idx(float k1);
float fx_td_free_time_s(float k1);
float fx_td_time_s(uint8_t sync_mode, float k1, float bpm);
/* FX_RING_MOD: FREE (1 Hz .. 4096 Hz) or TRACK (0.25x .. 4.0x of last played MIDI note) */
float fx_rm_free_hz(float k0);
float fx_rm_track_ratio(float k0);
void  fx_set_track_note(fx_state_t *fx, int note);
/* FX_RINGS: K4 TUNE maps 0..1 to -24..+24 semitones around tracked MIDI note (noon = 0 ST, fine cents around 0) */
float fx_rings_tune_st(float k3);
/* Cloudy/Beady int8_t fx_pitch encoding: -24..+24 = whole semitones; ±101..±104 = ±5c, ±12c, ±25c, ±50c around 0 */
int    fx_pitch_valid(int8_t code);
float  fx_pitch_to_st(int8_t code);
int8_t fx_pitch_step(int8_t cur, int32_t delta);
float  fx_pitch_norm01(int8_t code);
/* FX_DISTORT helpers shared by fx.c DSP and app.c's live transfer-curve / knob-unit display */
float fx_dist_drive(uint8_t dist_type, float k0);
float fx_dist_shape(uint8_t dist_type, float x, float k0, float k2);
int   fx_dist_overdriven(uint8_t dist_type, float x, float k0, float k2);
float fx_crush_rate_hz(float k0);
float fx_crush_bits(float k2);
float fx_dist_tone_hz(float tone, int *is_hp); /* 0.0f = flat bypass; *is_hp=1 pre-HPF, 0 post-LPF */
/* FX_REVERB K4 DIFFUSE (0..1 -> Clouds Reverb diffusion 0.15..0.85) */
float fx_reverb_diffuse(float k3);
/* BEADY's knobs in their units (the FX screen shows them): K2 at FX_BEADS_DELAY_K and up is its delay mode */
#define FX_BEADS_DELAY_K 0.97f
float fx_beads_time_s(float k1);
float fx_beads_size_s(float k2);
float fx_density_hz(float k3);   /* BEADY's and CLOUDY GRANULAR's bipolar DENSITY: 0 at noon */
float fx_cloud_size_s(float k2);
static inline int fx_is_cloudy_wrap(uint8_t algo)
{
    return algo == FX_CLOUDY_STRETCH || algo == FX_CLOUDY_LOOP || algo == FX_CLOUDY_SPECTRAL;
}
static inline int fx_has_pitch_freeze(uint8_t algo)
{
    return algo == FX_GRAIN_CLOUD || algo == FX_CLOUDY_STRETCH || algo == FX_CLOUDY_LOOP
        || algo == FX_CLOUDY_SPECTRAL || algo == FX_GRAIN_BEADS;
}
