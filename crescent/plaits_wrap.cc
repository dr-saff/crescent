// SPDX-License-Identifier: MPL-2.0
// Copyright (C) 2026 the Crescent project
// Implements lib/plaits_voice.h: see that header for what this is and the licensing/attribution of the
// technique (placement new + stmlib::BufferAllocator + per-voice engine instantiation, informed by KARMA's
// firmware/mi/plx.cc, GPL-3.0-only, not copied) versus the vendored Plaits DSP itself (Emilie Gillet, MIT).
#include "plaits_voice.h"
#include "fastmath.h"

#include <new>
#include <cstring>

#include "stmlib/utils/buffer_allocator.h"
#include "plaits/dsp/engine/engine.h"
#include "plaits/dsp/engine/virtual_analog_engine.h"
#include "plaits/dsp/engine/waveshaping_engine.h"
#include "plaits/dsp/engine/fm_engine.h"
#include "plaits/dsp/engine/grain_engine.h"
#include "plaits/dsp/engine/wavetable_engine.h"
#include "plaits/dsp/engine/string_engine.h"
#include "plaits/dsp/engine/swarm_engine.h"
#include "plaits/dsp/engine/modal_engine.h"
#include "plaits/dsp/engine/additive_engine.h"
#include "plaits/dsp/engine/chord_engine.h"
#include "plaits/dsp/engine/noise_engine.h"
#include "plaits/dsp/engine/particle_engine.h"
#include "plaits/dsp/engine/bass_drum_engine.h"
#include "plaits/dsp/engine/snare_drum_engine.h"
#include "plaits/dsp/engine/hi_hat_engine.h"
#include "plaits/dsp/engine/speech_engine.h"
#include "plaits/dsp/engine2/virtual_analog_vcf_engine.h"
#include "plaits/dsp/engine2/phase_distortion_engine.h"
#include "plaits/dsp/engine2/wave_terrain_engine.h"
#include "plaits/dsp/engine2/string_machine_engine.h"
#include "plaits/dsp/engine2/chiptune_engine.h"
#include "plaits/dsp/engine2/six_op_engine.h"
#include "plaits/resources.h"

using namespace plaits;
using namespace stmlib;

namespace {

// Plaits' own frequency math (plaits/dsp/dsp.h) assumes kCorrectedSampleRate = 47872.34 Hz; this codebase plays
// the result back at 44100 Hz. 12*log2(47872.34/44100) semitones compensates, the same fix KARMA's plx.cc makes
// for the same reason on the same hardware family.
const float kTuneOffset = 1.42071f;

const size_t kArenaBytes = 24576;

// Real Plaits normalizes each engine's raw Render() output through its own voice.cc (an LPG/output-post-processor
// chain this wrapper deliberately doesn't replicate -- Crescent applies its own ADSR and filter instead, per
// voice, the same as its other oscillators). Bypassing that chain means each engine's raw level is whatever that
// engine's own internals happen to produce, which varies a lot (measured here, one note, mid parameters: roughly
// 0.3 to 19 peak). These are empirical makeup gains from that measurement, not Plaits' own out_gain constants
// (which don't fully explain the spread either, e.g. WavetableEngine's int16-sourced samples): not calibrated
// for a full sweep of timbre/morph/harmonics, so the final fm_tanhf below is a deliberate safety limiter, not
// just character.
const float kEngineGain[N_PLAITS_ENGINE] = {
    0.75f,  // PLAITS_VIRTUAL_ANALOG
    0.85f,  // PLAITS_WAVESHAPING
    0.65f,  // PLAITS_FM
    1.12f,  // PLAITS_GRAIN
    0.67f,  // PLAITS_WAVETABLE (was 0.035: ~25 dB under the others, measured in the host on 2026-11-26)
    4.50f,  // PLAITS_STRING (also already-enveloped: see docs/ALPHA.md)
    3.00f,  // PLAITS_SWARM (8-voice sawtooth/sine swarm; matches ~-4.8 dBFS peak of VA/WS/FM/Grain at mid params)
    0.80f,  // PLAITS_MODAL (mallet-excited resonator; already-enveloped like STRING, tanh tames initial strike)
    0.80f,  // PLAITS_ADDITIVE (24-harmonic additive synth; aux: 8-harmonic organ)
    0.80f,  // PLAITS_CHORD (wavetable/organ chords; matches VA's -9.6 dBFS RMS at mid params)
    0.65f,  // PLAITS_NOISE (clocked multimode filtered noise; aux: dual bandpass)
    1.20f,  // PLAITS_PARTICLE (sparse resonant dust + diffuser; tanh soft-limits impulse spikes like voice.cc)
    3.20f,  // PLAITS_BASS_DRUM (analog 808 kick; aux: synthetic kick; already-enveloped)
    1.00f,  // PLAITS_SNARE_DRUM (analog 808 snare; aux: synthetic snare; already-enveloped)
    1.00f,  // PLAITS_HI_HAT (808 metallic hi-hat; aux: ring-mod metallic hi-hat; already-enveloped)
    0.80f,  // PLAITS_SPEECH (formant, SAM, and LPC word-bank speech synthesis)
    1.80f,  // PLAITS_VIRTUAL_ANALOG_VCF (Plaits 1.2: VA + resonant VCF; matches VA's -10 dBFS RMS)
    0.75f,  // PLAITS_PHASE_DISTORTION (Plaits 1.2: phase distortion and asymmetric modulation)
    0.75f,  // PLAITS_WAVE_TERRAIN (Plaits 1.2: 2D wave terrain synthesis)
    1.35f,  // PLAITS_STRING_MACHINE (Plaits 1.2: divide-down ensemble string machine)
    0.65f,  // PLAITS_CHIPTUNE (Plaits 1.2: chiptune arp/chord + NES triangle bass)
    1.40f,  // PLAITS_SIX_OP_1 (Plaits 1.2: 6-op DX7 FM synth, built-in bank 1)
    1.00f,  // PLAITS_SIX_OP_2 (Plaits 1.2: 6-op DX7 FM synth, built-in bank 2)
    1.00f,  // PLAITS_SIX_OP_3 (Plaits 1.2: 6-op DX7 FM synth, built-in bank 3)
};

// The largest of the wired engines plus padding; checked against PLAITS_VOICE_BYTES with a static_assert below.
union EngineUnion {
    VirtualAnalogEngine va;
    WaveshapingEngine ws;
    FMEngine fm;
    GrainEngine grain;
    WavetableEngine wavetable;
    StringEngine str;
    SwarmEngine swarm;
    ModalEngine modal;
    AdditiveEngine additive;
    ChordEngine chord;
    NoiseEngine noise;
    ParticleEngine particle;
    BassDrumEngine bass_drum;
    SnareDrumEngine snare_drum;
    HiHatEngine hi_hat;
    SpeechEngine speech;
    VirtualAnalogVCFEngine va_vcf;
    PhaseDistortionEngine pd;
    WaveTerrainEngine wave_terrain;
    StringMachineEngine string_machine;
    ChiptuneEngine chiptune;
    SixOpEngine six_op;
    EngineUnion() {} // the active member is placement-new'd explicitly; the union itself does nothing
    ~EngineUnion() {}
};

struct Voice {
    BufferAllocator allocator;
    uint8_t arena[kArenaBytes];
    EngineUnion engines;
    Engine *active;
    int active_type;
    float note, timbre, morph, harmonics;
    int trigger_pending; // 1: the next Render() call reports a rising edge (a fresh note-on)
    int gate;
};

static_assert(sizeof(Voice) <= PLAITS_VOICE_BYTES, "PLAITS_VOICE_BYTES: too small for Voice");

Engine *construct_engine(Voice *v, int engine)
{
    switch (engine) {
    case PLAITS_WAVESHAPING: return new (&v->engines.ws) WaveshapingEngine();
    case PLAITS_FM: return new (&v->engines.fm) FMEngine();
    case PLAITS_GRAIN: return new (&v->engines.grain) GrainEngine();
    case PLAITS_WAVETABLE: return new (&v->engines.wavetable) WavetableEngine();
    case PLAITS_STRING: return new (&v->engines.str) StringEngine();
    case PLAITS_SWARM: return new (&v->engines.swarm) SwarmEngine();
    case PLAITS_MODAL: return new (&v->engines.modal) ModalEngine();
    case PLAITS_ADDITIVE: return new (&v->engines.additive) AdditiveEngine();
    case PLAITS_CHORD: return new (&v->engines.chord) ChordEngine();
    case PLAITS_NOISE: return new (&v->engines.noise) NoiseEngine();
    case PLAITS_PARTICLE: return new (&v->engines.particle) ParticleEngine();
    case PLAITS_BASS_DRUM: return new (&v->engines.bass_drum) BassDrumEngine();
    case PLAITS_SNARE_DRUM: return new (&v->engines.snare_drum) SnareDrumEngine();
    case PLAITS_HI_HAT: return new (&v->engines.hi_hat) HiHatEngine();
    case PLAITS_SPEECH: return new (&v->engines.speech) SpeechEngine();
    case PLAITS_VIRTUAL_ANALOG_VCF: return new (&v->engines.va_vcf) VirtualAnalogVCFEngine();
    case PLAITS_PHASE_DISTORTION: return new (&v->engines.pd) PhaseDistortionEngine();
    case PLAITS_WAVE_TERRAIN: return new (&v->engines.wave_terrain) WaveTerrainEngine();
    case PLAITS_STRING_MACHINE: return new (&v->engines.string_machine) StringMachineEngine();
    case PLAITS_CHIPTUNE: return new (&v->engines.chiptune) ChiptuneEngine();
    case PLAITS_SIX_OP_1:
    case PLAITS_SIX_OP_2:
    case PLAITS_SIX_OP_3: return new (&v->engines.six_op) SixOpEngine();
    default: return new (&v->engines.va) VirtualAnalogEngine();
    }
}

} // namespace

#ifndef PLAT_HOST
// bsp/chip/libc.c provides freestanding memset/memcpy/memcmp, but not memmove. In the AC79 SDK's newlib
// libc.a, memmove lives in the same archive member (lib_a-memcpy.o) as memcpy, so any C++ std::copy lowering
// to memmove (SixOpEngine) would pull in lib_a-memcpy.o and collide with the BSP's memcpy. Supplying a tiny
// overlap-safe memmove here keeps the device link clean without modifying the bsp submodule.
extern "C" void *memmove(void *dst, const void *src, size_t n)
{
    unsigned char *d = static_cast<unsigned char *>(dst);
    const unsigned char *s = static_cast<const unsigned char *>(src);
    if (d < s || d >= s + n) {
        while (n--) *d++ = *s++;
    } else if (d > s) {
        d += n;
        s += n;
        while (n--) *--d = *--s;
    }
    return dst;
}
#endif

extern "C" void plaits_voice_init(void *storage)
{
    Voice *v = static_cast<Voice *>(storage);
    std::memset(v, 0, sizeof(Voice));
    v->allocator.Init(v->arena, kArenaBytes);
    v->note = 60.0f;
    v->timbre = v->morph = v->harmonics = 0.5f;
    v->active_type = -1;
    plaits_voice_set_engine(storage, PLAITS_VIRTUAL_ANALOG);
}

extern "C" void plaits_voice_set_engine(void *storage, int engine)
{
    Voice *v = static_cast<Voice *>(storage);
    if (engine < 0 || engine >= N_PLAITS_ENGINE)
        engine = PLAITS_VIRTUAL_ANALOG;
    v->allocator.Free();
    v->active = construct_engine(v, engine);
    v->active_type = engine;
    v->active->Init(&v->allocator);
    v->active->Reset();
    // Every engine's LoadUserData must be called once: WavetableEngine populates its wave_map_ from the built-in
    // bank when passed 0; SixOpEngine requires one of the three built-in DX7 SysEx banks (fm_patches_table[0..2]).
    const uint8_t *user_data = 0;
    if (engine >= PLAITS_SIX_OP_1 && engine <= PLAITS_SIX_OP_3)
        user_data = fm_patches_table[engine - PLAITS_SIX_OP_1];
    v->active->LoadUserData(user_data);
}

extern "C" void plaits_voice_note_on(void *storage, float note)
{
    Voice *v = static_cast<Voice *>(storage);
    v->note = note + kTuneOffset;
    v->gate = 1;
    v->trigger_pending = 1;
}

extern "C" void plaits_voice_set_note(void *storage, float note)
{
    static_cast<Voice *>(storage)->note = note + kTuneOffset;
}

extern "C" void plaits_voice_note_off(void *storage)
{
    Voice *v = static_cast<Voice *>(storage);
    v->gate = 0;
}

extern "C" void plaits_voice_set_params(void *storage, float timbre01, float morph01, float harmonics01)
{
    Voice *v = static_cast<Voice *>(storage);
    v->timbre = timbre01;
    v->morph = morph01;
    v->harmonics = harmonics01;
}

extern "C" void plaits_voice_render(void *storage, float *out, uint32_t n, float aux_mix01)
{
    Voice *v = static_cast<Voice *>(storage);
    float aux[PLAITS_RENDER_BLOCK];
    bool enveloped = false;
    EngineParameters p;
    if (n > PLAITS_RENDER_BLOCK)
        n = PLAITS_RENDER_BLOCK;
    // Match plaits/dsp/voice.cc: set both TRIGGER_RISING_EDGE and TRIGGER_HIGH on note-on so SixOpEngine
    // gates immediately on block 0.
    p.trigger = (v->trigger_pending ? TRIGGER_RISING_EDGE : TRIGGER_LOW) |
                (v->gate ? TRIGGER_HIGH : TRIGGER_LOW);
    p.note = v->note;
    p.timbre = v->timbre;
    p.morph = v->morph;
    p.harmonics = v->harmonics;
    p.accent = 0.8f;
    v->trigger_pending = 0;
    if (!v->active) {
        for (uint32_t i = 0; i < n; i++) out[i] = 0.0f;
        return;
    }
    v->active->Render(p, out, aux, (size_t)n, &enveloped);
    {
        float gain = kEngineGain[v->active_type];
        for (uint32_t i = 0; i < n; i++)
            out[i] = fm_tanhf((out[i] + aux[i] * aux_mix01) * gain); /* aux_mix01 = 0: identical to before */
    }
}
