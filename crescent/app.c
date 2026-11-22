/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 the Crescent project */
/* Crescent's top-level glue: the platform contract (app_init/app_render/app_panic/app_ui_init/app_frame/
 * app_input_only/app_say), the patch's settings/persistence, screen switching and every screen's input and
 * drawing. The synth engine itself lives in voice.c, the sequencer in seq.c, the arpeggiator/Turing generator in
 * arp.c, the master effect in fx.c -- this file only wires them to the panel and the screen. See docs/ALPHA.md
 * for the screen map and every judgment call made where the spec was open. */
#include "state.h"
#include "seq.h"
#include "arp.h"
#include "fx.h"
#include "fastmath.h"
#include <string.h>
#include <stdio.h>

/* ------------------------------------------------------------------- patch --- */
static void patch_defaults(patch_t *p)
{
    int i;
    p->magic = PATCH_MAGIC;
    p->osc_algo = OSC_BASS;
    for (i = 0; i < 4; i++) p->osc_k[i] = 0.3f;
    p->env_a = 0.01f; p->env_d = 0.2f; p->env_s = 0.7f; p->env_r = 0.3f;
    p->filter_cutoff_hz = 2000.0f; p->filter_reso = 0.2f; p->filter_env_amt = 0.3f; p->filter_keytrack = 0.0f;
    p->lfo_shape = LFO_TRIANGLE; p->lfo_dest = LFODEST_NONE;
    p->lfo_rate_hz = 2.0f; p->lfo_depth = 0.3f;
    p->fx_algo = FX_CLIP;
    for (i = 0; i < 4; i++) p->fx_k[i] = 0.3f;
    p->fx_k[1] = 1.0f; /* clip's K2 (output level) at unity by default */
    p->tempo_bpm = 120.0f;
    p->clock_source = CLOCK_INTERNAL;
    p->midi_channel = 0;
}

/* -------------------------------------------------------------------- state --- */
static patch_t patch;
static uint8_t patch_dirty;
static voice_t voices[POLY];
static seq_t seq;
static arp_t arp;
static fx_state_t fx;

static float lfo_phase;    /* 0..1 turns */
static uint32_t lfo_rng = 2463534242U;
static float lfo_sh_value; /* LFO_RANDOM: held sample-and-hold value */

static uint8_t screen = SCR_HOME;
static int8_t glo_item;    /* GLO: SELECT's current row */
enum { GLO_TEMPO, GLO_CLOCK, GLO_MIDICH, GLO_PANIC, N_GLOITEM };

static char msg[2][24];
static uint32_t msg_until;
static char last_param_name[20];     /* the full name of whichever knob was last turned */
static uint32_t last_param_at;       /* plat_ms() of that turn; 0 = none yet */
#define PARAM_POPUP_MS 1500u          /* how long the full name shows at the top before the screen title returns */
static uint32_t ui_keys, ui_btn;
static int32_t ui_turns[NE];
static uint32_t ui_turned_at[NE];
static uint8_t ui_redraw = 1;
static uint32_t midi_last, midi_count;

static const char *const SCR_NAMES[N_SCREEN] = {"HOME", "SEQ", "ARP", "SEL", "ENV", "EDIT", "LFO", "FX", "GLO"};
static const char *const OSC_NAMES[N_OSC] = {
    "BASS", "HARM", "SAWX", "VIRT AN", "WAVSHP", "FM", "GRAIN", "WAVTBL", "STRING"
};
static const char *const ARPMODE_NAMES[N_ARPMODE] = {"DISABLED", "ARP", "TURING"};
static const char *const ARPDIR_NAMES[N_ARPDIR] = {"UP", "DOWN", "ASPLAYED", "RANDOM"};
static const char *const ARPSUBDIV_NAMES[N_ARPSUBDIV] = {"1/4", "1/8", "1/16", "1/8T"};
static const char *const SEQMODE_NAMES[N_SEQMODE] = {"KEYS", "STEP"};
static const char *const LFOSHAPE_NAMES[N_LFOSHAPE] = {"TRI", "SQUARE", "RANDOM"};
static const char *const LFODEST_NAMES[N_LFODEST] = {"NONE", "CUTOFF", "OSC K1", "OSC K2", "OSC K3", "OSC K4"};
static const char *const FX_NAMES[N_FX] = {"CLIP", "DELAY", "REVERB"};
static const char *const GLO_NAMES[N_GLOITEM] = {"TEMPO", "CLOCK", "MIDI CH", "PANIC"};

void app_say(const char *a, const char *b);

/* --------------------------------------------------------------- settings --- */
static void settings_load(void)
{
    int n = plat_store_load(OBJ_PATCH, &patch, sizeof patch);
    if (n != (int)sizeof patch || patch.magic != PATCH_MAGIC)
        patch_defaults(&patch);
    voice_apply_osc_k(voices, &patch);
    voice_apply_env_times(voices, &patch, 44100.0f);
    voice_set_algo(voices, patch.osc_algo);
}

/* ----------------------------------------------------------------- helpers --- */
static int32_t clampi(int32_t v, int32_t lo, int32_t hi) { return v < lo ? lo : v > hi ? hi : v; }

static float step01(float cur, int32_t delta, float step)
{
    float v = cur + (float)delta * step;
    return fm_clampf(v, 0.0f, 1.0f);
}

static int step_enum(int cur, int32_t delta, int n)
{
    int v = (cur + (int)delta) % n;
    if (v < 0) v += n;
    return v;
}

/* Remembers a knob's full, unabbreviated name for title()'s transient popup (an OP-1/Digitakt-style "what did I
 * just touch" readout): shown at the top in place of the screen title for PARAM_POPUP_MS after any knob turn. */
static void touch_param(const char *name)
{
    uint32_t i;
    for (i = 0; i < 19u && name[i]; i++) last_param_name[i] = name[i];
    last_param_name[i] = 0;
    last_param_at = plat_ms();
}

/* ------------------------------------------------------------------ voices --- */
static void note_on(int8_t note, uint32_t now_ms)
{
    arp_note_in(&arp, voices, note, 1, now_ms);
}
static void note_off(int8_t note, uint32_t now_ms)
{
    arp_note_in(&arp, voices, note, 0, now_ms);
}

/* ------------------------------------------------------------------- input --- */
static int8_t octave = 0;

static void handle_key(uint32_t k, int on, uint32_t now_ms)
{
    int8_t note = (int8_t)(53 + (int32_t)k + 12 * octave); /* key 0 = F3, as the panel's PLAT_WHITE/BLACK_KEYS */
    if (seq.mode == SEQ_KEYS)
        seq_key_event(&seq, &arp, voices, note, on, ui_keys, now_ms);
    else if (on)
        seq_key_event(&seq, &arp, voices, note, on, ui_keys, now_ms);
}

static void midi_in(void)
{
    uint32_t pkt;
    int port;
    while (plat_midi_in(&pkt, &port)) {
        uint32_t st = (pkt >> 8) & 0xFFu, d1 = (pkt >> 16) & 0x7Fu, d2 = pkt >> 24;
        (void)port;
        if (st == 0xF8u) { /* MIDI clock: 24 per quarter note; only meaningful with clock_source = external */
            continue;      /* external clock sync is a natural follow-up; this alpha always runs its own tempo */
        }
        midi_last = pkt;
        midi_count++;
        if ((st & 0xF0u) == 0x90u && d2)
            note_on((int8_t)d1, plat_ms());
        else if ((st & 0xF0u) == 0x80u || ((st & 0xF0u) == 0x90u && !d2))
            note_off((int8_t)d1, plat_ms());
    }
}

/* per-screen encoder handling: each returns nonzero if it changed something worth a SAVE */
static int input_seq(uint32_t k, int32_t e)
{
    if (k == EN_SELECT) {
        if (e && seq.mode == SEQ_STEP) { seq_set_edit_step(&seq, (int)e); touch_param("EDIT STEP"); }
        else if (e) { seq_set_mode(&seq, (uint8_t)(seq.mode + (e > 0 ? 1 : N_SEQMODE - 1))); touch_param("SEQ MODE"); }
        app_say("SEQ", SEQMODE_NAMES[seq.mode]);
    } else if (k == EN_ALGO && seq.mode == SEQ_STEP && e) {
        seq_set_length(&seq, (uint8_t)clampi(seq.length + e, 2, NSTEPS));
        touch_param("SEQ LENGTH");
        app_say("LENGTH", "");
    } else if (k == EN_K4 && e) {
        seq.chord_hold = (uint8_t)!seq.chord_hold;
        touch_param("CHORD HOLD");
        app_say("HOLD", seq.chord_hold ? "ON" : "OFF");
    }
    return 0;
}

static int input_arp(uint32_t k, int32_t e)
{
    if (k == EN_SELECT && e) {
        arp.mode = (uint8_t)step_enum(arp.mode, e, N_ARPMODE);
        touch_param("ARP MODE");
        app_say("ARP", ARPMODE_NAMES[arp.mode]);
    } else if (k == EN_ALGO && e) {
        if (arp.mode == ARP_ARPEGGIATE) { arp.direction = (uint8_t)step_enum(arp.direction, e, N_ARPDIR); touch_param("ARP DIRECTION"); app_say("DIR", ARPDIR_NAMES[arp.direction]); }
        else if (arp.mode == ARP_TURING) { arp.tm_length = (uint8_t)clampi(arp.tm_length + e, 1, 16); touch_param("TURING LENGTH"); app_say("LENGTH", ""); }
    } else if (arp.mode == ARP_ARPEGGIATE) {
        if (k == EN_K1) { arp.subdiv = (uint8_t)step_enum(arp.subdiv, e, N_ARPSUBDIV); touch_param("SUBDIVISION"); app_say("SUBDIV", ""); }
        else if (k == EN_K2) { arp.octaves = (uint8_t)clampi(arp.octaves + e, 1, 4); touch_param("OCTAVES"); app_say("OCTAVES", ""); }
        else if (k == EN_K3) { arp.gate_len = step01(arp.gate_len, e, 0.02f); touch_param("GATE LENGTH"); }
        else if (k == EN_K4 && e) { arp.hold = (uint8_t)!arp.hold; touch_param("ARP HOLD"); app_say("HOLD", arp.hold ? "ON" : "OFF"); }
    } else if (arp.mode == ARP_TURING && k == EN_K1) {
        tm_set_probability(&arp.tm, step01(arp.tm.probability, e, 0.02f));
        touch_param("PROBABILITY");
    }
    return 0;
}

static const char *const SEL_PARAM_NAMES[4] = {"OSC PARAM 1", "OSC PARAM 2", "OSC PARAM 3", "OSC PARAM 4"};

static int input_sel(uint32_t k, int32_t e)
{
    if (k == EN_ALGO && e) {
        patch.osc_algo = (uint8_t)step_enum(patch.osc_algo, e, N_OSC);
        voice_set_algo(voices, patch.osc_algo);
        voice_apply_osc_k(voices, &patch);
        touch_param("ALGORITHM");
        app_say("ALGO", OSC_NAMES[patch.osc_algo]);
        return 1;
    }
    if (k >= EN_K1 && k <= EN_K4) {
        patch.osc_k[k - EN_K1] = step01(patch.osc_k[k - EN_K1], e, 0.02f);
        voice_apply_osc_k(voices, &patch);
        touch_param(SEL_PARAM_NAMES[k - EN_K1]);
        return 1;
    }
    return 0;
}

static int input_env(uint32_t k, int32_t e)
{
    int changed = 0;
    if (k == EN_K1) { patch.env_a = fm_clampf(patch.env_a + (float)e * 0.01f, 0.001f, 4.0f); touch_param("ATTACK"); changed = 1; }
    else if (k == EN_K2) { patch.env_d = fm_clampf(patch.env_d + (float)e * 0.01f, 0.001f, 4.0f); touch_param("DECAY"); changed = 1; }
    else if (k == EN_K3) { patch.env_s = step01(patch.env_s, e, 0.02f); touch_param("SUSTAIN"); changed = 1; }
    else if (k == EN_K4) { patch.env_r = fm_clampf(patch.env_r + (float)e * 0.01f, 0.001f, 4.0f); touch_param("RELEASE"); changed = 1; }
    if (changed) voice_apply_env_times(voices, &patch, 44100.0f);
    return changed;
}

static int input_edit(uint32_t k, int32_t e)
{
    if (k == EN_K1) { patch.filter_cutoff_hz = fm_clampf(patch.filter_cutoff_hz * fm_exp2f((float)e * 0.03f), 20.0f, 18000.0f); touch_param("CUTOFF"); return 1; }
    if (k == EN_K2) { patch.filter_reso = step01(patch.filter_reso, e, 0.02f); touch_param("RESONANCE"); return 1; }
    if (k == EN_K3) { patch.filter_env_amt = step01(patch.filter_env_amt, e, 0.02f); touch_param("ENV AMOUNT"); return 1; }
    if (k == EN_K4) { patch.filter_keytrack = step01(patch.filter_keytrack, e, 0.02f); touch_param("KEY TRACK"); return 1; }
    return 0;
}

static int input_lfo(uint32_t k, int32_t e)
{
    if (k == EN_ALGO && e) { patch.lfo_shape = (uint8_t)step_enum(patch.lfo_shape, e, N_LFOSHAPE); touch_param("LFO SHAPE"); app_say("LFO", LFOSHAPE_NAMES[patch.lfo_shape]); return 1; }
    if (k == EN_SELECT && e) { patch.lfo_dest = (uint8_t)step_enum(patch.lfo_dest, e, N_LFODEST); touch_param("LFO DESTINATION"); app_say("DEST", LFODEST_NAMES[patch.lfo_dest]); return 1; }
    if (k == EN_K1) { patch.lfo_rate_hz = fm_clampf(patch.lfo_rate_hz * fm_exp2f((float)e * 0.05f), 0.02f, 20.0f); touch_param("LFO RATE"); return 1; }
    if (k == EN_K2) { patch.lfo_depth = step01(patch.lfo_depth, e, 0.02f); touch_param("LFO DEPTH"); return 1; }
    return 0;
}

static const char *const FX_PARAM_NAMES[4] = {"FX PARAM 1", "FX PARAM 2", "FX PARAM 3", "FX PARAM 4"};

static int input_fx(uint32_t k, int32_t e)
{
    if (k == EN_ALGO && e) { patch.fx_algo = (uint8_t)step_enum(patch.fx_algo, e, N_FX); touch_param("FX ALGORITHM"); app_say("FX", FX_NAMES[patch.fx_algo]); return 1; }
    if (k >= EN_K1 && k <= EN_K4) { patch.fx_k[k - EN_K1] = step01(patch.fx_k[k - EN_K1], e, 0.02f); touch_param(FX_PARAM_NAMES[k - EN_K1]); return 1; }
    return 0;
}

static int input_glo(uint32_t k, int32_t e)
{
    if (k == EN_SELECT && e) { glo_item = (int8_t)step_enum(glo_item, e, N_GLOITEM); return 0; }
    if (k != EN_ALGO || !e) return 0;
    switch (glo_item) {
    case GLO_TEMPO: patch.tempo_bpm = fm_clampf(patch.tempo_bpm + (float)e, 20.0f, 300.0f); touch_param("TEMPO"); return 1;
    case GLO_CLOCK: patch.clock_source = (uint8_t)step_enum(patch.clock_source, e, N_CLOCKSRC); touch_param("CLOCK SOURCE"); return 1;
    case GLO_MIDICH: patch.midi_channel = (uint8_t)step_enum(patch.midi_channel, e, 16); touch_param("MIDI CHANNEL"); return 1;
    case GLO_PANIC: voice_all_off(voices); arp_panic(&arp, voices); app_say("PANIC", ""); return 0;
    default: return 0;
    }
}

static void input(void)
{
    uint32_t keys = plat_keys(), btn = plat_buttons(), k;
    int32_t e;

    for (k = 0; k < NKEYS; k++) {
        uint32_t bit = 1u << k;
        if ((keys & bit) && !(ui_keys & bit)) handle_key(k, 1, plat_ms());
        else if (!(keys & bit) && (ui_keys & bit)) handle_key(k, 0, plat_ms());
    }
    for (k = 0; k < NB; k++) {
        uint32_t bit = 1u << k;
        if (!(btn & bit) || (ui_btn & bit)) continue;
        if (k == B_OCTDN) { octave = (int8_t)clampi(octave - 1, -3, 3); app_say("OCTAVE", ""); }
        else if (k == B_OCTUP) { octave = (int8_t)clampi(octave + 1, -3, 3); app_say("OCTAVE", ""); }
        else if (k == B_PLAY) {
            seq_play(&seq, &arp, voices, !seq.running);
            /* PLAY/STOP doubles as panic: the one reliable way to silence a stuck note (a KEYS/chord-hold latch,
             * say), whichever way the transport goes and whichever SEQ sub-mode is active. */
            voice_all_off(voices);
            arp_panic(&arp, voices);
            app_say(seq.running ? "PLAY" : "STOP", "");
        }
        else if (k == B_REC) { seq_toggle_rec(&seq); app_say("REC", seq.recording ? "ON" : "OFF"); }
        else if (k == B_SAVE) {
            if (plat_store_save(OBJ_PATCH, &patch, sizeof patch) == 0) { patch_dirty = 0; app_say("SAVED", ""); }
            else app_say("SAVE", "FAILED");
        }
        else if (k == B_FX) screen = SCR_FX;
        else if (k == B_SEL) screen = SCR_SEL;
        else if (k == B_ENV) screen = SCR_ENV;
        else if (k == B_LFO) screen = SCR_LFO;
        else if (k == B_EDIT) screen = SCR_EDIT;
        else if (k == B_GLO) screen = SCR_GLO;
        else if (k == B_HOME) screen = SCR_HOME;
        else if (k == B_ARP) screen = SCR_ARP;
        else if (k == B_SEQ) {
            /* pressing SEQ again while already there cycles KEYS/STEP: once in STEP, SELECT is repurposed to
             * choose a step (see input_seq), so it can move forward into STEP but not back out of it. */
            if (screen == SCR_SEQ) { seq_set_mode(&seq, (uint8_t)(seq.mode + 1)); app_say("SEQ", SEQMODE_NAMES[seq.mode]); }
            screen = SCR_SEQ;
        }
        ui_redraw = 1;
    }
    for (k = 0; k < NE; k++) {
        if ((e = plat_enc((int)k)) == 0) continue;
        ui_turns[k] += e;
        ui_turned_at[k] = plat_ms();
        ui_redraw = 1;
        if (k == EN_PRESET) continue; /* reserved for a future preset bank */
        switch (screen) {
        case SCR_SEQ: patch_dirty |= (uint8_t)input_seq(k, e); break;
        case SCR_ARP: patch_dirty |= (uint8_t)input_arp(k, e); break;
        case SCR_SEL: patch_dirty |= (uint8_t)input_sel(k, e); break;
        case SCR_ENV: patch_dirty |= (uint8_t)input_env(k, e); break;
        case SCR_EDIT: patch_dirty |= (uint8_t)input_edit(k, e); break;
        case SCR_LFO: patch_dirty |= (uint8_t)input_lfo(k, e); break;
        case SCR_FX: patch_dirty |= (uint8_t)input_fx(k, e); break;
        case SCR_GLO: patch_dirty |= (uint8_t)input_glo(k, e); break;
        default: break;
        }
    }
    if (keys != ui_keys || btn != ui_btn) ui_redraw = 1;
    ui_keys = keys;
    ui_btn = btn;
    plat_glow(1);
    plat_leds(btn | (patch_dirty ? 1u << B_SAVE : 0u) | (seq.running ? LED_PLAY_GREEN : 0u), keys);
}

void app_input_only(void) { input(); }

/* ------------------------------------------------------------------- audio --- */
static float lfo_process(void)
{
    float v;
    lfo_phase += patch.lfo_rate_hz / 44100.0f;
    if (lfo_phase >= 1.0f) {
        lfo_phase -= 1.0f;
        lfo_rng ^= lfo_rng << 13; lfo_rng ^= lfo_rng >> 17; lfo_rng ^= lfo_rng << 5;
        lfo_sh_value = (float)(int32_t)lfo_rng * (1.0f / 2147483648.0f);
    }
    switch (patch.lfo_shape) {
    case LFO_SQUARE: v = lfo_phase < 0.5f ? 1.0f : -1.0f; break;
    case LFO_RANDOM: v = lfo_sh_value; break;
    default: v = 4.0f * fm_fabsf(lfo_phase - 0.5f) - 1.0f; break; /* triangle */
    }
    return v;
}

void app_render(int32_t *lr, uint32_t n, uint32_t master_q12)
{
    uint32_t i;
    float gain = (float)master_q12 / 4096.0f;
    midi_in();
    for (i = 0; i < n; i++) {
        float lfo_v = lfo_process();
        float s;
        seq_tick_sample(&seq, &arp, voices, &patch, plat_ms());
        arp_tick_sample(&arp, voices, &patch, plat_ms());
        s = voice_render_sample(voices, &patch, 44100.0f, lfo_v);
        s = fx_process(&fx, &patch, s, 44100.0f);
        s = fm_clampf(s * gain, -1.0f, 1.0f);
        lr[2 * i] = (int32_t)(s * 8000000.0f);
        lr[2 * i + 1] = (int32_t)(s * 8000000.0f);
    }
}

void app_panic(void)
{
    voice_all_off(voices);
    arp_panic(&arp, voices);
}

/* ------------------------------------------------------------------- draw --- */
static void itoa_dec(int32_t v, char *out)
{
    static const char DIG[] = "0123456789";
    char buf[12];
    int32_t n = 0, j = 0;
    uint32_t u = (uint32_t)(v < 0 ? -v : v);
    if (v < 0) out[j++] = '-';
    do { buf[n++] = DIG[u % 10u]; u /= 10u; } while (u && n < 11);
    while (n) out[j++] = buf[--n];
    out[j] = 0;
}

/* A rotary dial, real-pot sweep: 0 -> 210 deg (7 o'clock), 1 -> 510 deg i.e. 150 deg (5 o'clock), sweeping
 * clockwise the long way through 12 o'clock (300 deg of travel, a 60 deg dead zone at the bottom, same as a
 * real potentiometer). 0 deg is straight up; angle increases clockwise. A dim full ring, a brighter filled arc
 * from the dead-zone start to the current value, and a center-to-edge line at the exact value -- plain
 * pixels/lines only (device/gfx.c has no circle or arc primitive), no anti-aliasing: this is for clarity over
 * polish. */
#define DIAL_START_DEG 210.0f
#define DIAL_SWEEP_DEG 300.0f
static void dial_point(int32_t cx, int32_t cy, int32_t r, float deg, int32_t *x, int32_t *y)
{
    float rad = deg * (FM_PI / 180.0f);
    *x = cx + (int32_t)(r * fm_sinf(rad));
    *y = cy - (int32_t)(r * fm_cosf(rad));
}

static void dial(int32_t cx, int32_t cy, int32_t r, float value01)
{
    int32_t i, steps = 40;
    float cur_deg = DIAL_START_DEG + DIAL_SWEEP_DEG * fm_clampf(value01, 0.0f, 1.0f);
    for (i = 0; i <= steps; i++) {
        int32_t x, y;
        dial_point(cx, cy, r, DIAL_START_DEG + DIAL_SWEEP_DEG * (float)i / (float)steps, &x, &y);
        cv_pset(x, y, C_LINE);
    }
    steps = 1 + (int32_t)(DIAL_SWEEP_DEG * value01 / 6.0f);
    for (i = 0; i <= steps; i++) {
        int32_t x, y;
        dial_point(cx, cy, r, DIAL_START_DEG + (cur_deg - DIAL_START_DEG) * (float)i / (float)steps, &x, &y);
        cv_pset(x, y, C_HI);
        cv_pset(x, y - 1, C_HI); /* a two-pixel-thick arc: a single row of pixels reads as a dotted line, not a fill */
    }
    {
        int32_t x, y;
        dial_point(cx, cy, r, cur_deg, &x, &y);
        cv_line(cx, cy, x, y, C_WHITE);
    }
}

#define KNOB_R 18
#define KNOB_CY 168
static void knob(int32_t col, const char *label, float value01, const char *valtext)
{
    int32_t cx = 30 + col * 58;
    dial(cx, KNOB_CY, KNOB_R, value01);
    cv_text(cx - text_w(&FONT_XS, label) / 2, KNOB_CY + KNOB_R + 6, &FONT_XS, label, C_GRAY);
    if (valtext) cv_text(cx - text_w(&FONT_XS, valtext) / 2, KNOB_CY + KNOB_R + 18, &FONT_XS, valtext, C_WHITE);
}

static void knob_num(int32_t col, const char *label, float value01, float lo, float hi, const char *unit)
{
    char t[16];
    int32_t v = (int32_t)(lo + value01 * (hi - lo));
    static const char DIG[] = "0123456789";
    int32_t n = 0, neg = v < 0;
    uint32_t u = (uint32_t)(neg ? -v : v);
    char buf[12];
    do { buf[n++] = DIG[u % 10u]; u /= 10u; } while (u && n < 10);
    { int32_t j = 0; if (neg) t[j++] = '-'; while (n) t[j++] = buf[--n]; t[j] = 0; if (unit) { int32_t k2 = j; while (*unit) t[k2++] = *unit++; t[k2] = 0; } }
    knob(col, label, value01, t);
}

static void title(const char *sub)
{
    if (last_param_at && plat_ms() - last_param_at < PARAM_POPUP_MS) {
        cv_text(8, 6, &FONT_B, last_param_name, C_HI);
        return;
    }
    {
        int32_t x = cv_text(8, 6, &FONT_B, SCR_NAMES[screen], C_WHITE);
        if (sub) { cv_text(x + 6, 6, &FONT_XS, "/", C_DIM); cv_text(x + 14, 6, &FONT_B, sub, C_HI); }
    }
}

/* Every option in a named-choice list (mode, algorithm, direction...), the current one highlighted (filled,
 * inverted text); scrolled/centred so the current choice is always visible when the list is longer than fits.
 * x, w: the list's left edge and width, so two lists can sit side by side on one screen (ARP's mode + direction,
 * LFO's shape + destination). */
#define LIST_VISIBLE 5
#define LIST_ROW_H 18
static void list_options(int32_t x, int32_t w, int32_t y, const char *const *names, int n, int current)
{
    int32_t visible = n < LIST_VISIBLE ? n : LIST_VISIBLE;
    int32_t top = current - visible / 2, i;
    if (top > n - visible) top = n - visible;
    if (top < 0) top = 0;
    for (i = 0; i < visible; i++) {
        int32_t idx = top + i, ry = y + i * LIST_ROW_H;
        int on = idx == current;
        cv_rect(x, ry, w, LIST_ROW_H - 2, on ? C_HI : C_LINE);
        cv_text(x + 4, ry + 2, &FONT_S, names[idx], on ? C_BLACK : C_GRAY);
    }
}

static void draw_seq_screen(void)
{
    int32_t i;
    title(0);
    list_options(8, 100, 36, SEQMODE_NAMES, N_SEQMODE, seq.mode);
    if (seq.mode == SEQ_KEYS) {
        knob(3, "HOLD", seq.chord_hold ? 1.0f : 0.0f, seq.chord_hold ? "ON" : "OFF");
    } else {
        for (i = 0; i < seq.length; i++) {
            uint16_t c = (uint8_t)i == seq.playhead && seq.running ? C_WHITE
                        : (uint8_t)i == seq.edit_step ? C_AMB
                        : seq.steps[i].note != NOTE_NONE ? C_HI : C_LINE;
            cv_rect(120 + (i % 8) * 14, 36 + (i / 8) * 22, 12, 20, c);
        }
        knob_num(1, "LENGTH", (float)(seq.length - 2) / (float)(NSTEPS - 2), 2, NSTEPS, "");
    }
}

static void draw_arp_screen(void)
{
    title(0);
    list_options(8, 110, 36, ARPMODE_NAMES, N_ARPMODE, arp.mode);
    if (arp.mode == ARP_ARPEGGIATE) {
        list_options(124, 108, 36, ARPDIR_NAMES, N_ARPDIR, arp.direction);
        knob(0, "SUBDIV", (float)arp.subdiv / (float)(N_ARPSUBDIV - 1), ARPSUBDIV_NAMES[arp.subdiv]);
        knob_num(1, "OCTAVES", (float)(arp.octaves - 1) / 3.0f, 1, 4, "");
        knob(2, "GATE", arp.gate_len, 0);
        knob(3, "HOLD", arp.hold ? 1.0f : 0.0f, arp.hold ? "ON" : "OFF");
    } else if (arp.mode == ARP_TURING) {
        knob_num(0, "LENGTH", (float)(arp.tm_length - 1) / 15.0f, 1, 16, "");
        knob(1, "PROB", arp.tm.probability, 0);
    }
}

static void draw_sel_screen(void)
{
    title(0);
    list_options(8, 224, 36, OSC_NAMES, N_OSC, patch.osc_algo);
    knob(0, "K1", patch.osc_k[0], 0);
    knob(1, "K2", patch.osc_k[1], 0);
    knob(2, "K3", patch.osc_k[2], 0);
    knob(3, "K4", patch.osc_k[3], 0);
}

static void draw_env_screen(void)
{
    title(0);
    knob_num(0, "ATK", patch.env_a / 4.0f, 0, 4000, "ms");
    knob_num(1, "DCY", patch.env_d / 4.0f, 0, 4000, "ms");
    knob(2, "SUS", patch.env_s, 0);
    knob_num(3, "REL", patch.env_r / 4.0f, 0, 4000, "ms");
}

static void draw_edit_screen(void)
{
    char t[16];
    float cutoff01 = (fm_log2f(patch.filter_cutoff_hz) - fm_log2f(20.0f)) / (fm_log2f(18000.0f) - fm_log2f(20.0f));
    title(0);
    itoa_dec((int32_t)patch.filter_cutoff_hz, t);
    strcat(t, "Hz"); /* t is 16 bytes; filter_cutoff_hz is clamped under 18000, so this always fits */
    knob(0, "CUT", cutoff01, t);
    knob(1, "RES", patch.filter_reso, 0);
    knob(2, "AMT", patch.filter_env_amt, 0);
    knob(3, "KEY", patch.filter_keytrack, 0);
}

static void draw_lfo_screen(void)
{
    char t[16];
    float rate01 = (fm_log2f(patch.lfo_rate_hz) - fm_log2f(0.02f)) / (fm_log2f(20.0f) - fm_log2f(0.02f));
    title(0);
    list_options(8, 110, 36, LFOSHAPE_NAMES, N_LFOSHAPE, patch.lfo_shape);
    list_options(124, 108, 36, LFODEST_NAMES, N_LFODEST, patch.lfo_dest);
    itoa_dec((int32_t)(patch.lfo_rate_hz * 100.0f), t);
    strcat(t, "cHz");
    knob(0, "RATE", rate01, t);
    knob(1, "DEPTH", patch.lfo_depth, 0);
}

static void draw_fx_screen(void)
{
    title(0);
    list_options(8, 100, 36, FX_NAMES, N_FX, patch.fx_algo);
    knob(0, "K1", patch.fx_k[0], 0);
    knob(1, "K2", patch.fx_k[1], 0);
    knob(2, "K3", patch.fx_k[2], 0);
    knob(3, "K4", patch.fx_k[3], 0);
}

static void draw_glo_screen(void)
{
    title(0);
    list_options(8, 110, 36, GLO_NAMES, N_GLOITEM, glo_item);
    if (glo_item == GLO_TEMPO) knob_num(3, "BPM", (patch.tempo_bpm - 20.0f) / 280.0f, 20, 300, "");
    else if (glo_item == GLO_CLOCK) cv_text(124, 40, &FONT_S, patch.clock_source == CLOCK_INTERNAL ? "INTERNAL" : "EXTERNAL", C_HI);
    else if (glo_item == GLO_MIDICH) knob_num(3, "MIDI CH", (float)patch.midi_channel / 15.0f, 1, 16, "");
}

static void draw_home_screen(void)
{
    char t[12];
    int32_t n = (int)patch.tempo_bpm, i = 0, neg = 0;
    uint32_t u;
    static const char DIG[] = "0123456789";
    char buf[8];
    title(0);
    u = (uint32_t)(neg ? -n : n);
    do { buf[i++] = DIG[u % 10u]; u /= 10u; } while (u);
    { int32_t j = 0; while (i) t[j++] = buf[--i]; t[j] = 0; }
    cv_text(8, 40, &FONT_XS, "TEMPO", C_GRAY);
    cv_text(8, 54, &FONT_S, t, C_HI);
    cv_text(70, 40, &FONT_XS, "OCTAVE", C_GRAY);
    cv_text(70, 54, &FONT_S, octave < 0 ? "-" : "+", C_HI); /* a rough sign; the exact count is secondary on HOME */
    cv_text(140, 40, &FONT_XS, "DIRTY", C_GRAY);
    cv_text(140, 54, &FONT_S, patch_dirty ? "YES" : "NO", patch_dirty ? C_AMB : C_DIM);
}

static void draw(void)
{
    char t[24];
    uint32_t now = plat_ms();
    cv_begin(240, 240, C_BLACK);
    if (now < msg_until) {
        int32_t x = cv_text(10, 6, &FONT_B, msg[0], C_WHITE);
        cv_text(x + 8, 6, &FONT_B, msg[1], C_HI);
    } else {
        switch (screen) {
        case SCR_SEQ: draw_seq_screen(); break;
        case SCR_ARP: draw_arp_screen(); break;
        case SCR_SEL: draw_sel_screen(); break;
        case SCR_ENV: draw_env_screen(); break;
        case SCR_EDIT: draw_edit_screen(); break;
        case SCR_LFO: draw_lfo_screen(); break;
        case SCR_FX: draw_fx_screen(); break;
        case SCR_GLO: draw_glo_screen(); break;
        default: draw_home_screen(); break;
        }
    }
    (void)t;
    cv_blit(0, 0);
}

void app_ui_init(void)
{
    lcd_fill(0, 0, 240, 240, C_BLACK);
    ui_redraw = 1;
}

void app_frame(void)
{
    uint32_t now;
    int param_popup_expired;
    input();
    now = plat_ms();
    param_popup_expired = last_param_at && now - last_param_at >= PARAM_POPUP_MS;
    if (ui_redraw || (msg_until && now >= msg_until) || param_popup_expired) {
        if (now >= msg_until) msg_until = 0;
        if (param_popup_expired) last_param_at = 0; /* one redraw back to the screen title, not one every frame after */
        ui_redraw = 0;
        draw();
    }
}

void app_say(const char *a, const char *b)
{
    uint32_t i;
    for (i = 0; i < 23u && a && a[i]; i++) msg[0][i] = a[i];
    msg[0][i] = 0;
    for (i = 0; i < 23u && b && b[i]; i++) msg[1][i] = b[i];
    msg[1][i] = 0;
    msg_until = plat_ms() + 900u;
    ui_redraw = 1;
}

void app_init(void)
{
    int i;
    voice_init_all(voices);
    seq_init(&seq);
    arp_init(&arp);
    fx_init(&fx);
    for (i = 0; i < NE; i++) ui_turns[i] = 0;
    settings_load();
}

#ifdef PLAT_HOST
#include <stdlib.h>
int app_expect(const char *what, int *got)
{
    if (!strcmp(what, "screen")) *got = screen;
    else if (!strcmp(what, "octave")) *got = octave;
    else if (!strcmp(what, "dirty")) *got = patch_dirty;
    else if (!strcmp(what, "osc_algo")) *got = patch.osc_algo;
    else if (!strcmp(what, "arp_mode")) *got = arp.mode;
    else if (!strcmp(what, "seq_mode")) *got = seq.mode;
    else if (!strcmp(what, "seq_running")) *got = seq.running;
    else if (!strcmp(what, "seq_recording")) *got = seq.recording;
    else if (!strcmp(what, "any_voice_active")) *got = voice_any_active(voices);
    else if (!strncmp(what, "turns", 5)) *got = ui_turns[atoi(what + 5) % NE];
    else return 0;
    return 1;
}
#endif
