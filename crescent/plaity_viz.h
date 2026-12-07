/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 the Crescent project */
/* Live animated 240x154 visualizations for all 24 Plaity (Mutable Instruments Plaits) engines on SCR_SEL.
 * Included from crescent/app.c after canvas primitives (cv_pset, cv_rect, cv_line), colors.h, logo_data.h,
 * and sel_osc_k_now() are defined.
 *
 * Palette: pure black ground, warm cream (CR_WHITE), Digitakt yellow (CR_YELLOW / CR_YELLOW_DIM), greys,
 * with soft mint (CR_GREEN / CR_GREEN_DIM) strictly as a light highlight.
 * Strict single-precision float only (no double literals/calls — FM-1 FPU invariant). */
#pragma once

#define PV_W   240
#define PV_H   154
#define PV_Y0  CONTENT_Y0
#define PV_CX  120.0f
#define PV_CY  77.0f

#define PV_BG   C_BLACK
#define PV_Y    CR_YELLOW
#define PV_YD   CR_YELLOW_DIM
#define PV_YF   RGB(46, 33, 0)
#define PV_G    CR_GREEN
#define PV_GD   CR_GREEN_DIM
#define PV_GF   RGB(24, 42, 30)
#define PV_W_C  CR_WHITE
#define PV_GR   C_GRAY
#define PV_D    C_DIM
#define PV_L    C_LINE
#define PV_FILL RGB(20, 15, 8)
#define PV_RAY  RGB(22, 17, 6)

#if defined(__GNUC__) || defined(__clang__)
#define PV_NOINLINE __attribute__((noinline))
#else
#define PV_NOINLINE
#endif

typedef struct {
    float k1, k2, k3, k4;
    float t, hit;
} pv_ctx_t;

/* Direct fastmath.h mappings (-Oz already outlines shared fastmath helpers cleanly) */
#define pv_sin   fm_sinf
#define pv_cos   fm_cosf
#define pv_exp   fm_expf
#define pv_pow   fm_powf
#define pv_sqrt  fm_sqrtf
#define pv_floor fm_floorf
static PV_NOINLINE float pv_lerp(float a, float b, float u) { return a + (b - a) * u; }
static PV_NOINLINE float pv_frac(float x) { return x - pv_floor(x); }
static PV_NOINLINE int32_t pv_irnd(float x) { return (int32_t)pv_floor(x + 0.5f); }

static PV_NOINLINE float pv_hash(int32_t n)
{
    uint32_t x = (uint32_t)n * 2654435761u;
    x ^= x >> 16;
    x *= 2246822519u;
    x ^= x >> 13;
    return (float)(x & 0xFFFFu) * (1.0f / 65536.0f);
}

/* Clipped drawing primitives in local [0..239] x [0..153] coordinates */
static PV_NOINLINE void pv_pset(int32_t x, int32_t y, uint16_t c)
{
    if ((uint32_t)x < (uint32_t)PV_W && (uint32_t)y < (uint32_t)PV_H)
        cv_pset(x, PV_Y0 + y, c);
}

static PV_NOINLINE void pv_psetf(float x, float y, uint16_t c) { pv_pset(pv_irnd(x), pv_irnd(y), c); }

static PV_NOINLINE void pv_rect(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c)
{
    int32_t x1 = x + w, y1 = y + h;
    if (x < 0) x = 0;
    if (y < 0) y = 0;
    if (x1 > PV_W) x1 = PV_W;
    if (y1 > PV_H) y1 = PV_H;
    if (x1 > x && y1 > y) cv_rect(x, PV_Y0 + y, x1 - x, y1 - y, c);
}

static PV_NOINLINE void pv_line_ex(int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint16_t c, int dash)
{
    int32_t dx = x1 > x0 ? x1 - x0 : x0 - x1;
    int32_t dy = y1 > y0 ? y1 - y0 : y0 - y1;
    int32_t sx = x0 < x1 ? 1 : -1;
    int32_t sy = y0 < y1 ? 1 : -1;
    int32_t err = dx - dy, step = 0;
    for (;;) {
        if ((!dash || (step % 5) < 2) && (uint32_t)x0 < (uint32_t)PV_W && (uint32_t)y0 < (uint32_t)PV_H)
            cv_pset(x0, PV_Y0 + y0, c);
        if (x0 == x1 && y0 == y1) break;
        {
            int32_t e2 = err * 2;
            if (e2 > -dy) { err -= dy; x0 += sx; }
            if (e2 < dx)  { err += dx; y0 += sy; }
        }
        step++;
    }
}

static PV_NOINLINE void pv_line(int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint16_t c)
{
    pv_line_ex(x0, y0, x1, y1, c, 0);
}

static PV_NOINLINE void pv_linef(float x0, float y0, float x1, float y1, uint16_t c)
{
    pv_line_ex(pv_irnd(x0), pv_irnd(y0), pv_irnd(x1), pv_irnd(y1), c, 0);
}

static PV_NOINLINE void pv_dlinef(float x0, float y0, float x1, float y1, uint16_t c)
{
    pv_line_ex(pv_irnd(x0), pv_irnd(y0), pv_irnd(x1), pv_irnd(y1), c, 1);
}

static PV_NOINLINE void pv_box(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c)
{
    if (w < 1 || h < 1) return;
    pv_line(x, y, x + w - 1, y, c);
    pv_line(x, y + h - 1, x + w - 1, y + h - 1, c);
    pv_line(x, y, x, y + h - 1, c);
    pv_line(x + w - 1, y, x + w - 1, y + h - 1, c);
}

static PV_NOINLINE void pv_fillbox(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t fill, uint16_t stroke)
{
    pv_rect(x, y, w, h, fill);
    pv_box(x, y, w, h, stroke);
}

static PV_NOINLINE void pv_occlude_seg(int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t baseY)
{
    int32_t x;
    if (x1 < x0) return;
    for (x = x0; x <= x1; x++) {
        int32_t y = (x1 == x0) ? y1 : y0 + ((y1 - y0) * (x - x0)) / (x1 - x0);
        if (baseY > y) pv_rect(x, y, 1, baseY - y, PV_BG);
    }
}

static PV_NOINLINE void pv_poly(const int16_t *xs, const int16_t *ys, int n, uint16_t c, int close)
{
    int i;
    for (i = 0; i < n - 1; i++) pv_line(xs[i], ys[i], xs[i + 1], ys[i + 1], c);
    if (close && n > 2) pv_line(xs[n - 1], ys[n - 1], xs[0], ys[0], c);
}

static PV_NOINLINE void pv_fill_poly(const int16_t *xs, const int16_t *ys, int n, uint16_t fill, uint16_t stroke)
{
    int32_t ymin = PV_H, ymax = -1, y;
    int i, j;
    for (i = 0; i < n; i++) {
        if (ys[i] < ymin) ymin = ys[i];
        if (ys[i] > ymax) ymax = ys[i];
    }
    if (ymin < 0) ymin = 0;
    if (ymax >= PV_H) ymax = PV_H - 1;
    for (y = ymin; y <= ymax; y++) {
        int16_t nx[16];
        int nn = 0;
        for (i = 0, j = n - 1; i < n; j = i++) {
            int32_t y0 = ys[i], y1 = ys[j];
            if ((y0 <= y && y1 > y) || (y1 <= y && y0 > y)) {
                int32_t x = xs[i] + ((y - y0) * (xs[j] - xs[i])) / (y1 - y0);
                if (nn < 16) nx[nn++] = (int16_t)x;
            }
        }
        for (i = 1; i < nn; i++) {
            int16_t v = nx[i];
            j = i - 1;
            while (j >= 0 && nx[j] > v) { nx[j + 1] = nx[j]; j--; }
            nx[j + 1] = v;
        }
        for (i = 0; i + 1 < nn; i += 2)
            pv_rect(nx[i], y, nx[i + 1] - nx[i] + 1, 1, fill);
    }
    pv_poly(xs, ys, n, stroke, 1);
}

static PV_NOINLINE void pv_arc(float cx, float cy, float r, float a0, float a1, uint16_t c)
{
    int segs, i;
    int32_t px = 0, py = 0;
    if (r < 0.6f) return;
    segs = (int)(r * 0.5f) + 8;
    if (segs > 30) segs = 30;
    for (i = 0; i <= segs; i++) {
        float a = pv_lerp(a0, a1, (float)i / (float)segs);
        int32_t x = pv_irnd(cx + pv_cos(a) * r);
        int32_t y = pv_irnd(cy + pv_sin(a) * r);
        if (i > 0) pv_line(px, py, x, y, c);
        px = x; py = y;
    }
}

static PV_NOINLINE void pv_ell(float cx, float cy, float rx, float ry, uint16_t c, int fill)
{
    if (rx < 0.6f || ry < 0.6f) return;
    if (fill) {
        int32_t iy, ryi = pv_irnd(ry), icx = pv_irnd(cx), icy = pv_irnd(cy);
        for (iy = -ryi; iy <= ryi; iy++) {
            float u = (float)iy / (ry > 0.5f ? ry : 0.5f);
            float q = 1.0f - u * u;
            if (q > 0.0f) {
                int32_t hw = pv_irnd(rx * pv_sqrt(q));
                pv_rect(icx - hw, icy + iy, hw * 2 + 1, 1, c);
            }
        }
    } else {
        int segs = (int)((rx + ry) * 0.32f) + 12, i;
        int32_t px = 0, py = 0;
        if (segs > 32) segs = 32;
        for (i = 0; i <= segs; i++) {
            float a = FM_TWO_PI * (float)i / (float)segs;
            int32_t x = pv_irnd(cx + pv_cos(a) * rx);
            int32_t y = pv_irnd(cy + pv_sin(a) * ry);
            if (i > 0) pv_line(px, py, x, y, c);
            px = x; py = y;
        }
    }
}

static PV_NOINLINE void pv_circ(float cx, float cy, float r, uint16_t c, int fill) { pv_ell(cx, cy, r, r, c, fill); }

static PV_NOINLINE void pv_orb(float x, float y, float r, uint16_t body, uint16_t dim, int hot)
{
    if (r >= 1.6f) pv_circ(x, y, r + 1.5f, dim, 0);
    pv_circ(x, y, r, body, 1);
    if (r >= 2.8f) pv_psetf(x - r * 0.35f, y - r * 0.35f, PV_W_C);
    if (hot && r >= 2.2f) pv_circ(x, y, r * 0.45f, PV_W_C, 1);
}

static PV_NOINLINE void pv_quad(float x0, float y0, float x1, float y1, float x2, float y2, uint16_t c)
{
    int i;
    int32_t px = pv_irnd(x0), py = pv_irnd(y0);
    for (i = 1; i <= 12; i++) {
        float u = (float)i * (1.0f / 12.0f), iu = 1.0f - u;
        int32_t x = pv_irnd(iu * iu * x0 + 2.0f * iu * u * x1 + u * u * x2);
        int32_t y = pv_irnd(iu * iu * y0 + 2.0f * iu * u * y1 + u * u * y2);
        pv_line(px, py, x, y, c);
        px = x; py = y;
    }
}

typedef struct { float x, y, z, p; } pv_p3_t;

static PV_NOINLINE pv_p3_t pv_proj3(float x, float y, float z, float cx, float cy, float el)
{
    static float last_el = -99.0f, c_el = 1.0f, s_el = 0.0f;
    float y1, z1, p;
    if (el != last_el) { last_el = el; c_el = pv_cos(el); s_el = pv_sin(el); }
    y1 = y * c_el + z * s_el;
    z1 = -y * s_el + z * c_el;
    p = 270.0f / (270.0f - z1);
    {
        pv_p3_t r = { cx + x * p, cy + y1 * p, z1, p };
        return r;
    }
}

/* ===================================================== 0. PLAITY VIRT AN === */
static PV_NOINLINE void pv_draw_saw(float cx, float cy, float R, int teeth, float td, float skew, float ang, uint16_t col, int hot)
{
    int i;
    int32_t fx = 0, fy = 0, px = 0, py = 0;
    float invT = FM_TWO_PI / (float)teeth;
    pv_circ(cx, cy, R - td * 0.7f, PV_BG, 1);
    for (i = 0; i < teeth; i++) {
        float a0 = ang + (float)i * invT;
        float a1 = a0 + (0.35f + skew * 0.45f) * invT;
        float a2 = a0 + 0.72f * invT;
        int32_t x0 = pv_irnd(cx + pv_cos(a0) * (R - td)), y0 = pv_irnd(cy + pv_sin(a0) * (R - td));
        int32_t x1 = pv_irnd(cx + pv_cos(a1) * R),        y1 = pv_irnd(cy + pv_sin(a1) * R);
        int32_t x2 = pv_irnd(cx + pv_cos(a2) * (R - td * 0.92f)), y2 = pv_irnd(cy + pv_sin(a2) * (R - td * 0.92f));
        if (i == 0) { fx = x0; fy = y0; } else pv_line(px, py, x0, y0, col);
        pv_line(x0, y0, x1, y1, col);
        pv_line(x1, y1, x2, y2, col);
        px = x2; py = y2;
    }
    pv_line(px, py, fx, fy, col);
    pv_circ(cx, cy, R * 0.68f, PV_YD, 0);
    for (i = 0; i < 4; i++) {
        float a = ang + (float)i * (FM_PI * 0.5f), ca = pv_cos(a), sa = pv_sin(a);
        pv_linef(cx + ca * R * 0.28f, cy + sa * R * 0.28f, cx + ca * R * 0.62f, cy + sa * R * 0.62f, PV_D);
    }
    pv_circ(cx, cy, R * 0.22f, PV_YD, 1);
    pv_circ(cx, cy, R * 0.22f, hot ? PV_W_C : PV_Y, 0);
    pv_circ(cx, cy, R * 0.09f, PV_BG, 1);
}

static void pv_virt_an(const pv_ctx_t *p)
{
    const float woodY = 114.0f;
    float r[2], cy[2];
    static const float BX[2] = {62.0f, 178.0f};
    int i, ns;
    r[0] = 30.0f + p->hit * 1.5f;
    r[1] = 18.0f + p->k3 * 18.0f + p->hit * 1.5f;
    pv_rect(12, 130, 216, 6, PV_L);
    pv_line(12, 130, 228, 130, PV_GR);
    for (i = 20; i < 224; i += 14) pv_rect(i, 132, 4, 2, PV_D);
    for (i = 0; i < 2; i++) {
        int32_t iy;
        cy[i] = woodY - r[i] + 7.0f;
        iy = pv_irnd(cy[i]);
        pv_fillbox((int32_t)BX[i] - 4, iy, 8, 130 - iy, PV_L, PV_D);
        pv_arc(BX[i], cy[i], r[i] + 5.0f, i ? (FM_PI * 1.1f) : (FM_PI * 0.95f), i ? (FM_PI * 2.05f) : (FM_PI * 1.9f), PV_YD);
        pv_draw_saw(BX[i], cy[i], r[i],
                    (i ? 10 : 12) + pv_irnd((i ? p->k3 * 12.0f : p->k2 * 8.0f)),
                    (i ? 3.5f : 4.0f) + p->k2 * 4.0f, i ? (1.0f - p->k2) : p->k2,
                    i ? (-p->t * (1.2f + (1.0f - p->k1) * 1.8f)) : (p->t * (1.2f + p->k1 * 1.5f)),
                    i ? PV_W_C : PV_Y, p->hit > 0.35f);
    }
    pv_fillbox(14, 114, 212, 14, PV_BG, PV_GR);
    for (i = 21; i < 226; i += 7) pv_line(i, 115, i, 126, PV_YF);
    pv_line(14, 114, 226, 114, PV_YD);
    pv_rect(60, 114, 4, 4, p->hit > 0.3f ? PV_W_C : PV_Y);
    pv_rect(176, 114, 4, 4, p->k4 > 0.45f ? PV_G : PV_Y);
    {
        float wx0 = BX[0] + r[0] * 0.45f, wx1 = BX[1] - r[1] * 0.45f, pw = 0.2f + p->k1 * 0.6f;
        int16_t xs[37], ys[37];
        pv_dlinef(BX[0], cy[0], BX[1], cy[1], PV_L);
        for (i = 0; i <= 36; i++) {
            float u = (float)i * (1.0f / 36.0f);
            float ph = pv_frac(u * (2.0f + pv_floor(p->k3 * 2.0f)) - p->t * 0.9f);
            float v = pv_lerp(1.0f - 2.0f * ph, ph < pw ? 0.9f : -0.9f, p->k2);
            xs[i] = (int16_t)pv_irnd(pv_lerp(wx0, wx1, u));
            ys[i] = (int16_t)pv_irnd(pv_lerp(cy[0], cy[1], u) + v * (13.0f + p->hit * 4.0f) * pv_sin(u * FM_PI));
        }
        pv_poly(xs, ys, 37, p->hit > 0.4f ? PV_W_C : PV_Y, 0);
        if (p->k4 > 0.25f) pv_orb((float)xs[18], (float)ys[18], 2.2f, PV_G, PV_GD, 0);
    }
    ns = 6 + pv_irnd((p->k1 + p->hit) * 7.0f);
    for (i = 0; i < ns; i++) {
        float ph = pv_frac(p->t * 1.7f + pv_hash(i * 7 + 1));
        float sx = BX[i & 1] + ((i & 1) ? 1.0f : -1.0f) * (ph * 24.0f + 3.0f);
        float sy = woodY - ph * (14.0f + pv_hash(i * 13 + 3) * 12.0f) + ph * ph * 12.0f;
        pv_psetf(sx, sy, ph < 0.3f ? PV_W_C : ((p->k4 > 0.45f && (i & 3) == 0) ? PV_G : PV_Y));
    }
}

/* ===================================================== 1. PLAITY WAVSHP === */
static PV_NOINLINE float pv_fold_y(const pv_ctx_t *p, float t, float gain)
{
    float raw = (t + (p->k2 - 0.5f) * 0.5f) * gain * 1.6f;
    float ph = pv_frac(raw * (1.0f / FM_TWO_PI) + 0.25f);
    float tri = ph < 0.5f ? (ph * 4.0f - 1.0f) : (3.0f - ph * 4.0f);
    return pv_lerp(pv_sin(raw), tri, p->k3);
}

static void pv_wavshp(const pv_ctx_t *p)
{
    float vx = PV_CX + (p->k2 - 0.5f) * 32.0f, vy = PV_CY - 8.0f, gain = 1.0f + p->k1 * 4.6f;
    int layers = 5 + pv_irnd(p->k1 * 3.0f), l, i;
    for (l = layers; l >= 0; l--) {
        float u = (float)l / (float)layers, sc = 1.0f - u * 0.74f;
        float cx = pv_lerp(PV_CX, vx, u), cy = pv_lerp(PV_CY, vy, u);
        float hw = 96.0f * sc, hh = 58.0f * sc;
        int steps = l ? 20 : 40;
        int16_t xs[41], ys[41];
        pv_box(pv_irnd(cx - hw), pv_irnd(cy - hh), pv_irnd(hw * 2.0f), pv_irnd(hh * 2.0f),
               l == 0 ? PV_GR : (u < 0.45f ? PV_D : PV_L));
        for (i = 0; i <= steps; i++) {
            float t = ((float)i / (float)steps) * 2.0f - 1.0f;
            xs[i] = (int16_t)pv_irnd(cx + t * hw * 0.88f);
            ys[i] = (int16_t)pv_irnd(cy - pv_fold_y(p, t, gain) * hh * (0.72f + p->hit * 0.12f));
        }
        pv_poly(xs, ys, steps + 1,
                l == 0 ? (p->hit > 0.35f ? PV_W_C : PV_Y)
                       : ((l == 1 && p->k4 > 0.45f) ? PV_GD : (u < 0.5f ? PV_YD : PV_YF)), 0);
    }
    {
        float tx = pv_sin(p->t * 1.3f);
        pv_orb(PV_CX + tx * 84.0f, PV_CY - pv_fold_y(p, tx, gain) * 42.0f, 2.8f + p->hit * 1.2f,
               p->k4 > 0.25f ? PV_G : PV_W_C, PV_YD, 1);
    }
}

/* ========================================================= 2. PLAITY FM === */
static PV_NOINLINE void pv_dish(float x, float y, float dir, float tilt, uint16_t col, int hot, float *fx, float *fy)
{
    int16_t xs[15], ys[15];
    int i;
    float ct = pv_cos(tilt), st = pv_sin(tilt);
    pv_linef(x - dir * 2.0f, y + 4.0f, x - dir * 10.0f, y + 41.0f, PV_D);
    pv_linef(x - dir * 2.0f, y + 4.0f, x + dir * 7.0f,  y + 41.0f, PV_D);
    pv_linef(x - dir * 7.0f, y + 34.0f, x + dir * 4.0f, y + 34.0f, PV_L);
    pv_rect(pv_irnd(x) - 9, pv_irnd(y) + 40, 18, 2, PV_GR);
    for (i = -7; i <= 7; i++) {
        float u = (float)i * (1.0f / 7.0f), lx = u * u * 12.5f, ly = u * 26.0f;
        xs[i + 7] = (int16_t)pv_irnd(x + dir * (lx * ct - ly * st));
        ys[i + 7] = (int16_t)pv_irnd(y + (lx * st + ly * ct));
    }
    pv_poly(xs, ys, 15, col, 0);
    pv_poly(xs, ys, 5, hot ? PV_W_C : PV_Y, 0);
    *fx = x + dir * (17.7f * ct);
    *fy = y + (17.7f * st);
    pv_linef(x, y, *fx, *fy, PV_W_C);
    pv_linef((float)xs[2], (float)ys[2], *fx, *fy, PV_D);
    pv_linef((float)xs[12], (float)ys[12], *fx, *fy, PV_D);
    pv_orb(*fx, *fy, hot ? 2.8f : 2.2f, hot ? PV_G : PV_W_C, PV_YD, hot);
}

static void pv_fm(const pv_ctx_t *p)
{
    float tilt = (p->k3 - 0.5f) * 0.26f, fxL, fyL, fxR, fyR;
    float twists = 1.5f + pv_floor(p->k2 * 5.0f) * 0.5f, amp = 8.0f + p->k1 * 25.0f + p->hit * 5.0f;
    int s, i;
    pv_dish(24.0f, 76.0f, 1.0f, tilt, PV_Y, p->hit > 0.35f, &fxL, &fyL);
    pv_dish(216.0f, 76.0f, -1.0f, -tilt, PV_W_C, p->hit > 0.35f, &fxR, &fyR);
    for (s = 0; s < 3; s++) {
        float ph = (float)s * (FM_TWO_PI / 3.0f);
        uint16_t col = s == 0 ? (p->hit > 0.35f ? PV_W_C : PV_Y) : (s == 1 ? (p->k4 > 0.3f ? PV_G : PV_W_C) : PV_YD);
        int16_t xs[41], ys[41];
        for (i = 0; i <= 40; i++) {
            float u = (float)i * 0.025f;
            float mod = pv_sin(u * FM_TWO_PI * twists - p->t + ph)
                      + p->k3 * 0.32f * pv_sin(u * FM_TWO_PI * twists * 2.0f + p->t * 0.65f);
            xs[i] = (int16_t)pv_irnd(pv_lerp(fxL, fxR, u));
            ys[i] = (int16_t)pv_irnd(pv_lerp(fyL, fyR, u) + mod * amp * pv_sin(u * FM_PI));
        }
        pv_poly(xs, ys, 41, col, 0);
    }
    pv_line(12, 118, 228, 118, PV_L);
}

/* ====================================================== 3. PLAITY GRAIN === */
static void pv_grain(const pv_ctx_t *p)
{
    float neck = 4.0f + p->k2 * 5.0f;
    int i, d, n;
    int16_t sx[4] = {92, 148, 0, 0}, sy[4] = {42, 42, 78, 78};
    pv_fillbox(64, 16, 112, 5, PV_YD, PV_Y);
    pv_fillbox(64, 140, 112, 5, PV_YD, PV_Y);
    for (i = 0; i < 2; i++) {
        int32_t px = i ? 168 : 72;
        pv_line(px, 21, px, 140, PV_GR);
        pv_circ((float)px, 80.0f, 2.8f, PV_YD, 1);
        pv_circ((float)px, 27.0f, 1.8f, PV_Y, 1);
        pv_circ((float)px, 134.0f, 1.8f, PV_Y, 1);
    }
    for (d = 0; d < 2; d++) {
        int16_t xl[17], xr[17], yy[17];
        for (i = 0; i <= 16; i++) {
            float u = (float)i * 0.0625f;
            float w = d ? pv_lerp(neck, 40.0f, pv_pow(u, 0.72f)) : pv_lerp(40.0f, neck, pv_pow(u, 1.4f));
            xl[i] = (int16_t)pv_irnd(PV_CX - w);
            xr[i] = (int16_t)pv_irnd(PV_CX + w);
            yy[i] = (int16_t)pv_irnd(d ? pv_lerp(80.0f, 140.0f, u) : pv_lerp(21.0f, 80.0f, u));
        }
        pv_poly(xl, yy, 17, PV_GR, 0);
        pv_poly(xr, yy, 17, PV_GR, 0);
    }
    sx[2] = (int16_t)pv_irnd(PV_CX + neck * 0.7f);
    sx[3] = (int16_t)pv_irnd(PV_CX - neck * 0.7f);
    pv_fill_poly(sx, sy, 4, PV_YF, PV_YD);
    n = 7 + pv_irnd(p->k2 * 10.0f);
    for (i = 0; i < n; i++) {
        float ph = pv_frac(p->t * 0.26f + pv_hash(i * 19 + 5));
        float sp = (pv_hash(i * 31 + 11) - 0.5f) * (neck * 1.3f + ph * 8.0f);
        pv_orb(PV_CX + sp, pv_lerp(77.0f, 124.0f, ph), ph > 0.85f ? 1.8f : 1.3f,
               (p->k4 > 0.35f && (i % 5) == 0) ? PV_G : (ph < 0.2f ? PV_W_C : PV_Y), PV_YD, 0);
    }
    n = 3 + pv_irnd(p->k1 * 2.0f);
    for (i = 0; i < n; i++) {
        float rp = pv_frac(p->t * 0.28f + (float)i / (float)n);
        pv_ell(PV_CX, 124.0f, 5.0f + rp * (24.0f + p->k3 * 10.0f + p->hit * 4.0f), 2.0f + rp * 8.0f,
               (i == 0 && p->k4 > 0.35f) ? PV_G : (rp < 0.35f ? PV_W_C : (rp < 0.7f ? PV_Y : PV_YD)), 0);
    }
}

/* ===================================================== 4. PLAITY WAVTBL === */
static PV_NOINLINE float pv_wt_at(const pv_ctx_t *p, float u, int r, int act)
{
    float d = (u - p->k2) * 3.8f;
    float w = pv_sin(u * FM_TWO_PI * (2.0f + p->k3 * 3.0f) + (float)r) * 0.5f + 0.5f;
    return (w * 10.0f + pv_exp(-d * d) * (act ? (28.0f + p->hit * 8.0f) : 14.0f)) * pv_sin(u * FM_PI);
}

static void pv_wavtbl(const pv_ctx_t *p)
{
    int actR = pv_irnd(p->k1 * 7.0f), r, i;
    pv_p3_t dot = {PV_CX, PV_CY, 0.0f, 1.0f};
    for (r = 0; r < 8; r++) {
        float z = ((float)r - 3.5f) * 16.0f;
        int isAct = (r == actR);
        int32_t baseY = pv_irnd(pv_proj3(-84.0f, 24.0f, z, PV_CX, PV_CY + 20.0f, 0.44f).y + 12.0f);
        int16_t xs[33], ys[33];
        uint16_t col = isAct ? PV_W_C : (r > actR ? PV_Y : PV_YD);
        for (i = 0; i <= 32; i++) {
            float u = (float)i * 0.03125f;
            pv_p3_t pr = pv_proj3(pv_lerp(-84.0f, 84.0f, u), 24.0f - pv_wt_at(p, u, r, isAct), z, PV_CX, PV_CY + 20.0f, 0.44f);
            xs[i] = (int16_t)pv_irnd(pr.x);
            ys[i] = (int16_t)pv_irnd(pr.y);
            if (i > 0) pv_occlude_seg(xs[i - 1], ys[i - 1], xs[i], ys[i], baseY);
        }
        pv_line(xs[0], baseY, xs[32], baseY, PV_L);
        pv_poly(xs, ys, 33, col, 0);
        if (isAct) {
            for (i = 0; i <= 32; i++) ys[i]--;
            pv_poly(xs, ys, 33, col, 0);
            dot = pv_proj3(pv_lerp(-84.0f, 84.0f, p->k2), 24.0f - pv_wt_at(p, p->k2, r, 1), z, PV_CX, PV_CY + 20.0f, 0.44f);
        }
    }
    pv_orb(dot.x, dot.y, 3.0f + p->hit * 0.8f, p->k4 > 0.3f ? PV_G : PV_Y, PV_YD, 1);
}

/* ===================================================== 5. PLAITY STRING === */
/* V4-C: Hyperboloid Twisted Tension Curtain (pure floating curtain, ZERO instrument body!) */
static void pv_string(const pv_ctx_t *p)
{
    float twist = (1.0f - p->k3) * 12.76f;
    int i;
    for (i = 0; i < 18; i++) {
        float u = (float)i * (1.0f / 17.0f), xTop = 24.0f + u * 192.0f;
        float xBot = pv_lerp(xTop, 216.0f - u * 192.0f, (1.0f - p->k3) * 0.48f);
        float midX = (xTop + xBot) * 0.5f + pv_sin((u - 0.5f) * FM_PI) * twist
                   + p->hit * pv_sin(p->t * (24.0f + (float)i * 2.6f)) * (2.0f + p->k2 * 5.0f);
        float focus = fm_fabsf(u - p->k1);
        uint16_t col = (p->k4 > 0.35f && (i == 0 || i == 9 || i == 17)) ? PV_G
                     : (focus < 0.18f ? PV_W_C : (focus < 0.4f ? PV_Y : PV_YD));
        pv_quad(xTop, 20.0f, midX, 83.0f, xBot, 146.0f, col);
        if (focus < 0.14f) pv_quad(xTop + 1.0f, 20.0f, midX + 1.0f, 83.0f, xBot + 1.0f, 146.0f, col);
    }
}

/* ====================================================== 6. PLAITY SWARM === */
static PV_NOINLINE void pv_xf_poly(float x, float y, float c, float s, const float *lx, const float *ly, int n, uint16_t col)
{
    int16_t xs[7], ys[7];
    int k;
    for (k = 0; k < n; k++) {
        xs[k] = (int16_t)pv_irnd(x + lx[k] * c - ly[k] * s);
        ys[k] = (int16_t)pv_irnd(y + lx[k] * s + ly[k] * c);
    }
    pv_poly(xs, ys, n, col, 1);
}

static void pv_swarm(const pv_ctx_t *p)
{
    int n = 18 + pv_irnd(p->k3 * 10.0f), i;
    float waveR = (1.0f - p->hit) * 105.0f;
    pv_ell(PV_CX, PV_CY, 66.0f + p->k1 * 20.0f, 40.0f + p->k1 * 12.0f, PV_L, 0);
    for (i = 0; i < n; i++) {
        float a = p->t * (0.24f + pv_hash(i * 11 + 3) * 0.12f) + ((float)i / (float)n) * FM_TWO_PI;
        float rx = 20.0f + pv_hash(i * 17 + 7) * (46.0f + p->k1 * 34.0f), ry = rx * 0.58f;
        float ca = pv_cos(a), sa = pv_sin(a), tx = -sa * rx, ty = ca * ry;
        float inv = 1.0f / (pv_sqrt(tx * tx + ty * ty) + 0.01f);
        float sz = 3.8f + pv_hash(i * 23 + 13) * 3.2f, ph = p->t * 2.0f + (float)i;
        uint16_t col = (p->hit > 0.05f && fm_fabsf(rx - waveR) < 22.0f) ? (p->k4 > 0.3f ? PV_G : PV_W_C)
                     : ((i % 3 == 0) ? PV_W_C : ((i % 3 == 1) ? PV_Y : PV_YD));
        float lx[7], ly[7];
        if (p->k2 < 0.5f) {
            float b = 1.0f - p->k2 * 2.0f, wy = sz * pv_lerp(0.5f, 1.2f - pv_sin(ph) * 0.55f * b, b);
            lx[0] = sz * 1.1f; ly[0] = 0.0f; lx[1] = -sz * 0.2f * b; ly[1] = -wy;
            lx[2] = -sz * 0.9f; ly[2] = 0.0f; lx[3] = lx[1]; ly[3] = wy;
            pv_xf_poly(PV_CX + ca * rx, PV_CY + sa * ry, tx * inv, ty * inv, lx, ly, 4, col);
        } else {
            float f = (p->k2 - 0.5f) * 2.0f, wag = pv_sin(ph) * 0.38f * f * sz;
            lx[0] = sz * 1.05f; ly[0] = 0.0f; lx[1] = sz * 0.1f; ly[1] = -sz * 0.44f;
            lx[2] = -sz * 0.65f; ly[2] = wag * 0.28f;
            lx[3] = -sz * (0.95f + 0.3f * f); ly[3] = -sz * 0.52f * f + wag;
            lx[4] = lx[3]; ly[4] = sz * 0.52f * f + wag;
            lx[5] = lx[2]; ly[5] = ly[2]; lx[6] = lx[1]; ly[6] = -ly[1];
            pv_xf_poly(PV_CX + ca * rx, PV_CY + sa * ry, tx * inv, ty * inv, lx, ly, 7, col);
        }
    }
}

/* ====================================================== 7. PLAITY MODAL === */
static void pv_modal(const pv_ctx_t *p)
{
    float rx = pv_lerp(34.0f, 74.0f, p->k3), depth = pv_lerp(56.0f, 26.0f, p->k3), rimY = PV_CY - depth * 0.32f;
    float vib = p->hit * pv_sin(p->t * 22.0f) * 0.36f;
    int16_t bx[27], by[27], rxp[41], ryp[41];
    int i, modes = 2 + pv_irnd(p->k1 * 3.0f);
    if (p->hit > 0.08f) {
        float rp = 1.0f - p->hit;
        pv_ell(PV_CX, rimY, rx + rp * (14.0f + p->k2 * 14.0f), rx * 0.25f + rp * 5.0f, p->k4 > 0.35f ? PV_GD : PV_YD, 0);
    }
    for (i = 0; i <= 26; i++) {
        float a = ((float)i / 26.0f) * FM_PI;
        bx[i] = (int16_t)pv_irnd(PV_CX + pv_cos(a) * rx * (1.0f + 0.06f * pv_sin(a * 2.0f)));
        by[i] = (int16_t)pv_irnd(rimY + pv_sin(a) * depth);
    }
    pv_fill_poly(bx, by, 27, PV_FILL, PV_Y);
    pv_arc(PV_CX, rimY + depth * 0.16f, rx * 0.88f, 0.35f, FM_PI - 0.35f, PV_YD);
    pv_arc(PV_CX, rimY + depth * 0.44f, rx * 0.66f, 0.40f, FM_PI - 0.40f, PV_D);
    pv_ell(PV_CX, rimY + depth, rx * 0.38f, rx * 0.09f, PV_GR, 0);
    for (i = 0; i <= 40; i++) {
        float a = (float)i * (FM_TWO_PI * 0.025f);
        float dr = p->hit * pv_sin(a * (float)modes + p->t * 16.0f) * (0.8f + p->k1 * 0.9f);
        rxp[i] = (int16_t)pv_irnd(PV_CX + pv_cos(a) * (rx + dr));
        ryp[i] = (int16_t)pv_irnd(rimY + vib + pv_sin(a) * (rx * 0.25f + dr * 0.35f));
    }
    pv_poly(rxp, ryp, 41, (p->hit > 0.45f || p->k1 > 0.7f) ? PV_W_C : PV_Y, 1);
    pv_ell(PV_CX, rimY, rx * 0.72f, rx * 0.18f, p->k4 > 0.35f ? PV_G : PV_YD, 0);
}

/* =================================================== 8. PLAITY ADDITIVE === */
static void pv_additive(const pv_ctx_t *p)
{
    int i, x;
    float hSc = 0.56f + p->k3 * 0.44f, flat = (1.0f - p->k3) * 0.16f;
    pv_fillbox(24, 108, 192, 36, PV_FILL, PV_D);
    for (x = 32; x <= 74; x += 10) { pv_box(x, 114, 7, 24, PV_L); pv_box(x + 128, 114, 7, 24, PV_L); }
    pv_fillbox(86, 108, 68, 36, PV_BG, PV_GR);
    pv_circ(PV_CX, 116.0f, 11.0f, PV_YF, 1);
    pv_fillbox(106, 112, 28, 8, PV_L, PV_YD);
    pv_rect(94, 123, 52, 4, PV_W_C);
    pv_rect(92, 128, 56, 4, PV_Y);
    for (x = 95; x < 146; x += 4) { pv_pset(x + 2, 123, PV_BG); pv_pset(x, 128, PV_BG); }
    for (i = 0; i < 3; i++) { pv_pset(89, 120 + i * 4, PV_Y); pv_pset(150, 120 + i * 4, PV_Y); }
    pv_line(102, 138, 138, 138, PV_GR); pv_line(106, 138, 106, 144, PV_D); pv_line(134, 138, 134, 144, PV_D);
    pv_fillbox(20, 102, 200, 6, PV_L, PV_GR);
    for (i = 0; i < 25; i++) {
        float u = (float)i * (1.0f / 24.0f);
        float dL = fm_fabsf(u - 0.1f), dC = fm_fabsf(u - 0.5f), dR = fm_fabsf(u - 0.9f);
        float env = dC < 0.16f ? (0.96f - dC * 2.1f)
                  : (dL < 0.13f ? (0.84f - dL * 1.9f)
                  : (dR < 0.13f ? (0.84f - dR * 1.9f)
                  : (0.40f + flat + fm_fabsf(pv_sin((u - 0.3f) * FM_PI * 2.5f)) * 0.16f)));
        float en = fm_clampf(0.18f + p->k1 * 0.68f * pv_pow(1.0f - fm_fabsf(u - p->k2) + 1e-4f, 1.4f) + p->hit * 0.25f, 0.0f, 1.0f);
        int32_t h = pv_irnd(env * 88.0f * hSc), ix = pv_irnd(26.0f + u * 188.0f);
        int32_t pw = (dC < 0.14f || dL < 0.1f || dR < 0.1f) ? 6 : 5, topY;
        uint16_t col = (p->k4 > 0.35f && (i == 12 || i == 2 || i == 22)) ? PV_G
                     : (en > 0.72f ? PV_W_C : (en > 0.42f ? PV_Y : PV_YD));
        if (h < 16) h = 16;
        topY = 102 - h;
        pv_line(ix, 102, ix - pw / 2, 92, PV_D); pv_line(ix, 102, ix + pw / 2, 92, PV_D);
        pv_fillbox(ix - pw / 2, topY, pw, 92 - topY, en > 0.65f ? PV_YF : PV_FILL, col);
        pv_line(ix - pw / 2 + 1, 92, ix + pw / 2 - 1, 92, en > 0.55f ? PV_W_C : PV_Y);
    }
}

/* ====================================================== 9. PLAITY CHORD === */
static void pv_chord(const pv_ctx_t *p)
{
    static const int8_t CHORDS[7][4] = {
        {0,4,7,-1},{0,3,7,-1},{0,4,7,11},{0,3,7,10},{0,5,7,-1},{0,4,7,14},{0,3,7,14}
    };
    static const uint16_t BLK_MASK = 0x054Au; /* bits 1,3,6,8,10 = black keys */
    int ci = (int)pv_floor(p->k2 * 6.99f), inv = (int)pv_floor(p->k1 * 4.0f);
    int notes[4], sn[4], nn = 0, i, j, s, wi, pass;
    float noteX[24];
    uint32_t mask = 0u;
    if (ci < 0) ci = 0;
    if (ci > 6) ci = 6;
    for (i = 0; i < 4; i++) if (CHORDS[ci][i] >= 0) {
        int n = (CHORDS[ci][i] + (i < inv ? 12 : 0)) % 24;
        notes[nn] = sn[nn] = n;
        mask |= (1u << n);
        nn++;
    }
    for (i = 1; i < nn; i++) {
        int v = sn[i]; j = i - 1;
        while (j >= 0 && sn[j] > v) { sn[j + 1] = sn[j]; j--; }
        sn[j + 1] = v;
    }
    wi = 0;
    for (s = 0; s < 24; s++) {
        if (!((BLK_MASK >> (s % 12)) & 1u)) { noteX[s] = (float)(14 + wi * 15) + 7.5f; wi++; }
        else noteX[s] = (float)(14 + wi * 15) - 0.5f;
    }
    pv_dlinef(16.0f, 50.0f, 224.0f, 50.0f, PV_L);
    for (i = 0; i < 24; i++) {
        float u = (float)i * (1.0f / 23.0f);
        float br = pv_pow(1.0f - u + 1e-4f, 2.2f - p->k3 * 1.75f);
        int32_t h = pv_irnd(3.0f + br * (0.78f + 0.22f * pv_sin((float)i * 1.4f + p->k3 * 7.0f - p->t * 1.2f)) * (18.0f + p->hit * 4.0f));
        int32_t x = pv_irnd(18.0f + (float)i * 8.9f), topY = 50 - h;
        pv_line(x, 50, x, topY, h > 13 ? PV_YD : PV_D);
        pv_rect(x - 1, topY - 1, 3, 2, (i == 0 && p->k4 > 0.35f) ? PV_G : (h > 16 ? PV_W_C : PV_Y));
    }
    for (i = 0; i < nn - 1; i++) {
        float x1 = noteX[sn[i]], x2 = noteX[sn[i + 1]], rx = fm_maxf(4.0f, fm_fabsf(x2 - x1) * 0.5f);
        pv_ell((x1 + x2) * 0.5f, 82.0f, rx, fm_minf(24.0f, 8.0f + rx * 0.32f + p->hit * 3.0f), (i == 0 && p->k4 > 0.35f) ? PV_G : PV_Y, 0);
    }
    pv_rect(10, 82, 220, 62, PV_BG);
    for (pass = 0; pass < 2; pass++) {
        wi = 0;
        for (s = 0; s < 24; s++) {
            int blk = (int)((BLK_MASK >> (s % 12)) & 1u);
            if (!blk && pass == 1) { wi++; continue; }
            if (blk && pass == 0) continue;
            {
                int on = (int)((mask >> s) & 1u), isG = (on && s == notes[0] && p->k4 > 0.25f);
                if (!blk) {
                    int32_t x = 14 + wi * 15;
                    pv_fillbox(x, 84, 14, 58, on ? (isG ? PV_GF : PV_YF) : PV_FILL,
                               on ? (isG ? PV_G : (p->hit > 0.35f ? PV_W_C : PV_Y)) : PV_D);
                    if (on) pv_rect(x + 3, 134, 8, 4, isG ? PV_G : PV_Y);
                    wi++;
                } else {
                    pv_fillbox(14 + wi * 15 - 5, 84, 9, 34, on ? (isG ? PV_G : PV_Y) : PV_BG, on ? PV_W_C : PV_GR);
                }
            }
        }
    }
}

/* ===================================================== 10. PLAITY NOISE === */
/* V4-C Hybrid: Crescent-Moon Pixel Surf Horizon — reuses crescent_logo_bits for the moon! */
static void pv_noise(const pv_ctx_t *p)
{
    int32_t cell = pv_irnd(13.0f - p->k1 * 10.0f), py, px, ci, ncols = 0, tTick = (int32_t)pv_floor(p->t * 6.0f);
    float sinX[80], cosX[80];
    if (cell < 3) cell = 3;
    for (px = 0; px < PV_W && ncols < 80; px += cell) {
        float ax = (float)px * (FM_TWO_PI * 1.3f / 240.0f);
        sinX[ncols] = pv_sin(ax);
        cosX[ncols] = pv_cos(ax);
        ncols++;
    }
    for (py = 2; py < 46; py += cell) {
        for (px = 103; px < 137; px += cell) {
            int32_t lx = ((px + cell / 2 - 103) * CRESCENT_LOGO_W) / 34;
            int32_t ly = ((py + cell / 2 - 2) * CRESCENT_LOGO_H) / 44;
            int32_t lit = 0, dx, dy;
            for (dy = 0; dy < 3 && !lit && ly + dy < CRESCENT_LOGO_H; dy++)
                for (dx = 0; dx < 3 && !lit && lx + dx < CRESCENT_LOGO_W; dx++) {
                    int32_t idx = (ly + dy) * CRESCENT_LOGO_W + (lx + dx);
                    if (crescent_logo_bits[idx >> 3] & (0x80 >> (idx & 7))) lit = 1;
                }
            if (lit) pv_rect(px, py, cell, cell, PV_W_C);
        }
    }
    for (py = 48; py < PV_H; py += cell) {
        float d = (float)(py - 48) * (1.0f / 106.0f), z = 1.0f / (0.12f + d * 1.3f);
        float invPW = 1.0f / (16.0f + d * 56.0f), swBase = z * (2.5f + p->k3 * 2.1f) - p->t * 1.5f;
        float cz = pv_cos(z * 0.35f), sz = pv_sin(z * 0.35f);
        float glGain = 0.6f + p->k2 * 0.45f + p->hit * 0.18f;
        for (ci = 0, px = 0; ci < ncols; ci++, px += cell) {
            float gd = ((float)px - PV_CX) * invPW;
            float sw = pv_sin(swBase + (sinX[ci] * cz + cosX[ci] * sz) * 1.2f);
            float v = sw * 0.65f + (1.0f / (1.0f + gd * gd)) * glGain
                    + (pv_hash(px * 3 + py * 17 + tTick) - 0.5f) * 0.2f;
            if (v > 1.02f) pv_rect(px, py, cell, cell, PV_W_C);
            else if (v > 0.66f) pv_rect(px, py, cell, cell, (p->k4 > 0.42f && ((px + py) % (cell * 4)) == 0) ? PV_G : PV_Y);
            else if (v > 0.28f) pv_rect(px, py, cell, cell, PV_YD);
            else if (v > -0.05f) pv_rect(px, py, cell, cell, PV_YF);
        }
    }
}

/* ================================================== 11. PLAITY PARTICLE === */
static void pv_particle(const pv_ctx_t *p)
{
    int r, i, n = 12 + pv_irnd(p->k2 * 14.0f);
    for (r = 0; r < 5; r++) {
        int32_t x0 = 10 + r * 38, k;
        for (k = -3; k <= 3; k++) pv_line(x0 + k, 0, x0 + 62 + k, 124, PV_RAY);
    }
    pv_line(0, 110, 239, 110, PV_D);
    for (i = 0; i < n; i++) {
        float ph = pv_frac(p->t * (0.18f + pv_hash(i * 17 + 1) * 0.12f) + pv_hash(i * 53 + 7));
        float tx = 14.0f + pv_hash(i * 29 + 3) * 168.0f, hx = tx + 52.0f, hy = 116.0f + pv_hash(i * 11 + 5) * 26.0f;
        int isG = (p->k4 > 0.35f && (i % 5) == 0);
        if (ph < 0.62f) {
            float u = ph * (1.0f / 0.62f);
            int32_t mx = pv_irnd(pv_lerp(tx, hx, u) + pv_cos(p->t + (float)i) * 4.0f), my = pv_irnd(pv_lerp(6.0f, hy, u));
            pv_pset(mx, my, isG ? PV_G : PV_W_C); pv_pset(mx + 1, my + 1, PV_YD);
        } else {
            float rp = (ph - 0.62f) * (1.0f / 0.38f), rx = 5.0f + rp * (24.0f + p->k1 * 24.0f + p->hit * 5.0f);
            pv_ell(hx, hy, rx, rx * 0.26f, isG ? PV_G : (rp < 0.35f ? PV_W_C : (rp < 0.7f ? PV_Y : PV_YD)), 0);
            if (p->k3 > 0.4f && rp < 0.65f) pv_ell(hx, hy, rx * 0.55f, rx * 0.15f, PV_YF, 0);
        }
    }
}

/* =================================================== 12. PLAITY BASS DR === */
static void pv_bass_dr(const pv_ctx_t *p)
{
    float rx = 32.0f + p->k3 * 16.0f, ry = rx * 1.12f, depth = 16.0f + p->k2 * 44.0f;
    float fx = 122.0f + depth * 0.25f, bx = fx - depth, flex = p->hit * (3.0f + p->k1 * 4.0f);
    int i;
    if (p->hit > 0.05f) {
        for (i = 1; i <= 2; i++) {
            float s = 1.04f + (1.0f - p->hit) * (0.28f + p->k2 * 0.25f) + (float)i * 0.12f;
            pv_ell(fx, 76.0f, rx * s, ry * s, i == 1 ? PV_YD : PV_YF, 0);
        }
    }
    pv_ell(bx, 76.0f, rx, ry, PV_D, 0);
    pv_rect(pv_irnd(bx), pv_irnd(76.0f - ry), pv_irnd(depth), pv_irnd(ry * 2.0f), PV_FILL);
    pv_linef(bx, 76.0f - ry, fx, 76.0f - ry, PV_YD);
    pv_linef(bx, 76.0f + ry, fx, 76.0f + ry, PV_YD);
    for (i = -2; i <= 2; i++) pv_linef(bx + 3.0f, 76.0f + (float)i * ry * 0.38f, fx - 3.0f, 76.0f + (float)i * ry * 0.38f, PV_D);
    pv_linef(fx - 8.0f, 74.0f + ry, fx + 12.0f, 138.0f, PV_GR);
    pv_linef(bx + 4.0f, 74.0f + ry, bx - 12.0f, 138.0f, PV_D);
    pv_ell(fx, 76.0f, rx + 2.0f, ry + 2.0f, PV_Y, 0);
    pv_ell(fx, 76.0f, rx, ry, PV_FILL, 1);
    pv_ell(fx, 76.0f, rx, ry, p->hit > 0.3f ? PV_W_C : PV_Y, 0);
    for (i = 0; i < 8; i++) {
        float a = (float)i * (FM_PI * 0.25f);
        pv_circ(fx + pv_cos(a) * rx, 76.0f + pv_sin(a) * ry, 1.8f, PV_W_C, 1);
    }
    {
        float wSc = 0.24f + (1.0f - p->hit * 0.55f) * 0.45f;
        pv_ell(fx + flex * 0.45f, 76.0f, rx * wSc, ry * wSc, p->k4 > 0.35f ? PV_G : (p->hit > 0.35f ? PV_W_C : PV_Y), 0);
        if (p->hit > 0.15f) pv_ell(fx + flex * 0.3f, 76.0f, rx * wSc * 0.55f, ry * wSc * 0.55f, PV_YD, 0);
    }
    pv_ell(fx + rx * 0.34f, 76.0f + ry * 0.32f, rx * 0.2f, ry * 0.2f, PV_BG, 1);
    pv_ell(fx + rx * 0.34f, 76.0f + ry * 0.32f, rx * 0.2f, ry * 0.2f, PV_GR, 0);
}

/* ===================================================== 13. PLAITY SNARE === */
/* V4-A: Cutaway 3/4 Snare + Coiled Wire Bed & Throw-Off (zero sticks!) */
static void pv_snare(const pv_ctx_t *p)
{
    float depth = 36.0f + p->k3 * 22.0f, topY = PV_CY - depth * 0.5f, botY = PV_CY + depth * 0.5f;
    float buzz = p->hit * (2.5f + p->k1 * 4.0f), la = -0.75f + p->k3;
    int32_t it = pv_irnd(topY), ib = pv_irnd(botY);
    int w, i;
    pv_line(52, it, 52, ib, PV_GR); pv_line(188, it, 188, ib, PV_GR);
    pv_ell(PV_CX, botY, 68.0f, 21.0f, PV_GR, 0);
    pv_fillbox(66, ib - 8, 7, 16, PV_YD, PV_Y);
    pv_fillbox(167, ib - 8, 7, 16, PV_YD, PV_Y);
    for (w = 0; w < 10; w++) {
        float wy = botY - 6.5f + (float)w * 1.45f;
        int16_t xs[25], ys[25];
        for (i = 0; i <= 24; i++) {
            float u = (float)i * (1.0f / 24.0f);
            xs[i] = (int16_t)pv_irnd(73.0f + u * 94.0f);
            ys[i] = (int16_t)pv_irnd(wy + pv_sin(u * FM_TWO_PI * 13.0f) * 0.65f
                                     + pv_sin(u * FM_PI) * pv_sin(p->t * 44.0f + (float)w) * buzz);
        }
        pv_poly(xs, ys, 25, (p->k4 > 0.35f && w == 4) ? PV_G : (p->hit > 0.35f ? PV_W_C : PV_Y), 0);
    }
    pv_fillbox(186, 67, 7, 20, PV_L, PV_Y);
    pv_linef(193.0f, PV_CY, 193.0f + pv_cos(la) * 16.0f, PV_CY + pv_sin(la) * 16.0f, PV_W_C);
    pv_ell(PV_CX, topY, 68.0f, 21.0f, PV_FILL, 1);
    pv_ell(PV_CX, topY, 68.0f, 21.0f, p->hit > 0.3f ? PV_W_C : PV_Y, 0);
    if (p->hit > 0.08f) {
        float s = 0.25f + (1.0f - p->hit) * 0.6f;
        pv_ell(PV_CX, topY, 68.0f * s, 21.0f * s, p->k4 > 0.35f ? PV_G : PV_W_C, 0);
    }
}

/* ==================================================== 14. PLAITY HI-HAT === */
/* V4-B Hand-Hammered Arched Jazz Hi-Hats with moderate curvature halfway between V3 flat & V4 tall dome */
static void pv_hihat(const pv_ctx_t *p)
{
    float gap = 3.0f + p->k2 * 28.0f, arch = 6.0f + p->k3 * 9.0f, bellH = 5.0f + p->k3 * 4.0f;
    float tiltB = (p->k3 - 0.5f) * 9.0f, yT = 98.0f - gap + p->hit * pv_sin(p->t * 42.0f) * 2.0f;
    int16_t xs[50], ys[50];
    int i, dimples = 8 + pv_irnd(p->k1 * 16.0f);
    pv_line(120, 14, 120, pv_irnd(yT - arch - bellH - 3.0f), PV_D);
    pv_line(120, pv_irnd(98.0f + arch * 0.65f), 120, 148, PV_D);
    for (i = 0; i <= 20; i++) {
        float u = (float)i * 0.05f, d = fm_fabsf(u - 0.5f) * 2.0f, q = 1.0f - d * d, tl = (u - 0.5f) * tiltB;
        xs[i] = xs[41 - i] = (int16_t)pv_irnd(38.0f + u * 164.0f);
        ys[i] = (int16_t)pv_irnd(98.0f - q * 4.5f + tl);
        ys[41 - i] = (int16_t)pv_irnd(98.0f + q * arch * 0.72f + tl);
    }
    pv_fill_poly(xs, ys, 42, PV_FILL, PV_YD);
    for (i = 0; i <= 24; i++) {
        float u = (float)i * (1.0f / 24.0f), d = fm_fabsf(u - 0.5f) * 2.0f, q = 1.0f - d * d, bd = d * 4.2f;
        xs[i] = xs[49 - i] = (int16_t)pv_irnd(38.0f + u * 164.0f);
        ys[i] = (int16_t)pv_irnd(yT - q * arch - pv_exp(-bd * bd) * bellH);
        ys[49 - i] = (int16_t)pv_irnd(yT + q * 8.5f);
    }
    pv_fill_poly(xs, ys, 50, PV_FILL, p->hit > 0.3f ? PV_W_C : PV_Y);
    for (i = 0; i < dimples; i++) {
        float u = 0.14f + pv_hash(i * 17 + 3) * 0.72f, d = fm_fabsf(u - 0.5f) * 2.0f;
        pv_psetf(38.0f + u * 164.0f, yT - (1.0f - d * d) * arch * (0.2f + pv_hash(i * 29 + 7) * 0.65f),
                 ((i % 5 == 0) && p->hit > 0.25f) ? PV_W_C : (((i % 7 == 0) && p->k4 > 0.35f) ? PV_G : PV_YD));
    }
    pv_ell(PV_CX, yT - arch - 1.5f, 15.0f, 3.5f, p->k4 > 0.35f ? PV_G : PV_W_C, 0);
}

/* ==================================================== 15. PLAITY SPEECH === */
static void pv_speech(const pv_ctx_t *p)
{
    static const int16_t HX[11] = {50, 54, 44, 52, 82, 124, 144, 148, 156, 144, 146};
    static const int16_t HY[11] = {146, 118, 72, 34, 16, 20, 40, 62, 72, 80, 86};
    float jaw = 4.0f + p->k2 * 14.0f + p->hit * 3.0f;
    int16_t jx[4] = {144, 138, 114, 116};
    int16_t jy[4] = {0, 0, 114, 146};
    int i;
    jy[0] = (int16_t)pv_irnd(86.0f + jaw);
    jy[1] = (int16_t)pv_irnd(108.0f + jaw * 0.4f);
    pv_poly(HX, HY, 11, PV_GR, 0); pv_poly(jx, jy, 4, PV_GR, 0);
    pv_rect(124, 48, 17, 2, PV_W_C);
    for (i = 0; i < 12; i++) {
        float u = (float)i * (1.0f / 11.0f), ang = pv_lerp(FM_PI, FM_PI * 1.5f, u);
        float ca = pv_cos(ang), sa = pv_sin(ang), cx = 134.0f + ca * 52.0f, cy = 142.0f + sa * 56.0f;
        float rad = 7.0f + pv_sin(u * FM_TWO_PI + p->k1 * 3.0f) * (3.0f + p->k1 * 4.0f) + u * jaw * 0.35f;
        pv_linef(cx - ca * rad, cy - sa * rad, cx + ca * rad, cy + sa * rad,
                 (i == 6 && p->k4 > 0.35f) ? PV_G : ((i & 1) == 0 ? PV_Y : PV_YD));
    }
    for (i = 0; i < 4; i++) {
        float ph = pv_frac(p->t * (0.65f + p->k3 * 0.45f) + (float)i * 0.25f);
        pv_arc(148.0f, 86.0f + jaw * 0.4f, 8.0f + ph * (48.0f + p->hit * 12.0f), -0.55f, 0.55f,
               (i == 0 && p->k4 > 0.35f) ? PV_G : (ph < 0.35f ? PV_W_C : (ph < 0.7f ? PV_Y : PV_YD)));
    }
}

/* ==================================================== 16. PLAITY VA VCF === */
static void pv_va_vcf(const pv_ctx_t *p)
{
    int i, h, harms = 1 + (int)pv_floor(p->k1 * 4.0f);
    int16_t xs[41], ys[41], xg[41];
    pv_fillbox(88, 124, 64, 14, PV_L, PV_GR);
    for (i = 0; i < 4; i++) pv_rect(96 + i * 15, 138, 3, 9, PV_Y);
    pv_arc(PV_CX, 46.0f, 34.0f, FM_PI, FM_TWO_PI, PV_GR);
    pv_line(86, 46, 86, 124, PV_GR); pv_line(154, 46, 154, 124, PV_GR);
    pv_arc(PV_CX, 46.0f, 30.0f, FM_PI * 1.1f, FM_PI * 1.42f, PV_W_C);
    pv_ell(PV_CX, 44.0f, 28.0f, 6.0f, PV_D, 0); pv_ell(PV_CX, 114.0f, 28.0f, 6.0f, PV_D, 0);
    pv_line(96, 44, 96, 114, PV_YD); pv_line(144, 44, 144, 114, PV_YD);
    if (p->k2 > 0.15f)
        pv_ell(PV_CX, 79.0f, 13.0f + p->k2 * 13.0f, 22.0f + p->k2 * 12.0f, p->k4 > 0.45f ? PV_GD : PV_YF, 0);
    for (i = 0; i <= 40; i++) {
        float u = (float)i * 0.025f, v = 0.0f;
        for (h = 1; h <= harms; h++)
            v += (pv_sin(u * FM_TWO_PI * (1.5f + p->k3 * 1.5f) * (float)h - p->t * 1.5f) / (float)h)
                 * (h == harms ? (1.0f + p->k2 * 1.2f) : 1.0f);
        xs[i] = (int16_t)pv_irnd(PV_CX + (v / (1.0f + fm_fabsf(v))) * (15.0f + p->hit * 4.5f) * pv_sin(u * FM_PI));
        xg[i] = (int16_t)(xs[i] + 1);
        ys[i] = (int16_t)pv_irnd(46.0f + u * 66.0f);
    }
    pv_poly(xg, ys, 41, PV_YD, 0);
    pv_poly(xs, ys, 41, p->hit > 0.35f ? PV_W_C : PV_Y, 0);
    pv_orb(PV_CX, 46.0f, 2.3f, p->k4 > 0.4f ? PV_G : PV_W_C, PV_YD, p->hit > 0.35f);
    pv_orb(PV_CX, 112.0f, 2.3f, p->k4 > 0.4f ? PV_G : PV_W_C, PV_YD, p->hit > 0.35f);
}

/* =================================================== 17. PLAITY PH DIST === */
/* V4-B: S-Bend Sliding Dual Prisms + Fringe Plate */
static PV_NOINLINE void pv_draw_prism(float cx, float cy, float ang, int inv)
{
    int16_t xs[3], ys[3];
    float base = inv ? (FM_PI * 0.5f) : (-FM_PI * 0.5f);
    int k;
    for (k = 0; k < 3; k++) {
        float a = base + ang + (float)k * (FM_TWO_PI / 3.0f);
        xs[k] = (int16_t)pv_irnd(cx + pv_cos(a) * 23.0f);
        ys[k] = (int16_t)pv_irnd(cy + pv_sin(a) * 23.0f);
    }
    pv_fill_poly(xs, ys, 3, PV_FILL, PV_W_C);
}

static void pv_ph_dist(const pv_ctx_t *p)
{
    float shift = (10.0f + p->k2 * 24.0f) * 0.85f, p1y = PV_CY - shift, p2y = PV_CY + shift;
    float tilt = (p->k1 - 0.5f) * 0.55f;
    int n = 3 + pv_irnd(p->k3 * 4.0f), i, y;
    pv_linef(14.0f, p1y - 4.0f, 64.0f, p1y - 4.0f, PV_W_C);
    for (i = 0; i < n; i++) {
        float u = (float)i / (float)(n - 1) - 0.5f;
        uint16_t col = (i == n / 2 && p->k4 > 0.3f) ? PV_G : ((i & 1) == 0 ? PV_Y : PV_YD);
        float ym = p2y + u * (10.0f + p->k1 * 18.0f);
        pv_linef(86.0f, p1y + u * 8.0f, 134.0f, ym, col);
        pv_linef(154.0f, ym, 206.0f, p2y + u * (14.0f + p->k1 * 24.0f) - tilt * 14.0f, col);
    }
    pv_draw_prism(76.0f, p1y, tilt, 1);
    pv_draw_prism(144.0f, p2y, -tilt, 0);
    pv_fillbox(206, 30, 18, 94, PV_BG, PV_GR);
    for (y = 34; y <= 120; y += 3) {
        float v = pv_cos(((float)y - p2y) * (0.14f + p->k1 * 0.2f) + p->k2 * 4.0f - p->t * 1.1f) * 0.5f + 0.5f;
        if (v > 0.42f) pv_line(209, y, 221, y, v > 0.85f ? (p->k4 > 0.35f ? PV_G : PV_W_C) : PV_Y);
    }
}

/* =================================================== 18. PLAITY TERRAIN === */
static PV_NOINLINE float pv_terr_elev(const pv_ctx_t *p, float x, float z)
{
    float a = x + 22.0f, b = z + 8.0f, c = x - 28.0f, d = z - 14.0f;
    return -(pv_exp(-(a * a + b * b) * (1.0f / 1400.0f)) * (32.0f + p->k3 * 22.0f)
           + pv_exp(-(c * c + d * d) * (1.0f / 1200.0f)) * (24.0f + p->k3 * 18.0f));
}

static void pv_terrain(const pv_ctx_t *p)
{
    float rad = 22.0f + p->k1 * 44.0f, ox = (p->k2 - 0.5f) * 34.0f;
    int iz, ix, s;
    for (iz = 0; iz < 12; iz++) {
        float z = pv_lerp(-82.0f, 82.0f, (float)iz * (1.0f / 11.0f));
        float zNext = z + (164.0f / 11.0f);
        int32_t baseY = pv_irnd(pv_proj3(-82.0f, 26.0f, z, PV_CX, PV_CY + 14.0f, 0.42f).y + 24.0f);
        int16_t xs[23], ys[23];
        for (ix = 0; ix <= 22; ix++) {
            float x = pv_lerp(-82.0f, 82.0f, (float)ix * (1.0f / 22.0f));
            pv_p3_t pr = pv_proj3(x, pv_terr_elev(p, x, z) + 22.0f, z, PV_CX, PV_CY + 14.0f, 0.42f);
            xs[ix] = (int16_t)pv_irnd(pr.x); ys[ix] = (int16_t)pv_irnd(pr.y);
            if (ix > 0) pv_occlude_seg(xs[ix - 1], ys[ix - 1], xs[ix], ys[ix], baseY);
        }
        pv_poly(xs, ys, 23, (iz & 1) ? PV_D : PV_YD, 0);
        for (s = 0; s < 36; s++) {
            float a0 = (float)s * (FM_TWO_PI / 36.0f), a1 = a0 + (FM_TWO_PI / 36.0f);
            float x0 = ox + pv_cos(a0) * rad, z0 = pv_sin(a0) * rad;
            float x1 = ox + pv_cos(a1) * rad, z1 = pv_sin(a1) * rad, zm = (z0 + z1) * 0.5f;
            if (zm >= z - 8.0f && zm <= zNext + 8.0f) {
                pv_p3_t q0 = pv_proj3(x0, pv_terr_elev(p, x0, z0) + 21.0f, z0, PV_CX, PV_CY + 14.0f, 0.42f);
                pv_p3_t q1 = pv_proj3(x1, pv_terr_elev(p, x1, z1) + 21.0f, z1, PV_CX, PV_CY + 14.0f, 0.42f);
                pv_linef(q0.x, q0.y, q1.x, q1.y, PV_Y);
            }
        }
    }
    {
        float pa = p->t * 0.85f, rx = ox + pv_cos(pa) * rad, rz = pv_sin(pa) * rad;
        pv_p3_t rp = pv_proj3(rx, pv_terr_elev(p, rx, rz) + 20.0f, rz, PV_CX, PV_CY + 14.0f, 0.42f);
        pv_orb(rp.x, rp.y, 3.0f + p->hit * 1.1f, p->k4 > 0.3f ? PV_G : PV_W_C, PV_YD, 1);
    }
}

/* =================================================== 19. PLAITY STR MCH === */
static void pv_str_mch(const pv_ctx_t *p)
{
    static const float LCFG[3][6] = {
        {46.0f, 14.0f, 36.0f, 22.0f, 0.32f, 0.0f},
        {78.0f, 18.0f, 42.0f, 28.0f, 0.42f, 1.8f},
        {108.0f, 15.0f, 38.0f, 26.0f, 0.28f, 3.6f}
    };
    static const int16_t MX[7] = {0, 0, 54, 116, 178, 239, 239};
    static const int16_t MY[7] = {153, 144, 134, 145, 132, 144, 153};
    int s, li, idx, x;
    for (s = 0; s < 14; s++) pv_psetf(pv_hash(s * 17 + 1) * 239.0f, pv_hash(s * 31 + 3) * 60.0f, PV_D);
    for (li = 0; li < 3; li++) {
        uint16_t col = li == 0 ? PV_YD : (li == 1 ? (p->k4 > 0.3f ? PV_G : PV_W_C) : PV_Y);
        uint16_t ray = li == 0 ? PV_YF : (li == 1 ? (p->k4 > 0.3f ? PV_GD : PV_YD) : PV_YD);
        float lh = LCFG[li][2] + p->k1 * LCFG[li][3];
        int16_t hx[46], hy[46];
        idx = 0;
        for (x = 8; x <= 232 && idx < 46; x += 5) {
            float u = (float)x * (1.0f / 240.0f);
            float by = LCFG[li][0]
                     + pv_sin(u * FM_TWO_PI * (1.2f + p->k2 * 1.4f) + p->t * LCFG[li][4] + LCFG[li][5]) * LCFG[li][1]
                     + pv_cos(u * FM_TWO_PI * 2.5f - p->t * 0.22f + (float)li) * (6.0f + p->k3 * 8.0f);
            float rayH = lh * (0.8f + 0.275f * pv_sin(u * 14.0f + p->t * 0.8f + (float)li)) + p->hit * 8.0f;
            int32_t iby = pv_irnd(by), rt = pv_irnd(by - rayH), rb = pv_irnd(by - rayH * 0.32f);
            if (rt < 18) rt = 18;
            if (rb < 18) rb = 18;
            pv_line(x, iby, x, rt, ray);
            pv_line(x, iby, x, rb, col);
            hx[idx] = (int16_t)x; hy[idx] = (int16_t)iby; idx++;
        }
        pv_poly(hx, hy, idx, (li == 2 && p->hit > 0.35f) ? PV_W_C : col, 0);
    }
    pv_fill_poly(MX, MY, 7, PV_BG, PV_L);
}

/* ================================================== 20. PLAITY CHIPTUNE === */
/* V4-C: Transforming Invader (Scout -> Boss -> Crowned Mothership) + Twin-Channel 8-Bit Ground */
static void pv_chiptune(const pv_ctx_t *p)
{
    static const uint16_t BODY[3][2][6] = {
        { {0x0F8,0x1FC,0x3FE,0x1FC,0x0A8,0x104}, {0x0F8,0x1FC,0x3FE,0x1FC,0x124,0x202} },
        { {0x104,0x1FC,0x3FE,0x7FF,0x3FE,0x202}, {0x104,0x1FC,0x3FE,0x7FF,0x5FD,0x18C} },
        { {0x0F8,0x3FE,0x7FF,0x7FF,0x3FE,0x18C}, {0x0F8,0x3FE,0x7FF,0x7FF,0x5FD,0x154} }
    };
    static const uint16_t EYES[3] = {0x088, 0x088, 0x124};
    int step = ((int)pv_floor(p->t * 1.2f)) & 1, idx = (int)pv_floor(p->k2 * 3.0f), r, c, x, npt = 0;
    int32_t x0 = pv_irnd(81.5f + pv_sin(p->t * 0.38f) * 24.0f), y0 = pv_irnd(27.0f - p->hit * 4.0f);
    int16_t px[74], py1[74], py2[74];
    float pw = 0.16f + p->k1 * 0.68f, f2 = 2.0f + pv_floor(p->k3 * 2.0f);
    if (idx > 2) idx = 2;
    for (r = 0; r < 6; r++) {
        uint16_t row = BODY[idx][step][r], eye = (r == 2) ? EYES[idx] : 0u;
        for (c = 0; c < 11; c++) {
            uint16_t bit = (uint16_t)(1u << (10 - c));
            if (row & bit)
                pv_rect(x0 + c * 7, y0 + r * 7, 6, 6, (eye & bit) ? (p->k4 > 0.25f ? PV_G : PV_W_C) : (r == 0 ? PV_W_C : PV_Y));
        }
    }
    for (x = 12; x <= 228 && npt < 74; x += 3) {
        float u = (float)x * (1.0f / 216.0f);
        float ph1 = pv_frac(u * (float)(2 + idx) - p->t * 0.22f);
        float ph2 = pv_frac(u * f2 - p->t * 0.16f);
        float tri = pv_floor((fm_fabsf(ph2 * 4.0f - 2.0f) - 1.0f) * 3.0f + 0.5f) * (1.0f / 3.0f);
        px[npt] = (int16_t)x;
        py1[npt] = (int16_t)(114 + (ph1 < pw ? -9 : 9));
        py2[npt] = (int16_t)pv_irnd(136.0f + tri * 7.0f);
        npt++;
    }
    pv_poly(px, py2, npt, p->k4 > 0.35f ? PV_GD : PV_YD, 0);
    pv_poly(px, py1, npt, PV_Y, 0);
}

/* ========================================== 21–23. PLAITY SIX-OP 1 / 2 / 3 === */
typedef struct { pv_p3_t pr; float r; uint16_t col; uint8_t hot; } pv_node_t;

static PV_NOINLINE void pv_set_node(pv_node_t *o, pv_p3_t pr, float r, uint16_t col, int hot)
{
    o->pr = pr; o->r = r; o->col = col; o->hot = (uint8_t)hot;
}

static PV_NOINLINE void pv_sort_draw_nodes(pv_node_t *nd, int n)
{
    int i, j;
    for (i = 1; i < n; i++) {
        pv_node_t v = nd[i]; j = i - 1;
        while (j >= 0 && nd[j].pr.z > v.pr.z) { nd[j + 1] = nd[j]; j--; }
        nd[j + 1] = v;
    }
    for (i = 0; i < n; i++) pv_orb(nd[i].pr.x, nd[i].pr.y, nd[i].r * nd[i].pr.p, nd[i].col, PV_YD, nd[i].hot);
}

static PV_NOINLINE pv_p3_t pv_ring_pt(float ox, float oz, float r, float a, float inc, float yaw, float el)
{
    float x0 = pv_cos(a) * r, s0 = pv_sin(a) * r;
    float y0 = s0 * pv_sin(inc), z0 = s0 * pv_cos(inc);
    float cy = pv_cos(yaw), sy = pv_sin(yaw);
    return pv_proj3(ox + x0 * cy - z0 * sy, y0, oz + x0 * sy + z0 * cy, PV_CX, PV_CY, el);
}

static PV_NOINLINE void pv_ring3(float ox, float oz, float r, float inc, float yaw, float el, uint16_t col)
{
    int16_t xs[33], ys[33];
    float si = pv_sin(inc), ci = pv_cos(inc), cy = pv_cos(yaw), sy = pv_sin(yaw);
    int s;
    for (s = 0; s <= 32; s++) {
        float a = (float)s * (FM_TWO_PI * 0.03125f);
        float x0 = pv_cos(a) * r, s0 = pv_sin(a) * r;
        pv_p3_t pr = pv_proj3(ox + x0 * cy - s0 * ci * sy, s0 * si, oz + x0 * sy + s0 * ci * cy, PV_CX, PV_CY, el);
        xs[s] = (int16_t)pv_irnd(pr.x); ys[s] = (int16_t)pv_irnd(pr.y);
    }
    pv_poly(xs, ys, 33, col, 1);
}

/* 21. SIX-OP 1 — V4-C Hybrid: Coaxial Single-Sun Deep-Space Orrery */
static void pv_six_op_1(const pv_ctx_t *p)
{
    pv_node_t ops[6];
    int g, k, idx = 0;
    for (g = 0; g < 2; g++) {
        float r = g ? 74.0f : 48.0f;
        float inc = (g ? -0.26f : 0.22f) + (p->k1 - 0.5f) * 0.24f;
        float yaw = p->t * (g ? -0.06f : 0.08f) + p->k3 * 1.6f;
        pv_ring3(0.0f, 0.0f, r, inc, yaw, 0.28f, g ? PV_D : PV_YD);
        for (k = 0; k < 3; k++) {
            float a = p->t * (g ? -0.11f : 0.16f) + (float)k * (FM_TWO_PI / 3.0f) + (float)g * 0.5f;
            pv_set_node(&ops[idx++], pv_ring_pt(0.0f, 0.0f, r, a, inc, yaw, 0.28f),
                        g ? 2.9f : 3.8f, (g && k == 0 && p->k4 > 0.35f) ? PV_G : (g ? PV_W_C : PV_Y), !g && p->hit > 0.4f);
        }
    }
    for (k = 0; k < 3; k++) {
        int dst = (k + (int)pv_floor(p->k2 * 3.0f)) % 3;
        pv_dlinef(ops[3 + k].pr.x, ops[3 + k].pr.y, ops[dst].pr.x, ops[dst].pr.y, PV_YF);
    }
    pv_orb(PV_CX, PV_CY, 4.4f + p->hit * 1.5f, PV_W_C, PV_Y, 1);
    pv_sort_draw_nodes(ops, 6);
}

/* 22. SIX-OP 2 — V4-B Calm Binary Dual-Sun Relay Orrery */
static void pv_six_op_2(const pv_ctx_t *p)
{
    float el = 0.30f + p->k3 * 0.16f, sep = 22.0f + p->k1 * 22.0f, bAng = p->t * 0.13f + p->k3 * 1.5f;
    pv_p3_t s1 = pv_proj3( pv_cos(bAng) * sep, 0.0f,  pv_sin(bAng) * sep, PV_CX, PV_CY, el);
    pv_p3_t s2 = pv_proj3(-pv_cos(bAng) * sep, 0.0f, -pv_sin(bAng) * sep, PV_CX, PV_CY, el);
    pv_node_t nd[6];
    int i;
    pv_ring3(0.0f, 0.0f, 76.0f, 0.0f, 0.0f, el, PV_L);
    pv_linef(s1.x, s1.y, s2.x, s2.y, p->k4 > 0.35f ? PV_G : PV_YD);
    pv_set_node(&nd[0], s1, 5.2f + p->hit * 1.4f, PV_Y, p->hit > 0.35f);
    pv_set_node(&nd[1], s2, 5.2f + p->hit * 1.4f, PV_W_C, p->hit > 0.35f);
    for (i = 0; i < 4; i++) {
        float r = (i & 1) ? 76.0f : 52.0f;
        float a = p->t * (0.1f + (float)i * 0.025f) * ((i & 1) ? -1.0f : 1.0f) + (float)i * 1.57f;
        pv_p3_t pr = pv_proj3(pv_cos(a) * r, pv_sin(a * 2.0f) * (6.0f + p->k2 * 10.0f), pv_sin(a) * r, PV_CX, PV_CY, el);
        pv_p3_t tgt = (i & 1) ? s2 : s1;
        pv_dlinef(pr.x, pr.y, tgt.x, tgt.y, PV_YF);
        pv_set_node(&nd[2 + i], pr, 2.8f, (i == 3 && p->k4 > 0.4f) ? PV_G : PV_GR, 0);
    }
    pv_sort_draw_nodes(nd, 6);
}

/* 23. SIX-OP 3 — V4-A Tri-Ring Trefoil Venn Orrery */
static void pv_six_op_3(const pv_ctx_t *p)
{
    float el = 0.34f + p->k3 * 0.12f, off = 18.0f + (1.0f - p->k1) * 16.0f, baseA = p->t * 0.08f + p->k3 * 1.2f;
    pv_node_t nd[9];
    int ri, k, idx = 0;
    for (ri = 0; ri < 3; ri++) {
        float ra = baseA + (float)ri * (FM_TWO_PI / 3.0f);
        float cx3 = pv_cos(ra) * off, cz3 = pv_sin(ra) * off;
        pv_ring3(cx3, cz3, 38.0f, 0.0f, 0.0f, el, (ri == 2 && p->k4 > 0.35f) ? PV_GD : (ri == 0 ? PV_YD : PV_D));
        pv_set_node(&nd[idx++], pv_proj3(cx3, 0.0f, cz3, PV_CX, PV_CY, el), 3.6f + p->hit * 1.1f,
                    (ri == 2 && p->k4 > 0.35f) ? PV_G : (ri == 0 ? PV_Y : PV_W_C), p->hit > 0.4f);
        for (k = 0; k < 2; k++) {
            float a = p->t * ((ri & 1) ? -0.14f : 0.16f) + (float)k * FM_PI + (float)ri * 1.1f;
            pv_set_node(&nd[idx++], pv_proj3(cx3 + pv_cos(a) * 38.0f, pv_sin(a) * (4.0f + p->k2 * 8.0f), cz3 + pv_sin(a) * 38.0f, PV_CX, PV_CY, el),
                        2.7f, (ri == 2 && k == 0 && p->k4 > 0.4f) ? PV_G : (k == 0 ? PV_W_C : PV_Y), 0);
        }
    }
    pv_sort_draw_nodes(nd, 9);
}

/* =================================================== Top-Level Dispatch === */
static float pv_anim_t;
static float pv_hit_env;
static uint32_t pv_last_ms;
static uint32_t pv_last_attacks;

static void draw_plaity_viz(int algo)
{
    typedef void (*pv_fn_t)(const pv_ctx_t *);
    static const pv_fn_t TBL[24] = {
        pv_virt_an, pv_wavshp, pv_fm, pv_grain, pv_wavtbl, pv_string,
        pv_swarm, pv_modal, pv_additive, pv_chord, pv_noise, pv_particle,
        pv_bass_dr, pv_snare, pv_hihat, pv_speech, pv_va_vcf, pv_ph_dist,
        pv_terrain, pv_str_mch, pv_chiptune, pv_six_op_1, pv_six_op_2, pv_six_op_3
    };
    float k[4], env = 0.0f;
    uint32_t now = plat_ms();
    float dt = pv_last_ms ? (float)(now - pv_last_ms) * 0.001f : 0.0f;
    int i, eng = osc_to_plaits_engine(algo);
    pv_ctx_t p;

    pv_last_ms = now;
    if (dt > 0.1f) dt = 0.1f;
    pv_anim_t += dt;
    if (pv_anim_t > 3600.0f) pv_anim_t -= 3600.0f;
    if (voice_attacks != pv_last_attacks) { pv_last_attacks = voice_attacks; pv_hit_env = 1.0f; }
    for (i = 0; i < POLY; i++) {
        if (voices[i].note != NOTE_NONE) {
            float e = (patch.env_mode == ENVMODE_GATE) ? voices[i].gate_vca : voices[i].env.value;
            if (e > env) env = e;
        }
    }
    if (env > pv_hit_env) pv_hit_env = env;
    else pv_hit_env *= (1.0f - fm_clampf(dt * 2.8f, 0.0f, 0.5f));
    if (pv_hit_env < 0.005f) pv_hit_env = 0.0f;

    sel_osc_k_now(k);
    for (i = 0; i < 4; i++) sel_prev_k[i] = k[i];
    sel_preview_dirty = 0;
    sel_prev_at = now;

    p.k1 = k[0]; p.k2 = k[1]; p.k3 = k[2]; p.k4 = k[3];
    p.t = pv_anim_t; p.hit = pv_hit_env;
    if (eng >= 0 && eng < 24) TBL[eng](&p);
}
