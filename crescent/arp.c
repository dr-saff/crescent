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
    a->dr_rate = 9u; /* 1 BAR synced on hybrid K1 RATE knob */
    a->dr_length = 8;
    a->dr_dest = LFODEST_CUTOFF;
    a->dr_dejavu = 0.5f;
    a->dr_bias = 0.5f;
    a->dr_depth = 0.3f;
    a->cs_dest_x = LFODEST_CUTOFF;
    a->cs_dest_y = LFODEST_NONE; /* PITCH by default */
    a->cs_rate = 0.45f;
    a->cs_grow = 0.72f; /* gentle GROW so first note immediately blooms */
    a->cs_slew = 0.55f;
    a->cs_depth = 0.50f;
}

static void coster_init_work(arp_t *a);
static void coster_release_all(arp_t *a, voice_t v[POLY]);
static void coster_mark_dying(arp_t *a, int8_t note);
static void coster_mark_all_dying(arp_t *a);
static void arp_coster_tick(arp_t *a, voice_t v[POLY], const patch_t *p, uint32_t now_ms, const mod_t *mod, uint32_t n_samples);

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
    a->clock_phase += 1.0f / 32.0f;
    if (a->clock_phase < 1.0f) return;
    a->clock_phase -= 1.0f;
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
    } else if (a->mode == ARP_COSTER) {
        /* Tapping a selected note kills its blob via organic shrinking rather than instant cut. */
        coster_mark_dying(a, note);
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
        if (a->mode == ARP_COSTER) coster_mark_all_dying(a);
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
    if (prev == ARP_COSTER) coster_release_all(a, v);
    a->gate_open = 0;
    a->tm_tie = 0;
    a->clock_phase = 0.0f;
    a->pat_step = 0;
    a->mb.cur_subdiv = 0;
    a->mb.cur_sub_idx = 0;
    a->mb.gate_samples_left = 0.0f;
    a->mb.started = 0;
    a->mode = mode;
    if (mode == ARP_COSTER) coster_init_work(a);
    else if (mode == ARP_RAINTREE) arp_raintree_grow(a, a->rt_topology);
}

ARP_MINSIZE void arp_panic(arp_t *a, voice_t v[POLY])
{
    int i;
    if (a->sounding_note != NOTE_NONE) { voice_note_off(v, a->sounding_note); a->sounding_note = NOTE_NONE; }
    for (i = 0; i < RT_MAX_ACTIVE; i++)
        if (a->rt_active[i].note != NOTE_NONE) { voice_note_off(v, a->rt_active[i].note); a->rt_active[i].note = NOTE_NONE; }
    if (a->mode == ARP_RAINTREE) {
        for (i = 0; i < RT_MAX_BRANCHES; i++) a->rt_branches[i].excitation = 0.0f;
    } else if (a->mode == ARP_COSTER) {
        coster_release_all(a, v);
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
    for (i = 0; i < MARBLES_HIT_HIST; i++) { a->mb.hit_notes[i] = NOTE_NONE; a->mb.hit_times[i] = 0u; }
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
static float rt_px[RT_MAX_POINTS], rt_py[RT_MAX_POINTS];
static uint8_t rt_alive[RT_MAX_POINTS];
static float rt_nx[RT_MAX_NODES], rt_ny[RT_MAX_NODES];
static int16_t rt_parent[RT_MAX_NODES];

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

    uint32_t rng = a->rt_rng ^ (plat_ticks24() * 2654435761u); /* a fresh seed every time: a new tree each pick */
    int n_branches;
    if (!rng) rng = 0x52545245u;
    {   /* no tree while it grows: the audio's rain pauses (rt_n_live 0) and reads no branch until it is whole */
        uint32_t f = plat_lock();
        a->rt_n_live = 0;
        a->rt_n_branches = 0;
        plat_unlock(f);
    }

    for (i = 0; i < n_points; i++) { rt_seed_point(t, &rng, &rt_px[i], &rt_py[i]); rt_alive[i] = 1; }
    rt_nx[0] = 0.0f; rt_ny[0] = 0.0f; rt_parent[0] = -1;

    /* initial trunk, straight up (or leaning: trunk_lean), until a point enters the influence radius of the tip --
     * or, with trunk_h, to that height whatever is near */
    while (n_nodes < RT_MAX_BRANCHES) {
        int has_near = 0;
        float ty = rt_ny[n_nodes - 1] + t->step;
        float tx = rt_nx[n_nodes - 1] + t->trunk_lean * t->step * (0.5f + ty); /* a lean that grows with height */
        rt_nx[n_nodes] = tx; rt_ny[n_nodes] = ty; rt_parent[n_nodes] = (int16_t)(n_nodes - 1);
        n_nodes++;
        for (i = 0; i < n_points; i++) {
            float dx = rt_px[i] - tx, dy = rt_py[i] - ty;
            if (rt_alive[i] && dx * dx + dy * dy <= t->d_i * t->d_i) { has_near = 1; break; }
        }
        if (t->trunk_h > 0.0f ? ty >= t->trunk_h : (has_near || ty > 1.6f)) break;
    }

    /* the Space Colonization loop proper: associate, step, kill, repeat */
    for (iter = 0; iter < 300 && n_nodes < RT_MAX_BRANCHES; iter++) {
        static float accx[RT_MAX_NODES], accy[RT_MAX_NODES]; /* static: ~1.4 KB off the main loop's stack */
        static uint8_t assoc[RT_MAX_NODES];
        int any_near = 0, n_before = n_nodes;
        for (j = 0; j < n_nodes; j++) { accx[j] = accy[j] = 0.0f; assoc[j] = 0; }
        for (i = 0; i < n_points; i++) {
            float best_d2 = -1.0f; int best_j = -1;
            if (!rt_alive[i]) continue;
            for (j = 0; j < n_nodes; j++) {
                float dx = rt_px[i] - rt_nx[j], dy = rt_py[i] - rt_ny[j], d2 = dx * dx + dy * dy;
                if (d2 <= t->d_i * t->d_i && (best_j < 0 || d2 < best_d2)) { best_d2 = d2; best_j = j; }
            }
            if (best_j >= 0) {
                float dx = rt_px[i] - rt_nx[best_j], dy = rt_py[i] - rt_ny[best_j];
                float d = fm_sqrtf(dx * dx + dy * dy); if (d < 1e-6f) d = 1e-6f;
                accx[best_j] += dx / d; accy[best_j] += dy / d;
                assoc[best_j]++; any_near = 1;
            }
        }
        if (!any_near) break;
        for (j = 0; j < n_before && n_nodes < RT_MAX_BRANCHES; j++) {
            float vx, vy, len, gx = t->gx;
            if (!assoc[j]) continue;
            vx = accx[j] / assoc[j]; vy = accy[j] / assoc[j];
            if (t->gx_random_sign) gx = (rt_randf(&rng) < 0.5f) ? -gx : gx;
            vx += gx; vy += t->gy;
            len = fm_sqrtf(vx * vx + vy * vy); if (len < 1e-6f) len = 1e-6f;
            vx /= len; vy /= len;
            rt_nx[n_nodes] = rt_nx[j] + vx * t->step;
            rt_ny[n_nodes] = rt_ny[j] + vy * t->step;
            rt_parent[n_nodes] = (int16_t)j;
            n_nodes++;
        }
        for (i = 0; i < n_points; i++) {
            if (!rt_alive[i]) continue;
            for (j = 0; j < n_nodes; j++) {
                float dx = rt_px[i] - rt_nx[j], dy = rt_py[i] - rt_ny[j];
                if (dx * dx + dy * dy <= t->d_k * t->d_k) { rt_alive[i] = 0; break; }
            }
        }
    }

    n_branches = n_nodes - 1;
    {
        static float rp[RT_MAX_NODES];
        static uint8_t has_child[RT_MAX_NODES];
        float max_r = 0.0f, inv_max_r;
        const float inv_n_exp = 1.0f / 2.2f;
        rp[0] = 0.0f;
        for (i = 1; i < n_nodes; i++) {
            rt_branch_t *b = &a->rt_branches[i - 1];
            int p = rt_parent[i];
            float dx = rt_nx[i] - rt_nx[p], dy = rt_ny[i] - rt_ny[p];
            float seg = fm_sqrtf(dx * dx + dy * dy);
            b->x0 = rt_nx[p]; b->y0 = rt_ny[p]; b->x1 = rt_nx[i]; b->y1 = rt_ny[i];
            b->x_pos = (b->x0 + b->x1) * 0.5f;
            /* Geodesic branch distance from root along the tree (follows hanging willow curtains naturally) */
            b->y_pos = rp[p] + seg * 0.5f;
            rp[i] = rp[p] + seg;
            if (b->y_pos < ylo) ylo = b->y_pos;
            if (b->y_pos > yhi) yhi = b->y_pos;
            b->excitation = 0.0f;
            a->rt_branch_parent[i - 1] = (int16_t)(p - 1);
        }
        if (n_branches <= 0) { ylo = 0.0f; yhi = 1.0f; }

        /* pipe model thickness, tips to root: r_parent^n = sum(r_child^n), n = 2.2 (section 3). Every child has a
         * strictly greater node index than its parent (by construction, above), so one descending pass visits
         * every child before its parent and the accumulation is exact in one sweep. */
        for (i = 0; i < n_nodes; i++) { rp[i] = 0.0f; has_child[i] = 0; }
        for (i = 1; i < n_nodes; i++) has_child[rt_parent[i]] = 1;
        for (i = 1; i < n_nodes; i++) if (!has_child[i]) rp[i] = 1.0f; /* a tip's own base radius^n */
        for (i = n_nodes - 1; i >= 1; i--) if (rp[i] > 0.0f) rp[rt_parent[i]] += rp[i];
        for (i = 1; i < n_nodes; i++) {
            float r = rp[i] > 0.0f ? fm_powf(rp[i], inv_n_exp) : 0.0f;
            rp[i] = r;
            if (r > max_r) max_r = r;
        }
        inv_max_r = max_r > 0.0f ? (1.0f / max_r) : 1.0f;
        for (i = 1; i < n_nodes; i++) {
            float th = rp[i] * inv_max_r;
            a->rt_branches[i - 1].thickness = th;
            /* Structural length scale: thick boughs ring longer, fine outer twigs are crisper plucks */
            a->rt_branches[i - 1].length = 0.28f + 0.72f * th;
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
        float y = a->rt_branches[i].y_pos;
        float d = fm_fabsf(y - y_target);
        if (d < near_d) { near_d = d; near_i = i; }
        if (y >= y_lo && y <= y_hi) total += 0.3f + 0.7f * a->rt_branches[i].thickness;
    }
    if (total <= 0.0f) return near_i;
    chosen = near_i;
    r = rt_randf(&a->rt_rng) * total;
    for (i = 0; i < live; i++) {
        float y = a->rt_branches[i].y_pos;
        if (y < y_lo || y > y_hi) continue;
        chosen = i;
        acc += 0.3f + 0.7f * a->rt_branches[i].thickness;
        if (r <= acc) break;
    }
    return chosen;
}

static ARP_NOINLINE ARP_MINSIZE int rt_pick_range(arp_t *a, int live, float r_lo, float r_hi,
                                                float y_lo, float y_hi, float y_target, int skip)
{
    int i, best = -1, count = 0;
    for (i = 0; i < live; i++) {
        float y = a->rt_branches[i].y_pos;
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
    float yn = yhi - ylo > 1e-3f ? (b->y_pos - ylo) / (yhi - ylo) : 0.5f;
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

    bend_cents = eff_bend * (1.0f - b->thickness) * b->x_pos * 200.0f * bend_scale;
    vel01 = fm_clampf((45.0f + b->thickness * 75.0f) / 127.0f + vel_bias, 0.18f, 1.0f);
    gate_ms = (80.0f + b->length * 900.0f) * (6.0f / (1.0f + speed_hz)) * gate_scale;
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

    /* Struck branch flashes cleanly; immediate parent/children receive a 0.52 halfway green highlight */
    b->excitation = 1.0f;
    {
        int16_t par = a->rt_branch_parent[chosen];
        if (par >= 0 && par < live && a->rt_branches[par].excitation < 0.52f)
            a->rt_branches[par].excitation = 0.52f;
        for (i = chosen + 1; i < live; i++)
            if (a->rt_branch_parent[i] == chosen && a->rt_branches[i].excitation < 0.52f)
                a->rt_branches[i].excitation = 0.52f;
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
            float want_sign = a->rt_branches[chosen].x_pos >= 0.0f ? -1.0f : 1.0f;
            for (tries = 0; tries < 8; tries++) {
                int cand = rt_pick_weighted(a, live, y_lo, y_hi, y_target);
                if (cand != chosen && a->rt_branches[cand].x_pos * want_sign >= 0.0f) { best = cand; break; }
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
        float cur_y = (a->rt_cursor >= 0 && a->rt_cursor < live) ? a->rt_branches[a->rt_cursor].y_pos : (y_lo - 0.1f);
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
        if (a->rt_branches[chosen].y_pos > y_lo + zspan * 0.86f) next_dt *= 1.55f;
    } else if (topo == RT_WEEPING_WILLOW) {
        /* WEEPING WILLOW: cascades dripping outward along hanging curtains inside the active band */
        int cur = a->rt_cursor;
        if (cur < 0 || cur >= live || a->rt_burst_rem == 0 ||
            a->rt_branches[cur].y_pos > y_lo + zspan * 0.86f || a->rt_branches[cur].y_pos < y_lo) {
            chosen = rt_pick_range(a, live, y_lo, y_lo + zspan * 0.32f, y_lo, y_hi, y_target, -1);
            a->rt_burst_rem = (uint8_t)(3 + (int)(rt_randf(&a->rt_rng) * 3.9f));
            next_dt = base_dt * 0.62f;
        } else {
            /* Drip outward to a further in-band branch on the same hanging curtain side */
            float cx = a->rt_branches[cur].x_pos, cy = a->rt_branches[cur].y_pos;
            float best_score = 1e9f;
            int best = -1;
            for (i = 0; i < live; i++) {
                float y = a->rt_branches[i].y_pos;
                float dy = y - cy;
                if (y >= y_lo && y <= y_hi && dy > zspan * 0.04f && dy < zspan * 0.34f) {
                    float dx = fm_fabsf(a->rt_branches[i].x_pos - cx);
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
            int16_t par = a->rt_branch_parent[cur];
            for (i = 0; i < live; i++) {
                float y = a->rt_branches[i].y_pos;
                if (i != cur && y >= y_lo && y <= y_hi &&
                    (a->rt_branch_parent[i] == cur || a->rt_branch_parent[i] == par || i == par)) {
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
                float y = a->rt_branches[i].y_pos;
                if (a->rt_branch_parent[i] == cur && y >= y_lo && y <= y_hi) {
                    count++;
                    if (best < 0 || rt_randf(&a->rt_rng) * (float)count < 1.0f) best = i;
                }
            }
            if (best >= 0) chosen = best;
            else {
                float zig_lo = a->rt_branches[cur].y_pos - zspan * 0.15f;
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
                float y = a->rt_branches[i].y_pos;
                if (i == cur || y < y_lo || y > y_hi) continue;
                float dx = a->rt_branches[i].x_pos - a->rt_branches[cur].x_pos;
                float dy = y - a->rt_branches[cur].y_pos;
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
    m->viz_g[m->next_beat] = m->next_g;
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

    if (step_pos < MARBLES_MAX_LEN && sub_idx < 4u)
        m->viz_u[step_pos][sub_idx] = u_note;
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

static ARP_NOINLINE ARP_MINSIZE void arp_marbles_tick(arp_t *a, voice_t v[POLY], const patch_t *p, uint32_t now_ms, const mod_t *mod)
{
    static const float MB_INV_STEP = 1.0f / (0.5f * 60.0f * 44100.0f); /* 1/8-note step reciprocal */
    marbles_t *m = &a->mb;

    if (a->gate_open) {
        m->gate_samples_left -= 1.0f;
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
            for (i = 0; i < MARBLES_HIT_HIST; i++) { m->hit_notes[i] = NOTE_NONE; m->hit_times[i] = 0u; }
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
        a->clock_phase += p->tempo_bpm * MB_INV_STEP;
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
            m->viz_g[step_pos] = g;
            m->cur_subdiv = marbles_step_subdiv(g, step_pos, eff_gates);
            for (k = 0; k < m->cur_subdiv && k < 4u; k++)
                m->cur_u[k] = (k < m->next_u_n) ? m->next_u[k]
                                                : marbles_rseq_next(&m->note_seq, eff_dejavu, &m->rng);
        } else {
            g = marbles_rseq_next(&m->gate_seq, eff_dejavu, &m->rng);
            m->beat = (uint8_t)((m->beat + 1u) % eff_len);
            step_pos = m->beat; /* the metric position, not gate_seq.step (lib/marbles_seq.h, marbles_t.beat) */
            m->viz_g[step_pos] = g;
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
    note = (int8_t)fm_clampf((float)(sorted[deg % n] + 12 * ((int)oct - (int)(octs - 1) / 2)), 0.0f, 127.0f);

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

/* -------------------------------------------------------- coster's dream --- */
/* 2D bacterial-colony cellular automaton (Eden dendritic branching + perimeter lysis + Brownian chemotaxis).
 * Cell byte layout: bits 0..2 = owner (0=empty, 1..4=blob_id+1), bits 3..5 = parent_dir (0..7 child->parent),
 * bits 6..7 = age (0=newborn bud .. 3=old core). */
#define CS_OWN(c) ((uint8_t)((c) & 7u))
#define CS_DIR(c) ((uint8_t)(((c) >> 3) & 7u))
#define CS_AGE(c) ((uint8_t)(((c) >> 6) & 3u))
#define CS_PACK(o, d, ag) ((uint8_t)(((o) & 7u) | (((d) & 7u) << 3) | (((ag) & 3u) << 6)))

static const int8_t CS_DX[8]  = {-1,  1,  0,  0, -1,  1, -1,  1};
static const int8_t CS_DY[8]  = { 0,  0, -1,  1, -1, -1,  1,  1};

static uint32_t cs_rng_next(uint32_t *st)
{
    uint32_t x = *st ? *st : 0xC057E21Du;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *st = x;
    return x;
}

static float cs_rand01(uint32_t *st)
{
    return (float)(cs_rng_next(st) & 0xFFFFu) * (1.0f / 65536.0f);
}

ARP_MINSIZE int arp_coster_zone(float grow01)
{
    if (grow01 < 0.30f) return 0; /* SHRINK */
    if (grow01 < 0.45f) return 1; /* STAY */
    if (grow01 < 0.65f) return 2; /* ROAM */
    return 3;                     /* GROW */
}

ARP_MINSIZE int8_t arp_coster_pop_dead(arp_t *a)
{
    int8_t n;
    int i;
    if (a->mode != ARP_COSTER || a->cs.dead_n == 0u) return NOTE_NONE;
    n = a->cs.dead_notes[0];
    for (i = 1; i < (int)a->cs.dead_n; i++) a->cs.dead_notes[i - 1] = a->cs.dead_notes[i];
    a->cs.dead_n--;
    return n;
}

ARP_MINSIZE int arp_coster_active_blobs(const arp_t *a)
{
    int i, n = 0;
    if (a->mode != ARP_COSTER) return 0;
    for (i = 0; i < POLY; i++)
        if (a->cs.blobs[i].note != NOTE_NONE && a->cs.blobs[i].n_cells > 0u) n++;
    return n;
}

ARP_MINSIZE int arp_coster_total_cells(const arp_t *a)
{
    int i, sum = 0;
    if (a->mode != ARP_COSTER) return 0;
    for (i = 0; i < POLY; i++)
        if (a->cs.blobs[i].note != NOTE_NONE) sum += (int)a->cs.blobs[i].n_cells;
    return sum;
}

static ARP_NOINLINE ARP_MINSIZE void cs_push_dead(coster_work_t *cs, int8_t note)
{
    int i;
    if (note == NOTE_NONE) return;
    for (i = 0; i < (int)cs->dead_n; i++)
        if (cs->dead_notes[i] == note) return;
    if (cs->dead_n < POLY) cs->dead_notes[cs->dead_n++] = note;
}

static ARP_NOINLINE ARP_MINSIZE void coster_init_work(arp_t *a)
{
    int i;
    coster_work_t *cs = &a->cs;
    for (i = 0; i < CS_CELLS; i++) cs->grid[i] = 0u;
    for (i = 0; i < POLY; i++) {
        cs->blobs[i].note = NOTE_NONE;
        cs->blobs[i].dying = 0u;
        cs->blobs[i].n_cells = 0u;
        cs->blobs[i].samp_flash = 0.0f;
        cs->blobs[i].act_acc = 0.0f;
    }
    cs->mod_x = 0.0f;
    cs->mod_y = 0.0f;
    cs->sample_phase = 0.0f;
    cs->rng = a->rt_rng ? (a->rt_rng ^ 0xC057E21Du) : 0xC057E21Du;
    cs->seq_gen = 1u;
    cs->dead_n = 0u;
    cs->init_done = 1u;
    cs->last_vmode = 0xFFu;
}

static ARP_NOINLINE ARP_MINSIZE void cs_clear_blob_cells(coster_work_t *cs, int slot)
{
    uint8_t bid = (uint8_t)(slot + 1);
    int i;
    for (i = 0; i < CS_CELLS; i++)
        if (CS_OWN(cs->grid[i]) == bid) cs->grid[i] = 0u;
    cs->blobs[slot].n_cells = 0u;
}

static ARP_NOINLINE ARP_MINSIZE void cs_kill_slot_now(arp_t *a, voice_t v[POLY], int slot, int push_dead)
{
    coster_blob_t *b = &a->cs.blobs[slot];
    if (b->note != NOTE_NONE) {
        int8_t n = b->note;
        voice_note_off(v, n);
        held_remove(a, n);
        if (push_dead) cs_push_dead(&a->cs, n);
        b->note = NOTE_NONE;
    }
    b->dying = 0u;
    b->samp_flash = 0.0f;
    b->act_acc = 0.0f;
    cs_clear_blob_cells(&a->cs, slot);
}

static ARP_NOINLINE ARP_MINSIZE void coster_release_all(arp_t *a, voice_t v[POLY])
{
    int i;
    if (!a->cs.init_done) return;
    for (i = 0; i < POLY; i++) cs_kill_slot_now(a, v, i, 0);
    a->cs.mod_x = 0.0f;
    a->cs.mod_y = 0.0f;
    a->cs.dead_n = 0u;
}

static ARP_NOINLINE ARP_MINSIZE void coster_mark_dying(arp_t *a, int8_t note)
{
    int i;
    if (!a->cs.init_done) return;
    for (i = 0; i < POLY; i++)
        if (a->cs.blobs[i].note == note && a->cs.blobs[i].n_cells > 0u)
            a->cs.blobs[i].dying = 1u;
}

static ARP_NOINLINE ARP_MINSIZE void coster_mark_all_dying(arp_t *a)
{
    int i;
    if (!a->cs.init_done) return;
    for (i = 0; i < POLY; i++)
        if (a->cs.blobs[i].note != NOTE_NONE && a->cs.blobs[i].n_cells > 0u)
            a->cs.blobs[i].dying = 1u;
}

/* Territorial non-mixing check: (x, y) must be empty and have zero 8-neighbors belonging to another colony,
 * keeping a crisp 1-cell black seam where neighboring boundaries press and rub without mixing. */
static ARP_NOINLINE ARP_MINSIZE int cs_can_occupy(const uint8_t *grid, int x, int y, uint8_t bid)
{
    int d;
    if (x < 0 || x >= CS_W || y < 0 || y >= CS_H) return 0;
    if (grid[y * CS_W + x] != 0u) return 0;
    for (d = 0; d < 8; d++) {
        int nx = x + (int)CS_DX[d], ny = y + (int)CS_DY[d];
        if (nx >= 0 && nx < CS_W && ny >= 0 && ny < CS_H) {
            uint8_t o = CS_OWN(grid[ny * CS_W + nx]);
            if (o != 0u && o != bid) return 0;
        }
    }
    return 1;
}

/* Grow 1 dendritic Eden cell for blob `slot`. When `bias` != 0, favors candidates along (dx, dy). */
static ARP_NOINLINE ARP_MINSIZE int cs_grow_one(coster_work_t *cs, int slot, int bias, float dx, float dy)
{
    uint8_t bid = (uint8_t)(slot + 1);
    coster_blob_t *b = &cs->blobs[slot];
    int x, y, d, best_x = -1, best_y = -1, best_pdir = 0;
    uint32_t total_w = 0u;
    if (b->n_cells >= CS_MAX_BLOB_CELLS) return 0;

    for (y = 0; y < CS_H; y++) {
        for (x = 0; x < CS_W; x++) {
            int same_n = 0, pdir = -1, foreign = 0;
            uint32_t w;
            if (cs->grid[y * CS_W + x] != 0u) continue;
            for (d = 0; d < 8; d++) {
                int nx = x + (int)CS_DX[d], ny = y + (int)CS_DY[d];
                if (nx >= 0 && nx < CS_W && ny >= 0 && ny < CS_H) {
                    uint8_t o = CS_OWN(cs->grid[ny * CS_W + nx]);
                    if (o == bid) {
                        same_n++;
                        if (pdir < 0 || (cs_rng_next(&cs->rng) & 3u) == 0u) pdir = d;
                    } else if (o != 0u) {
                        foreign = 1;
                        break;
                    }
                }
            }
            if (foreign || same_n == 0) continue;
            /* Dendritic Bacillus coral bias: branching lobes with rich reticulation and crisp seams. */
            if (same_n == 1) w = 9u;
            else if (same_n == 2) w = 7u;
            else if (same_n == 3) w = 3u;
            else w = (b->n_cells < 12u) ? 1u : 0u;
            if (w == 0u) continue;
            if (bias) {
                /* Growth vector from parent -> child is (-CS_DX[pdir], -CS_DY[pdir]). */
                float dot = -(float)CS_DX[pdir] * dx - (float)CS_DY[pdir] * dy;
                if (dot > 0.25f) w *= 5u;
                else if (dot > -0.15f) w *= 2u;
                else w = 1u;
            }
            total_w += w;
            if ((cs_rng_next(&cs->rng) % total_w) < w) {
                best_x = x; best_y = y; best_pdir = pdir;
            }
        }
    }
    if (best_x < 0) return 0;
    cs->grid[best_y * CS_W + best_x] = CS_PACK(bid, (uint8_t)best_pdir, 0u);
    {
        int px = best_x + (int)CS_DX[best_pdir], py = best_y + (int)CS_DY[best_pdir];
        if (px >= 0 && px < CS_W && py >= 0 && py < CS_H) {
            uint8_t pc = cs->grid[py * CS_W + px];
            if (CS_OWN(pc) == bid && CS_AGE(pc) < 3u)
                cs->grid[py * CS_W + px] = CS_PACK(bid, CS_DIR(pc), (uint8_t)(CS_AGE(pc) + 1u));
        }
    }
    b->n_cells++;
    return 1;
}

/* Lyse 1 perimeter cell from blob `slot` (outer tips first; trailing side first when `bias` != 0).
 * Returns 1 if the blob died (reached 0 cells). */
static ARP_NOINLINE ARP_MINSIZE int cs_shrink_one(arp_t *a, voice_t v[POLY], int slot, int bias, float dx, float dy)
{
    coster_work_t *cs = &a->cs;
    uint8_t bid = (uint8_t)(slot + 1);
    coster_blob_t *b = &cs->blobs[slot];
    int x, y, d, best_x = -1, best_y = -1;
    uint32_t total_w = 0u;
    float cx = 0.0f, cy = 0.0f;

    if (b->n_cells == 0u) return 1;
    if (bias) {
        int cnt = 0;
        for (y = 0; y < CS_H; y++)
            for (x = 0; x < CS_W; x++)
                if (CS_OWN(cs->grid[y * CS_W + x]) == bid) { cx += (float)x; cy += (float)y; cnt++; }
        if (cnt > 0) { float inv = 1.0f / (float)cnt; cx *= inv; cy *= inv; }
    }

    for (y = 0; y < CS_H; y++) {
        for (x = 0; x < CS_W; x++) {
            int same_n = 0;
            uint32_t w;
            if (CS_OWN(cs->grid[y * CS_W + x]) != bid) continue;
            for (d = 0; d < 8; d++) {
                int nx = x + (int)CS_DX[d], ny = y + (int)CS_DY[d];
                if (nx >= 0 && nx < CS_W && ny >= 0 && ny < CS_H && CS_OWN(cs->grid[ny * CS_W + nx]) == bid)
                    same_n++;
            }
            if (same_n <= 1) w = 14u;
            else if (same_n == 2) w = 5u;
            else if (same_n == 3) w = 2u;
            else w = 1u;
            if (bias) {
                float dot = ((float)x - cx) * dx + ((float)y - cy) * dy;
                if (dot > 0.5f) w *= 6u;
                else if (dot > -0.5f) w *= 2u;
                else w = 1u;
            }
            total_w += w;
            if ((cs_rng_next(&cs->rng) % total_w) < w) {
                best_x = x; best_y = y;
            }
        }
    }
    if (best_x < 0) {
        b->n_cells = 0u;
    } else {
        cs->grid[best_y * CS_W + best_x] = 0u;
        b->n_cells--;
    }
    if (b->n_cells == 0u) {
        int8_t dead = b->note;
        if (dead != NOTE_NONE) {
            voice_note_off(v, dead);
            held_remove(a, dead);
            cs_push_dead(cs, dead);
        }
        b->note = NOTE_NONE;
        b->dying = 0u;
        b->samp_flash = 0.0f;
        b->act_acc = 0.0f;
        return 1;
    }
    return 0;
}

static ARP_NOINLINE ARP_MINSIZE void cs_seed_blob(arp_t *a, voice_t v[POLY], int slot, int8_t note, uint32_t now_ms)
{
    coster_work_t *cs = &a->cs;
    coster_blob_t *b = &cs->blobs[slot];
    uint8_t bid = (uint8_t)(slot + 1);
    int sy, sx = -1, t, x, y;

    cs_clear_blob_cells(cs, slot);
    sy = ((int)note - 36) * (CS_H - 4) / 48 + 2;
    if (sy < 2) sy = 2;
    if (sy > CS_H - 3) sy = CS_H - 3;

    /* Pick a random unoccupied X near sy that respects territorial non-mixing seams. */
    for (t = 0; t < 32; t++) {
        int cand_x = 3 + (int)(cs_rng_next(&cs->rng) % (uint32_t)(CS_W - 6));
        int cand_y = sy + (t >= 16 ? ((int)(cs_rng_next(&cs->rng) % 5u) - 2) : 0);
        if (cand_y < 2) cand_y = 2;
        if (cand_y > CS_H - 3) cand_y = CS_H - 3;
        if (cs_can_occupy(cs->grid, cand_x, cand_y, bid)) {
            sx = cand_x; sy = cand_y; break;
        }
    }
    if (sx < 0) {
        /* Crowded dish fallback: nearest legal cell to sy. */
        int best_dist = 9999;
        for (y = 1; y < CS_H - 1; y++) {
            for (x = 1; x < CS_W - 1; x++) {
                if (cs_can_occupy(cs->grid, x, y, bid)) {
                    int dy = y > sy ? y - sy : sy - y;
                    if (dy < best_dist) { best_dist = dy; sx = x; sy = y; }
                }
            }
        }
    }
    if (sx < 0) { sx = CS_W / 2; sy = CS_H / 2; }

    b->note = note;
    b->dying = 0u;
    b->seed_x = (uint8_t)sx;
    b->seed_y = (uint8_t)sy;
    b->samp_x = (uint8_t)sx;
    b->samp_y = (uint8_t)sy;
    b->born_seq = ++cs->seq_gen;
    b->drift_ang = cs_rand01(&cs->rng) * 6.2831853f;
    b->cur_x = b->tgt_x = ((float)sx + 0.5f) * (1.0f / (float)CS_W);
    b->cur_y = b->tgt_y = ((float)sy + 0.5f) * (1.0f / (float)CS_H);
    b->samp_flash = 1.0f;
    b->act_acc = 0.0f;

    cs->grid[sy * CS_W + sx] = CS_PACK(bid, 0u, 2u);
    b->n_cells = 1u;
    /* Sprout 4 tiny initial coral buds so the new colony is immediately visible and alive. */
    for (t = 0; t < 4; t++) cs_grow_one(cs, slot, 0, 0.0f, 0.0f);

    voice_note_on(v, note, 1.0f, now_ms);
}

static ARP_NOINLINE ARP_MINSIZE void cs_sample_blob(coster_work_t *cs, int slot)
{
    uint8_t bid = (uint8_t)(slot + 1);
    coster_blob_t *b = &cs->blobs[slot];
    uint32_t seen = 0u;
    int x, y, pick_x = (int)b->samp_x, pick_y = (int)b->samp_y;
    if (b->n_cells == 0u) return;
    for (y = 0; y < CS_H; y++) {
        for (x = 0; x < CS_W; x++) {
            if (CS_OWN(cs->grid[y * CS_W + x]) == bid) {
                seen++;
                if ((cs_rng_next(&cs->rng) % seen) == 0u) { pick_x = x; pick_y = y; }
            }
        }
    }
    if (seen > 0u) {
        b->samp_x = (uint8_t)pick_x;
        b->samp_y = (uint8_t)pick_y;
        b->tgt_x = ((float)pick_x + cs_rand01(&cs->rng)) * (1.0f / (float)CS_W);
        b->tgt_y = ((float)pick_y + cs_rand01(&cs->rng)) * (1.0f / (float)CS_H);
        b->samp_flash = 1.0f;
    }
}

static ARP_NOINLINE ARP_MINSIZE void arp_coster_tick(arp_t *a, voice_t v[POLY], const patch_t *p, uint32_t now_ms,
                                                     const mod_t *mod, uint32_t n_samples)
{
    coster_work_t *cs = &a->cs;
    int max_blobs = (p->voice_mode == VMODE_POLY) ? voice_max_poly(p->osc_algo) : 1;
    float dt = (float)n_samples * (1.0f / 44100.0f);
    float eff_rate, eff_grow, eff_slew, eff_depth;
    int zone, i, j, k = 0, n_act = 0;
    int8_t want[POLY];
    float samp_hz, slew_tau, slew_a, sum_x = 0.0f, sum_y = 0.0f;

    if (!cs->init_done) coster_init_work(a);
    if (max_blobs < 1) max_blobs = 1;
    if (max_blobs > POLY) max_blobs = POLY;

    /* Voice mode switched (e.g. POLY <-> MONO/UNISON): voice_set_mode stopped all voices, so resync cleanly. */
    if (cs->last_vmode != p->voice_mode) {
        if (cs->last_vmode != 0xFFu) {
            for (i = 0; i < POLY; i++) cs_kill_slot_now(a, v, i, 0);
        }
        cs->last_vmode = p->voice_mode;
    }

    /* Gather up to max_blobs newest held notes (matching ARP_DRONE's voice budget). */
    for (i = ARP_MAX_HELD - 1; i >= 0 && k < max_blobs; i--)
        if (a->held[i] != NOTE_NONE) want[k++] = a->held[i];

    /* Any older held notes beyond max_blobs (e.g. Mono switching note or Poly overflow) get evicted cleanly. */
    for (i = 0; i < ARP_MAX_HELD; i++) {
        int8_t hn = a->held[i];
        if (hn == NOTE_NONE) continue;
        for (j = 0; j < k; j++) if (want[j] == hn) break;
        if (j == k) {
            a->held[i] = NOTE_NONE;
            if (a->held_n) a->held_n--;
            cs_push_dead(cs, hn);
            for (j = 0; j < POLY; j++)
                if (cs->blobs[j].note == hn) cs_kill_slot_now(a, v, j, 0);
        }
    }

    /* Spawn or revive blobs for wanted held notes. */
    for (j = 0; j < k; j++) {
        int found = -1, free_s = -1, dying_s = -1, oldest_s = 0;
        uint32_t oldest_seq = 0xFFFFFFFFu;
        uint16_t min_dying = 0xFFFFu;
        for (i = 0; i < max_blobs; i++) {
            if (cs->blobs[i].note == want[j]) { found = i; break; }
            if (cs->blobs[i].note == NOTE_NONE && free_s < 0) free_s = i;
            if (cs->blobs[i].dying && cs->blobs[i].n_cells < min_dying) { min_dying = cs->blobs[i].n_cells; dying_s = i; }
            if (cs->blobs[i].born_seq < oldest_seq) { oldest_seq = cs->blobs[i].born_seq; oldest_s = i; }
        }
        if (found >= 0) {
            cs->blobs[found].dying = 0u; /* re-tapped while shrinking -> revive! */
            continue;
        }
        i = (free_s >= 0) ? free_s : (dying_s >= 0 ? dying_s : oldest_s);
        if (cs->blobs[i].note != NOTE_NONE) cs_kill_slot_now(a, v, i, 1);
        cs_seed_blob(a, v, i, want[j], now_ms);
    }

    /* Effective knobs (modulated by LFO if pointed at ARP K1..4). */
    eff_rate  = fm_clampf(a->cs_rate  + (mod ? mod_at(mod, LFODEST_ARPK1) : 0.0f), 0.0f, 1.0f);
    eff_grow  = fm_clampf(a->cs_grow  + (mod ? mod_at(mod, LFODEST_ARPK2) : 0.0f), 0.0f, 1.0f);
    eff_slew  = fm_clampf(a->cs_slew  + (mod ? mod_at(mod, LFODEST_ARPK3) : 0.0f), 0.0f, 1.0f);
    eff_depth = fm_clampf(a->cs_depth + (mod ? mod_at(mod, LFODEST_ARPK4) : 0.0f), 0.0f, 1.0f);
    zone = arp_coster_zone(eff_grow);

    /* Biological evolution (grow / stay / roam / shrink + organic dying shrink). */
    {
        float bio_base = 1.6f * fm_exp2f(eff_rate * 4.2f); /* ~1.6..29 cells/sec at full intensity */
        for (i = 0; i < POLY; i++) {
            coster_blob_t *b = &cs->blobs[i];
            int steps = 0;
            if (b->note == NOTE_NONE || b->n_cells == 0u) continue;
            if (b->samp_flash > 0.0f) {
                b->samp_flash -= dt * 3.5f;
                if (b->samp_flash < 0.0f) b->samp_flash = 0.0f;
            }
            if (b->dying) {
                float die_rate = 24.0f + 1.25f * (float)b->n_cells;
                b->act_acc += die_rate * dt;
                while (b->act_acc >= 1.0f && steps < 4) {
                    b->act_acc -= 1.0f;
                    steps++;
                    if (cs_shrink_one(a, v, i, 0, 0.0f, 0.0f)) break;
                }
                continue;
            }
            if (zone == 0) {
                /* SHRINK (0.00..0.30) */
                float inten = (0.30f - eff_grow) * (1.0f / 0.30f);
                b->act_acc += bio_base * (0.15f + 1.35f * inten) * dt;
                while (b->act_acc >= 1.0f && steps < 3) {
                    b->act_acc -= 1.0f;
                    steps++;
                    if (cs_shrink_one(a, v, i, 0, 0.0f, 0.0f)) break;
                }
            } else if (zone == 2) {
                /* ROAM (0.45..0.65): Brownian chemotaxis treadmilling preserving approximate blob size */
                float inten = (eff_grow - 0.45f) * (1.0f / 0.20f);
                b->act_acc += bio_base * (0.20f + 1.15f * inten) * dt;
                while (b->act_acc >= 1.0f && steps < 2) {
                    static const float COS16[16] = {
                        1.0f, 0.924f, 0.707f, 0.383f, 0.0f, -0.383f, -0.707f, -0.924f,
                        -1.0f, -0.924f, -0.707f, -0.383f, 0.0f, 0.383f, 0.707f, 0.924f
                    };
                    int ai;
                    float dx, dy;
                    b->act_acc -= 1.0f;
                    steps++;
                    b->drift_ang += (cs_rand01(&cs->rng) - 0.5f) * 1.15f;
                    ai = (int)(b->drift_ang * 2.546479f) & 15;
                    dx = COS16[ai];
                    dy = COS16[(ai + 12) & 15];
                    if (cs_grow_one(cs, i, 1, dx, dy)) {
                        if (b->n_cells > 3u) cs_shrink_one(a, v, i, 1, -dx, -dy);
                    } else {
                        /* Bumped wall or neighbor seam -> deflect heading smoothly to rub along boundary */
                        b->drift_ang += 1.57f + (cs_rand01(&cs->rng) - 0.5f) * 1.2f;
                    }
                }
            } else if (zone == 3) {
                /* GROW (0.65..1.00): stochastic Eden dendritic coral growth */
                float inten = (eff_grow - 0.65f) * (1.0f / 0.35f);
                b->act_acc += bio_base * (0.15f + 1.45f * inten) * dt;
                while (b->act_acc >= 1.0f && steps < 3) {
                    b->act_acc -= 1.0f;
                    steps++;
                    if (!cs_grow_one(cs, i, 0, 0.0f, 0.0f)) break;
                }
            } else {
                /* STAY (0.30..0.45): stasis */
                b->act_acc = 0.0f;
            }
        }
    }

    /* Sample a uniform live cell from each living blob at RATE. */
    samp_hz = 0.30f * fm_exp2f(eff_rate * 5.2f); /* ~0.3 Hz .. 11 Hz */
    cs->sample_phase += samp_hz * dt;
    if (cs->sample_phase >= 1.0f) {
        cs->sample_phase -= fm_floorf(cs->sample_phase);
        for (i = 0; i < POLY; i++)
            if (cs->blobs[i].note != NOTE_NONE && cs->blobs[i].n_cells > 0u)
                cs_sample_blob(cs, i);
    }

    /* Slew positions, update continuous microtonal voice pitch (when Y=PITCH), and average poly modulation. */
    slew_tau = 0.012f * fm_exp2f(eff_slew * 7.6f); /* 12 ms .. 2.3 s */
    slew_a = dt / (slew_tau + dt);
    for (i = 0; i < POLY; i++) {
        coster_blob_t *b = &cs->blobs[i];
        if (b->note == NOTE_NONE || b->n_cells == 0u) continue;
        b->cur_x += (b->tgt_x - b->cur_x) * slew_a;
        b->cur_y += (b->tgt_y - b->cur_y) * slew_a;
        if (a->cs_dest_y == LFODEST_NONE) {
            float dy_cells = b->cur_y * (float)CS_H - ((float)b->seed_y + 0.5f);
            float pf = fm_clampf((float)b->note + dy_cells * 1.5f, 12.0f, 115.0f);
            voice_set_pitch_live(v, b->note, pf);
        }
        sum_x += b->cur_x;
        sum_y += b->cur_y;
        n_act++;
    }
    if (n_act > 0) {
        float inv = 1.0f / (float)n_act;
        float tx = ((sum_x * inv) * 2.0f - 1.0f) * eff_depth;
        float ty = ((sum_y * inv) * 2.0f - 1.0f) * eff_depth;
        cs->mod_x += (tx - cs->mod_x) * slew_a;
        cs->mod_y += (ty - cs->mod_y) * slew_a;
    } else {
        cs->mod_x *= (1.0f - slew_a);
        cs->mod_y *= (1.0f - slew_a);
    }
}

ARP_MINSIZE void arp_tick_block(arp_t *a, voice_t v[POLY], const patch_t *p, uint32_t now_ms, const mod_t *mod, uint32_t n_samples)
{
    if (a->mode == ARP_RAINTREE) { arp_raintree_tick(a, v, now_ms, mod, n_samples); return; }
    if (a->mode == ARP_DRONE) { arp_drone_tick(a, v, p, now_ms); return; }
    if (a->mode == ARP_COSTER) { arp_coster_tick(a, v, p, now_ms, mod, n_samples); return; }
}

ARP_MINSIZE void arp_tick_sample(arp_t *a, voice_t v[POLY], const patch_t *p, uint32_t now_ms, const mod_t *mod)
{
    float eff_gate;
    int eff_subdiv;
    if (a->mode == ARP_DISABLED)
        return;
    if (a->mode == ARP_RAINTREE) { arp_raintree_tick(a, v, now_ms, mod, 1u); return; }
    if (a->mode == ARP_MARBLES) { arp_marbles_tick(a, v, p, now_ms, mod); return; }
    if (a->mode == ARP_DRONE) { arp_drone_tick(a, v, p, now_ms); return; }
    if (a->mode == ARP_COSTER) { arp_coster_tick(a, v, p, now_ms, mod, 1u); return; }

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
    a->clock_phase += p->tempo_bpm * SUBDIV_INV_S[eff_subdiv % N_ARPSUBDIV];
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
