/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 the Crescent project */
/* FX: one shared master-bus effect (not per-voice), picked by ALGORITHM: clip, Mutable Instruments Clouds' reverb
 * (lib/clouds_reverb.h), or the Clouds/Beads-style granular modes; K4 is a one-knob Clouds reverb send on all. */
#pragma once
#include "state.h"

void fx_init(fx_state_t *fx);

/* in: one mono sample (the mixed voices). Returns the processed mono sample; the caller writes it to both
 * output channels (this alpha has no per-effect stereo width control). */
float fx_process(fx_state_t *fx, const patch_t *p, float in, float sample_rate);
/* BEADS' knobs in their units (the FX screen shows them): K2 at FX_BEADS_DELAY_K and up is its delay mode */
#define FX_BEADS_DELAY_K 0.97f
float fx_beads_time_s(float k1);
float fx_beads_size_s(float k2);
float fx_density_hz(float k3);   /* BEADS' and CLOUD's bipolar DENSITY: 0 at noon */
float fx_cloud_size_s(float k2);
