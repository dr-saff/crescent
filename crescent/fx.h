/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 the Crescent project */
/* FX: one shared master-bus effect (not per-voice), picked by ALGORITHM: hard clip, delay, or reverb_plate.h's
 * plate reverb (a stand-in for Clouds' reverb -- see docs/ALPHA.md). */
#pragma once
#include "state.h"

void fx_init(fx_state_t *fx);

/* in: one mono sample (the mixed voices). Returns the processed mono sample; the caller writes it to both
 * output channels (this alpha has no per-effect stereo width control). */
float fx_process(fx_state_t *fx, const patch_t *p, float in, float sample_rate);
