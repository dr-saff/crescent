/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 the Crescent project */
/* Unified TLV preset serializer, 64-slot OTA-safe Flash Preset Bank (PLAT_XDATA1 0xE5000..0xFBFFF),
 * power-loss-safe sector journal, glitch-free CRL2 TLV working-patch save log (with CRL1 upgrade),
 * Elektron-style Quick-Restore + Undo, and WebMIDI APP_SYSEX transport.
 *
 * Included from crescent/app.c after patch_defaults(), arp_pack(), arp_apply_loaded(),
 * patch_apply_loaded(), and app_say() are defined. */
#pragma once

/* ----------------------------------------------------------- Permanent TLV Tag Registry --- */
/* Wire rule (NEVER renumber existing tags; unknown tags from newer firmware are skipped safely):
 *   0x01..0x3F : 1-byte scalar (u8 / i8)                 -> 2 bytes on wire [tag][b0]
 *   0x40..0xBF : 4-byte little-endian IEEE-754 float     -> 5 bytes on wire [tag][f0..f3]
 *   0xC0..0xFE : variable-length blob                    -> 2 + len bytes   [tag][len][bytes...]
 *   0x00, 0xFF : end-of-stream sentinel */
enum {
    /* u8 / i8 preset parameters (0x01..0x37) */
    PTAG_OSC_ALGO       = 0x01,
    PTAG_SAMPLER_INST   = 0x02,
    PTAG_RINGS_MODEL    = 0x03,
    PTAG_VOICE_MODE     = 0x04,
    PTAG_ENV_MODE       = 0x05,
    PTAG_FILTER_TYPE    = 0x06,
    PTAG_LFO_SHAPE      = 0x07,
    PTAG_LFO_DEST       = 0x08,
    PTAG_LFO_DIV        = 0x09,
    PTAG_LFO_TM_LEN     = 0x0A,
    PTAG_LFO_MB_LEN     = 0x0B,
    PTAG_LFO_ST_LEN     = 0x0C,
    PTAG_FX_ALGO        = 0x0D,
    PTAG_FX_DIST_TYPE   = 0x0E,
    PTAG_FX_PITCH       = 0x0F,
    PTAG_FX2_ALGO       = 0x10,
    PTAG_FX2_DIST_TYPE  = 0x11,
    PTAG_FX2_PITCH      = 0x12,
    PTAG_ARP_MODE       = 0x13,
    PTAG_ARP_DIR        = 0x14,
    PTAG_ARP_SUBDIV     = 0x15,
    PTAG_ARP_OCTAVES    = 0x16,
    PTAG_ARP_HOLD       = 0x17,
    PTAG_ARP_TM_LEN     = 0x18,
    PTAG_ARP_TM_RANGE   = 0x19,
    PTAG_ARP_MB_LEN     = 0x1A,
    PTAG_ARP_RT_TOPO    = 0x1B,
    PTAG_ARP_DR_DIV     = 0x1C,
    PTAG_ARP_DR_LEN     = 0x1D,
    PTAG_ARP_DR_DEST    = 0x1E,
    PTAG_LFO_TRIG       = 0x1F,
    PTAG_ARP_MB_NLEN    = 0x20,
    PTAG_FX_ROUTE       = 0x21,
    PTAG_LFO_SYNC       = 0x22,
    PTAG_LFO_SYNC_DIV   = 0x23,
    PTAG_ARP_PATTERN    = 0x24,
    PTAG_LFO_MB_RATE    = 0x25,
    PTAG_ARP_DR_RATE    = 0x26,
    PTAG_ENV_LEGATO     = 0x27,
    PTAG_RIFTIA_TWIST   = 0x28,
    PTAG_RAINS_BODY     = 0x29,
    PTAG_RAINS_MODE     = 0x2A,
    PTAG_DRYAD_MORPH    = 0x2B,
    PTAG_TRYAD_MORPH    = 0x2C,
    PTAG_SEQ_MODE       = 0x2D,
    PTAG_SEQ_LEN        = 0x2E,
    PTAG_SEQ_RATE       = 0x2F,
    PTAG_ARP_CS_DESTX   = 0x30,
    PTAG_ARP_CS_DESTY   = 0x31,
    PTAG_FLT_DRIVE_TYPE = 0x32,
    PTAG_SWARMZ_MOD     = 0x33,
    /* Global-only u8 tags (0x38..0x3F: saved in Working Patch save_log, omitted in presets) */
    PTAG_CLOCK_SRC      = 0x38,
    PTAG_MIDI_CH        = 0x39,
    PTAG_ACTIVE_SLOT    = 0x3A,
    PTAG_SEL_VIZ        = 0x3B,
    PTAG_DEF_PRESET     = 0x3C,
    PTAG_LARGE_UI       = 0x3D,

    /* f32 preset parameters (0x40..0xB7) */
    PTAG_OSC_K0         = 0x40,
    PTAG_OSC_K1         = 0x41,
    PTAG_OSC_K2         = 0x42,
    PTAG_OSC_K3         = 0x43,
    PTAG_OSC_AUX_MIX    = 0x44,
    PTAG_ENV_A          = 0x45,
    PTAG_ENV_D          = 0x46,
    PTAG_ENV_S          = 0x47,
    PTAG_ENV_R          = 0x48,
    PTAG_ENV_SHAPE      = 0x49,
    PTAG_PORTAMENTO     = 0x4A,
    PTAG_GATE_RISE      = 0x4B,
    PTAG_GATE_FALL      = 0x4C,
    PTAG_GATE_HOLD      = 0x4D,
    PTAG_GATE_RING      = 0x4E,
    PTAG_FLT_CUTOFF     = 0x4F,
    PTAG_FLT_RESO       = 0x50,
    PTAG_FLT_ENV_AMT    = 0x51,
    PTAG_FLT_KEYTRACK   = 0x52,
    PTAG_FLT_DRIVE      = 0x53,
    PTAG_LFO_RATE       = 0x54,
    PTAG_LFO_DEPTH      = 0x55,
    PTAG_LFO_ASR_A      = 0x56,
    PTAG_LFO_ASR_S      = 0x57,
    PTAG_LFO_ASR_R      = 0x58,
    PTAG_LFO_ASR_SLOPE  = 0x59,
    PTAG_LFO_TM_PROB    = 0x5A,
    PTAG_LFO_MB_DJV     = 0x5B,
    PTAG_FX_K0          = 0x5C,
    PTAG_FX_K1          = 0x5D,
    PTAG_FX_K2          = 0x5E,
    PTAG_FX_K3          = 0x5F,
    PTAG_FX_MIX         = 0x60,
    PTAG_FX2_K0         = 0x61,
    PTAG_FX2_K1         = 0x62,
    PTAG_FX2_K2         = 0x63,
    PTAG_FX2_K3         = 0x64,
    PTAG_FX2_MIX        = 0x65,
    PTAG_ARP_GATE       = 0x66,
    PTAG_ARP_TM_ACCENT  = 0x67,
    PTAG_ARP_TM_LEGATO  = 0x68,
    PTAG_ARP_TM_PROB    = 0x69,
    PTAG_ARP_MB_GATES   = 0x6A,
    PTAG_ARP_MB_DJV     = 0x6B,
    PTAG_ARP_MB_SPREAD  = 0x6C,
    PTAG_ARP_MB_BIAS    = 0x6D,
    PTAG_ARP_RT_SPEED   = 0x6E,
    PTAG_ARP_RT_CENTRE  = 0x6F,
    PTAG_ARP_RT_SPREAD  = 0x70,
    PTAG_ARP_RT_BEND    = 0x71,
    PTAG_ARP_DR_DJV     = 0x72,
    PTAG_ARP_DR_DEPTH   = 0x73,
    PTAG_LFO_MB_BIAS    = 0x74,
    PTAG_LFO_FADE       = 0x75,
    PTAG_FX_WIDTH       = 0x76,
    PTAG_FX2_WIDTH      = 0x77,
    PTAG_ARP_DR_BIAS    = 0x78,
    PTAG_ARP_CS_RATE    = 0x79,
    PTAG_ARP_CS_GROW    = 0x7A,
    PTAG_ARP_CS_SLEW    = 0x7B,
    PTAG_ARP_CS_DEPTH   = 0x7C,
    /* Global-only f32 tags (0xB8..0xBF: Working Patch save_log only) */
    PTAG_TEMPO_BPM      = 0xB8,

    /* Blob tags (0xC0..0xFE) */
    PTAG_LFO_ST_VALS    = 0xC0, /* 16 bytes int8_t */
    PTAG_ARP_TM_REG64   = 0xC1, /* 8 bytes LE uint64_t */
    PTAG_SEQ_STEPS      = 0xC2, /* sparse packed STEP notes + P-Locks + probs (repeatable chunk) */
    PTAG_TAPE_EV        = 0xC3, /* packed TAPE events: 5 B/ev [pos_lo, pos_hi, type, a, b] (repeatable chunk) */
    PTAG_CS_DESTS       = 0xC4, /* 8 bytes: 4 Costeria blob slots x [dest_x, dest_y] (no other blob state) */
    PTAG_FX_P2          = 0xC5, /* 20 bytes: FX1/FX2 Beady attenurandomizers/fb & Cloudy stereo/qual/smear/rnd/fb */
    PTAG_ACTIVE_NAME    = 0xF8  /* up to 15 bytes ASCII (global, save_log only) */
};

/* ----------------------------------------------------- 64-Slot Flash Preset Bank Layout --- */
/* PLAT_XDATA1 (0xE5000..0xFBFFF, 92 KiB): 100% outside app slot (<0x93000) & OTA staging (0xE0000..0xE4FFF).
 * Append-only CRP2 log across all 23 sectors x 7 slots/sector (512 B each) = 161 physical slots for 64 logical
 * user presets: saving, overwriting, renaming, or clearing appends 1..2 paced 256 B pages with ZERO sector erases
 * (up to ~97+ consecutive edits per session; dead sectors are garbage-collected silently at boot).
 * Bytes 0xE00..0xFFF of every sector remain permanently 0xFF (immune to loader's 0xF06 "AT" scan). */
#define PRESET_COUNT        64u
#define PRESET_SLOT_SZ      1024u       /* shared preset_buf[] size (also used by perf_cap.h) */
#define PRESET_REC_SZ       512u        /* on-flash CRP2 record size (32 B header + <=480 B TLV) */
#define PRESET_PER_SEC      7u          /* 7 x 512 = 3584 B (0x000..0xDFF); 0xE00..0xFFF stay 0xFF */
#define PRESET_NSEC         23u         /* 0xE5000..0xFBFFF */
#define PRESET_PHYS_N       (PRESET_NSEC * PRESET_PER_SEC) /* 161 physical records */
#define PRESET_PHYS_NONE    0xFFFFu
#define PRESET_BASE         0xE5000u
#define PRESET_JOURNAL_SEC  0xFB000u    /* legacy CRP1 journal recovery only */
#define PRESET_MAGIC_V1     0x31505243u /* "CRP1" legacy fixed-slot format */
#define PRESET_MAGIC        0x32505243u /* "CRP2" append-only log format */
#define PRESET_VER          1u
#define PRESET_FLAG_CLEARED 1u          /* tombstone record: zero-erase slot clear */
#define PRESET_NAME_MAX     14u         /* 14 visible ASCII chars + NUL in 16-byte field */
#define PRESET_JRN_MAGIC    0x314A5250u /* "PRJ1" legacy journal */
#define PRESET_JRN_OFF      0xC00u      /* legacy journal trailer offset */

typedef struct {
    uint32_t magic;
    uint8_t ver;
    uint8_t flags;
    uint16_t payload_len;
    uint32_t crc;       /* CRC-32 over bytes [12 .. 32 + payload_len) */
    char name[16];      /* null-terminated uppercase ASCII, max 14 chars */
    uint8_t slot_idx;   /* CRP2: logical slot 0..63 */
    uint8_t seq_b[3];   /* CRP2: 24-bit LE monotonic sequence >= 1 */
} preset_hdr_t;

typedef struct {
    uint32_t magic;     /* PRESET_JRN_MAGIC */
    uint32_t target_sec;/* 4 KiB-aligned sector address in 0xE5000..0xFA000 */
    uint32_t crc;       /* CRC-32 over 0x000..0xBFF of PRESET_JOURNAL_SEC */
    uint32_t inv_target;/* ~target_sec sanity check */
} preset_jrn_t;

typedef char preset_hdr_chk_t[sizeof(preset_hdr_t) == 32u ? 1 : -1];
typedef char preset_jrn_chk_t[sizeof(preset_jrn_t) == 16u ? 1 : -1];

/* Shared 1 KiB serialization & SysEx staging buffer (second 512 B half reused by GC relocation). */
/* Single-call transient scratch inside ui_scratch[0..1023] (main-loop-only, disjoint from draw_* and backup). */
#define preset_buf ui_scratch

/* O(1) RAM directory mapping each logical slot 0..63 -> physical CRP2 record 0..160 (or PRESET_PHYS_NONE). */
static uint16_t preset_phys[PRESET_COUNT];
static uint32_t preset_max_seq;
static uint16_t preset_wr_cur;

/* Active preset tracking (1..64 when loaded/stored from a slot, 0 = unnamed/working). */
static uint8_t active_preset_slot;
static char active_preset_name[16];

/* Helper to reference global seq_t without parameter-name shadowing in preset.h helpers. */
static seq_t *preset_global_seq(void) { return &seq; }

/* Compact TLV snapshot (patch + arp + sparse STEP pattern/P-Locks) for Quick-Restore, Undo, and Pre-Browse. */
typedef struct {
    uint8_t  tlv[PRESET_REC_SZ - sizeof(preset_hdr_t)];
    uint16_t len;
    uint8_t  slot;
    uint8_t  valid;
    char     name[16];
} preset_snap_t;

static preset_snap_t qr_snap;
static preset_snap_t aux_snap; /* shared between Undo Reload (when qr_in_undo=1) and Pre-Browse Revert (SCR_PRESET) */
static uint8_t qr_in_undo; /* 1 right after HOME+SAVE reload; a 2nd HOME+SAVE swaps back! */
static uint8_t pb_valid_flag;
#define pb_valid pb_valid_flag

/* ----------------------------------------------------------- CRC-32 & Helper Primitives --- */
static uint32_t save_crc32(const void *p, uint32_t n)
{
    static const uint32_t T[16] = {
        0x00000000u, 0x1DB71064u, 0x3B6E20C8u, 0x26D930ACu, 0x76DC4190u, 0x6B6B51F4u, 0x4DB26158u, 0x5005713Cu,
        0xEDB88320u, 0xF00F9344u, 0xD6D6A3E8u, 0xCB61B38Cu, 0x9B64C2B0u, 0x86D3D2D4u, 0xA00AE278u, 0xBDBDF21Cu};
    const uint8_t *b = (const uint8_t *)p;
    uint32_t c = 0xFFFFFFFFu;
    while (n--) {
        c ^= *b++;
        c = (c >> 4) ^ T[c & 15u];
        c = (c >> 4) ^ T[c & 15u];
    }
    return ~c;
}

static void preset_copy_name(char dst[16], const char *src)
{
    uint32_t i = 0u;
    if (src) {
        while (i < PRESET_NAME_MAX && src[i]) {
            char c = src[i];
            if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
            if (c < 0x20 || c > 0x7E) c = ' ';
            dst[i++] = c;
        }
    }
    while (i > 0u && dst[i - 1u] == ' ') i--;
    while (i < 16u) dst[i++] = 0;
}

static void preset_default_name(char dst[16], uint8_t idx0)
{
    uint32_t n = (uint32_t)idx0 + 1u;
    dst[0] = 'P'; dst[1] = 'R'; dst[2] = 'E'; dst[3] = 'S'; dst[4] = 'E'; dst[5] = 'T'; dst[6] = ' ';
    dst[7] = (char)('0' + (n / 10u));
    dst[8] = (char)('0' + (n % 10u));
    for (n = 9u; n < 16u; n++) dst[n] = 0;
}

static uint32_t preset_phys_addr(uint16_t phys)
{
    uint32_t sec = (uint32_t)phys / PRESET_PER_SEC;
    uint32_t sub = (uint32_t)phys % PRESET_PER_SEC;
    return PRESET_BASE + sec * 0x1000u + sub * PRESET_REC_SZ;
}

static uint32_t preset_slot_addr(uint8_t idx)
{
    return (idx < PRESET_COUNT && preset_phys[idx] != PRESET_PHYS_NONE)
         ? preset_phys_addr(preset_phys[idx]) : 0u;
}

static int save_log_range_erased(uint32_t off, uint32_t len)
{
    const uint8_t *p = plat_data(off);
    uint32_t i;
    if (!p) return 0;
    for (i = 0; i < len; i++)
        if (p[i] != 0xFFu) return 0;
    return 1;
}

static void arp_saved_defaults(arp_saved_t *s)
{
    unsigned i;
    uint32_t rng = 1u;
    for (i = 0; i < sizeof *s; i++) ((uint8_t *)s)[i] = 0;
    s->magic = ARP_SAVED_MAGIC;
    s->mode = ARP_MARBLES;
    s->direction = ARPDIR_UP;
    s->subdiv = 2u;
    s->octaves = 1u;
    s->hold = HOLD_NOTE;
    s->pattern = 0u;
    s->gate_len = 0.6f;
    s->tm_length = 8u;
    s->tm_range = 2u;
    s->tm_reg64 = tm__rand64(&rng);
    s->tm_reg = (uint16_t)(s->tm_reg64 & 0xFFFFu);
    s->tm_accent = 0.5f;
    s->tm_legato = 0.0f;
    s->tm_prob = 0.5f;
    s->mb_length = 8u;
    s->mb_gates = 0.50f;
    s->mb_deja_vu = 0.50f;
    s->mb_spread = 0.50f;
    s->mb_bias = 0.50f;
    s->rt_topology = RT_BROAD_OAK;
    s->rt_speed = 0.3f;
    s->rt_centre = 0.5f;
    s->rt_spread = 0.3f;
    s->rt_bend = 0.2f;
    s->dr_div = LFODIV_1BAR;
    s->dr_rate = 9u;
    s->dr_length = 8u;
    s->dr_dest = LFODEST_CUTOFF;
    s->dr_dejavu = 0.5f;
    s->dr_bias = 0.5f;
    s->dr_depth = 0.3f;
}

/* ----------------------------------------------------------- TLV Pack & Unpack Engine --- */
#define PDESC_PATCH 0u
#define PDESC_ARP   1u
#define PDESC_GLOB  2u /* Global-only: included in save_log, excluded from preset slots & clipboard */

typedef struct {
    uint8_t tag;
    uint8_t flags;   /* bit0: 0=patch_t, 1=arp_saved_t; bit1: PDESC_GLOB */
    uint16_t off;    /* byte offset inside patch_t or arp_saved_t */
} pdesc_t;

#define PD_P(t, fld)    { (t), PDESC_PATCH,              (uint16_t)__builtin_offsetof(patch_t, fld) }
#define PD_PG(t, fld)   { (t), PDESC_PATCH | PDESC_GLOB, (uint16_t)__builtin_offsetof(patch_t, fld) }
#define PD_A(t, fld)    { (t), PDESC_ARP,                (uint16_t)__builtin_offsetof(arp_saved_t, fld) }

static const pdesc_t PDESC_TABLE[] = {
    /* u8 / i8 params (0x01..0x3F) */
    PD_P(PTAG_OSC_ALGO,      osc_algo),
    PD_P(PTAG_SAMPLER_INST,  sampler_inst),
    PD_P(PTAG_RINGS_MODEL,   rings_model),
    PD_P(PTAG_VOICE_MODE,    voice_mode),
    PD_P(PTAG_ENV_MODE,      env_mode),
    PD_P(PTAG_FILTER_TYPE,   filter_type),
    PD_P(PTAG_FLT_DRIVE_TYPE, filter_drive_type),
    PD_P(PTAG_LFO_SHAPE,     lfo_shape),
    PD_P(PTAG_LFO_DEST,      lfo_dest),
    PD_P(PTAG_LFO_DIV,       lfo_div),
    PD_P(PTAG_LFO_TM_LEN,    lfo_tm_length),
    PD_P(PTAG_LFO_MB_LEN,    lfo_mb_length),
    PD_P(PTAG_LFO_ST_LEN,    lfo_st_length),
    PD_P(PTAG_FX_ALGO,       fx_algo),
    PD_P(PTAG_FX_DIST_TYPE,  fx_dist_type),
    PD_P(PTAG_FX_PITCH,      fx_pitch),
    PD_P(PTAG_FX2_ALGO,      fx2_algo),
    PD_P(PTAG_FX2_DIST_TYPE, fx2_dist_type),
    PD_P(PTAG_FX2_PITCH,     fx2_pitch),
    PD_A(PTAG_ARP_MODE,      mode),
    PD_A(PTAG_ARP_DIR,       direction),
    PD_A(PTAG_ARP_SUBDIV,    subdiv),
    PD_A(PTAG_ARP_OCTAVES,   octaves),
    PD_A(PTAG_ARP_HOLD,      hold),
    PD_A(PTAG_ARP_TM_LEN,    tm_length),
    PD_A(PTAG_ARP_TM_RANGE,  tm_range),
    PD_A(PTAG_ARP_MB_LEN,    mb_length),
    PD_A(PTAG_ARP_RT_TOPO,   rt_topology),
    PD_A(PTAG_ARP_DR_DIV,    dr_div),
    PD_A(PTAG_ARP_DR_LEN,    dr_length),
    PD_A(PTAG_ARP_DR_DEST,   dr_dest),
    PD_P(PTAG_LFO_TRIG,      lfo_trig),
    PD_A(PTAG_ARP_MB_NLEN,   mb_note_len),
    PD_P(PTAG_FX_ROUTE,      fx_route),
    PD_P(PTAG_LFO_SYNC,      lfo_sync),
    PD_P(PTAG_LFO_SYNC_DIV,  lfo_sync_div),
    PD_A(PTAG_ARP_PATTERN,   pattern),
    PD_P(PTAG_LFO_MB_RATE,   lfo_mb_rate),
    PD_A(PTAG_ARP_DR_RATE,   dr_rate),
    PD_P(PTAG_ENV_LEGATO,    env_legato),
    PD_P(PTAG_RIFTIA_TWIST,  riftia_twist),
    PD_P(PTAG_RAINS_BODY,    rains_body),
    PD_P(PTAG_RAINS_MODE,    rains_mode),
    PD_P(PTAG_DRYAD_MORPH,   dryad_morph),
    PD_P(PTAG_TRYAD_MORPH,   tryad_morph),
    PD_P(PTAG_SWARMZ_MOD,    swarmz_mod),
    PD_PG(PTAG_CLOCK_SRC,    clock_source),
    PD_PG(PTAG_MIDI_CH,      midi_channel),
    PD_PG(PTAG_SEL_VIZ,      sel_viz),
    PD_PG(PTAG_DEF_PRESET,   default_preset_slot),
    PD_PG(PTAG_LARGE_UI,     large_ui),

    /* f32 params (0x40..0xBF) */
    PD_P(PTAG_OSC_K0,        osc_k[0]),
    PD_P(PTAG_OSC_K1,        osc_k[1]),
    PD_P(PTAG_OSC_K2,        osc_k[2]),
    PD_P(PTAG_OSC_K3,        osc_k[3]),
    PD_P(PTAG_OSC_AUX_MIX,   osc_aux_mix),
    PD_P(PTAG_ENV_A,         env_a),
    PD_P(PTAG_ENV_D,         env_d),
    PD_P(PTAG_ENV_S,         env_s),
    PD_P(PTAG_ENV_R,         env_r),
    PD_P(PTAG_ENV_SHAPE,     env_shape),
    PD_P(PTAG_PORTAMENTO,    portamento),
    PD_P(PTAG_GATE_RISE,     gate_rise),
    PD_P(PTAG_GATE_FALL,     gate_fall),
    PD_P(PTAG_GATE_HOLD,     gate_hold),
    PD_P(PTAG_GATE_RING,     gate_ring),
    PD_P(PTAG_FLT_CUTOFF,    filter_cutoff_hz),
    PD_P(PTAG_FLT_RESO,      filter_reso),
    PD_P(PTAG_FLT_ENV_AMT,   filter_env_amt),
    PD_P(PTAG_FLT_KEYTRACK,  filter_keytrack),
    PD_P(PTAG_FLT_DRIVE,     filter_drive),
    PD_P(PTAG_LFO_RATE,      lfo_rate_hz),
    PD_P(PTAG_LFO_DEPTH,     lfo_depth),
    PD_P(PTAG_LFO_ASR_A,     lfo_asr_attack),
    PD_P(PTAG_LFO_ASR_S,     lfo_asr_sustain),
    PD_P(PTAG_LFO_ASR_R,     lfo_asr_release),
    PD_P(PTAG_LFO_ASR_SLOPE, lfo_asr_slope),
    PD_P(PTAG_LFO_TM_PROB,   lfo_tm_prob),
    PD_P(PTAG_LFO_MB_DJV,    lfo_mb_dejavu),
    PD_P(PTAG_FX_K0,         fx_k[0]),
    PD_P(PTAG_FX_K1,         fx_k[1]),
    PD_P(PTAG_FX_K2,         fx_k[2]),
    PD_P(PTAG_FX_K3,         fx_k[3]),
    PD_P(PTAG_FX_MIX,        fx_mix),
    PD_P(PTAG_FX2_K0,        rev_decay),
    PD_P(PTAG_FX2_K1,        rev_lo_damp),
    PD_P(PTAG_FX2_K2,        rev_hi_damp),
    PD_P(PTAG_FX2_K3,        rev_width),
    PD_P(PTAG_FX2_MIX,       reverb_send),
    PD_A(PTAG_ARP_GATE,      gate_len),
    PD_A(PTAG_ARP_TM_ACCENT, tm_accent),
    PD_A(PTAG_ARP_TM_LEGATO, tm_legato),
    PD_A(PTAG_ARP_TM_PROB,   tm_prob),
    PD_A(PTAG_ARP_MB_GATES,  mb_gates),
    PD_A(PTAG_ARP_MB_DJV,    mb_deja_vu),
    PD_A(PTAG_ARP_MB_SPREAD, mb_spread),
    PD_A(PTAG_ARP_MB_BIAS,   mb_bias),
    PD_A(PTAG_ARP_RT_SPEED,  rt_speed),
    PD_A(PTAG_ARP_RT_CENTRE, rt_centre),
    PD_A(PTAG_ARP_RT_SPREAD, rt_spread),
    PD_A(PTAG_ARP_RT_BEND,   rt_bend),
    PD_A(PTAG_ARP_DR_DJV,    dr_dejavu),
    PD_A(PTAG_ARP_DR_DEPTH,  dr_depth),
    PD_P(PTAG_LFO_MB_BIAS,   lfo_mb_bias),
    PD_P(PTAG_LFO_FADE,      lfo_fade),
    PD_P(PTAG_FX_WIDTH,      fx_width),
    PD_P(PTAG_FX2_WIDTH,     fx2_width),
    PD_A(PTAG_ARP_DR_BIAS,   dr_bias),
    PD_PG(PTAG_TEMPO_BPM,    tempo_bpm),
};
#define PDESC_N (sizeof(PDESC_TABLE) / sizeof(PDESC_TABLE[0]))

static APP_MINSIZE __attribute__((noinline)) uint32_t preset_tlv_pack(uint8_t *out, uint32_t cap, const patch_t *p, const arp_saved_t *as,
                                int include_globals, int delta_only,
                                uint8_t act_slot, const char *act_name)
{
    patch_t dp;
    arp_saved_t da;
    uint32_t pos = 0u, i;
    patch_defaults(&dp);
    arp_saved_defaults(&da);

    for (i = 0; i < PDESC_N; i++) {
        uint8_t tag = PDESC_TABLE[i].tag;
        uint8_t fl = PDESC_TABLE[i].flags;
        uint16_t off = PDESC_TABLE[i].off;
        const uint8_t *src, *def;
        uint32_t sz = (tag < 0x40u) ? 1u : 4u;
        if ((fl & PDESC_GLOB) && !include_globals) continue;
        src = ((fl & 1u) ? (const uint8_t *)as : (const uint8_t *)p) + off;
        def = ((fl & 1u) ? (const uint8_t *)&da : (const uint8_t *)&dp) + off;
        if (delta_only) {
            uint32_t k, same = 1u;
            for (k = 0; k < sz; k++) if (src[k] != def[k]) { same = 0u; break; }
            if (same) continue;
        }
        if (pos + 1u + sz > cap) break;
        out[pos++] = tag;
        {
            uint32_t k;
            for (k = 0; k < sz; k++) out[pos++] = src[k];
        }
    }

    /* Blob 0xC0: lfo_st_val[16] */
    {
        int diff = !delta_only;
        for (i = 0; i < LFO_STEPS_MAX && !diff; i++)
            if (p->lfo_st_val[i] != dp.lfo_st_val[i]) diff = 1;
        if (diff && pos + 2u + LFO_STEPS_MAX <= cap) {
            out[pos++] = PTAG_LFO_ST_VALS;
            out[pos++] = LFO_STEPS_MAX;
            for (i = 0; i < LFO_STEPS_MAX; i++) out[pos++] = (uint8_t)p->lfo_st_val[i];
        }
    }

    /* Blob 0xC4: FX1/FX2 Page 2 params (30 bytes: 20 B Beady/Cloudy + 10 B BARK RM) */
    {
        uint8_t cur[32], def[32];
        int diff = !delta_only;
        for (i = 0; i < 4; i++) {
            cur[i]      = (uint8_t)p->fx_bd_rnd[i];  def[i]      = (uint8_t)dp.fx_bd_rnd[i];
            cur[4 + i]  = (uint8_t)p->fx2_bd_rnd[i]; def[4 + i]  = (uint8_t)dp.fx2_bd_rnd[i];
            cur[10 + i] = p->fx_cl_p2[i];            def[10 + i] = dp.fx_cl_p2[i];
            cur[14 + i] = p->fx2_cl_p2[i];           def[14 + i] = dp.fx2_cl_p2[i];
        }
        cur[8] = p->fx_bd_fb;   def[8] = dp.fx_bd_fb;
        cur[9] = p->fx2_bd_fb;  def[9] = dp.fx2_bd_fb;
        cur[18] = p->fx_cl_fb;  def[18] = dp.fx_cl_fb;
        cur[19] = p->fx2_cl_fb; def[19] = dp.fx2_cl_fb;
        for (i = 0; i < 5; i++) {
            cur[20 + i] = p->fx_bark_p2[i];  def[20 + i] = dp.fx_bark_p2[i];
            cur[25 + i] = p->fx2_bark_p2[i]; def[25 + i] = dp.fx2_bark_p2[i];
        }
        cur[30] = p->fx_td_width;  def[30] = dp.fx_td_width;
        cur[31] = p->fx2_td_width; def[31] = dp.fx2_td_width;
        for (i = 0; i < 32 && !diff; i++) if (cur[i] != def[i]) diff = 1;
        if (diff && pos + 34u <= cap) {
            out[pos++] = PTAG_FX_P2;
            out[pos++] = 32u;
            for (i = 0; i < 32; i++) out[pos++] = cur[i];
        }
    }

    /* Blob 0xC1: arp.tm_reg64 (8 bytes LE) */
    if ((!delta_only || as->tm_reg64 != da.tm_reg64) && pos + 10u <= cap) {
        uint64_t r = as->tm_reg64;
        out[pos++] = PTAG_ARP_TM_REG64;
        out[pos++] = 8u;
        for (i = 0; i < 8u; i++) { out[pos++] = (uint8_t)(r & 0xFFu); r >>= 8; }
    }

    /* Sequencer mode/length/rate + sparse active steps OR TAPE loop events + Costeria per-slot mod dests. */
    {
        const seq_t *sq = preset_global_seq();
        if ((!delta_only || sq->mode != SEQ_KEYS) && pos + 2u <= cap) {
            out[pos++] = PTAG_SEQ_MODE;
            out[pos++] = sq->mode;
        }
        {
            int cs_diff = !delta_only;
            for (i = 0; !cs_diff && i < POLY; i++)
                if (sq->cs_slot_dx[i] != LFODEST_OSCK1 || sq->cs_slot_dy[i] != LFODEST_NONE) cs_diff = 1;
            if (cs_diff && pos + 2u + 2u * POLY <= cap) {
                out[pos++] = PTAG_CS_DESTS;
                out[pos++] = (uint8_t)(2u * POLY);
                for (i = 0; i < POLY; i++) {
                    out[pos++] = sq->cs_slot_dx[i];
                    out[pos++] = sq->cs_slot_dy[i];
                }
            }
        }
        if (sq->mode == SEQ_TAPE && sq->store_kind == 1u) {
            uint32_t eidx = 0u;
            if ((!delta_only || sq->tape.len_16 != 16u) && pos + 2u <= cap) {
                out[pos++] = PTAG_SEQ_LEN;
                out[pos++] = sq->tape.len_16;
            }
            while (eidx < (uint32_t)sq->tape.n_ev && pos + 7u <= cap) {
                uint32_t hdr_pos = pos;
                uint32_t chunk_lim = cap - (pos + 2u);
                uint32_t cpos = 0u;
                if (chunk_lim > 255u) chunk_lim = 255u;
                while (eidx < (uint32_t)sq->tape.n_ev && cpos + 5u <= chunk_lim) {
                    const tape_ev_t *ev = &sq->tape.ev[eidx++];
                    if (cpos == 0u) {
                        out[pos++] = PTAG_TAPE_EV;
                        out[pos++] = 0u; /* patched below */
                    }
                    out[pos++] = (uint8_t)(ev->pos & 0xFFu);
                    out[pos++] = (uint8_t)(ev->pos >> 8);
                    out[pos++] = ev->type;
                    out[pos++] = ev->a;
                    out[pos++] = ev->b;
                    cpos += 5u;
                }
                if (cpos > 0u) out[hdr_pos + 1u] = (uint8_t)cpos;
                else break;
            }
        } else if (sq->store_kind == 0u) {
            uint32_t sidx = 0u;
            if ((!delta_only || sq->length != 8u) && pos + 2u <= cap) {
                out[pos++] = PTAG_SEQ_LEN;
                out[pos++] = sq->length;
            }
            if ((!delta_only || sq->rate != SEQRATE_16) && pos + 2u <= cap) {
                out[pos++] = PTAG_SEQ_RATE;
                out[pos++] = sq->rate;
            }
            while (sidx < NSTEPS && pos + 5u <= cap) {
                uint32_t hdr_pos = pos;
                uint32_t chunk_lim = cap - (pos + 2u);
                uint32_t cpos = 0u;
                if (chunk_lim > 255u) chunk_lim = 255u;
                while (sidx < NSTEPS) {
                    const step_t *st = &sq->steps[sidx];
                    uint8_t nn = 0u, nl = 0u, j;
                    uint32_t need;
                    for (j = 0u; j < STEP_NOTES; j++) if (st->notes[j] != NOTE_NONE) nn++;
                    for (j = 0u; j < PLOCK_PER_STEP; j++)
                        if (st->locks[j].dest != LFODEST_NONE && st->locks[j].dest < N_LFODEST) nl++;
                    if (nn == 0u && nl == 0u && st->prob == 100u) { sidx++; continue; }
                    need = 2u + (st->prob != 100u ? 1u : 0u) + (uint32_t)nn + 2u * (uint32_t)nl;
                    if (cpos + need > chunk_lim) break;
                    if (cpos == 0u) {
                        out[pos++] = PTAG_SEQ_STEPS;
                        out[pos++] = 0u; /* chunk payload len patched below */
                    }
                    out[pos++] = (uint8_t)((sidx & 63u) | (st->prob != 100u ? 0x40u : 0u) | (nl > 0u ? 0x80u : 0u));
                    out[pos++] = (uint8_t)((nn & 0x0Fu) | ((nl & 0x0Fu) << 4));
                    if (st->prob != 100u) out[pos++] = st->prob;
                    for (j = 0u; j < STEP_NOTES; j++)
                        if (st->notes[j] != NOTE_NONE) out[pos++] = (uint8_t)st->notes[j];
                    for (j = 0u; j < PLOCK_PER_STEP; j++) {
                        if (st->locks[j].dest != LFODEST_NONE && st->locks[j].dest < N_LFODEST) {
                            out[pos++] = st->locks[j].dest;
                            out[pos++] = st->locks[j].val;
                        }
                    }
                    cpos += need;
                    sidx++;
                }
                if (cpos > 0u) out[hdr_pos + 1u] = (uint8_t)cpos;
                else break;
            }
        }
    }

    /* Global working-patch metadata (save_log only) */
    if (include_globals) {
        if (act_slot > 0u && pos + 2u <= cap) {
            out[pos++] = PTAG_ACTIVE_SLOT;
            out[pos++] = act_slot;
        }
        if (act_name && act_name[0]) {
            uint32_t nl = 0u;
            while (nl < PRESET_NAME_MAX && act_name[nl]) nl++;
            if (nl > 0u && pos + 2u + nl <= cap) {
                out[pos++] = PTAG_ACTIVE_NAME;
                out[pos++] = (uint8_t)nl;
                for (i = 0; i < nl; i++) out[pos++] = (uint8_t)act_name[i];
            }
        }
    }
    return pos;
}

static void preset_copy_globals(patch_t *dst, const patch_t *src)
{
    dst->tempo_bpm = src->tempo_bpm;
    dst->clock_source = src->clock_source;
    dst->midi_channel = src->midi_channel;
    dst->sel_viz = src->sel_viz;
    dst->default_preset_slot = src->default_preset_slot;
    dst->large_ui = src->large_ui;
}

static APP_MINSIZE uint8_t preset_tlv_peek_seq_mode(const uint8_t *in, uint32_t len)
{
    uint32_t pos = 0u;
    if (!in) return SEQ_KEYS;
    while (pos < len) {
        uint8_t tag = in[pos++];
        if (tag == 0x00u || tag == 0xFFu) break;
        if (tag < 0x40u) {
            if (pos + 1u > len) break;
            if (tag == PTAG_SEQ_MODE) return (uint8_t)(in[pos] % N_SEQMODE);
            pos += 1u;
        } else if (tag < 0xC0u) {
            if (pos + 4u > len) break;
            pos += 4u;
        } else {
            uint8_t blen;
            if (pos + 1u > len) break;
            blen = in[pos++];
            if (pos + (uint32_t)blen > len) break;
            pos += (uint32_t)blen;
        }
    }
    return SEQ_KEYS;
}

static APP_MINSIZE __attribute__((noinline)) void preset_tlv_unpack_ex(const uint8_t *in, uint32_t len, patch_t *p, arp_saved_t *as, seq_t *sq,
                              int accept_globals, uint8_t *act_slot_out, char *act_name_out, int keep_cs)
{
    patch_t saved = *p;
    uint32_t pos = 0u, i;

    patch_defaults(p);
    arp_saved_defaults(as);
    if (!accept_globals) preset_copy_globals(p, &saved);
    if (sq) {
        if (!keep_cs) {
            seq_clear_pattern(sq);
            sq->mode = SEQ_KEYS;
        }
        seq_costeria_reset_defaults(sq);
    }
    if (act_slot_out) *act_slot_out = 0u;
    if (act_name_out) act_name_out[0] = 0;

    while (pos < len) {
        uint8_t tag = in[pos++];
        if (tag == 0x00u || tag == 0xFFu) break;
        if (tag < 0x40u) {
            if (pos + 1u > len) break;
            if (tag == PTAG_ACTIVE_SLOT) {
                if (accept_globals && act_slot_out) *act_slot_out = in[pos];
            } else if (tag == PTAG_SEQ_MODE) {
                if (sq) seq_set_mode(sq, in[pos]);
            } else if (tag == PTAG_SEQ_LEN) {
                if (sq) {
                    if (sq->mode == SEQ_TAPE) tape_set_length(sq, in[pos]);
                    else seq_set_length(sq, in[pos]);
                }
            } else if (tag == PTAG_SEQ_RATE) {
                if (sq && in[pos] < N_SEQRATE) sq->rate = in[pos];
            } else {
                for (i = 0; i < PDESC_N; i++) {
                    if (PDESC_TABLE[i].tag == tag) {
                        if (!(PDESC_TABLE[i].flags & PDESC_GLOB) || accept_globals) {
                            uint8_t *dst = ((PDESC_TABLE[i].flags & 1u) ? (uint8_t *)as : (uint8_t *)p) + PDESC_TABLE[i].off;
                            dst[0] = in[pos];
                        }
                        break;
                    }
                }
            }
            pos += 1u;
        } else if (tag < 0xC0u) {
            if (pos + 4u > len) break;
            for (i = 0; i < PDESC_N; i++) {
                if (PDESC_TABLE[i].tag == tag) {
                    if (!(PDESC_TABLE[i].flags & PDESC_GLOB) || accept_globals) {
                        uint8_t *dst = ((PDESC_TABLE[i].flags & 1u) ? (uint8_t *)as : (uint8_t *)p) + PDESC_TABLE[i].off;
                        dst[0] = in[pos]; dst[1] = in[pos + 1u]; dst[2] = in[pos + 2u]; dst[3] = in[pos + 3u];
                    }
                    break;
                }
            }
            pos += 4u;
        } else {
            uint8_t blen;
            if (pos + 1u > len) break;
            blen = in[pos++];
            if (pos + (uint32_t)blen > len) break;
            if (tag == PTAG_LFO_ST_VALS && blen == LFO_STEPS_MAX) {
                for (i = 0; i < LFO_STEPS_MAX; i++) p->lfo_st_val[i] = (int8_t)in[pos + i];
            } else if (tag == PTAG_FX_P2 && (blen == 20u || blen == 30u || blen == 32u)) {
                for (i = 0; i < 4; i++) {
                    p->fx_bd_rnd[i]  = (int8_t)in[pos + i];
                    p->fx2_bd_rnd[i] = (int8_t)in[pos + 4 + i];
                    p->fx_cl_p2[i]   = in[pos + 10 + i];
                    p->fx2_cl_p2[i]  = in[pos + 14 + i];
                }
                p->fx_bd_fb  = in[pos + 8];
                p->fx2_bd_fb = in[pos + 9];
                p->fx_cl_fb  = in[pos + 18];
                p->fx2_cl_fb = in[pos + 19];
                if (blen >= 30u) {
                    for (i = 0; i < 5; i++) {
                        p->fx_bark_p2[i]  = in[pos + 20 + i];
                        p->fx2_bark_p2[i] = in[pos + 25 + i];
                    }
                }
                if (blen == 32u) {
                    p->fx_td_width  = in[pos + 30];
                    p->fx2_td_width = in[pos + 31];
                }
            } else if (tag == PTAG_ARP_TM_REG64 && blen == 8u) {
                uint64_t r = 0u;
                for (i = 0; i < 8u; i++) r |= ((uint64_t)in[pos + i]) << (i * 8u);
                as->tm_reg64 = r;
                as->tm_reg = (uint16_t)(r & 0xFFFFu);
            } else if (tag == PTAG_SEQ_STEPS && sq && sq->store_kind == 0u) {
                uint32_t sp = pos, end = pos + (uint32_t)blen;
                while (sp + 2u <= end) {
                    uint8_t b0 = in[sp++], b1 = in[sp++];
                    uint8_t si = b0 & 63u;
                    uint8_t has_p = (b0 & 0x40u) ? 1u : 0u;
                    uint8_t nn = b1 & 0x0Fu, nl = (b1 >> 4) & 0x0Fu;
                    uint8_t j;
                    if (sp + (uint32_t)has_p + (uint32_t)nn + 2u * (uint32_t)nl > end) break;
                    if (has_p) {
                        uint8_t pr = in[sp++];
                        sq->steps[si].prob = pr <= STEP_PROB_MAX ? pr : 100u;
                    }
                    for (j = 0u; j < nn; j++) {
                        int8_t note = (int8_t)in[sp++];
                        if (j < STEP_NOTES && note >= 0) sq->steps[si].notes[j] = note;
                    }
                    for (j = 0u; j < nl; j++) {
                        uint8_t ld = in[sp++], lv = in[sp++];
                        step_lock_set(&sq->steps[si], ld, lv);
                    }
                }
            } else if (tag == PTAG_TAPE_EV && sq) {
                uint32_t sp = pos, end = pos + (uint32_t)blen;
                if (sq->store_kind != 1u) tape_init_storage(sq);
                while (sp + 5u <= end && sq->tape.n_ev < TAPE_MAX_EV) {
                    tape_ev_t *ev = &sq->tape.ev[sq->tape.n_ev++];
                    ev->pos = (uint16_t)in[sp] | ((uint16_t)in[sp + 1u] << 8);
                    ev->type = in[sp + 2u];
                    ev->a = in[sp + 3u];
                    ev->b = in[sp + 4u];
                    ev->flags = 0u;
                    sp += 5u;
                }
            } else if (tag == PTAG_CS_DESTS && blen == 2u * POLY && sq) {
                for (i = 0; i < POLY; i++) {
                    uint8_t dx = in[pos + 2u * i], dy = in[pos + 2u * i + 1u];
                    if (dx < N_LFODEST) sq->cs_slot_dx[i] = dx;
                    if (dy < N_LFODEST) sq->cs_slot_dy[i] = dy;
                    if (sq->store_kind == 2u) {
                        sq->cs.blobs[i].dest_x = sq->cs_slot_dx[i];
                        sq->cs.blobs[i].dest_y = sq->cs_slot_dy[i];
                    }
                }
            } else if (tag == PTAG_ACTIVE_NAME && accept_globals && act_name_out) {
                char tmp[16];
                uint32_t c = blen < PRESET_NAME_MAX ? blen : PRESET_NAME_MAX;
                for (i = 0; i < c; i++) tmp[i] = (char)in[pos + i];
                tmp[c] = 0;
                preset_copy_name(act_name_out, tmp);
            }
            pos += (uint32_t)blen;
        }
    }
    if (keep_cs && sq && sq->store_kind == 2u) {
        for (i = 0; i < POLY; i++) {
            sq->cs.blobs[i].dest_x = sq->cs_slot_dx[i];
            sq->cs.blobs[i].dest_y = sq->cs_slot_dy[i];
        }
    }
    p->magic = PATCH_MAGIC;
    as->magic = ARP_SAVED_MAGIC;
}

static APP_MINSIZE void preset_tlv_unpack(const uint8_t *in, uint32_t len, patch_t *p, arp_saved_t *as, seq_t *sq,
                              int accept_globals, uint8_t *act_slot_out, char *act_name_out)
{
    preset_tlv_unpack_ex(in, len, p, as, sq, accept_globals, act_slot_out, act_name_out, 0);
}

/* ------------------------------------------- Power-Safe Append-Only 64-Slot Flash Bank (CRP2) --- */
#ifdef PLAT_HOST
static uint32_t dbg_preset_erases;
#endif

static uint32_t preset_hdr_seq(const preset_hdr_t *h)
{
    return (uint32_t)h->seq_b[0] | ((uint32_t)h->seq_b[1] << 8) | ((uint32_t)h->seq_b[2] << 16);
}

static void preset_hdr_stamp(uint8_t *rec, preset_hdr_t *h, uint8_t idx, uint32_t seq)
{
    h->magic = PRESET_MAGIC;
    h->ver = PRESET_VER;
    h->slot_idx = idx;
    h->seq_b[0] = (uint8_t)(seq & 0xFFu);
    h->seq_b[1] = (uint8_t)((seq >> 8) & 0xFFu);
    h->seq_b[2] = (uint8_t)((seq >> 16) & 0xFFu);
    memcpy(rec, h, sizeof(*h));
    h->crc = save_crc32(rec + 12u, (sizeof(*h) - 12u) + (uint32_t)h->payload_len);
    memcpy(rec, h, sizeof(*h));
}

static int preset_parse_rec(uint16_t phys, preset_hdr_t *h, uint32_t *seq_out)
{
    const uint8_t *raw;
    uint32_t seq;
    if (phys >= PRESET_PHYS_N) return 0;
    raw = plat_data(preset_phys_addr(phys));
    if (!raw) return 0;
    memcpy(h, raw, sizeof(*h));
    if (h->magic != PRESET_MAGIC || h->ver != PRESET_VER || h->slot_idx >= PRESET_COUNT) return 0;
    if (h->payload_len > PRESET_REC_SZ - sizeof(preset_hdr_t)) return 0;
    seq = preset_hdr_seq(h);
    if (seq == 0u) return 0;
    if (save_crc32(raw + 12u, (sizeof(preset_hdr_t) - 12u) + (uint32_t)h->payload_len) != h->crc) return 0;
    h->name[15] = 0;
    if (seq_out) *seq_out = seq;
    return 1;
}

/* Programs non-0xFF 256-byte pages of a 512-byte CRP2 record into an already-erased physical slot.
 * Writes page 1 first and page 0 (magic + CRC) last for power-loss atomicity, paced onto audio block edges. */
static int preset_write_rec_pages(uint32_t dst, const uint8_t *rec)
{
    const uint8_t *rd;
    int p;
    for (p = (int)PRESET_REC_SZ - 256; p >= 0; p -= 256) {
        if (!save_log_range_erased(dst + (uint32_t)p, 256u)) return -1;
        {
            uint32_t i, all_ff = 1u;
            for (i = 0u; i < 256u; i++) if (rec[p + (int)i] != 0xFFu) { all_ff = 0u; break; }
            if (!all_ff && flash_write_paced(dst + (uint32_t)p, rec + p, 256u) != 0) return -1;
        }
    }
    rd = plat_data(dst);
    return (rd && memcmp(rd, rec, PRESET_REC_SZ) == 0) ? 0 : -1;
}

static int preset_find_erased(uint16_t *first_out, uint32_t *free_cnt, uint32_t skip_sec)
{
    uint32_t k, cnt = 0u;
    int found = 0;
    for (k = 0u; k < PRESET_PHYS_N; k++) {
        uint16_t phys = (uint16_t)((preset_wr_cur + k) % PRESET_PHYS_N);
        if ((uint32_t)(phys / PRESET_PER_SEC) == skip_sec) continue;
        if (save_log_range_erased(preset_phys_addr(phys), PRESET_REC_SZ)) {
            if (!found) {
                if (first_out) *first_out = phys;
                found = 1;
            }
            cnt++;
            if (!free_cnt) break;
        }
    }
    if (free_cnt) *free_cnt = cnt;
    return found;
}

/* Garbage-collect the non-empty sector with the fewest live records (<=2 guaranteed since 64/23 < 2.8).
 * Relocates live records to erased slots in other sectors BEFORE erasing (power-loss-safe, no journal).
 * If dead_only != 0, only erases sectors with 0 live records (returns 1 if erased, 0 if none). */
static APP_MINSIZE int preset_gc_one(int live_audio, int dead_only)
{
    uint8_t live_cnt[PRESET_NSEC];
    uint32_t s, k, best_sec = PRESET_NSEC, best_live = dead_only ? 1u : 255u;
    uint32_t sec_addr;
    int erc;
    memset(live_cnt, 0, sizeof(live_cnt));
    for (k = 0u; k < PRESET_COUNT; k++)
        if (preset_phys[k] != PRESET_PHYS_NONE)
            live_cnt[preset_phys[k] / PRESET_PER_SEC]++;
    for (s = 0u; s < PRESET_NSEC; s++) {
        if (save_log_range_erased(PRESET_BASE + s * 0x1000u, 4096u)) continue;
        if (live_cnt[s] < best_live) {
            best_live = live_cnt[s];
            best_sec = s;
            if (best_live == 0u) break;
        }
    }
    if (best_sec >= PRESET_NSEC) return dead_only ? 0 : -1;

    if (best_live > 0u) {
        uint8_t *tmp = preset_buf + PRESET_REC_SZ;
        for (k = 0u; k < PRESET_COUNT; k++) {
            preset_hdr_t h;
            uint16_t np;
            if (preset_phys[k] == PRESET_PHYS_NONE || (uint32_t)(preset_phys[k] / PRESET_PER_SEC) != best_sec) continue;
            if (!preset_parse_rec(preset_phys[k], &h, 0)) return -1;
            memcpy(tmp, plat_data(preset_phys_addr(preset_phys[k])), PRESET_REC_SZ);
            if (!preset_find_erased(&np, 0, best_sec)) return -1;
            preset_hdr_stamp(tmp, &h, (uint8_t)k, ++preset_max_seq);
            if (preset_write_rec_pages(preset_phys_addr(np), tmp) != 0) return -1;
            preset_phys[k] = np;
            preset_wr_cur = (uint16_t)((np + 1u) % PRESET_PHYS_N);
        }
    }
    sec_addr = PRESET_BASE + best_sec * 0x1000u;
    if (live_audio) flash_mute_begin();
    erc = plat_data_erase(sec_addr);
    if (live_audio) flash_mute_end();
#ifdef PLAT_HOST
    if (erc == 0 && live_audio) dbg_preset_erases++;
#endif
    return dead_only ? (erc == 0 ? 1 : 0) : erc;
}

/* One-time boot migration for legacy CRP1 fixed-slot sectors (and any interrupted PRJ1 journal). */
static APP_MINSIZE void preset_migrate_legacy_v1(void)
{
    const uint8_t *jp = plat_data(PRESET_JOURNAL_SEC + PRESET_JRN_OFF);
    const uint8_t *jd = plat_data(PRESET_JOURNAL_SEC);
    preset_jrn_t j;
    uint32_t sec, sub;
    if (jp && jd) {
        memcpy(&j, jp, sizeof(j));
        if (j.magic == PRESET_JRN_MAGIC && j.inv_target == ~j.target_sec &&
            j.target_sec >= PRESET_BASE && j.target_sec < PRESET_JOURNAL_SEC &&
            (j.target_sec & 0xFFFu) == 0u && save_crc32(jd, PRESET_JRN_OFF) == j.crc) {
            if (plat_data_erase(j.target_sec) == 0) {
                uint32_t off;
                for (off = 0u; off < PRESET_JRN_OFF; off += 256u) {
                    memcpy(preset_buf, jd + off, 256u);
                    plat_data_write(j.target_sec + off, preset_buf, 256u);
                }
            }
            plat_data_erase(PRESET_JOURNAL_SEC);
        }
    }
    for (sec = 0u; sec < 22u; sec++) {
        uint32_t sec_addr = PRESET_BASE + sec * 0x1000u;
        int has_v1 = 0;
        for (sub = 0u; sub < 3u; sub++) {
            const uint8_t *raw = plat_data(sec_addr + sub * 1024u);
            uint32_t mg;
            if (raw) { memcpy(&mg, raw, 4u); if (mg == PRESET_MAGIC_V1) { has_v1 = 1; break; } }
        }
        if (!has_v1) continue;
        if (!save_log_range_erased(PRESET_JOURNAL_SEC, 4096u)) plat_data_erase(PRESET_JOURNAL_SEC);
        for (sub = 0u; sub < 3u; sub++) {
            uint32_t idx = sec * 3u + sub;
            const uint8_t *raw = plat_data(sec_addr + sub * 1024u);
            preset_hdr_t h;
            if (idx >= PRESET_COUNT || !raw) continue;
            memcpy(&h, raw, sizeof(h));
            if (h.magic != PRESET_MAGIC_V1 || h.ver != PRESET_VER ||
                h.payload_len > PRESET_REC_SZ - sizeof(preset_hdr_t) ||
                save_crc32(raw + 12u, (sizeof(preset_hdr_t) - 12u) + (uint32_t)h.payload_len) != h.crc) continue;
            memset(preset_buf, 0xFF, PRESET_REC_SZ);
            memcpy(preset_buf, raw, sizeof(preset_hdr_t) + (uint32_t)h.payload_len);
            h.flags = 0u;
            preset_hdr_stamp(preset_buf, &h, (uint8_t)idx, ++preset_max_seq);
            preset_write_rec_pages(PRESET_JOURNAL_SEC + sub * PRESET_REC_SZ, preset_buf);
        }
        if (plat_data_erase(sec_addr) == 0) {
            for (sub = 0u; sub < 3u; sub++) {
                uint32_t joff = PRESET_JOURNAL_SEC + sub * PRESET_REC_SZ;
                if (save_log_range_erased(joff, PRESET_REC_SZ)) continue;
                memcpy(preset_buf, plat_data(joff), PRESET_REC_SZ);
                preset_write_rec_pages(sec_addr + sub * PRESET_REC_SZ, preset_buf);
            }
        }
        plat_data_erase(PRESET_JOURNAL_SEC);
    }
}

/* On boot: migrate any legacy CRP1 presets, build the O(1) CRP2 RAM directory, and silently
 * garbage-collect dead sectors so live preset saves/overwrites/clears need ZERO erases. */
static APP_MINSIZE void preset_boot_recover(void)
{
    uint32_t best_seq[PRESET_COUNT];
    uint16_t phys, max_phys = 0u;
    uint32_t i, free_cnt = 0u;
#ifdef PLAT_HOST
    dbg_preset_erases = 0u;
#endif
    memset(preset_phys, 0xFF, sizeof(preset_phys));
    memset(best_seq, 0, sizeof(best_seq));
    preset_max_seq = 0u;
    preset_wr_cur = 0u;

    preset_migrate_legacy_v1();

    for (phys = 0u; phys < PRESET_PHYS_N; phys++) {
        preset_hdr_t h;
        uint32_t seq = 0u;
        if (!preset_parse_rec(phys, &h, &seq)) continue;
        if (seq > preset_max_seq) { preset_max_seq = seq; max_phys = phys; }
        if (seq > best_seq[h.slot_idx]) {
            best_seq[h.slot_idx] = seq;
            preset_phys[h.slot_idx] = (h.flags & PRESET_FLAG_CLEARED) ? PRESET_PHYS_NONE : phys;
        }
    }
    preset_wr_cur = (preset_max_seq > 0u) ? (uint16_t)((max_phys + 1u) % PRESET_PHYS_N) : 0u;

    while (preset_gc_one(0, 1)) { }
    preset_find_erased(0, &free_cnt, 0xFFu);
    for (i = 0u; i < 4u && free_cnt < 21u; i++) {
        if (preset_gc_one(0, 0) != 0) break;
        preset_find_erased(0, &free_cnt, 0xFFu);
    }
}

/* Appends one 512-byte CRP2 record (`new_slot` == NULL writes a 32-byte tombstone to clear it).
 * Zero sector erases for ~97+ consecutive edits; paced onto audio block edges for glitch-free audio. */
static APP_MINSIZE int preset_write_slot_raw(uint8_t idx, const uint8_t *new_slot)
{
    uint16_t phys = 0u;
    uint32_t free_cnt = 0u;
    preset_hdr_t h;
    if (idx >= PRESET_COUNT) return -1;
    if (!new_slot && preset_phys[idx] == PRESET_PHYS_NONE) return 0;

    if (!preset_find_erased(&phys, &free_cnt, 0xFFu) || free_cnt <= 3u) {
        if (preset_gc_one(1, 0) != 0) return -1;
        if (!preset_find_erased(&phys, &free_cnt, 0xFFu)) return -1;
    }

    if (new_slot) {
        if (new_slot != preset_buf) memcpy(preset_buf, new_slot, PRESET_REC_SZ);
        memcpy(&h, preset_buf, sizeof(h));
        h.flags &= (uint8_t)~PRESET_FLAG_CLEARED;
    } else {
        memset(preset_buf, 0xFF, PRESET_REC_SZ);
        memset(&h, 0, sizeof(h));
        h.flags = PRESET_FLAG_CLEARED;
    }
    preset_hdr_stamp(preset_buf, &h, idx, ++preset_max_seq);
    if (preset_write_rec_pages(preset_phys_addr(phys), preset_buf) != 0) return -1;
    preset_phys[idx] = new_slot ? phys : PRESET_PHYS_NONE;
    preset_wr_cur = (uint16_t)((phys + 1u) % PRESET_PHYS_N);
    return 0;
}

static int preset_slot_read_hdr(uint8_t idx, preset_hdr_t *h)
{
    if (idx >= PRESET_COUNT || preset_phys[idx] == PRESET_PHYS_NONE) return 0;
    if (!preset_parse_rec(preset_phys[idx], h, 0)) return 0;
    return (h->flags & PRESET_FLAG_CLEARED) ? 0 : 1;
}

static int preset_slot_store_tlv(uint8_t idx, const char *name, const uint8_t *tlv, uint32_t tlv_len)
{
    preset_hdr_t h;
    uint32_t i;
    if (idx >= PRESET_COUNT || tlv_len > PRESET_REC_SZ - sizeof(preset_hdr_t)) return -1;
    for (i = 0; i < sizeof h; i++) ((uint8_t *)&h)[i] = 0;
    h.flags = 0u;
    h.payload_len = (uint16_t)tlv_len;
    if (name && name[0]) preset_copy_name(h.name, name);
    else preset_default_name(h.name, idx);
    for (i = 0; i < PRESET_REC_SZ; i++) preset_buf[i] = 0xFFu;
    for (i = 0; i < sizeof h; i++) preset_buf[i] = ((const uint8_t *)&h)[i];
    for (i = 0; i < tlv_len; i++) preset_buf[sizeof h + i] = tlv[i];
    return preset_write_slot_raw(idx, preset_buf);
}

static void qr_capture_cur(void);

static int preset_slot_store_cur(uint8_t idx, const char *name)
{
    preset_hdr_t h;
    arp_saved_t as;
    uint32_t i, len;
    if (idx >= PRESET_COUNT) return -1;
    arp_pack(&as);
    for (i = 0; i < PRESET_REC_SZ; i++) preset_buf[i] = 0xFFu;
    len = preset_tlv_pack(preset_buf + sizeof(h), PRESET_REC_SZ - sizeof(h), &patch, &as, 0, 1, 0u, 0);
    for (i = 0; i < sizeof h; i++) ((uint8_t *)&h)[i] = 0;
    h.flags = 0u;
    h.payload_len = (uint16_t)len;
    if (name && name[0]) preset_copy_name(h.name, name);
    else preset_default_name(h.name, idx);
    for (i = 0; i < sizeof h; i++) preset_buf[i] = ((const uint8_t *)&h)[i];
    if (preset_write_slot_raw(idx, preset_buf) != 0) return -1;
    active_preset_slot = (uint8_t)(idx + 1u);
    preset_copy_name(active_preset_name, h.name);
    qr_capture_cur();
    return 0;
}

static int preset_slot_rename(uint8_t idx, const char *new_name)
{
    preset_hdr_t h;
    const uint8_t *raw;
    uint32_t i;
    if (!preset_slot_read_hdr(idx, &h)) return -1;
    raw = plat_data(preset_slot_addr(idx));
    if (!raw) return -1;
    for (i = 0; i < PRESET_REC_SZ; i++) preset_buf[i] = raw[i];
    preset_copy_name(h.name, new_name);
    if (!h.name[0]) preset_default_name(h.name, idx);
    for (i = 0; i < sizeof h; i++) preset_buf[i] = ((const uint8_t *)&h)[i];
    if (preset_write_slot_raw(idx, preset_buf) != 0) return -1;
    if (active_preset_slot == (uint8_t)(idx + 1u))
        preset_copy_name(active_preset_name, h.name);
    return 0;
}

static int preset_slot_clear(uint8_t idx)
{
    if (idx >= PRESET_COUNT) return -1;
    if (preset_write_slot_raw(idx, 0) != 0) return -1;
    if (active_preset_slot == (uint8_t)(idx + 1u)) {
        active_preset_slot = 0u;
        active_preset_name[0] = 0;
    }
    return 0;
}

/* ------------------------------------------- Quick-Restore Snapshot & Live Apply Helpers --- */
static void preset_snap_capture(preset_snap_t *sn)
{
    arp_saved_t as;
    arp_pack(&as);
    sn->len = (uint16_t)preset_tlv_pack(sn->tlv, (uint32_t)sizeof(sn->tlv), &patch, &as, 0, 1, 0u, 0);
    sn->slot = active_preset_slot;
    preset_copy_name(sn->name, active_preset_name);
    sn->valid = 1u;
}

static void qr_capture_cur(void)
{
    preset_snap_capture(&qr_snap);
    qr_in_undo = 0u;
}

static void pb_capture_cur(void)
{
    preset_snap_capture(&aux_snap);
    pb_valid_flag = 1u;
    qr_in_undo = 0u;
}

static APP_MINSIZE __attribute__((noinline)) void preset_apply_tlv_ex(const uint8_t *tlv, uint32_t len, int accept_globals,
                             uint8_t slot_id, const char *name, int keep_notes)
{
    patch_t np = patch;
    arp_saved_t na;
    uint8_t act_slot = slot_id;
    char act_name[16];
    uint32_t f;
    seq_t *sq = preset_global_seq();
    uint8_t prev_mode, next_mode;
    int preserve_live, keep_cs;
    uint8_t saved_playhead = 0u, saved_fired = 0u, saved_edit = 0u, saved_pinned = 0u;
    uint16_t saved_cycle = 0u, saved_prev_u16 = 0u;
    float saved_clock = 0.0f;
    act_name[0] = 0;
    f = plat_lock();
    prev_mode = sq->mode;
    next_mode = preset_tlv_peek_seq_mode(tlv, len);
    preserve_live = (keep_notes && next_mode == prev_mode);
    keep_cs = (preserve_live && prev_mode == SEQ_COSTERIA && sq->store_kind == 2u);
    if (preserve_live) {
        saved_playhead = sq->playhead;
        saved_clock = sq->clock_phase;
        saved_fired = sq->step_fired;
        saved_cycle = sq->step_cycle;
        saved_edit = sq->edit_step;
        saved_pinned = sq->edit_pinned;
        if (prev_mode == SEQ_TAPE && sq->store_kind == 1u)
            saved_prev_u16 = sq->tape.prev_u16;
    } else {
        if (sq->running) seq_play(sq, &arp, voices, 0);
        seq_chord_release(sq, &arp, voices, plat_ms());
    }
    if (tlv) {
        preset_tlv_unpack_ex(tlv, len, &np, &na, sq, accept_globals,
                             accept_globals ? &act_slot : 0, accept_globals ? act_name : 0, keep_cs);
    } else {
        patch_defaults(&np);
        arp_saved_defaults(&na);
        preset_copy_globals(&np, &patch);
        if (!keep_cs) {
            seq_clear_pattern(sq);
            sq->mode = SEQ_KEYS;
        }
        seq_costeria_reset_defaults(sq);
    }
    if (preserve_live) {
        if (prev_mode == SEQ_STEP && sq->store_kind == 0u) {
            uint8_t slen = sq->length > 0u ? sq->length : 1u;
            sq->playhead = (uint8_t)(saved_playhead % slen);
            sq->clock_phase = saved_clock;
            sq->step_fired = saved_fired;
            sq->step_cycle = saved_cycle;
            sq->edit_step = (uint8_t)(saved_edit % slen);
            sq->edit_pinned = saved_pinned;
            if (sq->running) seq_latch_step_locks(sq, sq->playhead);
        } else if (prev_mode == SEQ_TAPE && sq->running && sq->store_kind == 1u) {
            uint8_t len16 = sq->tape.len_16 >= TAPE_MIN_LEN ? sq->tape.len_16 : 16u;
            uint32_t lt = (uint32_t)len16 * TAPE_TICKS_PER_16;
            sq->clock_phase = saved_clock;
            while (sq->clock_phase >= (float)len16) sq->clock_phase -= (float)len16;
            if (sq->clock_phase < 0.0f) sq->clock_phase = 0.0f;
            sq->tape.pos_u16 = (uint16_t)(sq->clock_phase * (float)TAPE_TICKS_PER_16);
            if ((uint32_t)sq->tape.pos_u16 >= lt) sq->tape.pos_u16 = (uint16_t)(lt - 1u);
            sq->tape.prev_u16 = ((uint32_t)saved_prev_u16 < lt) ? saved_prev_u16 : sq->tape.pos_u16;
        }
    }
    patch = np;
    patch_apply_loaded((int)sizeof patch);
    arp_apply_loaded(&na, (int)sizeof na);
    active_preset_slot = accept_globals ? act_slot : slot_id;
    preset_copy_name(active_preset_name, (accept_globals && act_name[0]) ? act_name : name);
    sel_preview_dirty = 1;
    plat_unlock(f);
}

static APP_MINSIZE void preset_apply_tlv(const uint8_t *tlv, uint32_t len, int accept_globals,
                             uint8_t slot_id, const char *name)
{
    preset_apply_tlv_ex(tlv, len, accept_globals, slot_id, name, 0);
}

static void pb_revert(void)
{
    if (!pb_valid_flag || !aux_snap.valid) return;
    preset_apply_tlv(aux_snap.tlv, aux_snap.len, 0, aux_snap.slot, aux_snap.name);
    qr_capture_cur();
}

static int preset_slot_load_live(uint8_t idx)
{
    preset_hdr_t h;
    const uint8_t *raw;
    if (!preset_slot_read_hdr(idx, &h)) return -1;
    raw = plat_data(preset_slot_addr(idx));
    if (!raw) return -1;
    preset_apply_tlv(raw + sizeof(preset_hdr_t), h.payload_len, 0, (uint8_t)(idx + 1u), h.name);
    qr_capture_cur();
    patch_dirty = 1u; /* Working patch changed until Quick-Saved */
    return 0;
}

static void preset_load_init_live(void)
{
    preset_apply_tlv(0, 0u, 0, 0u, "");
    qr_capture_cur();
    patch_dirty = 1u;
}

/* Load the user's configured default/template patch (0 = 00 INIT PATCH, 1..64 = user preset slot,
 * falling back to 00 INIT PATCH if that slot is empty) into RAM as a fresh patch ready to edit. */
static void preset_load_default_live(char out_lbl[16])
{
    uint8_t tpl = patch.default_preset_slot;
    preset_hdr_t h;
    if (tpl >= 1u && tpl <= PRESET_COUNT && preset_slot_read_hdr((uint8_t)(tpl - 1u), &h)) {
        const uint8_t *raw = plat_data(preset_slot_addr((uint8_t)(tpl - 1u)));
        if (raw) {
            preset_apply_tlv(raw + sizeof(preset_hdr_t), h.payload_len, 0, 0u, "");
            qr_capture_cur();
            patch_dirty = 1u;
            if (out_lbl) preset_copy_name(out_lbl, h.name);
            return;
        }
    }
    preset_load_init_live();
    if (out_lbl) preset_copy_name(out_lbl, "INIT PATCH");
}

static void qr_toggle_restore(void)
{
    if (!qr_snap.valid) { app_say("NO SAVE", ""); return; }
    if (!qr_in_undo) {
        /* Stash current state into 1-slot RAM undo buffer, then restore Quick-Restore snapshot */
        preset_snap_capture(&aux_snap);
        pb_valid_flag = 0u;
        preset_apply_tlv_ex(qr_snap.tlv, qr_snap.len, 0, qr_snap.slot, qr_snap.name, 1);
        qr_in_undo = 1u;
        patch_dirty = 0u;
        app_say("RELOADED", "");
    } else {
        /* Second HOME+SAVE swaps back (Undo Reload) */
        preset_apply_tlv_ex(aux_snap.tlv, aux_snap.len, 0, aux_snap.slot, aux_snap.name, 1);
        qr_in_undo = 0u;
        patch_dirty = 1u;
        app_say("UNDO", "RELOAD");
    }
}

/* ------------------------------------------- Glitch-Free Working-Patch Save Log (CRL2) --- */
/* Append-only NOR save log across Crescent's 4 existing save sectors (0x97000/0x98000/0x9B000/0x9C000).
 * Writes CRL2 TLV records (same forward/backward-compatible format as preset slots, including globals +
 * active preset name) while transparently reading legacy CRL1 struct records on firmware upgrade. */
#define SAVE_LOG_MAGIC_V1 0x314C5243u /* "CRL1" legacy struct format */
#define SAVE_LOG_MAGIC    0x324C5243u /* "CRL2" TLV format */
#define SAVE_LOG_NSEC     4u
#define SAVE_LOG_SLOT_SZ  512u
#define SAVE_LOG_SLOTS    (4096u / SAVE_LOG_SLOT_SZ) /* 8 slots/sector -> 32 slots total */
static const uint32_t SAVE_LOG_SECS[SAVE_LOG_NSEC] = {0x97000u, 0x98000u, 0x9B000u, 0x9C000u};

typedef struct {
    uint32_t magic;
    uint32_t crc;       /* CRC-32 over bytes [8 .. 16 + patch_len + arp_len) */
    uint32_t seq;       /* monotonic >= 1 */
    uint16_t patch_len; /* CRL2: TLV byte length; CRL1: sizeof(patch_t) */
    uint16_t arp_len;   /* CRL2: 0;               CRL1: sizeof(arp_saved_t) */
} save_log_hdr_t;

typedef char save_log_hdr_chk_t[sizeof(save_log_hdr_t) == 16u ? 1 : -1];

static uint32_t save_log_sec, save_log_slot, save_log_seq;
#ifdef PLAT_HOST
static uint32_t dbg_save_erases, dbg_save_writes;
#endif

static int save_log_parse_slot(const uint8_t *raw, save_log_hdr_t *h)
{
    uint32_t i, total;
    if (!raw) return 0;
    for (i = 0; i < sizeof *h; i++) ((uint8_t *)h)[i] = raw[i];
    if ((h->magic != SAVE_LOG_MAGIC && h->magic != SAVE_LOG_MAGIC_V1) || h->seq == 0u) return 0;
    if (h->magic == SAVE_LOG_MAGIC) {
        if (h->arp_len != 0u || h->patch_len > SAVE_LOG_SLOT_SZ - sizeof(*h)) return 0;
        total = (uint32_t)sizeof(*h) + (uint32_t)h->patch_len;
    } else {
        if (h->patch_len > sizeof(patch_t) || h->arp_len > sizeof(arp_saved_t)) return 0;
        total = (uint32_t)sizeof(*h) + (uint32_t)h->patch_len + (uint32_t)h->arp_len;
    }
    if (total > SAVE_LOG_SLOT_SZ) return 0;
    return save_crc32(raw + 8u, total - 8u) == h->crc;
}

static uint32_t save_log_pack_cur(uint32_t seq)
{
    save_log_hdr_t h;
    arp_saved_t as;
    uint32_t i, tlv_len, total;
    arp_pack(&as);
    for (i = 0; i < SAVE_LOG_SLOT_SZ; i++) preset_buf[i] = 0xFFu;
    tlv_len = preset_tlv_pack(preset_buf + sizeof(h), SAVE_LOG_SLOT_SZ - sizeof(h),
                              &patch, &as, 1, 1, active_preset_slot, active_preset_name);
    total = (uint32_t)sizeof(h) + tlv_len;
    h.magic = SAVE_LOG_MAGIC;
    h.crc = 0u;
    h.seq = seq;
    h.patch_len = (uint16_t)tlv_len;
    h.arp_len = 0u;
    for (i = 0; i < sizeof h; i++) preset_buf[i] = ((const uint8_t *)&h)[i];
    h.crc = save_crc32(preset_buf + 8u, total - 8u);
    for (i = 0; i < sizeof h; i++) preset_buf[i] = ((const uint8_t *)&h)[i];
    return total;
}

static int save_log_write_slot(uint32_t off, uint32_t total)
{
    const uint8_t *rd;
    uint32_t i;
    if (total > 256u) {
        if (flash_write_paced(off + 256u, preset_buf + 256u, total - 256u) != 0) return -1;
        if (flash_write_paced(off, preset_buf, 256u) != 0) return -1;
    } else {
        if (flash_write_paced(off, preset_buf, total) != 0) return -1;
    }
    rd = plat_data(off);
    if (!rd) return -1;
    for (i = 0; i < total; i++)
        if (rd[i] != preset_buf[i]) return -1;
    return 0;
}

/* Built-in first-boot default patch ("ORGANIC ARP", 274 B delta-TLV): loaded automatically only
 * on a completely blank unit (no working-patch SAVE log, no legacy save, and no occupied preset
 * slots 01..64). Never overwrites user saves or custom presets on firmware reinstall, and keeps
 * 00 INIT PATCH clean and neutral. */
#if !defined(PLAT_HOST) || defined(PLAT_WEB)
static const uint8_t FACTORY_DEFAULT_TLV[274] = {
    0x01u, 0x19u, 0x02u, 0x04u, 0x04u, 0x01u, 0x05u, 0x01u, 0x07u, 0x03u, 0x08u, 0x02u, 0x09u, 0x00u, 0x0Bu, 0x05u,
    0x0Du, 0x05u, 0x11u, 0x02u, 0x16u, 0x02u, 0x18u, 0x10u, 0x1Au, 0x20u, 0x1Bu, 0x05u, 0x1Cu, 0x01u, 0x1Eu, 0x03u,
    0x40u, 0x24u, 0x5Cu, 0x0Fu, 0x3Eu, 0x41u, 0x94u, 0xC2u, 0xF5u, 0x3Eu, 0x42u, 0xEDu, 0x51u, 0xB8u, 0x3Eu, 0x43u,
    0x0Au, 0xD7u, 0xA3u, 0x3Du, 0x44u, 0x0Au, 0xD7u, 0xA3u, 0x3Du, 0x45u, 0x6Fu, 0x12u, 0x83u, 0x3Au, 0x46u, 0xDCu,
    0x7Au, 0x94u, 0x3Fu, 0x48u, 0xC5u, 0xCCu, 0x4Cu, 0x3Fu, 0x49u, 0xE4u, 0x51u, 0x38u, 0x3Eu, 0x4Au, 0xB6u, 0x1Eu,
    0x85u, 0x3Eu, 0x4Bu, 0x6Fu, 0x12u, 0x83u, 0x3Au, 0x4Cu, 0x34u, 0x33u, 0x53u, 0x3Fu, 0x4Eu, 0xAAu, 0x47u, 0x61u,
    0x3Fu, 0x4Fu, 0x20u, 0x25u, 0x3Cu, 0x45u, 0x51u, 0x00u, 0x00u, 0x80u, 0x3Fu, 0x52u, 0x00u, 0x00u, 0x80u, 0x3Fu,
    0x54u, 0xBBu, 0x24u, 0xA3u, 0x3Du, 0x55u, 0xEBu, 0x51u, 0xB8u, 0x3Eu, 0x5Bu, 0xD7u, 0xA3u, 0xF0u, 0x3Eu, 0x5Cu,
    0xDDu, 0x7Au, 0x54u, 0x3Fu, 0x5Du, 0x58u, 0x5Cu, 0x8Fu, 0x3Du, 0x5Eu, 0xA1u, 0x47u, 0x61u, 0x3Fu, 0x5Fu, 0xF0u,
    0x51u, 0x78u, 0x3Fu, 0x60u, 0x00u, 0x00u, 0x00u, 0x3Fu, 0x61u, 0x94u, 0xC2u, 0x35u, 0x3Fu, 0x62u, 0x36u, 0x0Au,
    0x57u, 0x3Fu, 0x63u, 0xAFu, 0x1Eu, 0x05u, 0x3Eu, 0x64u, 0x80u, 0xEBu, 0x51u, 0x3Fu, 0x65u, 0xB8u, 0x1Eu, 0x05u,
    0x3Eu, 0x67u, 0x22u, 0x5Cu, 0x8Fu, 0x3Eu, 0x68u, 0xA8u, 0x47u, 0x61u, 0x3Eu, 0x69u, 0x0Au, 0xD7u, 0xA3u, 0x3Cu,
    0x6Au, 0x01u, 0x00u, 0x00u, 0x3Fu, 0x6Bu, 0x8Cu, 0xC2u, 0xF5u, 0x3Eu, 0x6Cu, 0xE9u, 0x51u, 0xB8u, 0x3Eu, 0x6Du,
    0xBEu, 0xF5u, 0x28u, 0x3Fu, 0x6Eu, 0x71u, 0x3Du, 0x0Au, 0x3Fu, 0x6Fu, 0x55u, 0x8Fu, 0xC2u, 0x3Eu, 0x70u, 0xD7u,
    0xA3u, 0x70u, 0x3Fu, 0x71u, 0x7Du, 0x14u, 0xAEu, 0x3Eu, 0x73u, 0xA5u, 0x70u, 0x3Du, 0x3Fu, 0x74u, 0xFFu, 0xFFu,
    0xFFu, 0x3Eu, 0xC5u, 0x14u, 0x00u, 0x10u, 0x00u, 0xF0u, 0x00u, 0x00u, 0x00u, 0x00u, 0x48u, 0x1Eu, 0x32u, 0x00u,
    0x00u, 0x19u, 0x32u, 0x00u, 0x00u, 0x19u, 0x00u, 0x00u, 0xC1u, 0x08u, 0xF2u, 0x96u, 0x00u, 0x00u, 0x00u, 0x00u,
    0x00u, 0x00u
};
#endif
#ifdef PLAT_WEB
#include "factory_bank_web.h"
#endif

static APP_MINSIZE void save_log_boot_load(void)
{
    uint32_t sec, slot, best_sec = 0u, best_slot = 0u, best_seq = 0u;
    save_log_hdr_t best_h = {0};
    save_log_sec = 0u;
    save_log_slot = 0u;
    save_log_seq = 0u;
    active_preset_slot = 0u;
    active_preset_name[0] = 0;
    qr_snap.valid = 0u;
    qr_in_undo = 0u;
#ifdef PLAT_HOST
    dbg_save_erases = 0u;
    dbg_save_writes = 0u;
#endif
    preset_boot_recover();

    for (sec = 0; sec < SAVE_LOG_NSEC; sec++) {
        for (slot = 0; slot < SAVE_LOG_SLOTS; slot++) {
            save_log_hdr_t h;
            const uint8_t *raw = plat_data(SAVE_LOG_SECS[sec] + slot * SAVE_LOG_SLOT_SZ);
            if (save_log_parse_slot(raw, &h) && h.seq >= best_seq) {
                best_seq = h.seq;
                best_sec = sec;
                best_slot = slot;
                best_h = h;
            }
        }
    }
    if (best_seq > 0u) {
        const uint8_t *raw = plat_data(SAVE_LOG_SECS[best_sec] + best_slot * SAVE_LOG_SLOT_SZ);
        arp_saved_t as;
        uint32_t i;
        if (best_h.magic == SAVE_LOG_MAGIC) {
            preset_tlv_unpack(raw + sizeof(save_log_hdr_t), best_h.patch_len,
                              &patch, &as, preset_global_seq(), 1, &active_preset_slot, active_preset_name);
            patch_apply_loaded((int)sizeof patch);
            arp_apply_loaded(&as, (int)sizeof as);
        } else {
            /* Legacy CRL1 struct record upgrade */
            for (i = 0; i < sizeof patch; i++) ((uint8_t *)&patch)[i] = 0;
            for (i = 0; i < best_h.patch_len; i++) ((uint8_t *)&patch)[i] = raw[sizeof(save_log_hdr_t) + i];
            for (i = 0; i < sizeof as; i++) ((uint8_t *)&as)[i] = 0;
            for (i = 0; i < best_h.arp_len; i++) ((uint8_t *)&as)[i] = raw[sizeof(save_log_hdr_t) + best_h.patch_len + i];
            patch_apply_loaded((int)best_h.patch_len);
            arp_apply_loaded(&as, (int)best_h.arp_len);
        }
        save_log_sec = best_sec;
        save_log_slot = best_slot;
        save_log_seq = best_seq;
        qr_capture_cur();
        for (sec = 0; sec < SAVE_LOG_NSEC; sec++) {
            if (sec == best_sec) continue;
            if (!save_log_range_erased(SAVE_LOG_SECS[sec], 4096u))
                plat_data_erase(SAVE_LOG_SECS[sec]);
        }
        return;
    }

    /* No save log yet: check legacy plat_store OBJ_PATCH / OBJ_ARP (v0.8.0 upgrade path). */
    {
        arp_saved_t as;
        int pn = plat_store_load(OBJ_PATCH, &patch, sizeof patch);
        int an = plat_store_load(OBJ_ARP, &as, sizeof as);
        int had_legacy = (pn > 0 && patch.magic == PATCH_MAGIC) || (an > 0 && as.magic == ARP_SAVED_MAGIC);
        patch_apply_loaded(pn);
        arp_apply_loaded(&as, an);
        qr_capture_cur();
        if (had_legacy) {
            uint32_t total = save_log_pack_cur(1u);
            if (plat_data_erase(SAVE_LOG_SECS[0]) == 0 && save_log_write_slot(SAVE_LOG_SECS[0], total) == 0) {
                save_log_sec = 0u;
                save_log_slot = 0u;
                save_log_seq = 1u;
                for (sec = 1u; sec < SAVE_LOG_NSEC; sec++)
                    if (!save_log_range_erased(SAVE_LOG_SECS[sec], 4096u))
                        plat_data_erase(SAVE_LOG_SECS[sec]);
            }
        } else {
            for (sec = 0; sec < SAVE_LOG_NSEC; sec++)
                if (!save_log_range_erased(SAVE_LOG_SECS[sec], 4096u))
                    plat_data_erase(SAVE_LOG_SECS[sec]);
#if !defined(PLAT_HOST) || defined(PLAT_WEB)
            {
                int any_slot = 0;
                uint8_t sidx;
                for (sidx = 0; sidx < PRESET_COUNT; sidx++) {
                    preset_hdr_t sh;
                    if (preset_slot_read_hdr(sidx, &sh)) { any_slot = 1; break; }
                }
                if (!any_slot) {
#ifdef PLAT_WEB
                    uint32_t fi;
                    for (fi = 0u; fi < FACTORY_BANK_WEB_COUNT; fi++)
                        preset_slot_store_tlv(FACTORY_BANK_WEB[fi].slot0, FACTORY_BANK_WEB[fi].name,
                                              FACTORY_BANK_WEB[fi].tlv, FACTORY_BANK_WEB[fi].len);
                    active_preset_slot = 1u;
                    preset_copy_name(active_preset_name, FACTORY_BANK_WEB[0].name);
#endif
                    preset_tlv_unpack(FACTORY_DEFAULT_TLV, (uint32_t)sizeof FACTORY_DEFAULT_TLV,
                                      &patch, &as, preset_global_seq(), 0, NULL, NULL);
                    patch_apply_loaded((int)sizeof patch);
                    arp_apply_loaded(&as, (int)sizeof as);
                    qr_capture_cur();
                }
            }
#endif
        }
    }
}

static APP_MINSIZE int save_log_save(void)
{
    uint32_t next_seq = save_log_seq + 1u;
    uint32_t total = save_log_pack_cur(next_seq);
    uint32_t payload_len = total - (uint32_t)sizeof(save_log_hdr_t);
    uint32_t start_idx, k, target_sec = 0u, target_slot = 0u;
    int found = 0;

    qr_capture_cur();

    /* Skip flash write completely if the exact TLV payload is already the latest saved CRL2 record. */
    if (save_log_seq > 0u) {
        const uint8_t *cur = plat_data(SAVE_LOG_SECS[save_log_sec] + save_log_slot * SAVE_LOG_SLOT_SZ);
        save_log_hdr_t h;
        if (save_log_parse_slot(cur, &h) && h.magic == SAVE_LOG_MAGIC && h.patch_len == payload_len) {
            uint32_t i;
            int same = 1;
            for (i = 0; i < payload_len; i++) {
                if (cur[sizeof(save_log_hdr_t) + i] != preset_buf[sizeof(save_log_hdr_t) + i]) {
                    same = 0;
                    break;
                }
            }
            if (same) return 0;
        }
    }

    start_idx = (save_log_seq > 0u) ? ((save_log_sec * SAVE_LOG_SLOTS + save_log_slot + 1u) % (SAVE_LOG_NSEC * SAVE_LOG_SLOTS)) : 0u;
    for (k = 0; k < SAVE_LOG_NSEC * SAVE_LOG_SLOTS; k++) {
        uint32_t idx = (start_idx + k) % (SAVE_LOG_NSEC * SAVE_LOG_SLOTS);
        uint32_t sec = idx / SAVE_LOG_SLOTS;
        uint32_t slot = idx % SAVE_LOG_SLOTS;
        if (save_log_range_erased(SAVE_LOG_SECS[sec] + slot * SAVE_LOG_SLOT_SZ, SAVE_LOG_SLOT_SZ)) {
            target_sec = sec;
            target_slot = slot;
            found = 1;
            break;
        }
    }
    if (!found) {
        int erc;
        target_sec = (save_log_sec + 1u) % SAVE_LOG_NSEC;
        target_slot = 0u;
        flash_mute_begin();
        erc = plat_data_erase(SAVE_LOG_SECS[target_sec]);
        flash_mute_end();
        if (erc != 0) return -1;
#ifdef PLAT_HOST
        dbg_save_erases++;
#endif
    }
    if (save_log_write_slot(SAVE_LOG_SECS[target_sec] + target_slot * SAVE_LOG_SLOT_SZ, total) != 0)
        return -1;
    save_log_sec = target_sec;
    save_log_slot = target_slot;
    save_log_seq = next_seq;
#ifdef PLAT_HOST
    dbg_save_writes++;
#endif
    return 0;
}

/* ------------------------------------------- WebMIDI Live Preset SysEx Protocol (APP_SYSEX) --- */
/* Frame: F0 7D 43 52 <cmd> <seq> <pack7(body)> F7
 * Replies use <cmd | 0x40> with identical <seq>:
 *   0x01 INFO            -> { ver=1, count=64, active_slot, dirty, active_name[16] }
 *   0x02 LIST(start,cnt) -> { start, count, [occupied(1) + name(15)] x count } (max 16/frame)
 *   0x03 GET(idx,chunk)  -> { idx, chunk, total_len(u16), [name(16) on chunk 0], bytes(<=180) }
 *                           (idx == 0xFF reads live Working Patch!)
 *   0x04 PUT_BEGIN(idx, total_len(u16), name[16]) -> { status(0=ok) }
 *   0x05 PUT_CHUNK(off(u16), bytes...)            -> { status(0=ok) }
 *   0x06 PUT_COMMIT(crc32(u32))                   -> { status(0=ok), idx }
 *                           (idx == 0xFF applies live into RAM for instant auditioning!)
 *   0x07 LOAD(idx)       -> { status(0=ok), idx } (idx == 0xFE loads INIT PATCH)
 *   0x08 RENAME(idx, name[16]) -> { status(0=ok), idx }
 *   0x09 CLEAR(idx)      -> { status(0=ok), idx } */
static uint32_t sx_pack7(uint8_t *dst, uint32_t dcap, const uint8_t *src, uint32_t slen)
{
    uint32_t si = 0u, di = 0u;
    while (si < slen) {
        uint32_t n = (slen - si > 7u) ? 7u : (slen - si);
        uint8_t hi = 0u;
        uint32_t k;
        if (di + 1u + n > dcap) break;
        for (k = 0; k < n; k++) {
            uint8_t b = src[si + k];
            if (b & 0x80u) hi |= (uint8_t)(1u << k);
            dst[di + 1u + k] = b & 0x7Fu;
        }
        dst[di] = hi;
        di += 1u + n;
        si += n;
    }
    return di;
}

static uint32_t sx_unpack7(uint8_t *dst, uint32_t dcap, const uint8_t *src, uint32_t slen)
{
    uint32_t si = 0u, di = 0u;
    while (si < slen) {
        uint8_t hi = src[si++];
        uint32_t n = (slen - si > 7u) ? 7u : (slen - si);
        uint32_t k;
        for (k = 0; k < n && di < dcap; k++) {
            uint8_t b = src[si + k] & 0x7Fu;
            if (hi & (1u << k)) b |= 0x80u;
            dst[di++] = b;
        }
        si += n;
    }
    return di;
}

#define SX_TX_BUF_SZ 320u
#define sx_tx_buf (ui_scratch + 1024u) /* disjoint from preset_buf[0..1023], req[1344..1599], rep[1600..1879] */
static uint8_t sx_put_idx = 0xFEu;
static uint16_t sx_put_len;
static char sx_put_name[16];
#define SX_PUT_TLV_MAX (PRESET_REC_SZ - sizeof(preset_hdr_t))
static uint8_t sx_put_tlv[PRESET_REC_SZ]; /* persists across multi-chunk SysEx PUT frames */

static void sx_reply(uint8_t cmd, uint8_t seq, const uint8_t *body, uint32_t blen)
{
    uint8_t *tx = sx_tx_buf;
    uint32_t pos = 0u;
    tx[pos++] = 0xF0u;
    tx[pos++] = 0x7Du;
    tx[pos++] = 0x43u; /* 'C' */
    tx[pos++] = 0x52u; /* 'R' */
    tx[pos++] = (uint8_t)((cmd | 0x40u) & 0x7Fu);
    tx[pos++] = seq & 0x7Fu;
    pos += sx_pack7(tx + pos, SX_TX_BUF_SZ - pos - 1u, body, blen);
    tx[pos++] = 0xF7u;
    plat_sysex_send(tx, pos);
}

APP_MINSIZE int app_sysex(const uint8_t *p, uint32_t n)
{
    uint8_t *req = ui_scratch + 1344u;
    uint8_t *rep = ui_scratch + 1600u;
    uint8_t cmd, seq;
    uint32_t rlen;
    if (n < 5u || p[0] != 0x7Du || p[1] != 0x43u || p[2] != 0x52u) return 0;
    cmd = p[3];
    seq = p[4];
    rlen = sx_unpack7(req, 256u, p + 5u, n - 5u);

    if (cmd == 0x01u) { /* INFO */
        uint32_t i;
        rep[0] = PRESET_VER;
        rep[1] = PRESET_COUNT;
        rep[2] = active_preset_slot;
        rep[3] = patch_dirty;
        for (i = 0; i < 16u; i++) rep[4u + i] = (uint8_t)active_preset_name[i];
        sx_reply(cmd, seq, rep, 20u);
        return 1;
    }
    if (cmd == 0x02u && rlen >= 2u) { /* LIST(start, count <= 16) */
        uint8_t start = req[0], cnt = req[1], k;
        uint32_t pos = 2u;
        if (cnt > 16u) cnt = 16u;
        if (start >= PRESET_COUNT) cnt = 0u;
        else if ((uint32_t)start + (uint32_t)cnt > PRESET_COUNT) cnt = (uint8_t)(PRESET_COUNT - start);
        rep[0] = start;
        rep[1] = cnt;
        for (k = 0; k < cnt; k++) {
            preset_hdr_t h;
            uint32_t j;
            if (preset_slot_read_hdr((uint8_t)(start + k), &h)) {
                rep[pos++] = 1u;
                for (j = 0; j < 15u; j++) rep[pos++] = (uint8_t)h.name[j];
            } else {
                rep[pos++] = 0u;
                for (j = 0; j < 15u; j++) rep[pos++] = 0u;
            }
        }
        sx_reply(cmd, seq, rep, pos);
        return 1;
    }
    if (cmd == 0x03u && rlen >= 2u) { /* GET_SLOT(idx, chunk) */
        uint8_t idx = req[0], chunk = req[1];
        const uint8_t *src = 0;
        uint32_t total = 0u, off, take, pos = 0u, i;
        char nm[16];
        for (i = 0; i < 16u; i++) nm[i] = 0;
        if (idx == 0xFFu || idx == 0xFDu) {
            arp_saved_t as;
            arp_pack(&as);
            total = preset_tlv_pack(preset_buf, PRESET_SLOT_SZ, &patch, &as,
                                    (idx == 0xFDu) ? 1 : 0, 1,
                                    (idx == 0xFDu) ? active_preset_slot : 0u,
                                    (idx == 0xFDu) ? active_preset_name : 0);
            src = preset_buf;
            preset_copy_name(nm, active_preset_name);
        } else if (idx < PRESET_COUNT) {
            preset_hdr_t h;
            if (preset_slot_read_hdr(idx, &h)) {
                src = plat_data(preset_slot_addr(idx)) + sizeof(preset_hdr_t);
                total = h.payload_len;
                preset_copy_name(nm, h.name);
            }
        }
        rep[pos++] = idx;
        rep[pos++] = chunk;
        rep[pos++] = (uint8_t)(total & 0xFFu);
        rep[pos++] = (uint8_t)((total >> 8) & 0xFFu);
        if (chunk == 0u) {
            for (i = 0; i < 16u; i++) rep[pos++] = (uint8_t)nm[i];
        }
        off = (uint32_t)chunk * 180u;
        if (src && off < total) {
            take = total - off;
            if (take > 180u) take = 180u;
            for (i = 0; i < take; i++) rep[pos++] = src[off + i];
        }
        sx_reply(cmd, seq, rep, pos);
        return 1;
    }
    if (cmd == 0x04u && rlen >= 19u) { /* PUT_BEGIN(idx, total_len_lo, total_len_hi, name[16]) */
        uint8_t idx = req[0];
        uint16_t tlen = (uint16_t)req[1] | ((uint16_t)req[2] << 8);
        uint32_t i;
        uint8_t st = 1u;
        if ((idx < PRESET_COUNT || idx == 0xFFu || idx == 0xFDu) && tlen <= SX_PUT_TLV_MAX) {
            char tmp[17];
            sx_put_idx = idx;
            sx_put_len = tlen;
            for (i = 0; i < 16u; i++) tmp[i] = (char)req[3u + i];
            tmp[16] = 0;
            preset_copy_name(sx_put_name, tmp);
            for (i = 0; i < tlen; i++) sx_put_tlv[i] = 0u;
            st = 0u;
        }
        rep[0] = st;
        sx_reply(cmd, seq, rep, 1u);
        return 1;
    }
    if (cmd == 0x05u && rlen >= 2u) { /* PUT_CHUNK(off_lo, off_hi, bytes...) */
        uint16_t off = (uint16_t)req[0] | ((uint16_t)req[1] << 8);
        uint32_t dlen = rlen - 2u, i;
        uint8_t st = 1u;
        if (sx_put_idx != 0xFEu && (uint32_t)off + dlen <= (uint32_t)sx_put_len) {
            for (i = 0; i < dlen; i++) sx_put_tlv[off + i] = req[2u + i];
            st = 0u;
        }
        rep[0] = st;
        sx_reply(cmd, seq, rep, 1u);
        return 1;
    }
    if (cmd == 0x06u && rlen >= 4u) { /* PUT_COMMIT(crc32) */
        uint32_t expect_crc = (uint32_t)req[0] | ((uint32_t)req[1] << 8) |
                              ((uint32_t)req[2] << 16) | ((uint32_t)req[3] << 24);
        uint8_t st = 1u, idx = sx_put_idx;
        if (idx != 0xFEu && save_crc32(sx_put_tlv, sx_put_len) == expect_crc) {
            if (idx == 0xFFu) {
                /* Live audition straight into RAM (no flash write, preserves globals!) */
                preset_apply_tlv(sx_put_tlv, sx_put_len, 0, 0u, sx_put_name);
                qr_capture_cur();
                patch_dirty = 1u;
                app_say("AUDITION", sx_put_name[0] ? sx_put_name : "WEB");
                ui_redraw = 1;
                st = 0u;
            } else if (idx == 0xFDu) {
                /* Full live state restore WITH globals (tempo, clock, MIDI ch) for performance replay. */
                preset_apply_tlv(sx_put_tlv, sx_put_len, 1, 0u, sx_put_name);
                qr_capture_cur();
                patch_dirty = 0u;
                ui_redraw = 1;
                st = 0u;
            } else if (preset_slot_store_tlv(idx, sx_put_name, sx_put_tlv, sx_put_len) == 0) {
                ui_redraw = 1;
                st = 0u;
            }
        }
        sx_put_idx = 0xFEu;
        rep[0] = st;
        rep[1] = idx;
        sx_reply(cmd, seq, rep, 2u);
        return 1;
    }
    if (cmd == 0x07u && rlen >= 1u) { /* LOAD(idx) */
        uint8_t idx = req[0], st = 1u;
        if (idx == 0xFEu) { preset_load_init_live(); app_say("LOADED", "INIT"); ui_redraw = 1; st = 0u; }
        else if (preset_slot_load_live(idx) == 0) { app_say("LOADED", active_preset_name); ui_redraw = 1; st = 0u; }
        rep[0] = st; rep[1] = idx;
        sx_reply(cmd, seq, rep, 2u);
        return 1;
    }
    if (cmd == 0x08u && rlen >= 17u) { /* RENAME(idx, name[16]) */
        char tmp[17];
        uint32_t i;
        uint8_t st;
        for (i = 0; i < 16u; i++) tmp[i] = (char)req[1u + i];
        tmp[16] = 0;
        st = (preset_slot_rename(req[0], tmp) == 0) ? 0u : 1u;
        if (st == 0u) ui_redraw = 1;
        rep[0] = st; rep[1] = req[0];
        sx_reply(cmd, seq, rep, 2u);
        return 1;
    }
    if (cmd == 0x09u && rlen >= 1u) { /* CLEAR(idx) */
        uint8_t st = (preset_slot_clear(req[0]) == 0) ? 0u : 1u;
        if (st == 0u) ui_redraw = 1;
        rep[0] = st; rep[1] = req[0];
        sx_reply(cmd, seq, rep, 2u);
        return 1;
    }
    if (perf_cap_sysex(cmd, seq, req, rlen)) return 1;
    return 1;
}
