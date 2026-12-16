/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 the Crescent project */
/* Live Performance Capture & Deterministic Replay over Crescent USB-MIDI SysEx.
 *
 * Included from crescent/app.c after octave, dr_rng, fx, and preset.h are defined.
 * Zero overhead when inactive (single perf_cap_active byte check); ISR-safe SPSC ring
 * captures incoming external MIDI without XIP calls; main-loop flush checks plat_sysex_room()
 * so USB stalls never block audio or UI.
 *
 * Wire protocol (inside F0 7D 43 52 <cmd> <seq> <pack7(body)> F7):
 *   0x0A CAP_START()          -> 0x4A: live capture context (build, screen, octave, seq, RNG seeds, held notes)
 *   0x0B CAP_STOP()           -> 0x4B: capture footer (duration_ms, events_sent, events_dropped, build, peak_cpu)
 *   0x0C CAP_GET_SEQ(chunk)   -> 0x4C: chunked sparse step-sequencer pattern
 *   0x0D CAP_RESTORE_CTX(buf) -> 0x4D: restore exact screen/octave/freezes/seq/RNG seeds/held notes (for replay)
 *   0x0E CAP_RESTORE_SEQ(buf) -> 0x4E: restore sparse step-sequencer pattern (for replay)
 *   0x5B (unsolicited, seq=0) : batched live performance events:
 *        [dt_ms:u16 LE][type:u8][payload...]
 *          type 0x00 NOP    : 0 B (65535 ms time extension)
 *          type 0x01 KEYS   : 4 B (u32 LE 27-bit physical key mask)
 *          type 0x02 BTN    : 2 B (u16 LE 14-bit button mask)
 *          type 0x03 ENC    : 2 B (u8 role, i8 delta)
 *          type 0x04 MASTER : 2 B (u16 LE 0..4096 master pot)
 *          type 0x05 MIDI   : 4 B (u8 port, u8 status, u8 d1, u8 d2)
 *   (Full initial patch WITH globals reuses existing GET_SLOT(0xFD) and PUT_BEGIN/CHUNK/COMMIT(0xFD).) */
#pragma once

#define CAP_VER            1u
#define CAP_EV_NOP         0x00u
#define CAP_EV_KEYS        0x01u
#define CAP_EV_BTN         0x02u
#define CAP_EV_ENC         0x03u
#define CAP_EV_MASTER      0x04u
#define CAP_EV_MIDI        0x05u
#define CAP_EV_BUF_CAP     160u
#define CAP_MASTER_DB      32

static uint32_t cap_session;
static uint32_t cap_t0;
static uint32_t cap_last_ms;
static uint32_t cap_sent;
static uint32_t cap_dropped;
static uint32_t cap_prev_keys;
static uint16_t cap_prev_btn;
static uint16_t cap_prev_master;
static uint8_t  cap_ev_buf[CAP_EV_BUF_CAP];
static uint16_t cap_ev_len;

static void cap_put_u16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
}

static void cap_put_u32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
    p[2] = (uint8_t)((v >> 16) & 0xFFu);
    p[3] = (uint8_t)((v >> 24) & 0xFFu);
}

static uint16_t cap_get_u16(const uint8_t *p)
{
    return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}

static uint32_t cap_get_u32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static int perf_cap_try_flush(void)
{
    uint32_t packed_len;
    if (cap_ev_len == 0u) return 1;
    packed_len = 7u + (((uint32_t)cap_ev_len + 6u) / 7u) * 8u;
    if (plat_sysex_room() < packed_len) return 0;
    sx_reply(0x1Bu, 0u, cap_ev_buf, cap_ev_len); /* wire cmd = 0x5B, seq = 0 */
    cap_ev_len = 0u;
    return 1;
}

static void perf_cap_push(uint32_t now_ms, uint8_t type, const uint8_t *pay, uint32_t plen)
{
    uint32_t dt = (now_ms >= cap_last_ms) ? (now_ms - cap_last_ms) : 0u;
    uint32_t need, i;
    if (!perf_cap_active) return;

    while (dt > 65535u) {
        if (cap_ev_len + 3u > CAP_EV_BUF_CAP && !perf_cap_try_flush()) {
            cap_dropped++;
            return;
        }
        cap_ev_buf[cap_ev_len++] = 0xFFu;
        cap_ev_buf[cap_ev_len++] = 0xFFu;
        cap_ev_buf[cap_ev_len++] = CAP_EV_NOP;
        dt -= 65535u;
        cap_last_ms += 65535u;
    }

    need = 3u + plen;
    if (cap_ev_len + need > CAP_EV_BUF_CAP && !perf_cap_try_flush()) {
        cap_dropped++;
        return;
    }
    cap_put_u16(cap_ev_buf + cap_ev_len, (uint16_t)dt);
    cap_ev_buf[cap_ev_len + 2u] = type;
    for (i = 0; i < plen; i++) cap_ev_buf[cap_ev_len + 3u + i] = pay[i];
    cap_ev_len = (uint16_t)(cap_ev_len + need);
    cap_last_ms = now_ms;
    cap_sent++;
}

static void perf_cap_on_keys(uint32_t keys, uint32_t now_ms)
{
    uint8_t b[4];
    if (!perf_cap_active || keys == cap_prev_keys) return;
    cap_prev_keys = keys;
    cap_put_u32(b, keys);
    perf_cap_push(now_ms, CAP_EV_KEYS, b, 4u);
}

static void perf_cap_on_btn(uint32_t btn, uint32_t now_ms)
{
    uint8_t b[2];
    uint16_t bm = (uint16_t)(btn & 0xFFFFu);
    if (!perf_cap_active || bm == cap_prev_btn) return;
    cap_prev_btn = bm;
    cap_put_u16(b, bm);
    perf_cap_push(now_ms, CAP_EV_BTN, b, 2u);
}

static void perf_cap_on_enc(uint32_t role, int32_t delta, uint32_t now_ms)
{
    uint8_t b[2];
    if (!perf_cap_active || delta == 0) return;
    if (delta > 127) delta = 127;
    if (delta < -127) delta = -127;
    b[0] = (uint8_t)role;
    b[1] = (uint8_t)(int8_t)delta;
    perf_cap_push(now_ms, CAP_EV_ENC, b, 2u);
}

static void perf_cap_flush(uint32_t now_ms)
{
    uint16_t m;
    int32_t dm;
    if (!perf_cap_active) return;

    /* Auto-stop cleanly if USB host disconnects or resets. */
    if (plat_usb_session() != cap_session) {
        perf_cap_active = 0u;
        cap_ev_len = 0u;
        return;
    }

    /* Drain lock-free ISR MIDI-in ring. */
    while (cap_midi_r != cap_midi_w) {
        uint8_t idx = (uint8_t)(cap_midi_r & (CAP_MIDI_Q - 1u));
        uint32_t pkt = cap_midi_pkt[idx];
        uint32_t tms = cap_midi_ms[idx];
        uint8_t b[4];
        b[0] = cap_midi_port[idx];
        b[1] = (uint8_t)((pkt >> 8) & 0xFFu);
        b[2] = (uint8_t)((pkt >> 16) & 0x7Fu);
        b[3] = (uint8_t)((pkt >> 24) & 0x7Fu);
        cap_midi_r++;
        perf_cap_push(tms, CAP_EV_MIDI, b, 4u);
    }

    /* Track meaningful MASTER pot moves (deadband avoids ADC jitter spam). */
    m = (uint16_t)plat_master();
    dm = (int32_t)m - (int32_t)cap_prev_master;
    if (dm >= CAP_MASTER_DB || dm <= -CAP_MASTER_DB) {
        uint8_t b[2];
        cap_prev_master = m;
        cap_put_u16(b, m);
        perf_cap_push(now_ms, CAP_EV_MASTER, b, 2u);
    }

    (void)perf_cap_try_flush();
}

static uint32_t perf_cap_pack_seq(uint8_t *dst, uint32_t cap)
{
    uint32_t pos = 0u, s, k;
    for (s = 0; s < NSTEPS; s++) {
        uint8_t cnt = 0u;
        for (k = 0; k < STEP_NOTES; k++)
            if (seq.steps[s].notes[k] != NOTE_NONE) cnt++;
        if (cnt == 0u) continue;
        if (pos + 2u + cnt > cap) break;
        dst[pos++] = (uint8_t)s;
        dst[pos++] = cnt;
        for (k = 0; k < STEP_NOTES; k++)
            if (seq.steps[s].notes[k] != NOTE_NONE)
                dst[pos++] = (uint8_t)seq.steps[s].notes[k];
    }
    return pos;
}

static int perf_cap_sysex(uint8_t cmd, uint8_t seq_n, const uint8_t *req, uint32_t rlen)
{
    uint8_t *rep = ui_scratch + 1600u; /* disjoint from preset_buf[0..1023], sx_tx_buf[1024..1343], req[1344..1599] */

    if (cmd == 0x0Au) { /* CAP_START -> live context header */
        uint32_t now = plat_ms();
        uint32_t pos = 0u, i;
        uint8_t flags = 0u, hn;

        cap_session = plat_usb_session();
        cap_t0 = now;
        cap_last_ms = now;
        cap_sent = 0u;
        cap_dropped = 0u;
        cap_ev_len = 0u;
        cap_midi_r = cap_midi_w;
        cap_prev_keys = plat_keys();
        cap_prev_btn = (uint16_t)(plat_buttons() & 0xFFFFu);
        cap_prev_master = (uint16_t)plat_master();
        perf_cap_active = 1u;

        if (patch.fx_freeze)  flags |= 0x01u;
        if (patch.fx2_freeze) flags |= 0x02u;
        if (seq.running)      flags |= 0x04u;
        if (seq.recording)    flags |= 0x08u;
        flags |= (uint8_t)((seq.hold_mode & 3u) << 4);

        rep[pos++] = CAP_VER;
        cap_put_u32(rep + pos, (uint32_t)FM1B_BUILD); pos += 4u;
        rep[pos++] = screen;
        rep[pos++] = (uint8_t)octave;
        rep[pos++] = (uint8_t)glo_item;
        rep[pos++] = flags;
        rep[pos++] = seq.mode;
        rep[pos++] = seq.length;
        rep[pos++] = seq.rate;
        rep[pos++] = seq.edit_step;
        rep[pos++] = seq.playhead;
        cap_put_u16(rep + pos, cap_prev_master); pos += 2u;
        cap_put_u32(rep + pos, cap_prev_keys); pos += 4u;
        cap_put_u16(rep + pos, cap_prev_btn); pos += 2u;
        cap_put_u32(rep + pos, arp.tm.rng_state); pos += 4u;
        cap_put_u32(rep + pos, arp.mb.rng); pos += 4u;
        cap_put_u32(rep + pos, arp.rt_rng); pos += 4u;
        cap_put_u32(rep + pos, lfo_mb_rng); pos += 4u;
        cap_put_u32(rep + pos, dr_rng); pos += 4u;
        cap_put_u32(rep + pos, fx.slot[0].grain_rng); pos += 4u;

        {
            uint32_t hn_pos = pos++;
            hn = 0u;
            for (i = 0; i < ARP_MAX_HELD && hn < 16u; i++) {
                if (arp.held[i] != NOTE_NONE) {
                    rep[pos++] = (uint8_t)arp.held[i];
                    hn++;
                }
            }
            rep[hn_pos] = hn;
        }

        sx_reply(cmd, seq_n, rep, pos);
        return 1;
    }

    if (cmd == 0x0Bu) { /* CAP_STOP -> footer stats */
        uint32_t dur = perf_cap_active ? (plat_ms() - cap_t0) : 0u;
        if (perf_cap_active) (void)perf_cap_try_flush();
        perf_cap_active = 0u;
        cap_ev_len = 0u;
        cap_put_u32(rep + 0u, dur);
        cap_put_u32(rep + 4u, cap_sent);
        cap_put_u32(rep + 8u, cap_dropped);
        cap_put_u32(rep + 12u, (uint32_t)FM1B_BUILD);
        rep[16] = (uint8_t)(perf_cmax > 255u ? 255u : perf_cmax);
        rep[17] = perf_c1_max;
        rep[18] = perf_c2_max;
        cap_put_u16(rep + 19u, (uint16_t)(plat_xruns() & 0xFFFFu));
        sx_reply(cmd, seq_n, rep, 21u);
        return 1;
    }

    if (cmd == 0x0Cu && rlen >= 1u) { /* CAP_GET_SEQ(chunk) */
        uint8_t chunk = req[0];
        uint32_t total = perf_cap_pack_seq(preset_buf, PRESET_SLOT_SZ);
        uint32_t off = (uint32_t)chunk * 180u;
        uint32_t pos = 0u, take = 0u, i;
        rep[pos++] = chunk;
        cap_put_u16(rep + pos, (uint16_t)total); pos += 2u;
        if (off < total) {
            take = total - off;
            if (take > 180u) take = 180u;
            for (i = 0; i < take; i++) rep[pos++] = preset_buf[off + i];
        }
        sx_reply(cmd, seq_n, rep, pos);
        return 1;
    }

    if (cmd == 0x0Du && rlen >= 47u) { /* CAP_RESTORE_CTX(body) */
        uint32_t f, i;
        uint8_t flags = req[8];
        uint8_t hn = req[46];
        int8_t hnotes[16];
        if (hn > 16u) hn = 16u;
        if (47u + hn > rlen) hn = (uint8_t)(rlen - 47u);
        for (i = 0; i < hn; i++) hnotes[i] = (int8_t)req[47u + i];

        f = plat_lock();
        if (req[5] < N_SCREEN) screen = req[5];
        octave = (int8_t)clampi((int32_t)(int8_t)req[6], -3, 3);
        if (req[7] < N_GLOITEM) glo_item = (int8_t)req[7];
        patch.fx_freeze  = (uint8_t)((flags & 0x01u) != 0u);
        patch.fx2_freeze = (uint8_t)((flags & 0x02u) != 0u);
        seq.hold_mode    = (uint8_t)(((flags >> 4) & 3u) % N_HOLDMODE);
        if (req[9] < N_SEQMODE) seq_set_mode(&seq, req[9]);
        if (req[10] >= 2u && req[10] <= NSTEPS) seq_set_length(&seq, req[10]);
        if (req[11] < N_SEQRATE) seq.rate = req[11];
        if (req[12] < NSTEPS) seq.edit_step = req[12];
        if (req[13] < NSTEPS) seq.playhead = req[13];
        if (cap_get_u32(req + 22u)) arp.tm.rng_state = cap_get_u32(req + 22u);
        if (cap_get_u32(req + 26u)) arp.mb.rng = cap_get_u32(req + 26u);
        if (cap_get_u32(req + 30u)) arp.rt_rng = cap_get_u32(req + 30u);
        if (cap_get_u32(req + 34u)) lfo_mb_rng = cap_get_u32(req + 34u);
        if (cap_get_u32(req + 38u)) dr_rng = cap_get_u32(req + 38u);
        if (cap_get_u32(req + 42u)) fx.slot[0].grain_rng = cap_get_u32(req + 42u);
        seq.recording = (uint8_t)((flags & 0x08u) != 0u);
        seq_play(&seq, &arp, voices, (flags & 0x04u) ? 1 : 0);
        if (!(flags & 0x04u)) {
            arp_held_set(&arp, voices, hnotes, hn);
            if (seq.hold_mode == HOLD_CHORD) {
                uint32_t j = 0u;
                for (i = 0; i < ARP_MAX_HELD; i++) seq.chord_notes[i] = NOTE_NONE;
                for (i = 0; i < hn && j < ARP_MAX_HELD; i++)
                    if (hnotes[i] != NOTE_NONE) seq.chord_notes[j++] = hnotes[i];
            }
        }
        boot_splash_until = 0u;
        plat_unlock(f);

        ui_redraw = 1;
        rep[0] = 0u;
        sx_reply(cmd, seq_n, rep, 1u);
        return 1;
    }

    if (cmd == 0x0Eu && rlen >= 1u) { /* CAP_RESTORE_SEQ(flags, sparse steps...) */
        uint32_t f = plat_lock();
        uint32_t pos = 1u, s, k;
        if (req[0] & 0x01u) {
            for (s = 0; s < NSTEPS; s++)
                for (k = 0; k < STEP_NOTES; k++)
                    seq.steps[s].notes[k] = NOTE_NONE;
        }
        while (pos + 2u <= rlen) {
            uint8_t stp = req[pos++];
            uint8_t cnt = req[pos++];
            if (pos + cnt > rlen) break;
            if (stp < NSTEPS) {
                for (k = 0; k < STEP_NOTES; k++) seq.steps[stp].notes[k] = NOTE_NONE;
                for (k = 0; k < cnt && k < STEP_NOTES; k++) seq.steps[stp].notes[k] = (int8_t)req[pos + k];
            }
            pos += cnt;
        }
        plat_unlock(f);
        ui_redraw = 1;
        rep[0] = 0u;
        sx_reply(cmd, seq_n, rep, 1u);
        return 1;
    }

    return 0;
}
