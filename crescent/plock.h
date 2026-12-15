/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 the Crescent project */
/* STEP: Elektron-style absolute per-step parameter locks across all 43 LFODEST_* targets.
 * Included from crescent/app.c after LFODEST_*, OSC_*, FX_*, ARP_*, and formatting helpers. */
#pragma once

static patch_t eff_patch;
static uint32_t plock_last_sig = 0u;

static inline float plock_u(uint8_t val)
{
    return (float)(val <= PLOCK_VAL_MAX ? val : (uint8_t)PLOCK_VAL_MAX) * (1.0f / (float)PLOCK_VAL_MAX);
}

static inline uint8_t plock_from01(float u)
{
    int32_t v = (int32_t)(fm_clampf(u, 0.0f, 1.0f) * (float)PLOCK_VAL_MAX + 0.5f);
    if (v < 0) v = 0;
    if (v > (int32_t)PLOCK_VAL_MAX) v = (int32_t)PLOCK_VAL_MAX;
    return (uint8_t)v;
}

static inline int plock_u_to_idx(uint8_t val, int n)
{
    int idx;
    if (n <= 1) return 0;
    idx = ((int)val * (n - 1) + (int)(PLOCK_VAL_MAX / 2u)) / (int)PLOCK_VAL_MAX;
    if (idx < 0) idx = 0;
    if (idx >= n) idx = n - 1;
    return idx;
}

static inline uint8_t plock_idx_to_u(int idx, int n)
{
    if (n <= 1) return 0u;
    if (idx < 0) idx = 0;
    if (idx >= n) idx = n - 1;
    return (uint8_t)((idx * (int)PLOCK_VAL_MAX + (n - 1) / 2) / (n - 1));
}

/* Log conversions matching EDIT cutoff (5..18000 Hz) & ENV/LFO times. */
#define PLOCK_CUT_LOG2  11.813781f /* log2(18000 / 5) */
#define PLOCK_ENV_LOG2  11.965784f /* log2(4.0 / 0.001) */
#define PLOCK_GRIS_LOG2  9.965784f /* log2(1.0 / 0.001) */
#define PLOCK_GFAL_LOG2  8.058894f /* log2(4.0 / 0.015) */
#define PLOCK_LFOR_LOG2  9.965784f /* log2(20.0 / 0.02) */
#define PLOCK_LASR_LOG2  9.643856f /* log2(4.0 / 0.005) */

static inline float plock_log_f(float u, float lo, float log2_span, float hi)
{
    return fm_clampf(lo * fm_exp2f(u * log2_span), lo, hi);
}

static inline uint8_t plock_dest_voice_bit(uint8_t d)
{
    if (d == LFODEST_OSCKA || d == LFODEST_OSCKS) return 5u;
    if (d >= LFODEST_OSCK1 && d <= LFODEST_OSCK4) return 1u;
    if (d >= LFODEST_ENV_ATK && d <= LFODEST_ENV_SHP) return 2u;
    return 0u;
}

static float plock_cutoff_from_u(uint8_t val)
{
    return plock_log_f(plock_u(val), 5.0f, PLOCK_CUT_LOG2, 18000.0f);
}

static uint8_t plock_cutoff_to_u(float hz)
{
    float c = fm_clampf(hz, 5.0f, 18000.0f);
    return plock_from01((fm_log2f(c) - fm_log2f(5.0f)) * (1.0f / PLOCK_CUT_LOG2));
}

static float plock_log_from_u(uint8_t val, float lo, float log2_span, float hi)
{
    return plock_log_f(plock_u(val), lo, log2_span, hi);
}

static uint8_t plock_log_to_u(float v, float lo, float log2_span, float hi)
{
    float c = fm_clampf(v, lo, hi);
    return plock_from01((fm_log2f(c) - fm_log2f(lo)) / log2_span);
}

/* Number of discrete items for enum/integer destinations, or 0 for continuous (2% per click). */
static int plock_discrete_n(uint8_t dest)
{
    switch (dest) {
    case LFODEST_FX1_FRZ:
    case LFODEST_FX2_FRZ:
        return 2;
    case LFODEST_SEQ_RATE:
        return N_SEQRATE;
    case LFODEST_SEQ_LEN:
        return NSTEPS - 1; /* 2..64 -> 63 stops */
    case LFODEST_OSCKA:
        if (osc_is_plaits(patch.osc_algo)) return N_PLAITS_ALGOS;
        if (patch.osc_algo == OSC_RINGS) return N_RINGS_MODEL;
        return 0;
    case LFODEST_OSCKS:
        if (patch.osc_algo == OSC_SAMPLER) {
            int n = (int)sampler_bank_n_inst(sampler_active_bank());
            return n > 1 ? n : 0;
        }
        if (patch.osc_algo == OSC_RINGS) return N_RINGS_MODEL;
        return 0;
    case LFODEST_FXKA:
    case LFODEST_FX2_KA: {
        uint8_t fa = (dest == LFODEST_FX2_KA) ? patch.fx2_algo : patch.fx_algo;
        if (fa == FX_DISTORT) return N_DIST;
        if (fa == FX_RING_MOD) return N_RM_MODE;
        if (fa == FX_SAP) return N_SAP_MODE;
        if (fx_has_pitch_freeze(fa)) return 49; /* -24..+24 st */
        return 0;
    }
    case LFODEST_ARPK1:
        if (arp.mode == ARP_ARPEGGIATE) return N_ARPSUBDIV;
        return 0;
    case LFODEST_ARPK2:
        if (arp.mode == ARP_ARPEGGIATE) return 4; /* octaves 1..4 */
        return 0;
    case LFODEST_ARPK4:
        if (arp.mode == ARP_ARPEGGIATE) return N_ARPDIR;
        if (arp.mode == ARP_TURING) return 4; /* range 1..4 */
        return 0;
    case LFODEST_ARPKS:
        if (arp.mode == ARP_ARPEGGIATE) return N_ARPPAT;
        if (arp.mode == ARP_TURING) return TM_MAX_LEN;
        if (arp.mode == ARP_MARBLES) return MARBLES_MAX_LEN;
        if (arp.mode == ARP_DRONE) return MARBLES_MAX_LEN;
        return 0;
    case LFODEST_LFOK1:
        if (patch.lfo_shape == LFO_STEPS) return N_LFODIV;
        if ((patch.lfo_shape == LFO_TRIANGLE || patch.lfo_shape == LFO_SQUARE) && patch.lfo_sync) return N_LFOSYNC;
        return 0;
    case LFODEST_LFOKA:
        if (patch.lfo_shape == LFO_STEPS) return LFO_STEPS_MAX;
        if (patch.lfo_shape == LFO_MARBLES) return MARBLES_MAX_LEN;
        return 0;
    default:
        return 0;
    }
}

/* Current base patch/arp/seq value mapped into 0..PLOCK_VAL_MAX for smooth jump-free lock entry & OFF display. */
static __attribute__((noinline)) uint8_t plock_base_val(uint8_t dest)
{
    switch (dest) {
    case LFODEST_CUTOFF:    return plock_cutoff_to_u(patch.filter_cutoff_hz);
    case LFODEST_FLT_RESO:
        return filter_has_bipolar_reso(patch.filter_type)
            ? plock_from01(0.5f + 0.5f * patch.filter_reso)
            : plock_from01(patch.filter_reso);
    case LFODEST_FLT_DRIVE: return plock_from01(patch.filter_drive);
    case LFODEST_FLT_KEY:   return plock_from01(patch.filter_keytrack);
    case LFODEST_FLT_ENV:   return plock_from01(0.5f + 0.5f * patch.filter_env_amt);
    case LFODEST_OSCK1:     return plock_from01(patch.osc_k[0]);
    case LFODEST_OSCK2:     return plock_from01(patch.osc_k[1]);
    case LFODEST_OSCK3:     return plock_from01(patch.osc_k[2]);
    case LFODEST_OSCK4:     return plock_from01(osc_is_plaits(patch.osc_algo) ? patch.osc_aux_mix : patch.osc_k[3]);
    case LFODEST_OSCKS:
        if (patch.osc_algo == OSC_SAMPLER) {
            int n = (int)sampler_bank_n_inst(sampler_active_bank());
            return plock_idx_to_u((int)patch.sampler_inst, n);
        }
        if (patch.osc_algo == OSC_RINGS) return plock_idx_to_u((int)patch.rings_model, N_RINGS_MODEL);
        return plock_from01(patch.osc_aux_mix);
    case LFODEST_OSCKA:
        if (osc_is_plaits(patch.osc_algo)) return plock_idx_to_u((int)plaits_order_pos(patch.osc_algo), N_PLAITS_ALGOS);
        if (patch.osc_algo == OSC_RINGS) return plock_idx_to_u((int)patch.rings_model, N_RINGS_MODEL);
        if (patch.osc_algo == OSC_RIFTIA) return plock_from01((float)patch.riftia_twist * 0.01f);
        if (osc_is_rains(patch.osc_algo)) return plock_from01((float)patch.rains_body * 0.01f);
        if (patch.osc_algo == OSC_DRYAD) return plock_from01((float)patch.dryad_morph * 0.01f);
        if (patch.osc_algo == OSC_TRYAD) return plock_from01((float)patch.tryad_morph * 0.01f);
        return 0u;
    case LFODEST_ENV_ATK:
        return patch.env_mode == ENVMODE_GATE
            ? plock_log_to_u(patch.gate_rise, 0.001f, PLOCK_GRIS_LOG2, 1.0f)
            : plock_log_to_u(patch.env_a, 0.001f, PLOCK_ENV_LOG2, 4.0f);
    case LFODEST_ENV_DCY:
        return patch.env_mode == ENVMODE_GATE
            ? plock_log_to_u(patch.gate_fall, 0.015f, PLOCK_GFAL_LOG2, 4.0f)
            : plock_log_to_u(patch.env_d, 0.001f, PLOCK_ENV_LOG2, 4.0f);
    case LFODEST_ENV_SUS:
        return plock_from01(patch.env_mode == ENVMODE_GATE ? patch.gate_hold : patch.env_s);
    case LFODEST_ENV_REL:
        return patch.env_mode == ENVMODE_GATE
            ? plock_from01(patch.gate_ring)
            : plock_log_to_u(patch.env_r, 0.001f, PLOCK_ENV_LOG2, 4.0f);
    case LFODEST_ENV_SHP:
        return patch.env_mode == ENVMODE_GATE
            ? plock_from01(0.5f + 0.5f * patch.filter_env_amt)
            : plock_from01(patch.env_shape);
    case LFODEST_FXK1: return plock_from01(patch.fx_k[0]);
    case LFODEST_FXK2: return plock_from01(patch.fx_k[1]);
    case LFODEST_FXK3: return plock_from01(patch.fx_k[2]);
    case LFODEST_FXK4: return plock_from01(patch.fx_k[3]);
    case LFODEST_FXKS: return plock_from01(patch.fx_mix);
    case LFODEST_FXKA:
        if (patch.fx_algo == FX_DISTORT) return plock_idx_to_u((int)patch.fx_dist_type, N_DIST);
        if (patch.fx_algo == FX_RING_MOD) return plock_idx_to_u((int)patch.fx_dist_type % N_RM_MODE, N_RM_MODE);
        if (patch.fx_algo == FX_SAP) return plock_idx_to_u((int)patch.fx_dist_type % N_SAP_MODE, N_SAP_MODE);
        if (fx_has_pitch_freeze(patch.fx_algo)) return plock_from01(fx_pitch_norm01(patch.fx_pitch));
        return plock_from01(patch.fx_width);
    case LFODEST_FX1_FRZ: return patch.fx_freeze ? (uint8_t)PLOCK_VAL_MAX : 0u;
    case LFODEST_REV_DCY: return plock_from01(patch.rev_decay);
    case LFODEST_REV_LO:  return plock_from01(patch.rev_lo_damp);
    case LFODEST_REV_HI:  return plock_from01(patch.rev_hi_damp);
    case LFODEST_REV_WID: return plock_from01(patch.rev_width);
    case LFODEST_REV_MIX: return plock_from01(patch.reverb_send);
    case LFODEST_FX2_KA:
        if (patch.fx2_algo == FX_DISTORT) return plock_idx_to_u((int)patch.fx2_dist_type, N_DIST);
        if (patch.fx2_algo == FX_RING_MOD) return plock_idx_to_u((int)patch.fx2_dist_type % N_RM_MODE, N_RM_MODE);
        if (patch.fx2_algo == FX_SAP) return plock_idx_to_u((int)patch.fx2_dist_type % N_SAP_MODE, N_SAP_MODE);
        if (fx_has_pitch_freeze(patch.fx2_algo)) return plock_from01(fx_pitch_norm01(patch.fx2_pitch));
        return plock_from01(patch.fx2_width);
    case LFODEST_FX2_FRZ: return patch.fx2_freeze ? (uint8_t)PLOCK_VAL_MAX : 0u;
    case LFODEST_ARPK1:
        if (arp.mode == ARP_ARPEGGIATE) return plock_idx_to_u((int)arp.subdiv, N_ARPSUBDIV);
        if (arp.mode == ARP_TURING) return plock_from01(arp.tm.probability);
        if (arp.mode == ARP_MARBLES) return plock_from01(arp.mb.gates);
        if (arp.mode == ARP_RAINTREE) return plock_from01(arp.rt_speed);
        if (arp.mode == ARP_DRONE) return plock_from01(mod_rate_k01(arp.dr_rate, arp.dr_div));
        return 0u;
    case LFODEST_ARPK2:
        if (arp.mode == ARP_ARPEGGIATE) return plock_idx_to_u((int)arp.octaves - 1, 4);
        if (arp.mode == ARP_TURING) return plock_from01(arp.tm_accent);
        if (arp.mode == ARP_MARBLES) return plock_from01(arp.mb.deja_vu);
        if (arp.mode == ARP_RAINTREE) return plock_from01(arp.rt_centre);
        if (arp.mode == ARP_DRONE) return plock_from01(arp.dr_dejavu);
        return 0u;
    case LFODEST_ARPK3:
        if (arp.mode == ARP_ARPEGGIATE) return plock_from01(arp.gate_len);
        if (arp.mode == ARP_TURING) return plock_from01(arp.tm_legato);
        if (arp.mode == ARP_MARBLES) return plock_from01(arp.mb.bias);
        if (arp.mode == ARP_RAINTREE) return plock_from01(arp.rt_spread);
        if (arp.mode == ARP_DRONE) return plock_from01(arp.dr_bias);
        return 0u;
    case LFODEST_ARPK4:
        if (arp.mode == ARP_ARPEGGIATE) return plock_idx_to_u((int)arp.direction, N_ARPDIR);
        if (arp.mode == ARP_TURING) return plock_idx_to_u((int)arp.tm_range - 1, 4);
        if (arp.mode == ARP_MARBLES) return plock_from01(arp.mb.spread);
        if (arp.mode == ARP_RAINTREE) return plock_from01(arp.rt_bend);
        if (arp.mode == ARP_DRONE) return plock_from01(arp.dr_depth);
        return 0u;
    case LFODEST_ARPKS:
        if (arp.mode == ARP_ARPEGGIATE) return plock_idx_to_u((int)arp.pattern, N_ARPPAT);
        if (arp.mode == ARP_TURING) return plock_idx_to_u((int)arp.tm_length - 1, TM_MAX_LEN);
        if (arp.mode == ARP_MARBLES) return plock_idx_to_u((int)arp.mb.length - 1, MARBLES_MAX_LEN);
        if (arp.mode == ARP_DRONE) return plock_idx_to_u((int)arp.dr_length - 1, MARBLES_MAX_LEN);
        return 0u;
    case LFODEST_LFOK1:
        if (patch.lfo_shape == LFO_MARBLES) return plock_from01(mod_rate_k01(patch.lfo_mb_rate, patch.lfo_div));
        if (patch.lfo_shape == LFO_STEPS) return plock_idx_to_u((int)patch.lfo_div, N_LFODIV);
        if (patch.lfo_shape == LFO_ASR) return plock_log_to_u(patch.lfo_asr_attack, 0.005f, PLOCK_LASR_LOG2, 4.0f);
        if (patch.lfo_sync) return plock_idx_to_u((int)patch.lfo_sync_div, N_LFOSYNC);
        return plock_log_to_u(patch.lfo_rate_hz, 0.02f, PLOCK_LFOR_LOG2, 20.0f);
    case LFODEST_LFOK2:
        if (patch.lfo_shape == LFO_MARBLES) return plock_from01(patch.lfo_mb_dejavu);
        if (patch.lfo_shape == LFO_ASR) return plock_from01(patch.lfo_asr_sustain * 0.25f);
        return plock_from01(patch.lfo_depth);
    case LFODEST_LFOK3:
        if (patch.lfo_shape == LFO_MARBLES) return plock_from01(patch.lfo_mb_bias);
        if (patch.lfo_shape == LFO_ASR) return plock_log_to_u(patch.lfo_asr_release, 0.005f, PLOCK_LASR_LOG2, 4.0f);
        return plock_from01(0.5f + 0.5f * patch.lfo_fade);
    case LFODEST_LFOK4:
        if (patch.lfo_shape == LFO_ASR) return plock_from01(patch.lfo_asr_slope);
        return plock_from01(patch.lfo_depth);
    case LFODEST_LFOKA:
        if (patch.lfo_shape == LFO_STEPS) return plock_idx_to_u((int)patch.lfo_st_length - 1, LFO_STEPS_MAX);
        if (patch.lfo_shape == LFO_MARBLES) return plock_idx_to_u((int)patch.lfo_mb_length - 1, MARBLES_MAX_LEN);
        return 0u;
    case LFODEST_SEQ_LEN:  return plock_idx_to_u((int)seq.length - 2, NSTEPS - 1);
    case LFODEST_SEQ_RATE: return plock_idx_to_u((int)seq.rate, N_SEQRATE);
    default: return 0u;
    }
}

/* Step K4 LOCK value. cur_val < 0 means currently unlocked (starts smoothly from base +/- 1 step).
 * Returning -1 means unlocked (CCW one click past 0% clears the lock back to OFF). */
static int plock_step_val(uint8_t dest, int cur_val, int32_t e)
{
    int disc = plock_discrete_n(dest);
    if (disc > 1) {
        if (cur_val < 0) {
            int bi = plock_u_to_idx(plock_base_val(dest), disc);
            int ni = clampi(bi + e, 0, disc - 1);
            return (int)plock_idx_to_u(ni, disc);
        }
        {
            int ci = plock_u_to_idx((uint8_t)cur_val, disc);
            if (e < 0 && ci == 0) return -1; /* CCW past first item -> OFF (unlock) */
            if (e < 0 && ci + e < 0) return 0; /* land cleanly on item 0 first */
            return (int)plock_idx_to_u(clampi(ci + e, 0, disc - 1), disc);
        }
    }
    if (cur_val < 0) {
        int bv = (int)plock_base_val(dest);
        return (int)clampi(bv + e * 4, 0, (int)PLOCK_VAL_MAX);
    }
    if (e < 0 && cur_val == 0) return -1; /* CCW past 0% -> OFF (unlock) */
    if (e < 0 && cur_val + e * 4 < 0) return 0; /* land cleanly on 0% first */
    return (int)clampi(cur_val + e * 4, 0, (int)PLOCK_VAL_MAX);
}

/* Apply a single absolute P-Lock (continuous float u in 0..1) onto an effective patch_t copy. */
static __attribute__((noinline)) void plock_apply_dest_patch_u(patch_t *p, uint8_t dest, float u)
{
    uint8_t val = plock_from01(u);
    switch (dest) {
    case LFODEST_CUTOFF:    p->filter_cutoff_hz = plock_log_f(u, 5.0f, PLOCK_CUT_LOG2, 18000.0f); break;
    case LFODEST_FLT_RESO:
        p->filter_reso = filter_has_bipolar_reso(p->filter_type) ? (2.0f * u - 1.0f) : u;
        break;
    case LFODEST_FLT_DRIVE: p->filter_drive = u; break;
    case LFODEST_FLT_KEY:   p->filter_keytrack = u; break;
    case LFODEST_FLT_ENV:   p->filter_env_amt = 2.0f * u - 1.0f; break;
    case LFODEST_OSCK1:     p->osc_k[0] = u; break;
    case LFODEST_OSCK2:     p->osc_k[1] = u; break;
    case LFODEST_OSCK3:     p->osc_k[2] = u; break;
    case LFODEST_OSCK4:
        if (osc_is_plaits(p->osc_algo)) p->osc_aux_mix = u;
        else p->osc_k[3] = u;
        break;
    case LFODEST_OSCKS:
        if (p->osc_algo == OSC_SAMPLER) {
            int n = (int)sampler_bank_n_inst(sampler_active_bank());
            if (n > 0) p->sampler_inst = (uint8_t)plock_u_to_idx(val, n);
        } else if (p->osc_algo == OSC_RINGS) {
            p->rings_model = (uint8_t)plock_u_to_idx(val, N_RINGS_MODEL);
        } else {
            p->osc_aux_mix = u;
        }
        break;
    case LFODEST_OSCKA:
        if (osc_is_plaits(p->osc_algo)) p->osc_algo = PLAITS_ORDER[plock_u_to_idx(val, N_PLAITS_ALGOS)];
        else if (p->osc_algo == OSC_RINGS) p->rings_model = (uint8_t)plock_u_to_idx(val, N_RINGS_MODEL);
        else if (p->osc_algo == OSC_RIFTIA) p->riftia_twist = (uint8_t)clampi((int32_t)(u * 100.0f + 0.5f), 0, 100);
        else if (osc_is_rains(p->osc_algo)) p->rains_body = (uint8_t)clampi((int32_t)(u * 100.0f + 0.5f), 0, 100);
        else if (p->osc_algo == OSC_DRYAD) p->dryad_morph = (uint8_t)clampi((int32_t)(u * 100.0f + 0.5f), 0, 100);
        else if (p->osc_algo == OSC_TRYAD) p->tryad_morph = (uint8_t)clampi((int32_t)(u * 100.0f + 0.5f), 0, 100);
        break;
    case LFODEST_ENV_ATK:
        if (p->env_mode == ENVMODE_GATE) p->gate_rise = plock_log_f(u, 0.001f, PLOCK_GRIS_LOG2, 1.0f);
        else p->env_a = plock_log_f(u, 0.001f, PLOCK_ENV_LOG2, 4.0f);
        break;
    case LFODEST_ENV_DCY:
        if (p->env_mode == ENVMODE_GATE) p->gate_fall = plock_log_f(u, 0.015f, PLOCK_GFAL_LOG2, 4.0f);
        else p->env_d = plock_log_f(u, 0.001f, PLOCK_ENV_LOG2, 4.0f);
        break;
    case LFODEST_ENV_SUS:
        if (p->env_mode == ENVMODE_GATE) p->gate_hold = u;
        else p->env_s = u;
        break;
    case LFODEST_ENV_REL:
        if (p->env_mode == ENVMODE_GATE) p->gate_ring = u;
        else p->env_r = plock_log_f(u, 0.001f, PLOCK_ENV_LOG2, 4.0f);
        break;
    case LFODEST_ENV_SHP:
        if (p->env_mode == ENVMODE_GATE) p->filter_env_amt = 2.0f * u - 1.0f;
        else p->env_shape = u;
        break;
    case LFODEST_FXK1: p->fx_k[0] = u; break;
    case LFODEST_FXK2: p->fx_k[1] = u; break;
    case LFODEST_FXK3: p->fx_k[2] = u; break;
    case LFODEST_FXK4: p->fx_k[3] = u; break;
    case LFODEST_FXKS: p->fx_mix = u; break;
    case LFODEST_FXKA:
        if (p->fx_algo == FX_DISTORT) p->fx_dist_type = (uint8_t)plock_u_to_idx(val, N_DIST);
        else if (p->fx_algo == FX_RING_MOD) p->fx_dist_type = (uint8_t)plock_u_to_idx(val, N_RM_MODE);
        else if (p->fx_algo == FX_SAP) p->fx_dist_type = (uint8_t)plock_u_to_idx(val, N_SAP_MODE);
        else if (fx_has_pitch_freeze(p->fx_algo)) p->fx_pitch = (int8_t)(-24 + plock_u_to_idx(val, 49));
        else p->fx_width = u;
        break;
    case LFODEST_FX1_FRZ: p->fx_freeze = (uint8_t)(val >= (PLOCK_VAL_MAX / 2u) ? 1u : 0u); break;
    case LFODEST_REV_DCY: p->rev_decay = u; break;
    case LFODEST_REV_LO:  p->rev_lo_damp = u; break;
    case LFODEST_REV_HI:  p->rev_hi_damp = u; break;
    case LFODEST_REV_WID: p->rev_width = u; break;
    case LFODEST_REV_MIX: p->reverb_send = u; break;
    case LFODEST_FX2_KA:
        if (p->fx2_algo == FX_DISTORT) p->fx2_dist_type = (uint8_t)plock_u_to_idx(val, N_DIST);
        else if (p->fx2_algo == FX_RING_MOD) p->fx2_dist_type = (uint8_t)plock_u_to_idx(val, N_RM_MODE);
        else if (p->fx2_algo == FX_SAP) p->fx2_dist_type = (uint8_t)plock_u_to_idx(val, N_SAP_MODE);
        else if (fx_has_pitch_freeze(p->fx2_algo)) p->fx2_pitch = (int8_t)(-24 + plock_u_to_idx(val, 49));
        else p->fx2_width = u;
        break;
    case LFODEST_FX2_FRZ: p->fx2_freeze = (uint8_t)(val >= (PLOCK_VAL_MAX / 2u) ? 1u : 0u); break;
    case LFODEST_LFOK1:
        if (p->lfo_shape == LFO_MARBLES) p->lfo_mb_rate = (uint8_t)(1 + clampi((int32_t)(u * 100.0f + 0.5f), 0, 100));
        else if (p->lfo_shape == LFO_STEPS) p->lfo_div = (uint8_t)plock_u_to_idx(val, N_LFODIV);
        else if (p->lfo_shape == LFO_ASR) p->lfo_asr_attack = plock_log_f(u, 0.005f, PLOCK_LASR_LOG2, 4.0f);
        else if (p->lfo_sync) p->lfo_sync_div = (uint8_t)plock_u_to_idx(val, N_LFOSYNC);
        else p->lfo_rate_hz = plock_log_f(u, 0.02f, PLOCK_LFOR_LOG2, 20.0f);
        break;
    case LFODEST_LFOK2:
        if (p->lfo_shape == LFO_MARBLES) p->lfo_mb_dejavu = u;
        else if (p->lfo_shape == LFO_ASR) p->lfo_asr_sustain = u * 4.0f;
        else p->lfo_depth = u;
        break;
    case LFODEST_LFOK3:
        if (p->lfo_shape == LFO_MARBLES) p->lfo_mb_bias = u;
        else if (p->lfo_shape == LFO_ASR) p->lfo_asr_release = plock_log_f(u, 0.005f, PLOCK_LASR_LOG2, 4.0f);
        else p->lfo_fade = 2.0f * u - 1.0f;
        break;
    case LFODEST_LFOK4:
        if (p->lfo_shape == LFO_ASR) p->lfo_asr_slope = u;
        else p->lfo_depth = u;
        break;
    case LFODEST_LFOKA:
        if (p->lfo_shape == LFO_STEPS) p->lfo_st_length = (uint8_t)(1 + plock_u_to_idx(val, LFO_STEPS_MAX));
        else if (p->lfo_shape == LFO_MARBLES) p->lfo_mb_length = (uint8_t)(1 + plock_u_to_idx(val, MARBLES_MAX_LEN));
        break;
    default: break;
    }
}

static inline void plock_apply_dest_patch(patch_t *p, uint8_t dest, uint8_t val)
{
    plock_apply_dest_patch_u(p, dest, plock_u(val));
}

static void plock_apply_patch(patch_t *p, const seq_t *s)
{
    uint8_t i;
    if (s->mode == SEQ_TAPE && s->store_kind == 1u) {
        const float inv_q8 = 1.0f / ((float)PLOCK_VAL_MAX * 256.0f);
        uint32_t w;
        for (w = s->tape.param_mask[0]; w; w &= w - 1u) {
            uint8_t d = (uint8_t)__builtin_ctz(w);
            if (d > 0u && s->tape.param_val[d] <= PLOCK_VAL_MAX)
                plock_apply_dest_patch_u(p, d, (float)s->tape.param_smooth[d] * inv_q8);
        }
        for (w = s->tape.param_mask[1]; w; w &= w - 1u) {
            uint8_t d = (uint8_t)(32u + (uint32_t)__builtin_ctz(w));
            if (d < N_LFODEST && s->tape.param_val[d] <= PLOCK_VAL_MAX)
                plock_apply_dest_patch_u(p, d, (float)s->tape.param_smooth[d] * inv_q8);
        }
        return;
    }
    for (i = 0u; i < s->active_n && i < PLOCK_PER_STEP; i++)
        plock_apply_dest_patch(p, s->active_locks[i].dest, s->active_locks[i].val);
}

/* Compute signature strictly over voice-sync targets (OSCK1..OSCKA -> bit 0, ENV_ATK..ENV_SHP -> bit 1).
 * Automating Filter/FX/LFO/ARP leaves this signature unchanged so voice_apply_plock_sync costs 0 CPU! */
static uint32_t plock_compute_voice_sig(const seq_t *s, int enabled, uint8_t *out_mask)
{
    uint32_t h = 0u;
    uint8_t i, mask = 0u;
    if (out_mask) *out_mask = 0u;
    if (!enabled) return 0u;
    if (s->mode == SEQ_TAPE && s->store_kind == 1u) {
        const uint32_t voice_bits = ((1u << (LFODEST_OSCKA - LFODEST_OSCK1 + 1u)) - 1u) << LFODEST_OSCK1
                                  | ((1u << (LFODEST_ENV_SHP - LFODEST_ENV_ATK + 1u)) - 1u) << LFODEST_ENV_ATK;
        uint32_t w = s->tape.param_mask[0] & voice_bits;
        if (!w) return 0u;
        h = 0x54415045u;
        for (; w; w &= w - 1u) {
            uint8_t d = (uint8_t)__builtin_ctz(w);
            mask |= plock_dest_voice_bit(d);
            h ^= ((uint32_t)d << 16) | (uint32_t)(s->tape.param_smooth[d] >> 7);
            h *= 16777619u;
        }
        if (out_mask) *out_mask = mask;
        return h ? h : 1u;
    }
    if (s->active_n == 0u) return 0u;
    for (i = 0u; i < s->active_n && i < PLOCK_PER_STEP; i++) {
        uint8_t d = s->active_locks[i].dest;
        uint8_t b = plock_dest_voice_bit(d);
        if (!b) continue;
        if (!h) h = 0x811C9DC5u;
        mask |= b;
        h ^= ((uint32_t)d << 8) | (uint32_t)s->active_locks[i].val;
        h *= 16777619u;
    }
    if (out_mask) *out_mask = mask;
    return h;
}

/* Temporary stack override for ARP K1..K4/KS P-Locks around arp_tick_* (zero extra SRAM, zero arp.c changes). */
typedef struct {
    uint8_t active, subdiv, octaves, direction, pattern, tm_length, tm_range, mb_len, dr_rate, dr_length;
    float gate_len, tm_prob, tm_accent, tm_legato, mb_gates, mb_djv, mb_bias, mb_spread;
    float rt_speed, rt_centre, rt_spread, rt_bend, dr_djv, dr_bias, dr_depth;
} arp_plock_snap_t;

static void plock_arp_apply_one_u(arp_t *a, uint8_t d, float u)
{
    uint8_t v = plock_from01(u);
    if (d == LFODEST_ARPK1) {
        if (a->mode == ARP_ARPEGGIATE) a->subdiv = (uint8_t)plock_u_to_idx(v, N_ARPSUBDIV);
        else if (a->mode == ARP_TURING) a->tm.probability = u;
        else if (a->mode == ARP_MARBLES) a->mb.gates = u;
        else if (a->mode == ARP_RAINTREE) a->rt_speed = u;
        else if (a->mode == ARP_DRONE) a->dr_rate = (uint8_t)(1 + clampi((int32_t)(u * 100.0f + 0.5f), 0, 100));
    } else if (d == LFODEST_ARPK2) {
        if (a->mode == ARP_ARPEGGIATE) a->octaves = (uint8_t)(1 + plock_u_to_idx(v, 4));
        else if (a->mode == ARP_TURING) a->tm_accent = u;
        else if (a->mode == ARP_MARBLES) a->mb.deja_vu = u;
        else if (a->mode == ARP_RAINTREE) a->rt_centre = u;
        else if (a->mode == ARP_DRONE) a->dr_dejavu = u;
    } else if (d == LFODEST_ARPK3) {
        if (a->mode == ARP_ARPEGGIATE) a->gate_len = 0.05f + 0.93f * u;
        else if (a->mode == ARP_TURING) a->tm_legato = u;
        else if (a->mode == ARP_MARBLES) a->mb.bias = u;
        else if (a->mode == ARP_RAINTREE) a->rt_spread = u;
        else if (a->mode == ARP_DRONE) a->dr_bias = u;
    } else if (d == LFODEST_ARPK4) {
        if (a->mode == ARP_ARPEGGIATE) a->direction = (uint8_t)plock_u_to_idx(v, N_ARPDIR);
        else if (a->mode == ARP_TURING) a->tm_range = (uint8_t)(1 + plock_u_to_idx(v, 4));
        else if (a->mode == ARP_MARBLES) a->mb.spread = u;
        else if (a->mode == ARP_RAINTREE) a->rt_bend = u;
        else if (a->mode == ARP_DRONE) a->dr_depth = u;
    } else if (d == LFODEST_ARPKS) {
        if (a->mode == ARP_ARPEGGIATE) a->pattern = (uint8_t)plock_u_to_idx(v, N_ARPPAT);
        else if (a->mode == ARP_TURING) a->tm_length = (uint8_t)(1 + plock_u_to_idx(v, TM_MAX_LEN));
        else if (a->mode == ARP_MARBLES) a->mb.length = (uint8_t)(1 + plock_u_to_idx(v, MARBLES_MAX_LEN));
        else if (a->mode == ARP_DRONE) a->dr_length = (uint8_t)(1 + plock_u_to_idx(v, MARBLES_MAX_LEN));
    }
}

static void plock_arp_push(arp_t *a, const seq_t *s, int enabled, arp_plock_snap_t *sn)
{
    uint8_t i, any = 0u;
    int is_tape = (s->mode == SEQ_TAPE && s->store_kind == 1u);
    sn->active = 0u;
    if (!enabled) return;
    if (is_tape) {
        uint32_t arp_m0 = (1u << LFODEST_ARPK1) | (1u << LFODEST_ARPK2) |
                          (1u << LFODEST_ARPK3) | (1u << LFODEST_ARPK4);
        uint32_t arp_m1 = (1u << (LFODEST_ARPKS - 32u));
        if (((s->tape.param_mask[0] & arp_m0) | (s->tape.param_mask[1] & arp_m1)) == 0u) return;
        any = 1u;
    } else {
        if (s->active_n == 0u) return;
        for (i = 0u; i < s->active_n && i < PLOCK_PER_STEP; i++) {
            uint8_t d = s->active_locks[i].dest;
            if (d >= LFODEST_ARPK1 && d <= LFODEST_ARPKS) { any = 1u; break; }
        }
    }
    if (!any) return;
    sn->active = 1u;
    sn->subdiv = a->subdiv; sn->octaves = a->octaves; sn->direction = a->direction; sn->pattern = a->pattern;
    sn->gate_len = a->gate_len;
    sn->tm_length = a->tm_length; sn->tm_range = a->tm_range;
    sn->tm_prob = a->tm.probability; sn->tm_accent = a->tm_accent; sn->tm_legato = a->tm_legato;
    sn->mb_len = a->mb.length; sn->mb_gates = a->mb.gates; sn->mb_djv = a->mb.deja_vu;
    sn->mb_bias = a->mb.bias; sn->mb_spread = a->mb.spread;
    sn->rt_speed = a->rt_speed; sn->rt_centre = a->rt_centre; sn->rt_spread = a->rt_spread; sn->rt_bend = a->rt_bend;
    sn->dr_rate = a->dr_rate; sn->dr_length = a->dr_length;
    sn->dr_djv = a->dr_dejavu; sn->dr_bias = a->dr_bias; sn->dr_depth = a->dr_depth;
    if (is_tape) {
        const float inv_q8 = 1.0f / ((float)PLOCK_VAL_MAX * 256.0f);
        for (i = LFODEST_ARPK1; i <= LFODEST_ARPKS; i++)
            if (s->tape.param_val[i] <= PLOCK_VAL_MAX)
                plock_arp_apply_one_u(a, i, (float)s->tape.param_smooth[i] * inv_q8);
    } else {
        for (i = 0u; i < s->active_n && i < PLOCK_PER_STEP; i++)
            plock_arp_apply_one_u(a, s->active_locks[i].dest, plock_u(s->active_locks[i].val));
    }
}

static void plock_arp_pop(arp_t *a, const arp_plock_snap_t *sn)
{
    if (!sn->active) return;
    a->subdiv = sn->subdiv; a->octaves = sn->octaves; a->direction = sn->direction; a->pattern = sn->pattern;
    a->gate_len = sn->gate_len;
    a->tm_length = sn->tm_length; a->tm_range = sn->tm_range;
    a->tm.probability = sn->tm_prob; a->tm_accent = sn->tm_accent; a->tm_legato = sn->tm_legato;
    a->mb.length = sn->mb_len; a->mb.gates = sn->mb_gates; a->mb.deja_vu = sn->mb_djv;
    a->mb.bias = sn->mb_bias; a->mb.spread = sn->mb_spread;
    a->rt_speed = sn->rt_speed; a->rt_centre = sn->rt_centre; a->rt_spread = sn->rt_spread; a->rt_bend = sn->rt_bend;
    a->dr_rate = sn->dr_rate; a->dr_length = sn->dr_length;
    a->dr_dejavu = sn->dr_djv; a->dr_bias = sn->dr_bias; a->dr_depth = sn->dr_depth;
}

static void plock_fmt_time(char *out, float sec)
{
    if (sec < 1.0f) {
        itoa_dec((int32_t)(sec * 1000.0f + 0.5f), out);
        str_append(out, "ms");
    } else {
        int32_t t10 = (int32_t)(sec * 10.0f + 0.5f);
        char f[4];
        itoa_dec(t10 / 10, out);
        str_append(out, ".");
        itoa_dec(t10 % 10, f);
        str_append(out, f);
        str_append(out, "s");
    }
}

static void plock_fmt_bipolar_pct(char *out, float v_m11)
{
    int32_t pct = (int32_t)(v_m11 * 100.0f + (v_m11 < 0.0f ? -0.5f : 0.5f));
    if (pct > 0) { out[0] = '+'; itoa_dec(pct, out + 1); }
    else itoa_dec(pct, out);
    str_append(out, "%");
}

/* Format an absolute P-Lock value in its target's real physical units (for K4 & LIST_SEQDEST). */
static __attribute__((noinline)) void plock_fmt_val(uint8_t dest, uint8_t val, char out[16])
{
    float u = plock_u(val);
    out[0] = 0;
    switch (dest) {
    case LFODEST_NONE:
        str_set(out, "---");
        return;
    case LFODEST_CUTOFF:
        fmt_hz_short(out, plock_cutoff_from_u(val));
        return;
    case LFODEST_FLT_RESO:
        if (filter_has_bipolar_reso(patch.filter_type)) { plock_fmt_bipolar_pct(out, 2.0f * u - 1.0f); return; }
        break;
    case LFODEST_FLT_ENV:
        plock_fmt_bipolar_pct(out, 2.0f * u - 1.0f);
        return;
    case LFODEST_ENV_ATK:
        plock_fmt_time(out, patch.env_mode == ENVMODE_GATE
                       ? plock_log_from_u(val, 0.001f, PLOCK_GRIS_LOG2, 1.0f)
                       : plock_log_from_u(val, 0.001f, PLOCK_ENV_LOG2, 4.0f));
        return;
    case LFODEST_ENV_DCY:
        plock_fmt_time(out, patch.env_mode == ENVMODE_GATE
                       ? plock_log_from_u(val, 0.015f, PLOCK_GFAL_LOG2, 4.0f)
                       : plock_log_from_u(val, 0.001f, PLOCK_ENV_LOG2, 4.0f));
        return;
    case LFODEST_ENV_REL:
        if (patch.env_mode != ENVMODE_GATE) {
            plock_fmt_time(out, plock_log_from_u(val, 0.001f, PLOCK_ENV_LOG2, 4.0f));
            return;
        }
        break;
    case LFODEST_ENV_SHP:
        if (patch.env_mode == ENVMODE_GATE) { plock_fmt_bipolar_pct(out, 2.0f * u - 1.0f); return; }
        break;
    case LFODEST_FX1_FRZ:
    case LFODEST_FX2_FRZ:
        str_set(out, val >= (PLOCK_VAL_MAX / 2u) ? "ON" : "OFF");
        return;
    case LFODEST_SEQ_RATE:
        str_set(out, SEQ_RATE_NAMES[plock_u_to_idx(val, N_SEQRATE)]);
        return;
    case LFODEST_SEQ_LEN:
        itoa_dec(2 + plock_u_to_idx(val, NSTEPS - 1), out);
        return;
    case LFODEST_OSCK1:
        if (patch.osc_algo == OSC_DRYAD) { str_set(out, dryad_couple_label(u)); return; }
        if (patch.osc_algo == OSC_TRYAD) { str_set(out, tryad_couple_label(u)); return; }
        break;
    case LFODEST_OSCK2:
        if (patch.osc_algo == OSC_DRYAD) { str_set(out, dryad_drive_label(u)); return; }
        if (patch.osc_algo == OSC_TRYAD) { str_set(out, tryad_drive_label(u)); return; }
        break;
    case LFODEST_OSCK3:
        if (patch.osc_algo == OSC_TRYAD) { str_set(out, tryad_ratio_label(u)); return; }
        break;
    case LFODEST_OSCK4:
        if (patch.osc_algo == OSC_DRYAD) { str_set(out, dryad_filter_label(u)); return; }
        if (patch.osc_algo == OSC_TRYAD) { str_set(out, tryad_filter_label(u)); return; }
        break;
    case LFODEST_OSCKA:
        if (osc_is_plaits(patch.osc_algo)) {
            const char *nm = OSC_NAMES[PLAITS_ORDER[plock_u_to_idx(val, N_PLAITS_ALGOS)]];
            str_copy(out, nm, 9);
            return;
        }
        if (patch.osc_algo == OSC_RINGS) {
            str_copy(out, RINGS_MODEL_NAMES[plock_u_to_idx(val, N_RINGS_MODEL)], 9);
            return;
        }
        break;
    case LFODEST_OSCKS:
        if (patch.osc_algo == OSC_SAMPLER) {
            const uint8_t *bank = sampler_active_bank();
            int n = (int)sampler_bank_n_inst(bank);
            if (n > 0) {
                const sampler_inst_t *inst = sampler_bank_inst(bank, (uint8_t)plock_u_to_idx(val, n));
                if (inst) { str_copy(out, inst->name, 9); return; }
            }
        } else if (patch.osc_algo == OSC_RINGS) {
            str_copy(out, RINGS_MODEL_NAMES[plock_u_to_idx(val, N_RINGS_MODEL)], 9);
            return;
        }
        break;
    case LFODEST_FXK1:
    case LFODEST_REV_DCY: {
        uint8_t fa = (dest == LFODEST_REV_DCY) ? patch.fx2_algo : patch.fx_algo;
        if (fa == FX_DRYAD) { str_set(out, dryad_couple_label(u)); return; }
        if (fa == FX_TRYAD) { str_set(out, tryad_couple_label(u)); return; }
        break;
    }
    case LFODEST_FXK2:
    case LFODEST_REV_LO: {
        uint8_t fa = (dest == LFODEST_REV_LO) ? patch.fx2_algo : patch.fx_algo;
        if (fa == FX_DRYAD) { str_set(out, dryad_drive_label(u)); return; }
        if (fa == FX_TRYAD) { str_set(out, tryad_drive_label(u)); return; }
        break;
    }
    case LFODEST_FXK3:
    case LFODEST_REV_HI: {
        uint8_t fa = (dest == LFODEST_REV_HI) ? patch.fx2_algo : patch.fx_algo;
        if (fa == FX_TRYAD) { str_set(out, tryad_ratio_label(u)); return; }
        break;
    }
    case LFODEST_FXK4:
    case LFODEST_REV_WID: {
        uint8_t fa = (dest == LFODEST_REV_WID) ? patch.fx2_algo : patch.fx_algo;
        if (fa == FX_DRYAD) { str_set(out, dryad_filter_label(u)); return; }
        if (fa == FX_TRYAD) { str_set(out, tryad_filter_label(u)); return; }
        break;
    }
    case LFODEST_FXKA:
    case LFODEST_FX2_KA: {
        uint8_t fa = (dest == LFODEST_FX2_KA) ? patch.fx2_algo : patch.fx_algo;
        if (fa == FX_DISTORT) { str_copy(out, DIST_NAMES[plock_u_to_idx(val, N_DIST)], 9); return; }
        if (fa == FX_RING_MOD) { str_set(out, RM_MODE_NAMES[plock_u_to_idx(val, N_RM_MODE)]); return; }
        if (fa == FX_SAP) { str_set(out, SAP_MODE_NAMES[plock_u_to_idx(val, N_SAP_MODE)]); return; }
        if (fx_has_pitch_freeze(fa)) {
            int st = -24 + plock_u_to_idx(val, 49);
            if (st > 0) { out[0] = '+'; itoa_dec(st, out + 1); }
            else itoa_dec(st, out);
            str_append(out, "st");
            return;
        }
        break;
    }
    case LFODEST_ARPK1:
        if (arp.mode == ARP_ARPEGGIATE) { str_set(out, ARPSUBDIV_NAMES[plock_u_to_idx(val, N_ARPSUBDIV)]); return; }
        break;
    case LFODEST_ARPK2:
        if (arp.mode == ARP_ARPEGGIATE) { itoa_dec(1 + plock_u_to_idx(val, 4), out); str_append(out, " OCT"); return; }
        break;
    case LFODEST_ARPK4:
        if (arp.mode == ARP_ARPEGGIATE) { str_copy(out, ARPDIR_NAMES[plock_u_to_idx(val, N_ARPDIR)], 8); return; }
        if (arp.mode == ARP_TURING) { itoa_dec(1 + plock_u_to_idx(val, 4), out); str_append(out, " OCT"); return; }
        break;
    case LFODEST_ARPKS:
        if (arp.mode == ARP_ARPEGGIATE) { itoa_dec(1 + plock_u_to_idx(val, N_ARPPAT), out); return; }
        if (arp.mode == ARP_TURING) { itoa_dec(1 + plock_u_to_idx(val, TM_MAX_LEN), out); return; }
        if (arp.mode == ARP_MARBLES || arp.mode == ARP_DRONE) { itoa_dec(1 + plock_u_to_idx(val, MARBLES_MAX_LEN), out); return; }
        break;
    case LFODEST_LFOK1:
        if (patch.lfo_shape == LFO_STEPS) { str_set(out, LFODIV_NAMES[plock_u_to_idx(val, N_LFODIV)]); return; }
        if (patch.lfo_shape == LFO_ASR) { plock_fmt_time(out, plock_log_from_u(val, 0.005f, PLOCK_LASR_LOG2, 4.0f)); return; }
        if ((patch.lfo_shape == LFO_TRIANGLE || patch.lfo_shape == LFO_SQUARE) && patch.lfo_sync) {
            str_set(out, LFO_SYNC_NAMES[plock_u_to_idx(val, N_LFOSYNC)]);
            return;
        }
        if (patch.lfo_shape == LFO_TRIANGLE || patch.lfo_shape == LFO_SQUARE) {
            fmt_hz_short(out, plock_log_from_u(val, 0.02f, PLOCK_LFOR_LOG2, 20.0f));
            return;
        }
        break;
    case LFODEST_LFOK3:
        if (patch.lfo_shape == LFO_ASR) { plock_fmt_time(out, plock_log_from_u(val, 0.005f, PLOCK_LASR_LOG2, 4.0f)); return; }
        if (patch.lfo_shape != LFO_MARBLES) { plock_fmt_bipolar_pct(out, 2.0f * u - 1.0f); return; }
        break;
    case LFODEST_LFOKA:
        if (patch.lfo_shape == LFO_STEPS) { itoa_dec(1 + plock_u_to_idx(val, LFO_STEPS_MAX), out); return; }
        if (patch.lfo_shape == LFO_MARBLES) { itoa_dec(1 + plock_u_to_idx(val, MARBLES_MAX_LEN), out); return; }
        break;
    default: break;
    }
    itoa_dec((int32_t)(u * 100.0f + 0.5f), out);
    str_append(out, "%");
}
