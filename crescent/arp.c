/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 the Crescent project */
#include "arp.h"
#include "fastmath.h"
#include "plat.h"

#if defined(__GNUC__) || defined(__clang__)
#define ARP_NOINLINE __attribute__((noinline))
#else
#define ARP_NOINLINE
#endif
#ifndef fm_exp2f
#define fm_exp2f cr_exp2f
#endif
#ifndef fm_log2f
#define fm_log2f cr_log2f
#endif

#if defined(__clang__) && defined(__has_attribute)
#if __has_attribute(minsize)
#define ARP_MINSIZE __attribute__((minsize))
#endif
#endif
#ifndef ARP_MINSIZE
#define ARP_MINSIZE
#endif

/* Quarter-note fractions for ARP's K1 (1/4, 1/8, 1/16, 1/8 triplet), stored as precomputed reciprocals
 * 1 / (qn * 60 * 44100) so arp_tick_sample uses one multiply and zero per-sample float divides. */
static const float SUBDIV_INV_S[N_ARPSUBDIV] = {
    1.0f / (1.00f * 60.0f * 44100.0f),
    1.0f / (0.50f * 60.0f * 44100.0f),
    1.0f / (0.25f * 60.0f * 44100.0f),
    1.0f / ((1.0f / 3.0f) * 60.0f * 44100.0f)
};

ARP_MINSIZE void arp_init(arp_t *a)
{
    int i;
    a->mode = ARP_MARBLES;
    a->direction = ARPDIR_UP;
    a->subdiv = 2; /* 1/16 */
    a->octaves = 1;
    a->gate_len = 0.6f;
    a->pattern = 0; /* STRAIGHT */
    a->pat_step = 0;
    a->tm_length = 8;
    a->tm_pos = 0;
    a->tm_range = 2;
    a->tm_accent = 0.5f;
    a->tm_legato = 0.0f;
    a->tm_tie = 0;
    tm_init(&a->tm, 1);
    tm_set_length(&a->tm, a->tm_length);
    marbles_init(&a->mb, 0x4D52424Cu);
    a->rt_speed = 0.3f; /* ~1 drop a second with the exponential SPEED */
    a->rt_centre = 0.5f; a->rt_spread = 0.3f; a->rt_bend = 0.2f;
    a->rt_next_event_s = 0.2f;
    a->rt_rng = 0x52545245u; /* "RTRE", any nonzero seed */
    for (i = 0; i < RT_MAX_ACTIVE; i++) a->rt_active[i].note = NOTE_NONE;
    arp_raintree_grow(a, RT_BROAD_OAK);
    for (i = 0; i < ARP_MAX_HELD; i++) a->held[i] = NOTE_NONE;
    a->held_n = 0;
    a->step_idx = 0;
    a->sounding_note = NOTE_NONE;
    a->clock_phase = 0.0f;
    a->gate_open = 0;
    for (i = 0; i < POLY; i++) a->dr_notes[i] = NOTE_NONE;
    a->dr_div = LFODIV_1BAR;
    a->dr_rate = 42u; /* 1 BAR synced on hybrid K1 RATE knob */
    a->dr_length = 8;
    a->dr_dest = LFODEST_CUTOFF;
    a->dr_dejavu = 0.5f;
    a->dr_bias = 0.5f;
    a->dr_depth = 0.3f;
}

static ARP_MINSIZE void drone_release(arp_t *a, voice_t v[POLY])
{
    int i;
    for (i = 0; i < POLY; i++)
        if (a->dr_notes[i] != NOTE_NONE) { voice_note_off(v, a->dr_notes[i]); a->dr_notes[i] = NOTE_NONE; }
}

/* DRONE: the newest held notes (sustained for as long as they are held): up to voice_max_poly() in POLY x4,
 * else 1. What changes is retriggered, what stays keeps sounding. Its modulator is app.c's (drone_process).
 * Checked every 32 samples (0.7 ms). */
static ARP_NOINLINE ARP_MINSIZE void arp_drone_tick(arp_t *a, voice_t v[POLY], const patch_t *p, uint32_t now_ms)
{
    int8_t want[POLY];
    int n = p->voice_mode == VMODE_POLY ? voice_max_poly(p->osc_algo) : 1, k = 0, i, j;
    for (i = ARP_MAX_HELD - 1; i >= 0 && k < n; i--)
        if (a->held[i] != NOTE_NONE) want[k++] = a->held[i];
    for (i = 0; i < POLY; i++) {                  /* out: what is no longer wanted */
        int8_t s = a->dr_notes[i];
        if (s == NOTE_NONE) continue;
        for (j = 0; j < k; j++) if (want[j] == s) break;
        if (j == k) { voice_note_off(v, s); a->dr_notes[i] = NOTE_NONE; }
    }
    for (j = 0; j < k; j++) {                     /* in: what is wanted and not sounding yet */
        for (i = 0; i < POLY; i++) if (a->dr_notes[i] == want[j]) break;
        if (i < POLY) continue;
        for (i = 0; i < POLY; i++)
            if (a->dr_notes[i] == NOTE_NONE) { voice_note_on(v, want[j], 1.0f, now_ms); a->dr_notes[i] = want[j]; break; }
    }
}

static ARP_MINSIZE void held_add(arp_t *a, int8_t note)
{
    int i;
    for (i = 0; i < ARP_MAX_HELD; i++)
        if (a->held[i] == note) return; /* already held */
    for (i = 0; i < ARP_MAX_HELD; i++)
        if (a->held[i] == NOTE_NONE) { a->held[i] = note; a->held_n++; return; }
}

static ARP_MINSIZE void held_remove(arp_t *a, int8_t note)
{
    int i;
    for (i = 0; i < ARP_MAX_HELD; i++)
        if (a->held[i] == note) { a->held[i] = NOTE_NONE; if (a->held_n) a->held_n--; return; }
}

ARP_MINSIZE void arp_held_add(arp_t *a, int8_t note)
{
    if (note == NOTE_NONE) return;
    held_add(a, note);
}

ARP_MINSIZE void arp_held_remove(arp_t *a, int8_t note) { held_remove(a, note); }

static ARP_MINSIZE void held_clear(arp_t *a)
{
    int i;
    for (i = 0; i < ARP_MAX_HELD; i++) a->held[i] = NOTE_NONE;
    a->held_n = 0;
}

ARP_MINSIZE void arp_held_remove_note(arp_t *a, voice_t v[POLY], int8_t note)
{
    int i;
    held_remove(a, note);
    if (a->sounding_note == note) {
        voice_note_off(v, note);
        a->sounding_note = NOTE_NONE;
        a->gate_open = 0;
    }
    for (i = 0; i < RT_MAX_ACTIVE; i++) {
        if (a->rt_active[i].note == note) {
            voice_note_off(v, note);
            a->rt_active[i].note = NOTE_NONE;
        }
    }
    if (a->mode == ARP_DRONE) {
        for (i = 0; i < POLY; i++) {
            if (a->dr_notes[i] == note) {
                voice_note_off(v, note);
                a->dr_notes[i] = NOTE_NONE;
            }
        }
        if (a->held_n == 0)
            drone_release(a, v);
    }
}

/* Atomically replace the arp's held pool with a note list (empty clears & silences cleanly
 * without resetting the arp's step clock/register groove across non-empty steps). */
ARP_MINSIZE void arp_held_set(arp_t *a, voice_t v[POLY], const int8_t *notes, int count)
{
    int i;
    held_clear(a);
    for (i = 0; i < count; i++)
        if (notes[i] != NOTE_NONE) held_add(a, notes[i]);
    if (a->held_n == 0) {
        if (a->sounding_note != NOTE_NONE) {
            voice_note_off(v, a->sounding_note);
            a->sounding_note = NOTE_NONE;
        }
        for (i = 0; i < RT_MAX_ACTIVE; i++) {
            if (a->rt_active[i].note != NOTE_NONE) {
                voice_note_off(v, a->rt_active[i].note);
                a->rt_active[i].note = NOTE_NONE;
            }
        }
        if (a->mode == ARP_DRONE) drone_release(a, v);
        a->gate_open = 0;
        a->tm_tie = 0;
    }
}

/* held[], compacted and sorted ascending, into out[]; returns the count. */
static ARP_MINSIZE int held_sorted(const arp_t *a, int8_t out[ARP_MAX_HELD])
{
    int i, j, n = 0;
    for (i = 0; i < ARP_MAX_HELD; i++)
        if (a->held[i] != NOTE_NONE) out[n++] = a->held[i];
    for (i = 1; i < n; i++) {
        int8_t key = out[i];
        j = i - 1;
        while (j >= 0 && out[j] > key) { out[j + 1] = out[j]; j--; }
        out[j + 1] = key;
    }
    return n;
}

ARP_MINSIZE int arp_held_sorted(const arp_t *a, int8_t out[ARP_MAX_HELD])
{
    return held_sorted(a, out);
}

ARP_MINSIZE void arp_set_mode(arp_t *a, voice_t v[POLY], uint8_t mode)
{
    int i;
    uint8_t prev = a->mode;
    mode %= N_ARPMODE;
    if (mode == prev) return;
    if (a->sounding_note != NOTE_NONE) { voice_note_off(v, a->sounding_note); a->sounding_note = NOTE_NONE; }
    for (i = 0; i < RT_MAX_ACTIVE; i++)
        if (a->rt_active[i].note != NOTE_NONE) { voice_note_off(v, a->rt_active[i].note); a->rt_active[i].note = NOTE_NONE; }
    drone_release(a, v);
    a->gate_open = 0;
    a->tm_tie = 0;
    a->clock_phase = 0.0f;
    a->pat_step = 0;
    a->mb.cur_subdiv = 0;
    a->mb.cur_sub_idx = 0;
    a->mb.gate_samples_left = 0.0f;
    a->mb.started = 0;
    a->mode = mode;
}

ARP_MINSIZE void arp_panic(arp_t *a, voice_t v[POLY])
{
    int i;
    if (a->sounding_note != NOTE_NONE) { voice_note_off(v, a->sounding_note); a->sounding_note = NOTE_NONE; }
    for (i = 0; i < RT_MAX_ACTIVE; i++)
        if (a->rt_active[i].note != NOTE_NONE) { voice_note_off(v, a->rt_active[i].note); a->rt_active[i].note = NOTE_NONE; }
    if (a->mode == ARP_RAINTREE) {
        for (i = 0; i < RT_MAX_BRANCHES; i++) a->rt_branches[i].excitation = 0u;
    }
    drone_release(a, v);
    for (i = 0; i < ARP_MAX_HELD; i++) a->held[i] = NOTE_NONE;
    a->held_n = 0;
    a->gate_open = 0;
    a->tm_tie = 0;
    a->clock_phase = 0.0f;
    a->pat_step = 0;
    a->step_idx = 0;
    a->mb.cur_subdiv = 0;
    a->mb.cur_sub_idx = 0;
    a->mb.gate_samples_left = 0.0f;
    a->mb.started = 0;
    a->mb.hit_note = NOTE_NONE;
    for (i = 0; i < (int)MARBLES_HIT_HIST; i++) { a->mb.hit_notes[i] = NOTE_NONE; a->mb.hit_times[i] = 0u; }
}

/* OP-1 style rhythmic patterns for ARP_ARPEGGIATE (bit i = gate hit on step i, 0 = rest). */
const char *const ARP_PAT_NAMES[N_ARPPAT] = {
    "STRAIGHT", "GALLOP", "OFFBEAT", "TRESILLO",
    "SYNCOP",   "DOTTED", "PULSE 3", "CLAVE",
    "BOSSA",    "SKIP",   "DOUBLE",  "TRIPLET",
    "STUTTER",  "EUCLID 5","EUCLID 7","EUCLID 11"
};
typedef struct { uint16_t mask; uint8_t len; } arp_pat_t;
static const arp_pat_t ARP_PATS[N_ARPPAT] = {
    {0xFFFFu, 16}, /* 0  STRAIGHT  : XXXXXXXXXXXXXXXX */
    {0xDDDDu, 16}, /* 1  GALLOP    : X.XXX.XXX.XXX.XX */
    {0xAAAAu, 16}, /* 2  OFFBEAT   : .X.X.X.X.X.X.X.X */
    {0x4949u, 16}, /* 3  TRESILLO  : X..X..X.X..X..X. */
    {0x25A5u, 16}, /* 4  SYNCOP    : X.X..X.XX.X..X.. */
    {0x1249u, 16}, /* 5  DOTTED    : X..X..X..X..X... */
    {0x36DBu, 16}, /* 6  PULSE 3   : XX.XX.XX.XX.XX.. */
    {0x1449u, 16}, /* 7  CLAVE     : X..X..X...X.X... */
    {0x2449u, 16}, /* 8  BOSSA     : X..X..X...X..X.. */
    {0x7777u, 16}, /* 9  SKIP      : XXX.XXX.XXX.XXX. */
    {0x3333u, 16}, /* 10 DOUBLE    : XX..XX..XX..XX.. */
    {0x05D7u, 12}, /* 11 TRIPLET   : XXX.X.XXX.X.     */
    {0xB5EDu, 16}, /* 12 STUTTER   : X.XX.XXXX.X.XX.X */
    {0x2529u, 16}, /* 13 EUCLID 5  : X..X.X..X.X..X.. */
    {0x6AA5u, 16}, /* 14 EUCLID 7  : X.X..X.X.X.X.XX. */
    {0xDBB7u, 16}, /* 15 EUCLID 11 : XXX.XX.XX.XXX.XX */
};
ARP_MINSIZE uint8_t arp_pat_len(uint8_t pat) { return ARP_PATS[pat % N_ARPPAT].len; }
ARP_MINSIZE uint8_t arp_pat_bit(uint8_t pat, uint8_t step)
{
    const arp_pat_t *p = &ARP_PATS[pat % N_ARPPAT];
    return (uint8_t)((p->mask >> (step % p->len)) & 1u);
}
ARP_MINSIZE uint8_t arp_marbles_step_subdiv(float g, uint8_t step_pos, float gates01)
{
    return marbles_step_subdiv(g, step_pos, gates01);
}

/* ------------------------------------------------------------- raintree --- */
/* docs/raintree_midi_arpeggiator_specification.md section 4: Space Colonization growth (Runions et al., 2007)
 * and its six starter topologies, run once (control-thread only, never the audio ISR) whenever SEL's ALGORITHM
 * changes -- see arp_raintree_grow below and input_arp in app.c. */
enum { RT_SHAPE_ELLIPSE, RT_SHAPE_CONE, RT_SHAPE_RECT, RT_SHAPE_UMBRELLA };
typedef struct {
    uint8_t shape;
    float p0, p1, p2, p3;      /* ellipse: cx,cy,rx,ry; cone: y0,y1,r0,r1; rect: x0,x1,y0,y1;
                                * umbrella: cy (the dome's centre), rx, ry (the dome), y_bottom (the curtains') */
    int n_points;
    float d_i, d_k, step, gx, gy;
    uint8_t gx_random_sign;    /* Desert Scrub's "(+-0.15, -0.05)": randomize gx's sign per node */
    float trunk_h, trunk_lean; /* the trunk grows to trunk_h before any branch (0: until a point is near, the
                                * doc's rule), leaning trunk_lean sideways a unit up: a conifer's straight leader */
} rt_topology_t;

/* Shapes retuned on the hardware's request ("not very evocative of the trees they refer to"), with 160 branches
 * instead of 64: the attraction points now outline each tree's silhouette, and the growth tropism its habit. */
static const rt_topology_t RT_TOPO[N_RT_TOPOLOGY] = {
    /* shape               p0     p1     p2     p3    N    d_i    d_k    step    gx     gy   +-gx trunk  lean */
    {RT_SHAPE_ELLIPSE,   0.00f, 0.68f, 1.00f, 0.34f, 260, 0.30f, 0.05f, 0.035f, 0.00f,  0.05f, 0, 0.36f, 0.00f},
        /* Broad Oak: a short, stout trunk under a wide, low dome */
    {RT_SHAPE_CONE,      0.30f, 1.05f, 0.48f, 0.02f, 240, 0.20f, 0.04f, 0.030f, 0.00f, -0.25f, 0, 1.00f, 0.00f},
        /* Tall Conifer: a straight leader to the top, short side branches held level, wide low and narrow up */
    {RT_SHAPE_UMBRELLA,  0.74f, 0.80f, 0.18f, 0.05f, 260, 0.26f, 0.03f, 0.035f, 0.00f, -0.75f, 0, 0.58f, 0.00f},
        /* Weeping Willow: a dome, its outer branches hanging down in curtains to near the ground */
    {RT_SHAPE_RECT,     -0.80f, 0.80f, 0.04f, 0.55f, 200, 0.30f, 0.06f, 0.030f, 0.25f,  0.10f, 1, 0.00f, 0.00f},
        /* Desert Scrub: low and wide, many stems straight from the base */
    {RT_SHAPE_RECT,     -0.40f, 0.40f, 0.10f, 1.00f,  70, 0.50f, 0.10f, 0.060f, 0.40f,  0.10f, 1, 0.00f, 0.00f},
        /* Lightning: long jagged strokes zigzagging up */
    {RT_SHAPE_ELLIPSE,   0.30f, 0.66f, 0.55f, 0.16f, 200, 0.26f, 0.05f, 0.030f, 0.20f,  0.00f, 0, 0.55f, 0.45f},
        /* Bonsai: a trunk leaning out under a flat pad of foliage */
};
const char *const RT_TOPOLOGY_NAMES[N_RT_TOPOLOGY] = {
    "BROAD OAK", "TALL CONIFER", "WEEPING WILLOW", "DESERT SCRUB", "LIGHTNING", "BONSAI"
};

#define RT_MAX_POINTS 260
#define RT_MAX_NODES (RT_MAX_BRANCHES + 1)
typedef struct {
    float accx[RT_MAX_NODES], accy[RT_MAX_NODES];
    uint8_t alive[RT_MAX_POINTS];
    uint8_t assoc[RT_MAX_NODES];
} rt_grow_p1_t;
typedef struct {
    float nx[RT_MAX_NODES], ny[RT_MAX_NODES];
    float rp[RT_MAX_NODES];
    int16_t parent[RT_MAX_NODES];
    int16_t px[RT_MAX_POINTS], py[RT_MAX_POINTS]; /* Q13 attraction points */
    uint8_t has_child[RT_MAX_NODES];
} rt_grow_p2_t;
typedef char rt_grow_p1_fits_[(sizeof(rt_grow_p1_t) <= sizeof(((arp_t *)0)->rt_branches)) ? 1 : -1];
typedef char rt_grow_p1_aligned_[(__builtin_offsetof(arp_t, rt_branches) % 4u == 0u) ? 1 : -1]; /* (a misaligned float store faults on the FM-1) */
typedef char rt_grow_p2_fits_[(sizeof(rt_grow_p2_t) <= 3840u) ? 1 : -1];

static ARP_NOINLINE ARP_MINSIZE int16_t rt_f2q13(float v)
{
    int32_t q = (int32_t)(v * 8192.0f + (v >= 0.0f ? 0.5f : -0.5f));
    if (q < -32767) q = -32767;
    if (q >  32767) q =  32767;
    return (int16_t)q;
}

static ARP_NOINLINE float rt_randf(uint32_t *rng) { return (float)(tm__xorshift32(rng) & 0xFFFFFFu) * (1.0f / 16777216.0f); }

static ARP_NOINLINE ARP_MINSIZE void rt_seed_point(const rt_topology_t *t, uint32_t *rng, float *px, float *py)
{
    int tries;
    for (tries = 0; tries < 60; tries++) {
        float x, y;
        if (t->shape == RT_SHAPE_ELLIPSE) {
            float nx = rt_randf(rng) * 2.0f - 1.0f, ny = rt_randf(rng) * 2.0f - 1.0f;
            if (nx * nx + ny * ny > 1.0f) continue;
            x = t->p0 + nx * t->p2; y = t->p1 + ny * t->p3;
        } else if (t->shape == RT_SHAPE_CONE) {
            float r;
            y = t->p0 + rt_randf(rng) * (t->p1 - t->p0);
            r = t->p2 + (t->p3 - t->p2) * (y - t->p0) / (t->p1 - t->p0);
            x = (rt_randf(rng) * 2.0f - 1.0f) * r;
        } else if (t->shape == RT_SHAPE_UMBRELLA) {
            if (rt_randf(rng) < 0.25f) {             /* the dome's upper half */
                float nx = rt_randf(rng) * 2.0f - 1.0f, ny = rt_randf(rng);
                if (nx * nx + ny * ny > 1.0f) continue;
                x = nx * t->p1; y = t->p0 + ny * t->p2;
            } else {                                 /* the curtains: hanging from the dome's rim */
                float side = rt_randf(rng) < 0.5f ? -1.0f : 1.0f;
                x = side * t->p1 * (0.70f + 0.35f * rt_randf(rng));
                y = t->p3 + rt_randf(rng) * (t->p0 - t->p3);
            }
        } else {
            x = t->p0 + rt_randf(rng) * (t->p1 - t->p0);
            y = t->p2 + rt_randf(rng) * (t->p3 - t->p2);
        }
        *px = x; *py = y;
        return;
    }
    *px = 0.0f; *py = (t->shape == RT_SHAPE_CONE) ? t->p0 : t->p1;
}

ARP_MINSIZE void arp_raintree_grow(arp_t *a, int topology)
{
    const rt_topology_t *t = &RT_TOPO[topology % N_RT_TOPOLOGY];
    int n_points = t->n_points > RT_MAX_POINTS ? RT_MAX_POINTS : t->n_points;
    int n_nodes = 1, i, j, iter;
    float ylo = 1e9f, yhi = -1e9f;
    rt_grow_p1_t *p1;
    rt_grow_p2_t *p2;

    uint32_t rng = a->rt_rng ^ (plat_ticks24() * 2654435761u); /* a fresh seed every time: a new tree each pick */
    int n_branches;
    if (!rng) rng = 0x52545245u;
    {   /* no tree while it grows: the audio's rain pauses (rt_n_live 0) and reads no branch until it is whole */
        uint32_t f = plat_lock();
        a->rt_n_live = 0;
        a->rt_n_branches = 0;
        plat_unlock(f);
    }

    /* Phase 1 transient scratch lives inside a->rt_branches (unused while rt_n_live == 0) and ui_scratch
     * (main-loop-only): saves permanent static SRAM with zero extra stack. */
    p1 = (rt_grow_p1_t *)(void *)a->rt_branches;
    p2 = (rt_grow_p2_t *)(void *)ui_scratch;

    for (i = 0; i < n_points; i++) {
        float sx, sy;
        rt_seed_point(t, &rng, &sx, &sy);
        p2->px[i] = rt_f2q13(sx);
        p2->py[i] = rt_f2q13(sy);
        p1->alive[i] = 1;
    }
    p2->nx[0] = 0.0f; p2->ny[0] = 0.0f; p2->parent[0] = -1;

    /* initial trunk, straight up (or leaning: trunk_lean), until a point enters the influence radius of the tip --
     * or, with trunk_h, to that height whatever is near */
    while (n_nodes < RT_MAX_BRANCHES) {
        int has_near = 0;
        float ty = p2->ny[n_nodes - 1] + t->step;
        float tx = p2->nx[n_nodes - 1] + t->trunk_lean * t->step * (0.5f + ty); /* a lean that grows with height */
        p2->nx[n_nodes] = tx; p2->ny[n_nodes] = ty; p2->parent[n_nodes] = (int16_t)(n_nodes - 1);
        n_nodes++;
        for (i = 0; i < n_points; i++) {
            float dx = (float)p2->px[i] * RT_Q13_INV - tx, dy = (float)p2->py[i] * RT_Q13_INV - ty;
            if (p1->alive[i] && dx * dx + dy * dy <= t->d_i * t->d_i) { has_near = 1; break; }
        }
        if (t->trunk_h > 0.0f ? ty >= t->trunk_h : (has_near || ty > 1.6f)) break;
    }

    /* the Space Colonization loop proper: associate, step, kill, repeat */
    for (iter = 0; iter < 300 && n_nodes < RT_MAX_BRANCHES; iter++) {
        int any_near = 0, n_before = n_nodes;
        for (j = 0; j < n_nodes; j++) { p1->accx[j] = p1->accy[j] = 0.0f; p1->assoc[j] = 0; }
        for (i = 0; i < n_points; i++) {
            float best_d2 = -1.0f; int best_j = -1;
            float pxi, pyi;
            if (!p1->alive[i]) continue;
            pxi = (float)p2->px[i] * RT_Q13_INV;
            pyi = (float)p2->py[i] * RT_Q13_INV;
            for (j = 0; j < n_nodes; j++) {
                float dx = pxi - p2->nx[j], dy = pyi - p2->ny[j], d2 = dx * dx + dy * dy;
                if (d2 <= t->d_i * t->d_i && (best_j < 0 || d2 < best_d2)) { best_d2 = d2; best_j = j; }
            }
            if (best_j >= 0) {
                float dx = pxi - p2->nx[best_j], dy = pyi - p2->ny[best_j];
                float d = fm_sqrtf(dx * dx + dy * dy); if (d < 1e-6f) d = 1e-6f;
                p1->accx[best_j] += dx / d; p1->accy[best_j] += dy / d;
                p1->assoc[best_j]++; any_near = 1;
            }
        }
        if (!any_near) break;
        for (j = 0; j < n_before && n_nodes < RT_MAX_BRANCHES; j++) {
            float vx, vy, len, gx = t->gx;
            if (!p1->assoc[j]) continue;
            vx = p1->accx[j] / p1->assoc[j]; vy = p1->accy[j] / p1->assoc[j];
            if (t->gx_random_sign) gx = (rt_randf(&rng) < 0.5f) ? -gx : gx;
            vx += gx; vy += t->gy;
            len = fm_sqrtf(vx * vx + vy * vy); if (len < 1e-6f) len = 1e-6f;
            vx /= len; vy /= len;
            p2->nx[n_nodes] = p2->nx[j] + vx * t->step;
            p2->ny[n_nodes] = p2->ny[j] + vy * t->step;
            p2->parent[n_nodes] = (int16_t)j;
            n_nodes++;
        }
        for (i = 0; i < n_points; i++) {
            float pxi, pyi;
            if (!p1->alive[i]) continue;
            pxi = (float)p2->px[i] * RT_Q13_INV;
            pyi = (float)p2->py[i] * RT_Q13_INV;
            for (j = 0; j < n_nodes; j++) {
                float dx = pxi - p2->nx[j], dy = pyi - p2->ny[j];
                if (dx * dx + dy * dy <= t->d_k * t->d_k) { p1->alive[i] = 0; break; }
            }
        }
    }

    /* Phase 1 scratch (p1 inside a->rt_branches) is now dead; write final branches from p2 (in ui_scratch). */
    n_branches = n_nodes - 1;
    {
        float max_r = 0.0f, inv_max_r;
        const float inv_n_exp = 1.0f / 2.2f;
        p2->rp[0] = 0.0f;
        for (i = 1; i < n_nodes; i++) {
            rt_branch_t *b = &a->rt_branches[i - 1];
            int p = p2->parent[i];
            float dx = p2->nx[i] - p2->nx[p], dy = p2->ny[i] - p2->ny[p];
            float seg = fm_sqrtf(dx * dx + dy * dy);
            float yp = p2->rp[p] + seg * 0.5f;
            int32_t yq = (int32_t)(yp * 4096.0f + 0.5f);
            if (yq < 0) yq = 0;
            if (yq > 65535) yq = 65535;
            b->x0 = rt_f2q13(p2->nx[p]); b->y0 = rt_f2q13(p2->ny[p]);
            b->x1 = rt_f2q13(p2->nx[i]); b->y1 = rt_f2q13(p2->ny[i]);
            /* Geodesic branch distance from root along the tree (follows hanging willow curtains naturally) */
            b->y_pos = (uint16_t)yq;
            p2->rp[i] = p2->rp[p] + seg;
            if (yp < ylo) ylo = yp;
            if (yp > yhi) yhi = yp;
            b->excitation = 0u;
            a->rt_branch_parent[i - 1] = (p <= 0) ? RT_NO_PARENT : (uint8_t)(p - 1);
        }
        if (n_branches <= 0) { ylo = 0.0f; yhi = 1.0f; }

        /* pipe model thickness, tips to root: r_parent^n = sum(r_child^n), n = 2.2 (section 3). Every child has a
         * strictly greater node index than its parent (by construction, above), so one descending pass visits
         * every child before its parent and the accumulation is exact in one sweep. */
        for (i = 0; i < n_nodes; i++) { p2->rp[i] = 0.0f; p2->has_child[i] = 0; }
        for (i = 1; i < n_nodes; i++) p2->has_child[p2->parent[i]] = 1;
        for (i = 1; i < n_nodes; i++) if (!p2->has_child[i]) p2->rp[i] = 1.0f; /* a tip's own base radius^n */
        for (i = n_nodes - 1; i >= 1; i--) if (p2->rp[i] > 0.0f) p2->rp[p2->parent[i]] += p2->rp[i];
        for (i = 1; i < n_nodes; i++) {
            float r = p2->rp[i] > 0.0f ? fm_powf(p2->rp[i], inv_n_exp) : 0.0f;
            p2->rp[i] = r;
            if (r > max_r) max_r = r;
        }
        inv_max_r = max_r > 0.0f ? (255.0f / max_r) : 255.0f;
        for (i = 1; i < n_nodes; i++) {
            int32_t th = (int32_t)(p2->rp[i] * inv_max_r + 0.5f);
            if (th < 0) th = 0;
            if (th > 255) th = 255;
            a->rt_branches[i - 1].thickness = (uint8_t)th;
        }
    }
    {   /* whole now: app.c reveals it from rt_n_live 0 */
        uint32_t f = plat_lock();
        a->rt_n_branches = (uint8_t)n_branches;
        a->rt_n_live = 0;
        a->rt_topology = (uint8_t)(topology % N_RT_TOPOLOGY);
        a->rt_ylo = ylo;
        a->rt_yhi = yhi;
        a->rt_rng = rng;
        a->rt_cursor = -1;
        a->rt_burst_rem = 0;
        a->rt_dir = 0;
        plat_unlock(f);
    }
}

static int arp_mod_step(int base, float mv, float scale, int lo, int hi)
{
    int v = base + (int)(mv * scale + (mv >= 0.0f ? 0.5f : -0.5f));
    if (v < lo) v = lo;
    if (v > hi) v = hi;
    return v;
}

static ARP_NOINLINE ARP_MINSIZE int rt_pick_weighted(arp_t *a, int live, float y_lo, float y_hi, float y_target)
{
    int i, chosen = 0, near_i = 0;
    float total = 0.0f, r, acc = 0.0f, near_d = 1e9f;
    for (i = 0; i < live; i++) {
        float y = rt_branch_ypos(&a->rt_branches[i]);
        float d = fm_fabsf(y - y_target);
        if (d < near_d) { near_d = d; near_i = i; }
        if (y >= y_lo && y <= y_hi) total += 0.3f + 0.7f * rt_branch_thick(&a->rt_branches[i]);
    }
    if (total <= 0.0f) return near_i;
    chosen = near_i;
    r = rt_randf(&a->rt_rng) * total;
    for (i = 0; i < live; i++) {
        float y = rt_branch_ypos(&a->rt_branches[i]);
        if (y < y_lo || y > y_hi) continue;
        chosen = i;
        acc += 0.3f + 0.7f * rt_branch_thick(&a->rt_branches[i]);
        if (r <= acc) break;
    }
    return chosen;
}

static ARP_NOINLINE ARP_MINSIZE int rt_pick_range(arp_t *a, int live, float r_lo, float r_hi,
                                                float y_lo, float y_hi, float y_target, int skip)
{
    int i, best = -1, count = 0;
    for (i = 0; i < live; i++) {
        float y = rt_branch_ypos(&a->rt_branches[i]);
        if (i != skip && y >= r_lo && y <= r_hi) {
            count++;
            if (best < 0 || rt_randf(&a->rt_rng) * (float)count < 1.0f) best = i;
        }
    }
    return best >= 0 ? best : rt_pick_weighted(a, live, y_lo, y_hi, y_target);
}

static ARP_NOINLINE ARP_MINSIZE void rt_fire_branch(arp_t *a, voice_t v[POLY], uint32_t now_ms,
                           const int8_t *sorted, int n, int chosen, int live,
                           float ylo, float yhi, float speed_hz,
                           float eff_centre, float eff_spread, float eff_bend,
                           float y_bias, float gate_scale, float vel_bias, float bend_scale)
{
    rt_branch_t *b = &a->rt_branches[chosen];
    float th = rt_branch_thick(b);
    float yn = yhi - ylo > 1e-3f ? (rt_branch_ypos(b) - ylo) / (yhi - ylo) : 0.5f;
    float half = eff_spread * 0.5f;
    float dev = fm_clampf(yn - eff_centre, -half, half);
    float pitch_y = fm_clampf(eff_centre + dev + y_bias * half, 0.0f, 1.0f);
    float kf = (pitch_y * 4.0f - 2.0f) * (float)n;
    int k, idx, oct, note_i, i, slot = -1, oldest = 0;
    int8_t note;
    float bend_cents, vel01, gate_ms;

    k = (int)(kf >= 0.0f ? kf + 0.5f : kf - 0.5f);
    idx = k % n; if (idx < 0) idx += n;
    oct = (k - idx) / n;
    note_i = sorted[idx] + 12 * oct;
    while (note_i > 115) note_i -= 12;
    while (note_i < 12) note_i += 12;
    note = (int8_t)note_i;
    if (note < a->rt_note_lo) a->rt_note_lo = note;
    if (note > a->rt_note_hi) a->rt_note_hi = note;

    bend_cents = eff_bend * (1.0f - th) * rt_branch_xpos(b) * 200.0f * bend_scale;
    vel01 = fm_clampf((45.0f + th * 75.0f) / 127.0f + vel_bias, 0.18f, 1.0f);
    gate_ms = (80.0f + rt_branch_len(b) * 900.0f) * (6.0f / (1.0f + speed_hz)) * gate_scale;
    if (gate_ms > 4000.0f) gate_ms = 4000.0f;
    if (gate_ms < 28.0f) gate_ms = 28.0f;

    for (i = 0; i < RT_MAX_ACTIVE; i++) if (a->rt_active[i].note == NOTE_NONE) { slot = i; break; }
    if (slot < 0) {
        uint32_t oldest_deadline = a->rt_active[0].release_at_ms;
        for (i = 1; i < RT_MAX_ACTIVE; i++)
            if ((int32_t)(a->rt_active[i].release_at_ms - oldest_deadline) < 0) { oldest_deadline = a->rt_active[i].release_at_ms; oldest = i; }
        voice_note_off(v, a->rt_active[oldest].note);
        slot = oldest;
    }
    voice_note_on_bend(v, note, bend_cents, vel01, now_ms);
    a->rt_active[slot].branch = (uint8_t)chosen;
    a->rt_active[slot].note = note;
    a->rt_active[slot].release_at_ms = now_ms + (uint32_t)gate_ms;

    /* Struck branch flashes cleanly; immediate parent/children receive a 0.52 (133/255) halfway green highlight */
    b->excitation = 255u;
    {
        uint8_t par = a->rt_branch_parent[chosen];
        if (par != RT_NO_PARENT && (int)par < live && a->rt_branches[par].excitation < 133u)
            a->rt_branches[par].excitation = 133u;
        for (i = chosen + 1; i < live; i++)
            if (a->rt_branch_parent[i] == (uint8_t)chosen && a->rt_branches[i].excitation < 133u)
                a->rt_branches[i].excitation = 133u;
    }
}

static ARP_NOINLINE ARP_MINSIZE void arp_raintree_tick(arp_t *a, voice_t v[POLY], uint32_t now_ms, const mod_t *mod, uint32_t n_samples)
{
    int i, n, chosen = 0, live, topo;
    int8_t sorted[ARP_MAX_HELD];
    float speed_hz, r, base_dt, next_dt;
    float eff_speed, eff_centre, eff_spread, eff_bend;
    float ylo, yhi, yspan, sel_half, y_lo, y_hi, y_target, zspan;
    float y_bias = 0.0f, gate_scale = 1.0f, vel_bias = 0.0f, bend_scale = 1.0f;

    for (i = 0; i < RT_MAX_ACTIVE; i++)
        if (a->rt_active[i].note != NOTE_NONE && (int32_t)(now_ms - a->rt_active[i].release_at_ms) >= 0) {
            voice_note_off(v, a->rt_active[i].note);
            a->rt_active[i].note = NOTE_NONE;
        }

    live = a->rt_n_live < a->rt_n_branches ? a->rt_n_live : a->rt_n_branches; /* rain on the grown part only */
    if (a->held_n == 0) {
        for (i = 0; i < RT_MAX_ACTIVE; i++)
            if (a->rt_active[i].note != NOTE_NONE) {
                voice_note_off(v, a->rt_active[i].note);
                a->rt_active[i].note = NOTE_NONE;
            }
        a->rt_next_event_s = 0.2f;
        a->rt_cursor = -1;
        a->rt_burst_rem = 0;
        return;
    }
    if (live == 0) { a->rt_next_event_s = 0.2f; return; } /* no tree yet: pause (section 5) */

    a->rt_next_event_s -= (float)n_samples * (1.0f / 44100.0f);
    if (a->rt_next_event_s > 0.0f) return;

    n = held_sorted(a, sorted);
    if (n == 0) { a->rt_next_event_s = 0.2f; return; }
    eff_speed  = fm_clampf(a->rt_speed  + (mod ? mod_at(mod, LFODEST_ARPK1) : 0.0f), 0.0f, 1.0f);
    eff_centre = fm_clampf(a->rt_centre + (mod ? mod_at(mod, LFODEST_ARPK2) : 0.0f), 0.0f, 1.0f);
    eff_spread = fm_clampf(a->rt_spread + (mod ? mod_at(mod, LFODEST_ARPK3) : 0.0f), 0.0f, 1.0f);
    eff_bend   = fm_clampf(a->rt_bend   + (mod ? mod_at(mod, LFODEST_ARPK4) : 0.0f), 0.0f, 1.0f);
    speed_hz = 0.25f * fm_exp2f(eff_speed * 6.9f); /* exponential 0.25 Hz .. 30 Hz */
    r = rt_randf(&a->rt_rng); if (r < 1e-6f) r = 1e-6f;
    base_dt = -fm_logf(r) / speed_hz; /* base Poisson inter-onset */
    next_dt = base_dt;

    ylo = a->rt_ylo;
    yhi = a->rt_yhi;
    yspan = yhi - ylo > 1e-3f ? (yhi - ylo) : 1.0f;
    sel_half = eff_spread * 0.5f;
    if (sel_half < 0.07f) sel_half = 0.07f;
    y_lo = ylo + fm_clampf(eff_centre - sel_half, 0.0f, 1.0f) * yspan;
    y_hi = ylo + fm_clampf(eff_centre + sel_half, 0.0f, 1.0f) * yspan;
    y_target = ylo + eff_centre * yspan;
    zspan = y_hi - y_lo > 1e-3f ? (y_hi - y_lo) : yspan;
    topo = a->rt_topology % N_RT_TOPOLOGY;

    if (topo == RT_BROAD_OAK) {
        /* BROAD OAK: lush canopy coverage within the active band with warm polyphonic 2-note chords (~32%) */
        chosen = rt_pick_weighted(a, live, y_lo, y_hi, y_target);
        gate_scale = 1.15f;
        rt_fire_branch(a, v, now_ms, sorted, n, chosen, live, ylo, yhi, speed_hz,
                       eff_centre, eff_spread, eff_bend, 0.0f, gate_scale, 0.0f, 1.0f);
        if (live > 4 && rt_randf(&a->rt_rng) < 0.32f) {
            /* Pick a companion branch on the opposite side of the wide oak crown */
            int best = -1, tries;
            float want_sign = rt_branch_xpos(&a->rt_branches[chosen]) >= 0.0f ? -1.0f : 1.0f;
            for (tries = 0; tries < 8; tries++) {
                int cand = rt_pick_weighted(a, live, y_lo, y_hi, y_target);
                if (cand != chosen && rt_branch_xpos(&a->rt_branches[cand]) * want_sign >= 0.0f) { best = cand; break; }
            }
            if (best >= 0) {
                rt_fire_branch(a, v, now_ms, sorted, n, best, live, ylo, yhi, speed_hz,
                               eff_centre, eff_spread, eff_bend, 0.0f, gate_scale * 1.1f, -0.14f, 1.0f);
            }
        }
        a->rt_cursor = (int16_t)chosen;
        a->rt_next_event_s = next_dt;
        return;
    }

    if (topo == RT_TALL_CONIFER) {
        /* TALL CONIFER: rising tiered spiral climbs across the active vertical band */
        float cur_y = (a->rt_cursor >= 0 && a->rt_cursor < live) ? rt_branch_ypos(&a->rt_branches[a->rt_cursor]) : (y_lo - 0.1f);
        float want_min = cur_y + zspan * 0.05f;
        float want_max = cur_y + zspan * 0.24f;
        if (cur_y > y_lo + zspan * 0.86f || cur_y < y_lo || a->rt_cursor < 0) {
            want_min = y_lo;
            want_max = y_lo + zspan * 0.25f;
        }
        if (want_max > y_hi) want_max = y_hi;
        chosen = rt_pick_range(a, live, want_min, want_max, y_lo, y_hi, y_target, -1);
        gate_scale = 0.85f;
        /* Steadier rhythmic climb pulse; slight breath at the top of the band before restarting */
        next_dt = (0.55f / speed_hz) + 0.55f * base_dt;
        if (rt_branch_ypos(&a->rt_branches[chosen]) > y_lo + zspan * 0.86f) next_dt *= 1.55f;
    } else if (topo == RT_WEEPING_WILLOW) {
        /* WEEPING WILLOW: cascades dripping outward along hanging curtains inside the active band */
        int cur = a->rt_cursor;
        if (cur < 0 || cur >= live || a->rt_burst_rem == 0 ||
            rt_branch_ypos(&a->rt_branches[cur]) > y_lo + zspan * 0.86f || rt_branch_ypos(&a->rt_branches[cur]) < y_lo) {
            chosen = rt_pick_range(a, live, y_lo, y_lo + zspan * 0.32f, y_lo, y_hi, y_target, -1);
            a->rt_burst_rem = (uint8_t)(3 + (int)(rt_randf(&a->rt_rng) * 3.9f));
            next_dt = base_dt * 0.62f;
        } else {
            /* Drip outward to a further in-band branch on the same hanging curtain side */
            float cx = rt_branch_xpos(&a->rt_branches[cur]), cy = rt_branch_ypos(&a->rt_branches[cur]);
            float best_score = 1e9f;
            int best = -1;
            for (i = 0; i < live; i++) {
                float y = rt_branch_ypos(&a->rt_branches[i]);
                float dy = y - cy;
                if (y >= y_lo && y <= y_hi && dy > zspan * 0.04f && dy < zspan * 0.34f) {
                    float dx = fm_fabsf(rt_branch_xpos(&a->rt_branches[i]) - cx);
                    float score = dx * 2.4f + dy + rt_randf(&a->rt_rng) * 0.14f;
                    if (score < best_score) { best_score = score; best = i; }
                }
            }
            chosen = best >= 0 ? best : rt_pick_weighted(a, live, y_lo, y_hi, y_target);
            a->rt_burst_rem--;
            /* Accelerate gently mid-cascade; pause gracefully after the last falling drop */
            next_dt = a->rt_burst_rem > 0 ? ((0.35f / speed_hz) + 0.35f * base_dt) : (base_dt * 1.75f);
        }
        gate_scale = 1.75f;
    } else if (topo == RT_DESERT_SCRUB) {
        /* DESERT SCRUB: earthy, lower-biased dry staccato plucks with quick neighbor scurries */
        if (a->rt_burst_rem > 0 && a->rt_cursor >= 0 && a->rt_cursor < live) {
            /* Quick nearby stem scurry within the active band */
            int cur = a->rt_cursor, best = -1, count = 0;
            uint8_t par = a->rt_branch_parent[cur];
            for (i = 0; i < live; i++) {
                float y = rt_branch_ypos(&a->rt_branches[i]);
                if (i != cur && y >= y_lo && y <= y_hi &&
                    (a->rt_branch_parent[i] == (uint8_t)cur ||
                     (par != RT_NO_PARENT && (a->rt_branch_parent[i] == par || (uint8_t)i == par)))) {
                    count++;
                    if (best < 0 || rt_randf(&a->rt_rng) * (float)count < 1.0f) best = i;
                }
            }
            chosen = best >= 0 ? best : rt_pick_weighted(a, live, y_lo, y_hi, y_target);
            a->rt_burst_rem--;
            vel_bias = -0.10f;
            next_dt = a->rt_burst_rem > 0 ? (0.30f / speed_hz) : (base_dt * 1.45f);
        } else {
            chosen = rt_pick_weighted(a, live, y_lo, y_hi, y_target);
            if (rt_randf(&a->rt_rng) < 0.42f) {
                a->rt_burst_rem = (uint8_t)(1 + (rt_randf(&a->rt_rng) < 0.35f ? 1 : 0));
                next_dt = (0.28f / speed_hz) + 0.12f * base_dt;
            } else {
                next_dt = base_dt * 1.35f;
            }
            vel_bias = 0.08f;
        }
        y_bias = -0.18f;
        gate_scale = 0.38f;
    } else if (topo == RT_LIGHTNING_CORAL) {
        /* LIGHTNING: rapid jagged forked streaks along connected in-band branches followed by thunder pauses */
        if (a->rt_burst_rem == 0 || a->rt_cursor < 0 || a->rt_cursor >= live) {
            chosen = rt_pick_range(a, live, y_lo, y_lo + zspan * 0.45f, y_lo, y_hi, y_target, -1);
            a->rt_burst_rem = (uint8_t)(2 + (int)(rt_randf(&a->rt_rng) * 3.0f)); /* 3..5 total notes in bolt */
            vel_bias = 0.18f;
            next_dt = (0.16f + 0.12f * rt_randf(&a->rt_rng)) / speed_hz;
        } else {
            /* Follow a direct child branch outward while staying in the active band */
            int cur = a->rt_cursor, best = -1, count = 0;
            for (i = cur + 1; i < live; i++) {
                float y = rt_branch_ypos(&a->rt_branches[i]);
                if (a->rt_branch_parent[i] == (uint8_t)cur && y >= y_lo && y <= y_hi) {
                    count++;
                    if (best < 0 || rt_randf(&a->rt_rng) * (float)count < 1.0f) best = i;
                }
            }
            if (best >= 0) chosen = best;
            else {
                float zig_lo = rt_branch_ypos(&a->rt_branches[cur]) - zspan * 0.15f;
                if (zig_lo < y_lo) zig_lo = y_lo;
                chosen = rt_pick_range(a, live, zig_lo, y_hi, y_lo, y_hi, y_target, cur);
            }
            a->rt_burst_rem--;
            vel_bias = 0.14f;
            next_dt = a->rt_burst_rem > 0
                ? ((0.16f + 0.14f * rt_randf(&a->rt_rng)) / speed_hz)
                : ((1.90f + 1.50f * rt_randf(&a->rt_rng)) / speed_hz + base_dt * 0.8f);
        }
        gate_scale = 0.30f;
        bend_scale = 1.35f;
    } else {
        /* BONSAI: sparse, meditative, asymmetric legato phrases with occasional gentle grace-note pairs */
        if (a->rt_burst_rem > 0 && a->rt_cursor >= 0 && a->rt_cursor < live) {
            /* Soft grace-note neighbor inside the active band */
            int cur = a->rt_cursor, best = -1;
            float best_d = 1e9f;
            for (i = 0; i < live; i++) {
                float y = rt_branch_ypos(&a->rt_branches[i]);
                if (i == cur || y < y_lo || y > y_hi) continue;
                float dx = rt_branch_xpos(&a->rt_branches[i]) - rt_branch_xpos(&a->rt_branches[cur]);
                float dy = y - rt_branch_ypos(&a->rt_branches[cur]);
                float d = dx * dx + dy * dy + rt_randf(&a->rt_rng) * 0.04f;
                if (d < best_d) { best_d = d; best = i; }
            }
            chosen = best >= 0 ? best : rt_pick_weighted(a, live, y_lo, y_hi, y_target);
            a->rt_burst_rem = 0;
            vel_bias = -0.14f;
            next_dt = base_dt * 1.65f;
        } else {
            chosen = rt_pick_weighted(a, live, y_lo, y_hi, y_target);
            if (rt_randf(&a->rt_rng) < 0.34f) {
                a->rt_burst_rem = 1;
                next_dt = (0.34f / speed_hz) + 0.12f * base_dt;
            } else {
                next_dt = base_dt * 1.55f;
            }
        }
        gate_scale = 2.15f;
        bend_scale = 1.15f;
    }

    rt_fire_branch(a, v, now_ms, sorted, n, chosen, live, ylo, yhi, speed_hz,
                   eff_centre, eff_spread, eff_bend, y_bias, gate_scale, vel_bias, bend_scale);
    a->rt_cursor = (int16_t)chosen;
    a->rt_next_event_s = next_dt;
}

/* -------------------------------------------------------------- marbles --- */
/* Strictly mono Marbles-style sequencer: gate_seq steps once per 1/8-note beat and produces 0..4 sub-pulses
 * via marbles_step_subdiv(); note_seq advances on every fired gate/sub-pulse (polymetric), shaped by Beta
 * SPREAD/BIAS onto +-2 octaves of the held keyboard notes. */
static ARP_MINSIZE void marbles_preroll_next(marbles_t *m, float eff_gates, float eff_dejavu, uint8_t eff_len)
{
    uint8_t k;
    m->next_beat = (uint8_t)((m->beat + 1u) % eff_len);
    m->next_g = marbles_rseq_next(&m->gate_seq, eff_dejavu, &m->rng);
    m->viz_g[m->next_beat] = (uint8_t)(m->next_g * 256.0f);
    m->next_u_n = marbles_step_subdiv(m->next_g, m->next_beat, eff_gates);
    if (m->note_len == 0u && m->next_beat == 0u)
        m->note_seq.step = (uint8_t)(m->note_seq.length - 1u);
    for (k = 0; k < m->next_u_n && k < 4u; k++)
        m->next_u[k] = marbles_rseq_next(&m->note_seq, eff_dejavu, &m->rng);
    m->next_ready = 1;
}

static ARP_MINSIZE void arp_marbles_fire(arp_t *a, voice_t v[POLY], uint8_t step_pos, uint8_t sub_idx,
                             float u_note, float gate_samples, uint32_t now_ms, const mod_t *mod)
{
    marbles_t *m = &a->mb;
    int8_t sorted[ARP_MAX_HELD];
    int n = held_sorted(a, sorted);
    float shaped_y, eff_bias, eff_spread;
    int8_t note;

    m->last_fire_step = step_pos;
    m->last_fire_sub = sub_idx;

    if (n <= 0)
        return;

    eff_bias   = fm_clampf(m->bias   + (mod ? mod_at(mod, LFODEST_ARPK3) : 0.0f), 0.0f, 1.0f);
    eff_spread = fm_clampf(m->spread + (mod ? mod_at(mod, LFODEST_ARPK4) : 0.0f), 0.0f, 1.0f);
    shaped_y = marbles_shape(u_note, eff_spread, eff_bias);
    note = marbles_pick_note(sorted, n, shaped_y);
    if (note == NOTE_NONE)
        return;

    {
        uint8_t idx = m->hit_wr & (MARBLES_HIT_HIST - 1u);
        m->hit_notes[idx] = note;
        m->hit_times[idx] = now_ms ? now_ms : 1u;
        m->hit_wr = (uint8_t)((idx + 1u) & (MARBLES_HIT_HIST - 1u));
        m->hit_note = note;
    }

    if (a->sounding_note != NOTE_NONE) {
        voice_note_off(v, a->sounding_note);
        a->sounding_note = NOTE_NONE;
    }
    voice_note_on(v, note, 1.0f, now_ms);
    a->sounding_note = note;
    a->gate_open = 1;
    m->gate_samples_left = gate_samples;
}

static ARP_NOINLINE ARP_MINSIZE void arp_marbles_tick(arp_t *a, voice_t v[POLY], const patch_t *p, uint32_t now_ms, const mod_t *mod, uint32_t n_samples)
{
    static const float MB_INV_STEP = 1.0f / (0.5f * 60.0f * 44100.0f); /* 1/8-note step reciprocal */
    marbles_t *m = &a->mb;

    if (a->gate_open) {
        m->gate_samples_left -= (float)n_samples;
        if (m->gate_samples_left <= 0.0f) {
            if (a->sounding_note != NOTE_NONE) {
                voice_note_off(v, a->sounding_note);
                a->sounding_note = NOTE_NONE;
            }
            a->gate_open = 0;
            m->gate_samples_left = 0.0f;
        }
    }

    if (a->held_n == 0) {
        if (a->sounding_note != NOTE_NONE) {
            voice_note_off(v, a->sounding_note);
            a->sounding_note = NOTE_NONE;
        }
        if (m->started) {
            int i;
            m->hit_note = NOTE_NONE;
            for (i = 0; i < (int)MARBLES_HIT_HIST; i++) { m->hit_notes[i] = NOTE_NONE; m->hit_times[i] = 0u; }
        }
        a->gate_open = 0;
        m->gate_samples_left = 0.0f;
        m->cur_subdiv = 0;
        m->cur_sub_idx = 0;
        m->started = 0;
        a->clock_phase = 0.0f;
        return;
    }

    if (!m->started) {
        m->started = 1;
        m->beat = (uint8_t)(m->length - 1); /* so the first step is the downbeat */
        a->clock_phase = 1.0f;
    } else {
        a->clock_phase += p->tempo_bpm * MB_INV_STEP * (float)n_samples;
    }

    if (a->clock_phase >= 1.0f) {
        float g;
        float eff_gates  = fm_clampf(m->gates   + (mod ? mod_at(mod, LFODEST_ARPK1) : 0.0f), 0.0f, 1.0f);
        float eff_dejavu = fm_clampf(m->deja_vu + (mod ? mod_at(mod, LFODEST_ARPK2) : 0.0f), 0.0f, 1.0f);
        uint8_t eff_len  = (uint8_t)arp_mod_step((int)m->length, mod ? mod_at(mod, LFODEST_ARPKS) : 0.0f,
                                                 8.0f, 1, MARBLES_MAX_LEN);
        uint8_t want_nlen = m->note_len ? m->note_len : eff_len;
        uint8_t step_pos, k;
        a->clock_phase -= 1.0f;
        if (m->gate_seq.length != eff_len)
            marbles_rseq_set_length(&m->gate_seq, eff_len);
        if (m->note_seq.length != want_nlen)
            marbles_rseq_set_length(&m->note_seq, want_nlen);

        if (m->next_ready) {
            g = m->next_g;
            m->beat = (uint8_t)((m->beat + 1u) % eff_len);
            step_pos = m->beat;
            m->viz_g[step_pos] = (uint8_t)(g * 256.0f);
            m->cur_subdiv = marbles_step_subdiv(g, step_pos, eff_gates);
            for (k = 0; k < m->cur_subdiv && k < 4u; k++)
                m->cur_u[k] = (k < m->next_u_n) ? m->next_u[k]
                                                : marbles_rseq_next(&m->note_seq, eff_dejavu, &m->rng);
        } else {
            g = marbles_rseq_next(&m->gate_seq, eff_dejavu, &m->rng);
            m->beat = (uint8_t)((m->beat + 1u) % eff_len);
            step_pos = m->beat; /* the metric position, not gate_seq.step (lib/marbles_seq.h, marbles_t.beat) */
            m->viz_g[step_pos] = (uint8_t)(g * 256.0f);
            m->cur_subdiv = marbles_step_subdiv(g, step_pos, eff_gates);
            if (m->note_len == 0u && step_pos == 0u)
                m->note_seq.step = (uint8_t)(m->note_seq.length - 1u);
            for (k = 0; k < m->cur_subdiv && k < 4u; k++)
                m->cur_u[k] = marbles_rseq_next(&m->note_seq, eff_dejavu, &m->rng);
        }
        marbles_preroll_next(m, eff_gates, eff_dejavu, eff_len);
        m->cur_sub_idx = 0;

        if (m->cur_subdiv > 0) {
            float samples_per_step = 0.5f * 60.0f / p->tempo_bpm * 44100.0f;
            float gate_len_steps = (m->cur_subdiv == 1)
                ? (1.6f - fm_clampf(eff_gates / 0.45f, 0.0f, 1.0f) * 0.95f)
                : (0.55f / (float)m->cur_subdiv);
            arp_marbles_fire(a, v, step_pos, 0, m->cur_u[0], gate_len_steps * samples_per_step, now_ms, mod);
            m->cur_sub_idx = 1;
        }
    }

    if (m->cur_subdiv > 1 && m->cur_sub_idx < m->cur_subdiv) {
        float next_phase = (float)m->cur_sub_idx / (float)m->cur_subdiv;
        if (a->clock_phase >= next_phase) {
            float samples_per_step = 0.5f * 60.0f / p->tempo_bpm * 44100.0f;
            float gate_samples = (0.55f / (float)m->cur_subdiv) * samples_per_step;
            arp_marbles_fire(a, v, m->beat, m->cur_sub_idx, m->cur_u[m->cur_sub_idx], gate_samples, now_ms, mod);
            m->cur_sub_idx++;
        }
    }
}

/* --------------------------------------------------------------- turing --- */
/* The register rotated right by `by` within its `len` bits: another read of the same loop, as the module's
 * expanders take theirs (Volts weights bits into a second CV; Pulses gates from single bits). */
static uint64_t tm_rot(uint64_t reg, uint8_t len, uint8_t by)
{
    uint64_t mask = tm__mask(len);
    by = (uint8_t)(by % len);
    reg &= mask;
    return by ? (((reg >> by) | (reg << (len - by))) & mask) : reg;
}

/* One clock of the TURING arp. Bit 0 gates (the module's pulse output); the whole register picks the pitch over
 * RANGE octaves of the held notes (its CV output and SCALE knob); two other reads of the same register, locked
 * and evolving with it, give each note an accent (one bit, ACCENT = depth) and a tie (three bits against LEGATO:
 * a tied note holds, through rests, until the next note glides from it without a new attack). */
static ARP_MINSIZE void arp_turing_tick(arp_t *a, voice_t v[POLY], uint32_t now_ms, const mod_t *mod)
{
    int8_t sorted[ARP_MAX_HELD];
    int n = held_sorted(a, sorted);
    uint8_t L, oct, octs, eff_len;
    uint64_t reg;
    int pool, deg;
    int8_t note;
    float vel, tie_v, saved_prob, eff_accent, eff_legato;
    int accent;

    if (n <= 0) {
        if (a->sounding_note != NOTE_NONE) {
            voice_note_off(v, a->sounding_note);
            a->sounding_note = NOTE_NONE;
        }
        a->gate_open = 0;
        a->tm_tie = 0;
        return;
    }

    eff_len = (uint8_t)arp_mod_step((int)a->tm_length, mod ? mod_at(mod, LFODEST_ARPKS) : 0.0f, 8.0f, 1, TM_MAX_LEN);
    tm_set_length(&a->tm, eff_len);
    saved_prob = a->tm.probability;
    if (mod) a->tm.probability = fm_clampf(saved_prob + mod_at(mod, LFODEST_ARPK1), 0.0f, 1.0f);
    reg = tm_clock(&a->tm);
    a->tm.probability = saved_prob;
    L = a->tm.length;
    a->tm_pos = (uint8_t)((a->tm_pos + 1) % L); /* for the drawing only (app.c) */

    if (!(reg & 1ULL)) {                    /* a rest: an untied note ends here, a tied one holds through it */
        if (!a->tm_tie && a->sounding_note != NOTE_NONE) {
            voice_note_off(v, a->sounding_note);
            a->sounding_note = NOTE_NONE;
            a->gate_open = 0;
        }
        return;
    }

    eff_accent = fm_clampf(a->tm_accent + (mod ? mod_at(mod, LFODEST_ARPK2) : 0.0f), 0.0f, 1.0f);
    eff_legato = fm_clampf(a->tm_legato + (mod ? mod_at(mod, LFODEST_ARPK3) : 0.0f), 0.0f, 1.0f);
    octs = (uint8_t)arp_mod_step((int)a->tm_range, mod ? mod_at(mod, LFODEST_ARPK4) : 0.0f, 2.0f, 1, 4);
    pool = n * octs;
    deg = (int)tm_degree(&a->tm, (uint8_t)pool);
    oct = (uint8_t)(deg / n);
    {
        int note_i = (int)sorted[deg % n] + 12 * ((int)oct - (int)(octs - 1) / 2);
        while (note_i > 127) note_i -= 12;
        while (note_i < 0) note_i += 12;
        note = (int8_t)note_i;
    }

    accent = (int)(tm_rot(reg, L, (uint8_t)(L / 2)) & 1ULL);
    vel = accent ? 1.0f : 1.0f - 0.75f * eff_accent;
    {
        uint8_t bits = L < 3 ? L : 3;
        uint32_t t = (uint32_t)(tm_rot(reg, L, (uint8_t)((3u * L) / 4u)) & ((1ULL << bits) - 1ULL));
        tie_v = ((float)t + 0.5f) / (float)(1u << bits);
    }

    voice_set_accent(accent ? eff_accent : 0.0f); /* accented: louder, the filter opened and driven, by ACCENT */
    if (a->tm_tie && a->sounding_note != NOTE_NONE && voice_glide(v, a->sounding_note, note, vel)) {
        /* the previous note was tied: this one takes its voice over, no new attack */
    } else {
        if (a->sounding_note != NOTE_NONE) voice_note_off(v, a->sounding_note);
        voice_note_on(v, note, vel, now_ms);
    }
    voice_set_accent(0.0f); /* only TURING's own notes */
    a->sounding_note = note;
    a->gate_open = 1;
    a->tm_tie = (uint8_t)(tie_v < eff_legato);
}

static ARP_MINSIZE int8_t pick_arp_note(arp_t *a, const int8_t sorted[], int n, const mod_t *mod)
{
    uint32_t total, step;
    int idx, oct, dir, octs, note_i;
    if (n == 0) return NOTE_NONE;
    dir  = arp_mod_step((int)a->direction, mod ? mod_at(mod, LFODEST_ARPK4) : 0.0f, 2.0f, 0, N_ARPDIR - 1);
    octs = arp_mod_step((int)a->octaves,   mod ? mod_at(mod, LFODEST_ARPK2) : 0.0f, 2.0f, 1, 4);
    total = (uint32_t)(n * octs);
    step = (uint32_t)a->step_idx % total;
    a->step_idx = (uint8_t)((step + 1u) % total);
    if (dir == ARPDIR_RANDOM) {
        step = tm__xorshift32(&a->tm.rng_state) % total;
        idx = (int)(step % (uint32_t)n);
        oct = (int)(step / (uint32_t)n);
    } else if (dir == ARPDIR_DOWN) {
        idx = n - 1 - (int)(step % (uint32_t)n);
        oct = octs - 1 - (int)(step / (uint32_t)n);
    } else {
        /* ARPDIR_UP and ARPDIR_ASPLAYED */
        idx = (int)(step % (uint32_t)n);
        oct = (int)(step / (uint32_t)n);
    }
    note_i = (int)sorted[idx] + 12 * oct;
    while (note_i > 127) note_i -= 12;
    return (int8_t)note_i;
}

ARP_MINSIZE void arp_tick_block(arp_t *a, voice_t v[POLY], const patch_t *p, uint32_t now_ms, const mod_t *mod, uint32_t n_samples)
{
    if (a->mode == ARP_RAINTREE) { arp_raintree_tick(a, v, now_ms, mod, n_samples); return; }
    if (a->mode == ARP_DRONE) { arp_drone_tick(a, v, p, now_ms); return; }
}

ARP_MINSIZE void arp_tick_n(arp_t *a, voice_t v[POLY], const patch_t *p, uint32_t now_ms, const mod_t *mod, uint32_t n_samples)
{
    float eff_gate;
    int eff_subdiv;
    if (a->mode == ARP_DISABLED)
        return;
    if (a->mode == ARP_RAINTREE) { arp_raintree_tick(a, v, now_ms, mod, n_samples); return; }
    if (a->mode == ARP_MARBLES) { arp_marbles_tick(a, v, p, now_ms, mod, n_samples); return; }
    if (a->mode == ARP_DRONE) { arp_drone_tick(a, v, p, now_ms); return; }

    if (a->held_n == 0) {
        if (a->sounding_note != NOTE_NONE) {
            voice_note_off(v, a->sounding_note);
            a->sounding_note = NOTE_NONE;
        }
        a->gate_open = 0;
        a->tm_tie = 0;
        a->pat_step = 0;
        a->step_idx = 0;
        a->clock_phase = 1.0f; /* first key press fires immediately on the downbeat */
        return;
    }

    eff_gate = a->mode == ARP_TURING ? 0.5f : fm_clampf(a->gate_len + (mod ? mod_at(mod, LFODEST_ARPK3) : 0.0f), 0.05f, 0.98f);
    if (a->gate_open && !a->tm_tie && a->clock_phase >= eff_gate) {
        if (a->sounding_note != NOTE_NONE) { voice_note_off(v, a->sounding_note); a->sounding_note = NOTE_NONE; }
        a->gate_open = 0;
    }

    /* TURING: fixed 1/16 and half-step gates, not ARP's SUBDIV/GATE (set on another sub-mode's screen) */
    eff_subdiv = a->mode == ARP_TURING ? 2
        : arp_mod_step((int)a->subdiv, mod ? mod_at(mod, LFODEST_ARPK1) : 0.0f, 2.0f, 0, N_ARPSUBDIV - 1);
    a->clock_phase += p->tempo_bpm * SUBDIV_INV_S[eff_subdiv % N_ARPSUBDIV] * (float)n_samples;
    if (a->clock_phase >= 1.0f) {
        a->clock_phase -= 1.0f;
        if (a->mode == ARP_TURING) { arp_turing_tick(a, v, now_ms, mod); return; }
        if (a->sounding_note != NOTE_NONE) { voice_note_off(v, a->sounding_note); a->sounding_note = NOTE_NONE; a->gate_open = 0; }

        if (a->mode == ARP_ARPEGGIATE) {
            uint8_t eff_pat = (uint8_t)arp_mod_step((int)a->pattern, mod ? mod_at(mod, LFODEST_ARPKS) : 0.0f,
                                                    6.0f, 0, N_ARPPAT - 1);
            uint8_t plen = arp_pat_len(eff_pat);
            uint8_t cur_ps = (uint8_t)(a->pat_step % plen);
            a->pat_step = (uint8_t)((cur_ps + 1u) % plen);
            if (arp_pat_bit(eff_pat, cur_ps)) {
                int8_t sorted[ARP_MAX_HELD];
                int n = held_sorted(a, sorted);
                int8_t note = pick_arp_note(a, sorted, n, mod);
                if (note != NOTE_NONE) {
                    voice_note_on(v, note, 1.0f, now_ms);
                    a->sounding_note = note;
                    a->gate_open = 1;
                }
            }
        }
    }
}

ARP_MINSIZE void arp_tick_sample(arp_t *a, voice_t v[POLY], const patch_t *p, uint32_t now_ms, const mod_t *mod)
{
    arp_tick_n(a, v, p, now_ms, mod, 1u);
}
