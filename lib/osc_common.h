/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 the Crescent project */
/* Shared pieces for lib/osc_bass.*, lib/osc_harm.*, lib/osc_sawx.*: three oscillators built in the spirit of
 * Noise Engineering's Bass, Harm and SawX (the three digital oscillator modes Arturia licensed from Noise
 * Engineering's Virt Iter for the MicroFreak). Neither company has published that code or hardware's algorithms;
 * these are original implementations from the techniques their own descriptions and manuals name (a quadrature
 * oscillator with wavefolding; an additive/harmonic stack with a partial-level fold; a detuned-saw bank with
 * phase modulation and chorus) -- not ports, and not claiming to match their sound exactly. See lib/osc_bass.h,
 * lib/osc_harm.h and lib/osc_sawx.h for the sources of each description.
 *
 * Reference only (not linked, not copied from): third_party/vendor/daisysp (MIT) has a conventional wavefolder
 * (Source/Effects/wavefolder.{h,cpp}) and additive/bank oscillators (Source/Synthesis/harmonic_osc.h,
 * oscillatorbank.h) that show the same techniques; reading them is how these were written correctly the first
 * time, same as Felucca's PHYS engine did for its own hand-ported-to-C DSP (see CREDITS.md there). All synthesis
 * math here uses include/fastmath.h, as the rest of this codebase does, not libm. */
#pragma once
#include <stdint.h>
#include "fastmath.h"

/* Reflects the input back into [-1, 1] instead of clipping it, the classic triangle-fold: amplitude above 1
 * folds back down, above 3 folds again, and so on, producing new harmonics as the fold amount increases. Same
 * shape as DaisySP's Wavefolder::Process (Source/Effects/wavefolder.cpp, MIT), reimplemented here in C with
 * fastmath's fm_floorf instead of floorf. */
static inline float osc_wavefold(float x)
{
    float t = fm_floorf((x + 1.0f) * 0.5f);
    int32_t ti = (int32_t)t;
    float sign = (ti & 1) ? -1.0f : 1.0f;
    return sign * (x - 2.0f * t);
}

/* A tiny self-contained noise source (xorshift32) for the "Noise" control each of the three has; state must be
 * nonzero. Not shared RNG state with anything else in the codebase, so one oscillator's noise doesn't correlate
 * with another's. */
static inline float osc_noise(uint32_t *state)
{
    uint32_t x = *state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *state = x;
    return (float)(int32_t)x * (1.0f / 2147483648.0f); /* -1..1 */
}
