/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 the Crescent project */
/* A plain-C wrapper around six of Mutable Instruments Plaits' real synthesis engines (Emilie Gillet,
 * third_party/vendor/mutable-instruments/plaits, MIT), unmodified, compiled as-is -- not a reimplementation,
 * the actual DSP. The engines don't malloc: each instance is placement-new'd into a caller-owned, fixed-size,
 * 16-byte-aligned byte buffer (PLAITS_VOICE_BYTES), with a small stmlib::BufferAllocator arena inside that same
 * buffer for the handful of engines that ask their allocator for scratch space. The technique -- placement new,
 * a BufferAllocator arena, one concrete Engine subclass instantiated per voice -- is the same one KARMA
 * (github.com/eatyourgreensstudio-dotcom/karma-fm1, GPL-3.0-only, firmware/mi/plx.cc) uses to run real Plaits on
 * this same JieLi pi32v2 toolchain family on actual FM-1 hardware; read for the pattern, not copied (this is an
 * independent implementation choosing a different, simpler subset of engines and a different storage layout).
 * See docs/ALPHA.md for which six engines, why, and the build plumbing (tools/build.py's new `cxx` support,
 * host/web only this alpha; the on-device path is scaffolded but unverified -- no JieLi toolchain here).
 * Plaits assumes a 47872.34 Hz sample rate baked into its tuning math (plaits/dsp/dsp.h's kCorrectedSampleRate);
 * this codebase runs at 44100 Hz. Rather than resample, plaits_voice_note_on shifts the note up by
 * 12*log2(47872.34/44100) semitones before handing it to the engine, which is Plaits' own frequency math, so the
 * pitch lands right once played back at 44100 Hz -- the same trick KARMA's plx.cc uses, for the same reason. */
#pragma once
#include <stdint.h>

enum {
    PLAITS_VIRTUAL_ANALOG, /* 2 detuned variable-shape oscillators, sync, crossfade: classic analog-style */
    PLAITS_WAVESHAPING,    /* a waveshaper driven by a variable-shape oscillator: wavefolding/distortion family */
    PLAITS_FM,             /* 2-operator FM, with a sub-oscillator */
    PLAITS_GRAIN,          /* FOF-style formant/grain synthesis */
    PLAITS_WAVETABLE,      /* a 3-dimensional wavetable scan */
    PLAITS_STRING,         /* Karplus-Strong-family plucked/bowed string physical model */
    PLAITS_SWARM,          /* 8-voice sawtooth/sine grain swarm */
    PLAITS_MODAL,          /* mallet-excited modal resonator */
    PLAITS_ADDITIVE,       /* 24-harmonic additive synthesizer (aux: 8-harmonic organ) */
    PLAITS_CHORD,          /* wavetable and divide-down organ/string machine chords */
    PLAITS_NOISE,          /* clocked noise processed by a multimode filter */
    PLAITS_PARTICLE,       /* resonant filtered dust particles with all-pass diffuser */
    PLAITS_BASS_DRUM,      /* analog 808 bass drum (aux: synthetic bass drum) */
    PLAITS_SNARE_DRUM,     /* analog 808 snare drum (aux: synthetic snare drum) */
    PLAITS_HI_HAT,         /* 808-style metallic hi-hat (aux: ring-mod metallic hi-hat) */
    PLAITS_SPEECH,              /* formant, SAM, and LPC speech synthesis */
    PLAITS_VIRTUAL_ANALOG_VCF,  /* Plaits 1.2: classic VA oscillator + resonant VCF */
    PLAITS_PHASE_DISTORTION,    /* Plaits 1.2: phase distortion and asymmetric modulation */
    PLAITS_WAVE_TERRAIN,        /* Plaits 1.2: 2D wave terrain synthesis */
    PLAITS_STRING_MACHINE,      /* Plaits 1.2: divide-down ensemble string machine */
    PLAITS_CHIPTUNE,            /* Plaits 1.2: chiptune arpeggiator/chord + NES triangle bass */
    PLAITS_SIX_OP_1,            /* Plaits 1.2: 6-operator DX7 FM synth (bank 1) */
    PLAITS_SIX_OP_2,            /* Plaits 1.2: 6-operator DX7 FM synth (bank 2) */
    PLAITS_SIX_OP_3,            /* Plaits 1.2: 6-operator DX7 FM synth (bank 3) */
    N_PLAITS_ENGINE
};

#define PLAITS_RENDER_BLOCK 24u             /* plaits/dsp/dsp.h's kMaxBlockSize: render in chunks this size or smaller */
/* WavetableEngine's own LoadUserData() writes kNumBanks*kNumWavesPerBank (4*64=256) pointers into a wave_map_ it
 * allocates for only kNumWavesPerBank (64) of them -- true on real Plaits hardware too, just harmless there
 * because its shared scratch pool is much bigger than any one engine asks for. StringEngine is three full
 * physically-modelled strings (kNumStrings=3), each with its own kDelayLineSize (1024 + 256 floats, >5 KiB):
 * about 16 KiB total. Found by testing (a too-small arena here reproduced every one of these as a crash, not
 * silently): give the arena enough headroom that it never matters, rather than patching the vendored engines. */
#define PLAITS_VOICE_BYTES 32768u


#ifdef __cplusplus
extern "C" {
#endif

/* storage: PLAITS_VOICE_BYTES bytes, 16-byte aligned (state.h declares it with __attribute__((aligned(16)))).
 * Call once per voice slot before any other plaits_voice_* call on that storage. */
void plaits_voice_init(void *storage);

/* Destroys whichever engine is active (if any) and placement-constructs `engine` (PLAITS_*) in its place. Safe
 * to call again with the same engine (a clean Reset()). */
void plaits_voice_set_engine(void *storage, int engine);

void plaits_voice_note_on(void *storage, float note);
void plaits_voice_note_off(void *storage);
/* a new pitch for the sounding note, without a trigger: a legato glide (the engine's envelope/LPG carries on) */
void plaits_voice_set_note(void *storage, float note);

/* 0..1 each; mapped to Plaits' own timbre/morph/harmonics (EngineParameters), the three controls every engine
 * interprets in its own way -- the real Plaits "three main knobs". */
void plaits_voice_set_params(void *storage, float timbre01, float morph01, float harmonics01);

/* Renders n (<= PLAITS_RENDER_BLOCK) mono samples into out, roughly -1..1. Every engine's Render() actually
 * produces two signals, `out` and a second `aux` one (e.g. Virtual Analog's two oscillators pre-crossfade,
 * FM's two operators separately); this wrapper used to throw `aux` away entirely. aux_mix01 (0..1) blends it
 * back in, additively, before the per-engine makeup gain and safety limiter: 0 reproduces the old out-only
 * behavior exactly. SEL's SELECT drives this for the six Plaits engines (docs/ALPHA.md); the three stand-in
 * oscillators have no aux signal and don't call this. */
void plaits_voice_render(void *storage, float *out, uint32_t n, float aux_mix01);

#ifdef __cplusplus
}
#endif
