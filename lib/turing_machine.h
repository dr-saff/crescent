/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 the Crescent project */
/* A Turing-Machine-style generative sequencer (inspired by Tom Whitwell / Music Thing Modular's Turing Machine):
 * a circular shift register clocked one step at a time. The bit about to shift out is, with `probability` chance,
 * flipped before it re-enters at the other end, so the register is a loop of `length` bits that mutates over time
 * rather than a fixed pattern or pure noise. Original C99 implementation.
 * probability=0 locks whatever loop is already in the register; probability=0.5 is the most random; probability=1
 * flips every bit on its way round, which locks too, into a loop of twice the length whose second half is the
 * first inverted (the module's big knob fully clockwise); values in between slowly evolve a loop (Music Thing Modular's "Turing Machine", 2011). Original implementation, not a
 * port; the shift/flip-and-feedback structure is the same well-known idea behind Jason Justian's "ShiftGate"
 * applet for Ornament & Crime's Hemisphere Suite (https://github.com/Chysn/O_C-HemisphereSuite, MIT), a useful
 * second reference, and was independently reimplemented once before in an earlier, since-abandoned attempt at
 * this project on a different hardware base. Pure C, stdint.h only. */
#pragma once
#include <stdint.h>

typedef struct {
    uint16_t shift_register; /* low `length` bits are the active loop */
    uint8_t length;          /* 1..16 steps */
    float probability;       /* 0..1 chance of flipping the re-entering bit */
    uint32_t rng_state;      /* xorshift32, must be nonzero */
} tm_t;

static inline uint32_t tm__xorshift32(uint32_t *state)
{
    uint32_t x = *state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *state = x;
    return x;
}

/* seed must be nonzero; 0 is replaced with a fixed fallback. */
static inline void tm_init(tm_t *tm, uint32_t seed)
{
    tm->length = 16;
    tm->probability = 0.5f;
    tm->rng_state = seed ? seed : 2463534242U;
    tm->shift_register = (uint16_t)tm__xorshift32(&tm->rng_state);
}

static inline void tm_set_length(tm_t *tm, uint8_t length)
{
    if (length < 1) length = 1;
    if (length > 16) length = 16;
    tm->length = length;
}

static inline void tm_set_probability(tm_t *tm, float probability01)
{
    tm->probability = probability01 < 0.0f ? 0.0f : probability01 > 1.0f ? 1.0f : probability01;
}

static inline void tm_randomize(tm_t *tm) { tm->shift_register = (uint16_t)tm__xorshift32(&tm->rng_state); }

/* Advances one step and returns the new `length`-bit register value. Call this once per sequencer clock tick. */
static inline uint16_t tm_clock(tm_t *tm)
{
    uint16_t mask = (uint16_t)((1U << tm->length) - 1U);
    uint16_t reg = tm->shift_register & mask;
    int out_bit = (reg >> (tm->length - 1)) & 1; /* the bit about to wrap from the top back to the bottom */
    float roll = (float)(tm__xorshift32(&tm->rng_state) & 0xFFFFU) * (1.0f / 65536.0f);
    if (roll < tm->probability)
        out_bit ^= 1;
    reg = (uint16_t)(((reg << 1) | (unsigned)out_bit) & mask);
    tm->shift_register = reg;
    return reg;
}

/* bit 0 of the current register value: on/off, the classic module's "pulse" output. */
static inline int tm_gate(const tm_t *tm) { return tm->shift_register & 1; }

/* Maps the register (scaled by its `length`-bit range) onto 0..degrees-1, e.g. to index into a pitch pool. */
static inline uint8_t tm_degree(const tm_t *tm, uint8_t degrees)
{
    uint16_t mask, value;
    uint32_t range;
    if (degrees == 0)
        return 0;
    mask = (uint16_t)((1U << tm->length) - 1U);
    value = tm->shift_register & mask;
    range = (uint32_t)mask + 1U;
    return (uint8_t)(((uint32_t)value * degrees) / range);
}
