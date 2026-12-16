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

// Real Plaits normalizes each engine's raw Render() output through its own voice.cc (an LPG/output-post-processor
// chain this wrapper deliberately doesn't replicate -- Crescent applies its own ADSR and filter instead, per
// voice, the same as its other oscillators). Bypassing that chain means each engine's raw level is whatever that
// engine's own internals happen to produce, which varies a lot (measured here, one note, mid parameters: roughly
// 0.3 to 19 peak). These are empirical makeup gains from that measurement, not Plaits' own out_gain constants
// (which don't fully explain the spread either, e.g. WavetableEngine's int16-sourced samples): not calibrated
// for a full sweep of timbre/morph/harmonics, so the final soft limiter below is a deliberate safety limiter, not
// just character.
const float kEngineGain[N_PLAITS_ENGINE] = {
    0.75f,  // PLAITS_VIRTUAL_ANALOG
    0.85f,  // PLAITS_WAVESHAPING
    0.65f,  // PLAITS_FM
    1.12f,  // PLAITS_GRAIN
    0.67f,  // PLAITS_WAVETABLE (was 0.035: ~25 dB under the others, measured in the host on 2026-11-26)
    4.50f,  // PLAITS_STRING (also already-enveloped: see docs/ALPHA.md)
    3.00f,  // PLAITS_SWARM (8-voice sawtooth/sine swarm; matches ~-4.8 dBFS peak of VA/WS/FM/Grain at mid params)
    0.80f,  // PLAITS_MODAL (mallet-excited resonator; already-enveloped like STRING, limiter tames initial strike)
    0.80f,  // PLAITS_ADDITIVE (24-harmonic additive synth; aux: 8-harmonic organ)
    0.80f,  // PLAITS_CHORD (wavetable/organ chords; matches VA's -9.6 dBFS RMS at mid params)
    0.65f,  // PLAITS_NOISE (clocked multimode filtered noise; aux: dual bandpass)
    1.20f,  // PLAITS_PARTICLE (sparse resonant dust + diffuser; soft-limits impulse spikes like voice.cc)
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

// Unified per-voice header: the active Engine is placement-new'd from the caller-supplied trailing buffer
// (immediately after kVoiceHdrBytes, 8-byte aligned) and shares the remainder with its BufferAllocator.
struct Voice {
    BufferAllocator allocator;
    Engine *active;
    int active_type;
    float note, timbre, morph, harmonics;
    int trigger_pending; // 1: the next Render() call reports a rising edge (a fresh note-on)
    int gate;
    uint32_t arp_samples; // sample accumulator for ChiptuneEngine's internal tempo-synced arpeggiator
    uint32_t arena_bytes; // usable bytes after kVoiceHdrBytes
};

static const size_t kVoiceHdrBytes = (sizeof(Voice) + 7u) & ~size_t(7u);
static uint32_t g_plaits_arp_step = 2756u; // 44100*60 / (120*8)

static_assert(kVoiceHdrBytes <= 128u, "Voice header unexpectedly large");

static inline uint32_t engine_min_arena(int engine)
{
    if (engine == PLAITS_PARTICLE) return 16640u;
    if (engine == PLAITS_STRING)   return 16000u;
    if (engine == PLAITS_SPEECH)   return 15200u;
    if (engine >= PLAITS_SIX_OP_1 && engine <= PLAITS_SIX_OP_3) return 11520u;
    if (engine == PLAITS_STRING_MACHINE) return 4800u;
    return 1024u;
}

#if defined(__clang__) && defined(__has_attribute)
#if __has_attribute(minsize)
#define PW_MINSIZE __attribute__((minsize))
#else
#define PW_MINSIZE
#endif
#else
#define PW_MINSIZE
#endif

static __attribute__((noinline)) PW_MINSIZE void *alloc_raw(BufferAllocator *alloc, size_t bytes)
{
    size_t words = (bytes + sizeof(uint64_t) - 1u) / sizeof(uint64_t);
    void *mem = alloc->Allocate<uint64_t>(words);
    std::memset(mem, 0, words * sizeof(uint64_t));
    return mem;
}

template <typename T>
static inline Engine *alloc_engine(BufferAllocator *alloc)
{
    return new (alloc_raw(alloc, sizeof(T))) T();
}

// Division-free C1 tanh-matched soft-clipper: unity slope at 0, smooth knee to +-1.0 at |x| = 2.5, NaN->0.
static inline float fast_soft_limit(float x)
{
    float ax = x < 0.0f ? -x : x;
    if (ax < 2.5f) return x * (1.0f - ax * (0.32f - 0.032f * ax));
    return (x > 0.0f) ? 1.0f : ((x < 0.0f) ? -1.0f : 0.0f);
}

PW_MINSIZE Engine *construct_engine(Voice *v, int engine)
{
    switch (engine) {
    case PLAITS_WAVESHAPING: return alloc_engine<WaveshapingEngine>(&v->allocator);
    case PLAITS_FM: return alloc_engine<FMEngine>(&v->allocator);
    case PLAITS_GRAIN: return alloc_engine<GrainEngine>(&v->allocator);
    case PLAITS_WAVETABLE: return alloc_engine<WavetableEngine>(&v->allocator);
    case PLAITS_STRING: return alloc_engine<StringEngine>(&v->allocator);
    case PLAITS_SWARM: return alloc_engine<SwarmEngine>(&v->allocator);
    case PLAITS_MODAL: return alloc_engine<ModalEngine>(&v->allocator);
    case PLAITS_ADDITIVE: return alloc_engine<AdditiveEngine>(&v->allocator);
    case PLAITS_CHORD: return alloc_engine<ChordEngine>(&v->allocator);
    case PLAITS_NOISE: return alloc_engine<NoiseEngine>(&v->allocator);
    case PLAITS_PARTICLE: return alloc_engine<ParticleEngine>(&v->allocator);
    case PLAITS_BASS_DRUM: return alloc_engine<BassDrumEngine>(&v->allocator);
    case PLAITS_SNARE_DRUM: return alloc_engine<SnareDrumEngine>(&v->allocator);
    case PLAITS_HI_HAT: return alloc_engine<HiHatEngine>(&v->allocator);
    case PLAITS_SPEECH: return alloc_engine<SpeechEngine>(&v->allocator);
    case PLAITS_VIRTUAL_ANALOG_VCF: return alloc_engine<VirtualAnalogVCFEngine>(&v->allocator);
    case PLAITS_PHASE_DISTORTION: return alloc_engine<PhaseDistortionEngine>(&v->allocator);
    case PLAITS_WAVE_TERRAIN: return alloc_engine<WaveTerrainEngine>(&v->allocator);
    case PLAITS_STRING_MACHINE: return alloc_engine<StringMachineEngine>(&v->allocator);
    case PLAITS_CHIPTUNE: return alloc_engine<ChiptuneEngine>(&v->allocator);
    case PLAITS_SIX_OP_1:
    case PLAITS_SIX_OP_2:
    case PLAITS_SIX_OP_3: return alloc_engine<SixOpEngine>(&v->allocator);
    default: return alloc_engine<VirtualAnalogEngine>(&v->allocator);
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
extern "C" PW_MINSIZE float powf(float x, float y) { return fm_powf(x, y); }
#endif

extern "C" PW_MINSIZE void plaits_voice_init(void *storage, uint32_t storage_bytes)
{
    Voice *v = static_cast<Voice *>(storage);
    uint8_t *arena = static_cast<uint8_t *>(storage) + kVoiceHdrBytes;
    uint32_t abytes = storage_bytes > kVoiceHdrBytes ? (storage_bytes - (uint32_t)kVoiceHdrBytes) : 0u;
    std::memset(v, 0, sizeof(Voice));
    v->arena_bytes = abytes;
    v->allocator.Init(arena, abytes);
    v->note = 60.0f;
    v->timbre = v->morph = v->harmonics = 0.5f;
    v->active_type = -1;
    plaits_voice_set_engine(storage, PLAITS_VIRTUAL_ANALOG);
}

extern "C" PW_MINSIZE int plaits_voice_engine_fits(const void *storage, int engine)
{
    if (!storage) return 0;
    const Voice *v = static_cast<const Voice *>(storage);
    return engine_min_arena(engine) <= v->arena_bytes;
}

extern "C" PW_MINSIZE void plaits_voice_set_engine(void *storage, int engine)
{
    Voice *v = static_cast<Voice *>(storage);
    if (engine < 0 || engine >= N_PLAITS_ENGINE)
        engine = PLAITS_VIRTUAL_ANALOG;
    if (engine_min_arena(engine) > v->arena_bytes) {
        if (v->active) return; /* keep current engine safely until arena is re-sliced */
        engine = PLAITS_VIRTUAL_ANALOG;
    }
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

extern "C" PW_MINSIZE int plaits_voice_get_engine(const void *storage)
{
    return static_cast<const Voice *>(storage)->active_type;
}

extern "C" PW_MINSIZE void plaits_voice_note_on(void *storage, float note)
{
    Voice *v = static_cast<Voice *>(storage);
    v->note = note + kTuneOffset;
    v->gate = 1;
    v->trigger_pending = 1;
    v->arp_samples = 0u;
}

extern "C" PW_MINSIZE void plaits_voice_set_note(void *storage, float note)
{
    static_cast<Voice *>(storage)->note = note + kTuneOffset;
}

extern "C" PW_MINSIZE void plaits_voice_note_off(void *storage)
{
    Voice *v = static_cast<Voice *>(storage);
    v->gate = 0;
}

extern "C" PW_MINSIZE void plaits_voice_set_params(void *storage, float timbre01, float morph01, float harmonics01)
{
    Voice *v = static_cast<Voice *>(storage);
    v->timbre = timbre01;
    v->morph = morph01;
    v->harmonics = harmonics01;
}

extern "C" PW_MINSIZE void plaits_voice_set_tempo(float bpm)
{
    float b = (bpm >= 20.0f && bpm <= 300.0f) ? bpm : 120.0f;
    uint32_t step = (uint32_t)((44100.0f * 60.0f) / (b * 8.0f));
    g_plaits_arp_step = step < 512u ? 512u : step;
}

extern "C" void plaits_voice_render(void *__restrict storage, float *__restrict out, uint32_t n, float aux_mix01)
{
    Voice *__restrict v = static_cast<Voice *>(storage);
    float aux[PLAITS_RENDER_BLOCK];
    bool enveloped = false;
    EngineParameters p;
    if (n > PLAITS_RENDER_BLOCK)
        n = PLAITS_RENDER_BLOCK;
    // Match plaits/dsp/voice.cc: set both TRIGGER_RISING_EDGE and TRIGGER_HIGH on note-on so SixOpEngine
    // gates immediately on block 0.
    p.trigger = (v->trigger_pending ? TRIGGER_RISING_EDGE : TRIGGER_LOW) |
                (v->gate ? TRIGGER_HIGH : TRIGGER_LOW);
    // ChiptuneEngine's clocked arpeggiator only steps on TRIGGER_RISING_EDGE; auto-clock it on 1/32nd steps
    // locked to Crescent's master tempo so held notes produce a true NES/C64 chiptune arpeggio.
    if (v->active_type == PLAITS_CHIPTUNE && !v->trigger_pending) {
        uint32_t step = g_plaits_arp_step;
        v->arp_samples += n;
        if (v->arp_samples >= step) {
            v->arp_samples -= step;
            p.trigger |= TRIGGER_RISING_EDGE;
        }
    }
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
    if (v->active_type >= PLAITS_SIX_OP_1 && v->active_type <= PLAITS_SIX_OP_3 && n > 12u) {
        // SixOpEngine::Render runs staggered 2-voice blocks of size*2 inside a 4*kMaxBlockSize (96-float)
        // temp_buffer_ where buffers[2]=temp+2*(size*2); chunking to <=12 (real Plaits kBlockSize) keeps
        // buffers[2] at temp+48..71 instead of overflowing into acc_buffer_ at temp+96..143.
        uint32_t off = 0u;
        while (off < n) {
            uint32_t chunk = n - off;
            if (chunk > 12u) chunk = 12u;
            v->active->Render(p, out + off, aux + off, (size_t)chunk, &enveloped);
            p.trigger &= ~TRIGGER_RISING_EDGE;
            off += chunk;
        }
    } else {
        v->active->Render(p, out, aux, (size_t)n, &enveloped);
    }
    {
        float gain = kEngineGain[v->active_type];
        if (aux_mix01 <= 0.0f) {
            for (uint32_t i = 0; i < n; i++)
                out[i] = fast_soft_limit(out[i] * gain);
        } else {
            /* Modal's raw mallet exciter impulse (~0.15-0.25) is much quieter than the 24-mode resonator output,
             * so boost PLAITS_MODAL's aux by 3.5x to make the mallet strike clearly audible at normal attack times. */
            float ag = (v->active_type == PLAITS_MODAL) ? (aux_mix01 * 3.5f) : aux_mix01;
            for (uint32_t i = 0; i < n; i++)
                out[i] = fast_soft_limit((out[i] + aux[i] * ag) * gain);
        }
    }
}

static inline float wavshp_tame(float f0, float harmonics, float order)
{
    float f = f0 * harmonics;
    float max_f = 0.5f / order;
    float max_amt = 1.0f - (f - max_f) / (0.5f - max_f);
    if (max_amt < 0.0f) max_amt = 0.0f;
    if (max_amt > 1.0f) max_amt = 1.0f;
    return max_amt * max_amt * max_amt;
}

extern "C" PW_MINSIZE float plaits_wavshp_sample(float phase01, float timbre, float morph, float harm, float aux_mix, float note)
{
    // Exact WaveshapingEngine transfer including pitch-dependent Tame() anti-aliasing:
    // skewed triangle slope -> 4-table waveshaper (tamed harm) -> wavefolder (tamed timbre)
    float ph = phase01 - fm_floorf(phase01);
    float f0 = NoteToFrequency(note + kTuneOffset);
    float pw = morph * 0.45f + 0.5f;
    float slope_est = 3.0f + fm_fabsf(morph - 0.5f) * 5.0f;
    float shape_amt = fm_fabsf(harm - 0.5f) * 2.0f;
    float shape_att = wavshp_tame(f0, slope_est, 16.0f);
    float wf_att = wavshp_tame(f0, slope_est * (3.0f + shape_amt * shape_att * 5.0f), 12.0f);
    float tamed_harm = 0.5f + (harm - 0.5f) * shape_att;
    float slope = (ph < pw) ? (2.0f * ph / pw - 1.0f) : (1.0f - 2.0f * (ph - pw) / (1.0f - pw));
    float tri = (ph < 0.5f) ? (4.0f * ph - 1.0f) : (3.0f - 4.0f * ph);
    float shape = tamed_harm * 3.9999f;
    int si = (int)shape;
    float sf = shape - (float)si;
    if (si < 0) si = 0;
    if (si > 3) si = 3;
    const int16_t *t1 = lookup_table_i16_table[si];
    const int16_t *t2 = lookup_table_i16_table[si + 1];
    float ws = 127.0f * slope + 128.0f;
    int wi = ((int)ws) & 255;
    float wf = ws - (float)(int)ws;
    float x = ((float)t1[wi] + ((float)t1[wi + 1] - (float)t1[wi]) * wf) * (1.0f / 32768.0f);
    float y = ((float)t2[wi] + ((float)t2[wi + 1] - (float)t2[wi]) * wf) * (1.0f / 32768.0f);
    float mix = x + (y - x) * sf;
    float wf_gain = 0.03f + 0.46f * timbre * wf_att;
    float idx = mix * wf_gain + 0.5f;
    if (idx < 0.0f) idx = 0.0f;
    if (idx > 0.999f) idx = 0.999f;
    float fi_f = idx * 512.0f;
    int fi = (int)fi_f;
    float ff = fi_f - (float)fi;
    float fold = lut_fold[1 + fi] + (lut_fold[2 + fi] - lut_fold[1 + fi]) * ff;
    if (aux_mix <= 0.005f) return fold;
    float fold2 = -(lut_fold_2[1 + fi] + (lut_fold_2[2 + fi] - lut_fold_2[1 + fi]) * ff);
    float sine = fm_sinf((tri * 0.25f + 0.5f) * FM_TWO_PI);
    float ot = timbre * (2.0f - timbre);
    float aux = sine + (fold2 - sine) * ot * (2.0f - ot);
    return fast_soft_limit((fold + aux * aux_mix) * 0.85f);
}

static inline float wavtbl_read_one(int x, int y, int bank, float ph)
{
    int i = bank * 64 + y * 8 + x;
    int w = (bank == 3) ? ((i * 101) % 192) : i;
    if (w < 0) w = 0;
    if (w >= 192) w = 191;
    const int16_t *tbl = wav_integrated_waves + (size_t)w * 132u;
    float pos = ph * 128.0f;
    int idx = ((int)pos) & 127;
    float f = pos - (float)(int)pos;
    // wav_integrated_waves stores cumulative sums: first difference recovers the exact 128-pt waveform
    float s0 = (float)(tbl[idx + 1] - tbl[idx]);
    float s1 = (float)(tbl[idx + 2] - tbl[idx + 1]);
    return (s0 + (s1 - s0) * f) * (1.0f / 2600.0f);
}

extern "C" PW_MINSIZE float plaits_wavtbl_sample(float phase01, float bank_k, float row_k, float col_k)
{
    float ph = phase01 - fm_floorf(phase01);
    float z = bank_k * 3.999f;
    int zi = (int)z;
    if (zi < 0) zi = 0;
    if (zi > 3) zi = 3;
    float x = col_k * 6.999f, y = row_k * 6.999f;
    int xi = (int)x, yi = (int)y;
    float xf = x - (float)xi, yf = y - (float)yi;
    if (xi < 0) { xi = 0; xf = 0.0f; } else if (xi > 6) { xi = 6; xf = 1.0f; }
    if (yi < 0) { yi = 0; yf = 0.0f; } else if (yi > 6) { yi = 6; yf = 1.0f; }
    float a = wavtbl_read_one(xi, yi, zi, ph);
    float b = wavtbl_read_one(xi + 1, yi, zi, ph);
    float c = wavtbl_read_one(xi, yi + 1, zi, ph);
    float d = wavtbl_read_one(xi + 1, yi + 1, zi, ph);
    float top = a + (b - a) * xf;
    float bot = c + (d - c) * xf;
    float v = top + (bot - top) * yf;
    return fast_soft_limit(v);
}

extern "C" PW_MINSIZE void plaits_sixop_patch_name(int bank012, float harmonics01, char out[12])
{
    int b = bank012 < 0 ? 0 : (bank012 > 2 ? 2 : bank012);
    int idx = (int)(harmonics01 * 1.02f * 32.0f);
    if (idx < 0) idx = 0;
    if (idx > 31) idx = 31;
    const uint8_t *raw = fm_patches_table[b] + (size_t)idx * 128u + 118u;
    int n = 10;
    for (int i = 0; i < 10; i++) {
        uint8_t c = raw[i] & 0x7Fu;
        out[i] = (c >= 32u && c < 127u) ? (char)c : ' ';
    }
    while (n > 0 && out[n - 1] == ' ') n--;
    out[n] = '\0';
}

extern "C" PW_MINSIZE float plaits_fm_ratio(float harmonics01)
{
    float k = harmonics01 < 0.0f ? 0.0f : (harmonics01 > 1.0f ? 1.0f : harmonics01);
    float st = stmlib::Interpolate(lut_fm_frequency_quantizer, k, 128.0f);
    return fm_exp2f(st * (1.0f / 12.0f));
}
