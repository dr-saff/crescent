/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 the Crescent project */
/* FX: one shared master-bus effect (not per-voice), picked by PRESET: Typhon-inspired multi-mode distortion/bitcrush
 * (ALGORITHM switches curves), Mutable Instruments Clouds' reverb (lib/clouds_reverb.h), or Clouds/Beads granular. */
#pragma once
#include "state.h"

void fx_init(fx_state_t *fx);

/* in: one mono sample (the mixed voices). Returns the processed mono sample; the caller writes it to both
 * output channels (this alpha has no per-effect stereo width control). */
float fx_process(fx_state_t *fx, const patch_t *p, float in, float sample_rate, float *out_r); /* returns L */
/* FX_PINGPONG's TIME: K1 picks a note value (at the tempo, up to the ring's 0.9 s) */
#define FX_PP_N_TIMES 11
extern const char *const FX_PP_TIME_NAMES[FX_PP_N_TIMES];
int fx_pp_time_idx(float k1);
float fx_pp_time_s(float k1, float bpm);
/* FX_DISTORT helpers shared by fx.c DSP and app.c's live transfer-curve / knob-unit display */
float fx_dist_shape(uint8_t dist_type, float x, float k0, float k2);
int   fx_dist_overdriven(uint8_t dist_type, float x, float k0, float k2);
float fx_crush_rate_hz(float k0);
float fx_crush_bits(float k2);
float fx_dist_tone_hz(float tone, int *is_hp); /* 0.0f = flat bypass; *is_hp=1 pre-HPF, 0 post-LPF */
/* BEADS' knobs in their units (the FX screen shows them): K2 at FX_BEADS_DELAY_K and up is its delay mode */
#define FX_BEADS_DELAY_K 0.97f
float fx_beads_time_s(float k1);
float fx_beads_size_s(float k2);
float fx_density_hz(float k3);   /* BEADS' and CLOUD's bipolar DENSITY: 0 at noon */
float fx_cloud_size_s(float k2);
