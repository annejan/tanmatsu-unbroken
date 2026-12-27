// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// The ways of the line, scene by scene. All of them are one polyline: where it must go back, it goes back over itself.
#include "scenes.h"

int spline(const float (*v)[2], int n, int each, pt* o) {      // Catmull-Rom
    int k = 0;
    for (int i = 0; i < n - 1; i++) {
        const float *a = v[i ? i - 1 : 0], *b = v[i], *c = v[i + 1], *d = v[i + 2 < n ? i + 2 : n - 1];
        for (int j = 0; j < each; j++) { const float t = (float)j / (float)each, t2 = t * t, t3 = t2 * t; float p[2];
            for (int q = 0; q < 2; q++) p[q] = .5f * (2 * b[q] + (c[q] - a[q]) * t + (2 * a[q] - 5 * b[q] + 4 * c[q] - d[q]) * t2 + (3 * b[q] - a[q] - 3 * c[q] + d[q]) * t3);
            o[k++] = at(p[0], p[1], 0, 1, 0); }
    }
    o[k++] = at(v[n - 1][0], v[n - 1][1], 0, 1, 0); return k;
}
INLINE float heard(const int8_t* s, int size, float i) { if (i < 0 || i >= (float)(size - 1)) return 0; const int k = (int)i; return mixf(s[k], s[k + 1], i - (float)k) / 127.0f; }

// ---- 0: the dot, the line, the wave. The wave is the lead voice itself, 40 ms of it ----
int scene_wave(float t, pt* p) {
    const float bar = t / BAR, kick = fexpn(fract(t / (2 * BEAT)) * 5); enum { N = 268 };
    const float head = bar < 2 ? 100 : mixf(100, 860, smooth(2, 3.8f, bar)), tail = mixf(100, -40, smooth(3.2f, 4.4f, bar));
    if (bar < 2) { const float on = bar < .5f ? smooth(.05f, .4f, bar) * .35f : .45f + .55f * kick; p[0] = at(100, 240, 4 + 5 * (bar < .5f ? 0 : kick), on, 20); return 1; }
    const float amp = 150 * smooth(3.6f, 5.5f, bar) * (1 + .3f * smooth(5.5f, 8, bar)); const int size = song.frames / LEAD_DIV; float from = t * RATE / LEAD_DIV - 230;
    int at_ = (int)maxf(from, 0); for (int i = 0; i < 400 && at_ + 1 < size; i++, at_++) { const int a = song.phase[at_], b = song.phase[at_ + 1]; if (b < a) { from = (float)at_ + (float)(256 - a) / (float)(256 - a + b); break; } }      // it starts where the oscillator does, so the wave stands still
    for (int i = 0; i < N; i++) {
        const float f = (float)i / (N - 1), x = mixf(tail, head, f), e = smooth(-20, 150, x) * (1 - smooth(650, 820, x));
        p[i] = at(x, 240 - amp * e * heard(song.lead, size, from + x * .30f), 3.2f, .8f, fract(.05f + f * .9f) * 250);
    }
    if (bar < 4.2f) { const float k = 1 - smooth(3.7f, 4.2f, bar); for (int i = 0; i < 8; i++) p[N - 8 + i].r += k * (float)i * .8f; }
    return N;
}

// ---- 1: the title, written ----
static pt title_pts[1400]; static int title_n;
static void title_make(void) {
    static const float u[][2] = {{0, 0}, {.22f, .45f}, {.42f, 1}, {.38f, .4f}, {.55f, .02f}, {.85f, .18f}, {1.04f, 1}, {1.02f, .4f}, {1.16f, .02f}, {1.4f, .22f}};
    static const float n[][2] = {{0, .22f}, {.2f, .72f}, {.34f, 1}, {.40f, .7f}, {.40f, .02f}, {.46f, .5f}, {.72f, 1}, {.94f, .82f}, {.96f, .3f}, {1.12f, .02f}, {1.36f, .22f}};
    static const float b[][2] = {{0, .22f}, {.28f, .95f}, {.50f, 1.75f}, {.38f, 2.15f}, {.22f, 1.75f}, {.20f, .7f}, {.32f, .08f}, {.62f, .03f}, {.84f, .42f}, {.74f, .86f}, {.62f, .98f}, {.78f, .82f}, {1.1f, .86f}};
    static const float r[][2] = {{0, .86f}, {.12f, 1.12f}, {.26f, .98f}, {.56f, .96f}, {.60f, .60f}, {.60f, .22f}, {.76f, .0f}, {1.0f, .22f}};
    static const float o[][2] = {{0, .22f}, {.35f, .78f}, {.66f, .98f}, {.36f, .90f}, {.20f, .46f}, {.42f, .03f}, {.76f, .12f}, {.90f, .55f}, {.72f, .96f}, {.80f, .84f}, {1.16f, .80f}};
    static const float k[][2] = {{0, .80f}, {.26f, 1.25f}, {.42f, 1.85f}, {.30f, 2.15f}, {.16f, 1.75f}, {.14f, .8f}, {.14f, .0f}, {.22f, .55f}, {.52f, 1}, {.72f, .82f}, {.52f, .56f}, {.28f, .5f}, {.50f, .38f}, {.70f, .06f}, {.90f, .02f}, {1.1f, .22f}};
    static const float e[][2] = {{0, .22f}, {.36f, .42f}, {.66f, .70f}, {.56f, 1.0f}, {.30f, .80f}, {.24f, .36f}, {.46f, .02f}, {.76f, .08f}, {1.02f, .30f}};
    static const float n2[][2] = {{0, .30f}, {.16f, .74f}, {.30f, 1}, {.36f, .7f}, {.36f, .02f}, {.42f, .5f}, {.68f, 1}, {.90f, .82f}, {.92f, .3f}, {1.08f, .02f}, {1.5f, .14f}, {2.0f, .0f}};
    static const struct { const float (*v)[2]; int n; float w; } word[] = {{u, 10, 1.4f}, {n, 11, 1.36f}, {b, 13, 1.1f}, {r, 8, 1.0f}, {o, 11, 1.16f}, {k, 16, 1.1f}, {e, 9, 1.02f}, {n2, 12, 2}};
    static float all[100][2]; int c = 0; float x = 0; const float S = 78, X0 = 400 - 4.68f * S, Y0 = 292;
    all[c][0] = -60; all[c++][1] = Y0; all[c][0] = X0 * .5f; all[c++][1] = Y0 + 6;
    for (int i = 0; i < 8; i++) { for (int j = i ? 1 : 0; j < word[i].n; j++) { const float px = x + word[i].v[j][0], py = word[i].v[j][1]; all[c][0] = X0 + (px + py * .16f) * S; all[c++][1] = Y0 - py * S; } x += word[i].w; }
    all[c][0] = 860; all[c++][1] = Y0; title_n = spline((const float(*)[2])all, c, 10, title_pts);
}
int scene_title(float t, pt* p) {
    const float bar = t / BAR; for (int i = 0; i < title_n; i++) {
        const float f = (float)i / (float)title_n, w = fsin(f * 40 - t * 5) * 1.6f, run = fexpn(20 * fabsf(fract(t / (2 * BAR)) * 1.3f - f - .1f));
        p[i] = at(title_pts[i].x, title_pts[i].y + w, 4.2f + 3.2f * run * smooth(10, 10.5f, bar), .82f + .18f * run, fract(f * .96f + .02f) * 250);
    }
    return title_n;
}

// ---- 2: the walk ----
static pt* P; static int N; static float Ox, Oy, Sc;             // a pen in units of the walk's world, y up
static void put(float x, float y) { P[N++] = at(Ox + x * Sc, Oy - y * Sc, 3.0f, .8f, 0); }
static void puts2(const float (*v)[2], int n, float x, float y) { for (int i = 0; i < n; i++) put(x + v[i][0], y + v[i][1]); }
static void ring(float x, float y, float r, float a0, int n) { for (int i = 0; i <= n; i++) { const float a = a0 - PI2 * (float)i / (float)n; put(x + r * fcos(a), y + r * fsin(a)); } }
static void ground_to(float* from, float to) { while (*from + 26 < to) { *from += 24; put(*from, 0); } *from = to; put(to, 0); }
static void hill(float x, float w, float h) { for (int i = 0; i <= 24; i++) { const float f = (float)i / 24; put(x + w * f, h * powf(fsin(f * 3.14159f), 1.6f)); } }
static void house(float x) { static const float v[][2] = {{0, 0}, {0, 64}, {-12, 60}, {44, 112}, {62, 96}, {62, 120}, {76, 120}, {76, 83}, {100, 60}, {88, 64}, {88, 0}, {66, 0}, {66, 40}, {44, 40}, {44, 0}, {88, 0}}; puts2(v, 16, x, 0); }
static void tree(float x, float h, float t) {
    const float sway = 3 * fsin(t * 1.7f + x); put(x, 0); put(x + 3, h * .45f);
    for (int i = 0; i <= 40; i++) { const float a = -1.35f - PI2 * (float)i / 40, r = h * (.30f + .035f * fabsf(fsin(a * 3.5f))); put(x + 6 + sway * (1 + fsin(a)) * .6f + r * fcos(a), h * .74f + r * 1.05f * fsin(a)); }
    put(x + 10, h * .45f); put(x + 13, 0);
}
static void mill(float x, float t) {
    put(x, 0); put(x + 16, 96); put(x + 14, 100); put(x + 22, 114); put(x + 37, 119); const float cx = x + 37, cy = 104, turn = -t * PI2 / (4 * BEAT); put(cx, cy);
    for (int b = 0; b < 4; b++) { const float a = turn + (float)b * PI2 / 4, c = fcos(a), s = fsin(a), w = 15; put(cx, cy); put(cx + 80 * c, cy + 80 * s); put(cx + 80 * c - w * s, cy + 80 * s + w * c); put(cx + 18 * c - w * s, cy + 18 * s + w * c); put(cx + 18 * c, cy + 18 * s); put(cx, cy); }
    put(x + 37, 119); put(x + 52, 114); put(x + 60, 100); put(x + 58, 96); put(x + 74, 0);
}
static void cat(float x, float t) {      // it sits with its back to us; the tail keeps the beat
    static const float v[][2] = {{0, 0}, {-3, 16}, {3, 34}, {12, 46}, {8, 56}, {8, 70}, {15, 63}, {23, 63}, {30, 70}, {30, 56}, {26, 46}, {35, 34}, {41, 16}, {38, 0}}; pt q[80]; const int n = spline(v, 14, 5, q); for (int i = 0; i < n; i++) put(x + q[i].x, q[i].y);
    const float w = fsin(t * PI2 / (2 * BEAT)); for (int i = 0; i <= 10; i++) { const float f = (float)i / 10; put(x + 38 + 34 * f, 3 + 26 * f * f + 8 * w * f * fsin(f * 3)); } for (int i = 10; i >= 0; i--) { const float f = (float)i / 10; put(x + 38 + 34 * f, 3 + 26 * f * f + 8 * w * f * fsin(f * 3)); }
    put(x + 38, 0);
}
static void church(float x) { static const float v[][2] = {{0, 0}, {0, 88}, {-5, 88}, {15, 150}, {15, 166}, {9, 160}, {21, 160}, {15, 166}, {15, 150}, {35, 88}, {30, 88}, {30, 56}, {104, 56}, {116, 30}, {110, 32}, {110, 0}, {84, 0}, {84, 26}, {77, 36}, {70, 26}, {70, 0}, {110, 0}}; puts2(v, 22, x, 0); }
static void bridge(float x) { for (int i = 0; i <= 20; i++) { const float f = (float)i / 20; put(x + 190 * f, 46 * fsin(f * 3.14159f)); } for (int i = 20; i >= 0; i--) { const float f = (float)i / 20; put(x + 25 + 140 * f, 30 * fsin(f * 3.14159f)); } put(x + 190, 0); }
static void limb(float x0, float y0, float a, float b, float l1, float l2, float out[4]) { out[0] = x0 + l1 * fsin(a); out[1] = y0 - l1 * fcos(a); out[2] = out[0] + l2 * fsin(b); out[3] = out[1] - l2 * fcos(b); }
static float walked(float t) { const float a = t - B_WALK * BAR, b = t - (B_BIKE - .4f) * BAR; return 96 * a + (b > 0 ? b < 2 ? 42 * b * b : 168 * (b - 1) : 0); }
static float hop(float t) { const float bar = t / BAR; const float s = fract(bar * 4 + .0f); if (bar > 14.9f && bar < 15.4f) return 0; return bar > 16.75f && bar < 17.0f ? fsin(s * 3.14159f) * 34 : 0; }
static void walker(float x, float t, float air) {
    const float ph = t * 3.14159f / BEAT, leg = 30, bob = 2.2f * fabsf(fcos(ph)); float L[2][4], A[2][4], low = 1e9f;
    for (int i = 0; i < 2; i++) { const float q = ph + (float)i * 3.14159f, a = .52f * fsin(q) + .06f, bend = .95f * powf(maxf(0, fcos(q - .25f)), 1.3f); limb(0, 0, a + bend * .35f, a - bend, leg, leg, L[i]); if (L[i][3] < low) low = L[i][3]; }
    const float hy = -low + air, lean = 5 + bob * .5f, sy = hy + 40; const int s = L[0][3] < L[1][3] ? 0 : 1;
    for (int i = 0; i < 2; i++) { const float q = ph + (float)(1 - i) * 3.14159f, a = .55f * fsin(q); limb(x + lean, sy, a, a + .45f, 19, 19, A[i]); }
    #define LEG(i) (x + L[i][0]), (hy + L[i][1])
    #define FOOT(i) (x + L[i][2]), (hy + L[i][3])
    put(x + L[s][2], 0); put(FOOT(s)); put(LEG(s)); put(x, hy); put(x + lean * .6f, hy + 22); put(x + lean, sy);
    for (int i = 0; i < 2; i++) { put(A[i][0], A[i][1]); put(A[i][2], A[i][3]); put(A[i][0], A[i][1]); put(x + lean, sy); }
    put(x + lean + 1, sy + 7); ring(x + lean + 2, sy + 20, 12.5f, -1.6f, 16); put(x + lean + 1, sy + 7); put(x + lean, sy); put(x + lean * .6f, hy + 22); put(x, hy);
    put(LEG(1 - s)); put(FOOT(1 - s)); put(x + L[1 - s][2] + 8, hy + L[1 - s][3] + 2); put(FOOT(1 - s)); put(LEG(1 - s)); put(x, hy); put(LEG(s)); put(FOOT(s)); put(x + L[s][2] + 8, maxf(hy + L[s][3], 0)); put(x + L[s][2] + 8, 0);
}
enum { WHEEL_R = 34, WHEEL_X = 52 };
static float home = -1;                         // the way home, in the last scene: how far it has rolled
static float wheel_turn(float t) { return (home >= 0 ? home : walked(t)) / WHEEL_R; }
static int wheel_from, wheel_to;
static void wheel(float x, float t, bool front) {   // from the ground, once round, the hub, two spokes over and back, the hub
    if (front) { put(x, WHEEL_R); }
    else { put(x, 0); ring(x, WHEEL_R, WHEEL_R, -1.5708f, 40); put(x, WHEEL_R); }
    for (int i = 0; i < 3; i++) { const float a = -wheel_turn(t) + (float)i * PI2 / 6, c = (WHEEL_R - 1) * fcos(a), s = (WHEEL_R - 1) * fsin(a); put(x + c, WHEEL_R + s); put(x - c, WHEEL_R - s); put(x, WHEEL_R); }
    if (front) { wheel_from = N; ring(x, WHEEL_R, WHEEL_R, -1.5708f, 60); wheel_to = N; put(x, 0); }
}
static void knee(float hx, float hy, float fx, float fy, float l, float* kx, float* ky) { const float dx = fx - hx, dy = fy - hy, d = minf(sqrtf(dx * dx + dy * dy), 2 * l - .1f), h = sqrtf(l * l - d * d / 4); *kx = hx + dx / 2 - dy / d * h; *ky = hy + dy / 2 + dx / d * h; if (*kx < hx + dx / 2) { *kx = hx + dx / 2 + dy / d * h; *ky = hy + dy / 2 - dx / d * h; } }
static void cyclist(float x, float t) {
    const float ped = -t * 3.14159f / BEAT, cx = x - 4, cy = 31, sx = x - 22, sy = 78, hx = x + 34, hy = 82, seat = 88, bob = 1.5f * fsin(ped * 2);
    wheel(x - WHEEL_X, t, false); put(sx + 4, sy - 12); put(cx, cy); put(x - WHEEL_X, WHEEL_R); put(cx, cy); put(sx, sy); put(sx + 3, sy - 8); put(hx - 2, hy - 10); put(cx, cy); put(sx, sy); put(sx, seat + bob);
    for (int i = 0; i < 2; i++) { const float a = ped + (float)i * 3.14159f, fx = cx + 13 * fcos(a), fy = cy + 13 * fsin(a); float kx, ky; knee(sx, seat + bob, fx, fy, 35, &kx, &ky); put(kx, ky); put(fx, fy); put(fx + 9, fy); put(fx, fy); put(kx, ky); put(sx, seat + bob); }
    const float nx = x + 4, ny = 126 + bob; put(sx + 10, seat + 20 + bob); put(nx, ny); put(nx + 6, ny + 7); ring(nx + 9, ny + 19, 12.5f, -1.9f, 16); put(nx + 6, ny + 7); put(nx, ny); put(x + 16, 100 + bob); put(hx + 4, hy + 10); put(hx - 4, hy + 11); put(hx + 4, hy + 10); put(hx, hy); wheel(x + WHEEL_X, t, true);
}
static float zoom_at(float t) { return smooth(22.6f, 24.0f, t / BAR); }
int scene_walk(float t, pt* p) {
    P = p; N = 0; const float me = walked(t), z = zoom_at(t), bar = t / BAR, ride = smooth(B_BIKE - .35f, B_BIKE + .1f, bar);
    // the camera goes in on the front wheel, until it is as large as the record
    Sc = 1.28f * powf(218.0f / (WHEEL_R * 1.28f), z); const float fx = me + WHEEL_X, sx = mixf(330 + WHEEL_X * 1.28f, 400, z), sy = mixf(330 - WHEEL_R * 1.28f, 240, z); Ox = sx - fx * Sc; Oy = sy + WHEEL_R * Sc;
    const float left = me - (460 / Sc + 60) * 1.05f, right = me + 640 / Sc + 60; float g = floorf(left / 24) * 24; put(g, 0); bool done = false;
    // the things on the way, each on its own piece of ground
    static const struct { float x, w; int what; float a; } things[] = {
        {-330, 180, 1, 40}, {-60, 26, 3, 88}, {210, 100, 2, 0}, {345, 22, 3, 96}, {440, 20, 3, 74}, {520, 74, 4, 0}, {690, 72, 5, 0}, {810, 200, 1, 62}, {1050, 116, 6, 0}, {1200, 22, 3, 90}, {1262, 100, 2, 0}, {1410, 190, 7, 0}, {1660, 22, 3, 98}, {1730, 22, 3, 80}, {1800, 74, 4, 0}, {1960, 240, 1, 84}, {2260, 100, 2, 0}, {2380, 100, 2, 0}, {2510, 116, 6, 0}, {2680, 22, 3, 90}, {2760, 74, 4, 0}, {2900, 74, 4, 0}, {3060, 190, 7, 0}, {3300, 72, 5, 0}, {3420, 22, 3, 96}, {3500, 220, 1, 70}, {3760, 100, 2, 0}, {3900, 22, 3, 80}, {3960, 22, 3, 104}, {4040, 116, 6, 0}, {4240, 74, 4, 0}, {4400, 100, 2, 0}, {4540, 22, 3, 90} };
    static pt one[400], two[400]; int who = -1; (void)who;
    #define ME() do { ground_to(&g, me - 30); if (ride <= 0) walker(me, t, hop(t)); else if (ride >= 1) cyclist(me, t); else { const int n0 = N; walker(me, t, 0); const int na = N - n0; memcpy(one, p + n0, (size_t)na * sizeof(pt)); N = n0; cyclist(me, t); const int nb = N - n0; memcpy(two, p + n0, (size_t)nb * sizeof(pt)); for (int j = 0; j < nb; j++) { const float ia = (float)j * (float)(na - 1) / (float)(nb - 1); const int k = (int)ia; const pt* a = &one[k]; const pt* b = &one[k + 1 < na ? k + 1 : k]; p[n0 + j].x = mixf(mixf(a->x, b->x, ia - (float)k), two[j].x, ride); p[n0 + j].y = mixf(mixf(a->y, b->y, ia - (float)k), two[j].y, ride); } } \
        const int m1 = N; for (int j = m0; j < m1; j++) { p[j].c = 60; p[j].r = 3.6f; } g = me + 40; put(g, 0); done = true; } while (0)
    for (int i = 0; i < (int)(sizeof things / sizeof *things); i++) {
        const float x = things[i].x, w = things[i].w; if (x + w + 40 < left) continue; if (x - 40 > right) break; const int m0 = N;
        if (!done && me < x - 20) ME();
        const float rise = smooth(right + 20, right - 210 / maxf(Sc, .5f), x);      // it grows out of the ground as it comes
        if (x < g) g = x; ground_to(&g, x); const int from = N;
        switch (things[i].what) { case 1: hill(x, w, things[i].a); break; case 2: house(x); break; case 3: tree(x, things[i].a, t); break; case 4: mill(x, t); break; case 5: cat(x, t); break; case 6: church(x); break; default: bridge(x); }
        for (int j = from; j < N; j++) { p[j].y = Oy - (Oy - p[j].y) * rise; { const float d = (p[j].x - Ox) / Sc - me; p[j].b = .34f + .22f * smooth(50, 170, d < 0 ? -d : d); } p[j].c = 6 + fract((float)i * .37f) * 34; p[j].r = 2.1f; }
        g = x + w; put(g, 0);
    }
    { const int m0 = N; if (!done) ME(); }
    ground_to(&g, right); const float fade = 1 - smooth(.35f, .9f, z);
    if (z > 0) for (int i = 0; i < N; i++) { const bool rim = i >= wheel_from && i < wheel_to; if (!rim) p[i].b *= fade; else { p[i].r = mixf(p[i].r, 5, z); } }
    for (int i = 0; i < N; i++) p[i].r *= mixf(1, 1.6f, z * (1 - z) * 2);
    return N;
}

void walk_wet(float t, float x[2], float* push) {
    const float me = walked(t), ride = smooth(B_BIKE - .35f, B_BIKE + .1f, t / BAR), step = fract(t / BEAT + .5f); x[0] = Ox + (me - WHEEL_X * ride) * Sc; x[1] = Ox + (me + WHEEL_X * ride) * Sc; *push = mixf(hop(t) > 0 ? 0 : 3.2f * fexpn(step * 3), 3.6f, ride);
}

// ---- 3: the record. The groove is the music itself: what the needle hears is what is cut under it ----
#define TURN 1.8f                           // a turn at 33 1/3
float scene_reach;
static struct { float t, now, ct, st, cs, sn, zoom, lift, beat; int size, m; pt* p; } R_;
INLINE pt on_disc(float X, float Y, float Z, float r, float b, float c) {
    const float ax = X * R_.cs - Y * R_.sn, ay = X * R_.sn + Y * R_.cs, yy = ay * R_.ct - Z * R_.st, zz = ay * R_.st + Z * R_.ct, q = 760 * R_.zoom / (760 - zz); return at(400 + ax * q, 240 + 24 * R_.st + yy * q, r * q, b, c);
}
#define NEEDLE (-.62f)
#define OUTER 218.0f
#define PITCH 15.5f
enum { STEPS = 200, FRESH = 3 * 360 };                              // the first three turns from the needle on have a point every 5 ms, older ones every 10
static HOT void groove_half(int who) {
    const float step = 1.0f / STEPS, now = R_.now, st = R_.st, lift = R_.lift, beat = R_.beat; const int m = R_.m, a_ = who ? m / 2 : 0, b_ = who ? m : m / 2;
    for (int i = a_; i < b_; i++) {
        const float u = i < FRESH ? (float)i * step : (float)(2 * i - FRESH) * step, at_ = now - u, a = NEEDLE + PI2 * u / TURN, r = OUTER - PITCH * at_ / TURN; const float s = at_ > 0 ? heard(song.groove, R_.size, (R_.t - u) * 441) : 0;
        const float rr = minf(r, OUTER) + s * 7.0f * (1 - .55f * st), up = s * 30 * st + lift * lift * u * 26 * fsin(u * 1.3f + R_.t * 2);
        R_.p[i] = on_disc(rr * fcos(a), rr * fsin(a), up, 2.5f + (i < 40 ? (float)(40 - i) * .06f * (1 + beat) : 0), minf(1, .62f + .38f * fexpn(u * 1.1f) + (s < 0 ? -s : s) * .4f), minf(4 + 250 * (1 - fexpn(u * .24f)), 250));
    }
}
int scene_record(float t, pt* p) {
    const float bar = t / BAR, t0 = B_RECORD * BAR, tilt = 1.02f * smooth(25.6f, 28, bar) * (1 - smooth(30.6f, 32.2f, bar)), spin = .5f * fsin((bar - 24) * .5f) * smooth(26, 28, bar); int n = 0;
    R_.t = t; R_.now = t - t0; R_.ct = fcos(tilt); R_.st = fsin(tilt); R_.cs = fcos(spin); R_.sn = fsin(spin); R_.zoom = 1 + .24f * smooth(27, 30, bar) * (1 - smooth(30.6f, 32, bar)); R_.lift = smooth(30.8f, 32.6f, bar); R_.beat = song_kick(t); R_.size = song.frames / GROOVE_DIV;
    // the arm: from outside the picture to the needle, and there it is the groove
    const float now = maxf(R_.now, 0), rn = OUTER - PITCH * now / TURN, nx = rn * fcos(NEEDLE), ny = rn * fsin(NEEDLE); const float arm = (1 - smooth(30.4f, 31.2f, bar)) * smooth(24.0f, 24.5f, bar);
    if (arm > .01f) { static const float v[3][2] = {{560, -330}, {330, -190}, {290, -40}}; for (int i = 0; i < 12; i++) { const float f = (float)i / 11, a = (1 - f) * (1 - f), b = 2 * f * (1 - f), c = f * f; p[n++] = on_disc(v[0][0] * a + v[1][0] * b + nx * c + (1 - arm) * 300, v[0][1] * a + v[2][1] * b * .9f + ny * c - (1 - arm) * 200, 46 * b * 1.3f, 4.2f, .8f * arm, 8); } }
    R_.m = (int)((now + TURN) * STEPS) + 1; if (R_.m > FRESH) R_.m = FRESH + (R_.m - FRESH) / 2; R_.p = p + n; plat_both(groove_half); scene_reach = mixf(7, 3, smooth(25, 27, bar)); return n + R_.m;
}

static void axis(float s, float* x, float* y) { *x = 1.9f * fsin(s * .21f) + .8f * fsin(s * .47f + 1); *y = 1.3f * fsin(s * .27f + 2) + .5f * fcos(s * .55f); }
static struct { float phase, kick, cam, out, cn, ch, cx, cy, dx, dy, cr, sr, cw, sw, first; int m; pt* p; } S_; enum { ROUND = 36 }; static const float turns = 1.7f;
static HOT void spring_half(int who) {
    const float phase = S_.phase, kick = S_.kick, cam = S_.cam, out = S_.out, cn = S_.cn, ch = S_.ch, cx = S_.cx, cy = S_.cy, dx = S_.dx, dy = S_.dy, cr = S_.cr, sr = S_.sr, cw = S_.cw, sw = S_.sw, F = 430;
    const float w = cn ? PI2 / cn : 1, cw2 = fcos(w / 2) * 1.16f; const int a_ = who ? S_.m / 2 : 0, b_ = who ? S_.m : S_.m / 2;
    for (int i = a_; i < b_; i++) {
        const float q = S_.first + (float)i, s = q / (turns * ROUND), a = fract(q / ROUND) * PI2; float gx, gy; axis(s, &gx, &gy);
        float R = 1 + .10f * kick * fsin(s * 2.1f - phase * PI2 / 2); if (ch > 0) R *= mixf(1, cw2 / fcos(fract(a / w) * w - w / 2), ch);
        float X = gx - cx - dx * (s - cam) + R * fcos(a), Y = gy - cy - dy * (s - cam) + R * fsin(a), Z = s - cam;
        if (out > 0) { const float zc = Z - 4, x2 = X * cw - zc * sw, z2 = X * sw + zc * cw; X = x2; Z = z2 + mixf(4, 9.5f, out); }
        if (Z < .13f) { S_.p[i] = at(400, 240, 1, 0, 0); continue; }        // behind the eye: b is 0, and nothing is drawn from there or to there
        const float iz = 1 / Z, x = X * cr - Y * sr, y = X * sr + Y * cr, fog = 1 - smooth(9, 23, Z), wave = .5f + .5f * fsin(s * 1.3f - phase * 3.14159f * 2);
        S_.p[i] = at(400 + x * F * iz, 240 + y * F * iz, clampf(13.0f * iz, .8f, 22), .004f + fog * (.42f + .58f * wave * wave) * (Z < .5f ? (Z - .13f) / .37f : 1), fract(s * .055f + a * .02f) * 250);
    }
}
int scene_spring(float t, pt* p) {
    const float bar = t / BAR, b = bar - B_SPRING, cam = 5.2f * (t - B_SPRING * BAR) + 100, out = smooth(3.6f, 5.2f, b) * (1 - smooth(7.0f, 8.1f, b));
    const float from = out > 0 ? cam - 9 * out + .16f : cam + .16f, len = 25; const int m = (int)(len * turns * ROUND);
    static const float corners[] = {0, 4, 3, 6, 0, 6, 3, 4, 0, 6, 3, 4, 0}; const int k = (int)clampf(b, 0, 12); const float cn = corners[k], ch = cn ? smooth(0, .12f, fract(b)) * (1 - smooth(.86f, 1, fract(b))) : 0;
    float cx, cy, ax, ay; axis(cam, &cx, &cy); axis(cam + 1.6f, &ax, &ay); const float dx = (ax - cx) / 1.6f, dy = (ay - cy) / 1.6f, roll = .5f * fsin(b * .8f) + dx * .5f, yaw = out * (1.15f + .5f * fsin((b - 4) * 1.1f));
    S_ = (typeof(S_)){t / BEAT, song_kick(t), cam, out, cn, ch, cx, cy, dx, dy, fcos(roll), fsin(roll), fcos(yaw), fsin(yaw), floorf(from * turns * ROUND), m, p}; plat_both(spring_half);
    for (int i = 1; i < m; i++) if (p[i].b == 0) p[i - 1].b = 0;
    return m;
}

// ---- 5: the jumper ----
enum { COLS = 22, ROWS = 14 };
static const char* const motif[ROWS] = {        // from the top row down: the cat from the street, on a yellow line
    "......................", ".......w.....w........", ".......ww...ww........", ".......wwwwwww........", ".......wgwwwgw........", ".......wwwywww........", "........wwwww......ww.",
    "........wwwww.......w.", ".......wwwwwww......w.", "......wwwwwwwww....ww.", "......wwwwwwwww...ww..", "......wwwwwwwwwwwwww..", "......ww.www.wwwww....", "yyyyyyyyyyyyyyyyyyyyyy" };
static struct { float t, rows, pull, wx, wy, Z; int each, total; pt* p; } K;
static HOT void knit_half(int who) {
    const float t = K.t, rows = K.rows, pull = K.pull, wx = K.wx, wy = K.wy, Z = K.Z, sx = 34, sy = 29, one = 1.0f / (float)K.each; const int a_ = who ? K.total / 2 : 0, b_ = who ? K.total : K.total / 2;
    for (int i = a_; i < b_; i++) {
        const int st = i / K.each, row = st / COLS; int col = st % COLS; const float f = (float)(i % K.each) * one, a = f * PI2; const bool rev = row & 1; float x = (float)col + f + .165f * fsin(2 * a); if (rev) { x = COLS - x; col = COLS - 1 - col; }
        const float age = rows * COLS - (float)i * one, loose = pull > 0 ? fexpn(age * .16f) : 0; float X = x * sx, Y = (float)row * sy + sy * .86f * (.5f - .5f * fcos(a)) * 1.55f; const float zz = fcos(2 * a);
        if (loose > .01f) { X += loose * 30 * fsin(age * .5f - t * 9); Y += loose * 26 * (1 + fsin(age * .33f + t * 7)); }
        const float wave = fsin(X * .011f + Y * .006f - t * 1.6f); const char m = motif[ROWS - 1 - row][col]; const int yarn = m == 'r' ? 1 : m == 'w' ? 1 : m == 'g' ? 2 : m == 'y' ? 3 : 0;
        const float twist = .86f + .14f * fsin(((float)st + f) * 38.4f);
        K.p[i] = at(400 + (X - wx + 5 * wave) * Z, 240 - (Y - wy + 6 * fsin(X * .013f + t * 1.3f)) * Z, 6.4f * minf(Z, 2.6f), clampf((.80f + .20f * wave - .10f * zz) * twist, 0, 1), (float)(yarn * 64 + 10)); K.p[i].z = zz;
    }
}
int scene_knit(float t, pt* p) {
    const float bar = t / BAR, b = bar - B_KNIT, made = clampf(1.4f + .8f * b + (b > 2 ? .38f * (b - 2) * (b - 2) : 0), 0, ROWS), pull = maxf(0, bar - B_PULL), left = ROWS - ROWS * powf(clampf(pull / 3.7f, 0, 1), 1.7f);
    const float rows = minf(made, left), Z = mixf(3.0f, .90f, smooth(1.3f, 4.3f, b)); const float sx = 34, sy = 29;
    // the camera stays with the needle while it is near
    const float tip_x = (fmodf(rows, 2) < 1 ? fract(rows) : 1 - fract(rows)) * COLS * sx, near = clampf((Z - 1) / 1.6f, 0, 1); const float wx = mixf(COLS * sx / 2, clampf(tip_x, 130, COLS * sx - 130), near), wy = mixf(ROWS * sy / 2 - 4, rows * sy - 8, near);
    const int each = Z > 1.8f ? 24 : Z > 1.25f ? 16 : 9; int n = (int)(rows * COLS * (float)each); if (n > MAXP - 60) n = MAXP - 60;
    K = (typeof(K)){t, rows, pull, wx, wy, Z, each, n, p}; plat_both(knit_half);
    // the thread that goes on from the last stitch: to the ball, or to the one who pulls
    if (!n) { p[n] = at(400 - wx * Z, 240 + (wy - 6) * Z, 6.4f, .86f, 202); p[n].z = -1; n++; }
    const pt e = p[n - 1]; const float q = smooth(0, .4f, pull); const float ex = mixf(e.x < 400 ? -60 : 860, 860, q), ey = mixf(e.y - 120, 60, q);
    for (int i = 1; i <= 40; i++) { const float f = (float)i / 40, crimp = q * 9 * fsin(f * 60 - t * 24) * (1 - f * .5f) + (1 - q) * 14 * fsin(f * 5 + t * 2); p[n] = at(mixf(e.x, ex, f), mixf(e.y, ey, f) + crimp + 40 * fsin(f * 3.14f) * (1 - q), e.r, .86f + .14f * fsin((float)i * 2.4f), e.c); p[n].z = -3; n++; }
    return n;
}

static void hilbert(int k, uint32_t i, float* x, float* y) {   // the i-th cell of 15 * 4^k, in pixels
    const uint32_t sq = i >> (2 * k); uint32_t d = i & ((1u << (2 * k)) - 1), px = 0, py = 0;
    for (uint32_t s = 1; s < 1u << k; s <<= 1) { const uint32_t rx = 1 & (d >> 1), ry = 1 & (d ^ rx); if (!ry) { if (rx) { px = s - 1 - px; py = s - 1 - py; } const uint32_t q = px; px = py; py = q; } px += s * rx; py += s * ry; d >>= 2; }
    const float c = 1.0f / (float)(1u << k); float u = ((float)px + .5f) * c, v = ((float)py + .5f) * c; const int row = (int)sq / 5; int col = (int)sq % 5; if (row == 1) col = 4 - col;
    if (sq == 4 || sq == 5) { const float q = u; u = v; v = q; } else if (row == 1) { u = 1 - u; v = 1 - v; }
    *x = ((float)col + u) * 160; *y = 480 - ((float)row + v) * 160;
}
static float *hx[5], *hy[5]; enum { FINEST = 4 };
static struct { float t, in, r, kick, one, phase; int k, n, sub; pt* p; } F_; static uint16_t* bends; static int nbends;     // the corners of the finest curve
INLINE void fold(int i, float* px, float* py) {
    const int k = F_.k, n = F_.n; const float in = F_.in; float x = hx[k][i], y = hy[k][i];
    if (in < 1) { const int j = i >> 2, j1 = j + 1 < n / 4 ? j + 1 : j; const float q = ((float)(i & 3) - 1.5f) * .25f; float ox = hx[k - 1][j], oy = hy[k - 1][j]; if (q > 0) { ox += (hx[k - 1][j1] - ox) * q; oy += (hy[k - 1][j1] - oy) * q; } else if (j) { ox += (hx[k - 1][j - 1] - ox) * -q; oy += (hy[k - 1][j - 1] - oy) * -q; } x = mixf(ox, x, in); y = mixf(oy, y, in); }
    *px = x; *py = y;
}
static HOT void fill_half(int who) {
    const float t = F_.t, one = F_.one; const int k = F_.k, n = F_.n, sub = F_.sub; const bool few = k == FINEST && F_.in >= 1; const int m = few ? nbends : (n - 1) * sub + 1, a_ = who ? m / 2 : 0, b_ = who ? m : m / 2;
    for (int e = a_; e < b_; e++) {
        const int i = few ? bends[e] : e / sub; const float g = few ? 0 : (float)(e % sub) / (float)sub; float x, y; fold(i, &x, &y); if (g > 0) { float x1, y1; fold(i + 1, &x1, &y1); x = mixf(x, x1, g); y = mixf(y, y1, g); }
        const float dx = x - 400, dy = y - 240, d = sqrtf(dx * dx + dy * dy), ripple = .5f + .5f * fsin(d * .021f - F_.phase * 3.14159f), blob = .5f + .5f * fsin(x * .013f + t * 1.3f) * fsin(y * .017f - t * 1.1f); const float f = ((float)i + g) * one;
        F_.p[e] = at(x, y, F_.r * (.55f + .75f * mixf(blob, ripple, .5f) + .18f * F_.kick), .50f + .46f * blob * ripple + .15f * F_.kick, fract(f * 1.5f - t * .16f + blob * .12f) * 252);
    }
}
int scene_fill(float t, pt* p) {
    const float bar = t / BAR; int k = 0; while (k < FINEST && bar >= fill_bar[k + 1]) k++; const float in = k ? smooth(0, .22f, bar - fill_bar[k]) : 1, cell = 160.0f / (float)(1 << k), was = k ? cell * 2 : cell; const int n = 15 << (2 * k);
    const float r = mixf(minf(was * .20f, 11), minf(cell * .20f, 11), in) * (k == FINEST ? 1.12f : 1), thick = mixf(.30f, 1, smooth(56.7f, 58.0f, bar)); const int sub = k < 3 ? 8 >> k : 1; scene_reach = mixf(12, (k == FINEST ? 1.8f : minf(7, mixf(was, cell, in) * .22f)), smooth(56.7f, 58.0f, bar));
    F_ = (typeof(F_)){t, in, r * thick, song_kick(t), 1.0f / (float)n, t / BEAT, k, n, sub, p}; plat_both(fill_half); return k == FINEST && in >= 1 ? nbends : (n - 1) * sub + 1;
}

// ---- 7: the eye: one spiral line, thick where the picture is dark (after Claude Mellan, 1649) ----
enum { EYE_N = 5800 }; static float *ea, *er; static uint8_t* fibre;
static struct { float open, gx, gy, pupil, shut; } eye;
static float lid62[258], lid80[258];
static uint8_t* skin_map; enum { SKIN_W = 408, SKIN_H = 246 };          // the open eye's surroundings, a place for each 2 x 2 pixels: they do not move
static HOT float eye_dark(float x, float y, float* c) {       // 0: paper, 1: ink
    const float u = x / 318; *c = 0; const float lid = 1 - u * u, au = (u < 0 ? -u : u) * 256; const int iu = au < 256 ? (int)au : 256; const float up = lid > 0 ? -128 * eye.open * lid62[iu] + 26 * (1 - eye.open) * lid : 0, dn = lid > 0 ? 74 * lid80[iu] * (.55f + .45f * eye.open) : 0;
    const float skew = 14 * u; const float yy = y + skew;
    if (lid > 0 && yy > up && yy < dn) {
        const float dx = x - eye.gx, dy = y - eye.gy, d = sqrtf(dx * dx + dy * dy); const float shade = .52f * fexpn((yy - up) * .035f);
        const float hx_ = dx + 34, hy_ = dy + 36, h = hx_ * hx_ + hy_ * hy_; if (h < 15 * 15) return 0; if (h < 19 * 19) return .5f;
        if (d < eye.pupil) return 1;
        if (d < 100) { const int a = (int)((fatan2(dy, dx) + 3.14159f) * (256 / PI2)) & 255; const float q = (d - eye.pupil) / (100 - eye.pupil); *c = 62 + 60 * q; const float f = (float)fibre[a] / 255; const float v = d > 90 ? .95f : .40f + .42f * f * (1 - q * .5f) + .25f * (1 - smooth(0, .18f, q)) - .22f * smooth(-20, 90, dy); return minf(1, v + shade * .7f); }
        const float corner = u * u * .38f; *c = (u < 0 ? -u : u) > .73f + yy * yy * 3.6e-5f ? 190 : 0; return .05f + corner + shade + .10f * smooth(dn - 26, dn, yy);
    }
    if (skin_map && eye.open >= 1 && eye.shut >= 1) { const int mx = (int)((x + 408) * .5f), my = (int)((y + 262) * .5f); if (mx >= 0 && mx < SKIN_W && my >= 0 && my < SKIN_H) return (float)skin_map[my * SKIN_W + mx] * (1.0f / 255); }
    const float skin = .15f + .10f * minf(u * u, 1.2f);
    if (lid > -.30f) {
        const float over = lid > 0 ? up : 0, below = lid > 0 ? dn : 0; const float a = over - yy, b = yy - below;
        if (a >= 0) {       // the lid, its edge and lashes, the fold above, the brow
            float v = skin; if (a < 9 && lid > 0) return 1; const float fold = a - (34 + 26 * lid) * (.4f + .6f * eye.open) - 14 * (1 - eye.open); v += .62f * fexpn(fold * fold * .02f) * clampf(lid * 3, 0, 1);
            const float lash = fsin(u * 46 + a * .035f * (u < 0 ? -1 : 1) * 1.1f); if (eye.open > .3f && a < 46 * clampf(lid * 1.6f, .3f, 1) && lash > .72f) v = maxf(v, 1 - a / 60);
            const float brow = a - 122 + 60 * u * u - 14 * u; v += .74f * fexpn(brow * brow * .0022f) * smooth(1.05f, .7f, (u < 0 ? -u : u)) * (.75f + .25f * fsin(x * .22f + y * .30f)); return minf(v, 1) * eye.shut;
        }
        if (b >= 0) { float v = skin; if (b < 4 && lid > 0) v = .55f + .4f * (1 - eye.open); const float lash = fsin(u * 40 - b * .03f * (u < 0 ? -1 : 1)); const float ll = 20 + 26 * (1 - eye.open); if (b < ll * clampf(lid * 1.4f, 0, 1) && lash > .80f) v = maxf(v, .9f - b / ll * .6f); const float bag = b - 46 * lid - 6; v += .22f * fexpn(bag * bag * .006f); return b < 4 && lid > 0 ? v : v * eye.shut; }
    }
    return skin * eye.shut;
}
static void eye_state(float t) {
    const float bar = t / BAR, b = bar - B_EYE; static const float look[][2] = {{0, 6}, {0, 6}, {-92, 0}, {-92, 0}, {88, 14}, {88, 14}, {10, -26}, {0, 6}, {0, 6}, {-60, 22}, {0, 6}, {0, 6}, {0, 10}}; const int k = (int)clampf(b, 0, 11); const float f = smooth(0, .16f, fract(b) + (b < 0 ? 1 : 0));
    eye.gx = mixf(look[k ? k - 1 : 0][0], look[k][0], f) + 2 * fsin(t * 2.3f); eye.gy = mixf(look[k ? k - 1 : 0][1], look[k][1], f) + 1.5f * fsin(t * 1.7f); eye.pupil = 40 + 7 * fsin(t * .9f) + 7 * song_kick(t);
    static const float blink[] = {66.5f, 68.5f, 70.5f, 70.75f, 72.5f}; float o = smooth(B_EYE - .1f, B_EYE + .5f, bar); for (int i = 0; i < 5; i++) { const float d = fabsf(bar - blink[i] - .06f); o *= smooth(.015f, .085f, d); }
    o *= 1 - smooth(73.4f, 75.0f, bar) * .999f; eye.open = o; eye.shut = 1 - .55f * smooth(75.0f, 75.8f, bar);
}
static pt* eye_out; static float eye_t;
static HOT void eye_half(int who) {
    const float t = eye_t; const int a = who ? EYE_N / 2 : 0, b = who ? EYE_N : EYE_N / 2; const float cx = 400 + eye.gx * .5f, cy = 252 + eye.gy * .5f, turn = -t * .5f, fine = fcos(turn), finf = fsin(turn);
    for (int i = a; i < b; i++) {
        const float x = (ea[i] * fine - er[i] * finf), y = (ea[i] * finf + er[i] * fine), X = cx + x, Y = cy + y; if (X < -9 || X > W + 9 || Y < -9 || Y > H + 9) { eye_out[i] = at(X, Y, .3f, 0, 0); continue; }
        float c; const float v = eye_dark(X - 400, Y - 252, &c); eye_out[i] = at(X, Y, .25f + 4.1f * v, v < .02f ? .16f : minf(1, .34f + v * 1.4f), c);
    }
}
int scene_eye(float t, pt* p) { eye_state(t); eye_out = p; eye_t = t; plat_both(eye_half); return EYE_N; }

// ---- 8: the eye is shut, and its lid is a line. The rider goes home along it and winds it up, back to where the dot was ----
static float hue_at(float x) { return fract(clampf(.05f + x * .001125f, 0, .95f)) * 250; }
int scene_out(float t, pt* p) {
    const float bar = t / BAR, straight = smooth(76.2f, 77.0f, bar), last = 1 - smooth(81.7f, 82.0f, bar); enum { FLAT = 240 };
    if (bar < 77) { for (int i = 0; i < FLAT; i++) { const float f = (float)i / (FLAT - 1), u = 2 * f - 1, x = 400 + u * mixf(318, 460, straight), y = mixf(252 - 14 * u + 58 * powf(maxf(1 - u * u, 0), .8f), 240, straight); p[i] = at(x, y, 3.6f, .85f, mixf(0, hue_at(x), straight)); } return FLAT; }
    if (bar >= 80) { const float k = fexpn(fract(t / (2 * BEAT)) * 5); p[0] = at(100, 240, 4 + 5 * k, last * (.45f + .55f * k), 20); return 1; }       // as in the first bar
    // drawn from right to left as a way from left to right, then mirrored
    const float s = .86f, on = (bar - 77) * BAR, me = (-90 + 134 * on) / s, end = mixf(860, 700, smooth(77.4f, 79.5f, bar)) / s, cat_x = 470 / s; P = p; N = 0; Sc = s; Ox = 0; Oy = 240; home = 134 * on / s;
    float g = maxf(-60 / s, me - 130 + 44 * smooth(77.2f, 78, bar)); if (g > me - WHEEL_X) g = me - WHEEL_X; put(g, 0); ground_to(&g, me - WHEEL_X); cyclist(me, t); g = me + WHEEL_X; const int rider = N;
    const float up = smooth(77.1f, 77.6f, bar) * (1 - smooth(cat_x - 175, cat_x - 95, me));
    if (g < cat_x) { ground_to(&g, cat_x); const int from = N; cat(cat_x, t); for (int i = from; i < N; i++) p[i].y = 240 - (240 - p[i].y) * up; g = cat_x + 38; }
    if (g < end) ground_to(&g, end); home = -1;
    const float in = smooth(79.35f, 80, bar); (void)rider;
    for (int i = 0; i < N; i++) { const float x = 800 - p[i].x; p[i] = at(mixf(x, 100, in), mixf(p[i].y, 240, in), mixf(3.4f, 6, in), .85f, mixf(hue_at(x), 20, in)); }
    return N;
}

bool scenes_init(void) {
    title_make();
    for (int i = 0; i < 258; i++) { const float q = maxf(1 - (float)(i * i) / 65536, 0); lid62[i] = powf(q, .62f); lid80[i] = powf(q, .8f); }
    for (int k = 0; k <= FINEST; k++) { const int n = 15 << (2 * k); if (!(hx[k] = plat_big((size_t)n * 4)) || !(hy[k] = plat_big((size_t)n * 4))) return false; for (int i = 0; i < n; i++) hilbert(k, (uint32_t)i, &hx[k][i], &hy[k][i]); }
    { const int n = 15 << (2 * FINEST); const float *x = hx[FINEST], *y = hy[FINEST]; if (!(bends = plat_big((size_t)n * 2))) return false; for (int i = 0; i < n; i++) if (!i || i == n - 1 || fabsf(x[i - 1] + x[i + 1] - 2 * x[i]) + fabsf(y[i - 1] + y[i + 1] - 2 * y[i]) > .1f) bends[nbends++] = (uint16_t)i; }
    ea = plat_big(EYE_N * 4); er = plat_big(EYE_N * 4); fibre = plat_fast(256); if (!ea || !er || !fibre) return false;
    const float pitch = 9.4f; float len = 0; for (int i = 0; i < EYE_N; i++) { const float a = sqrtf(2 * len * PI2 / pitch), r = pitch * a / PI2; ea[i] = r * fcos(a); er[i] = r * fsin(a); len += 3.8f + .050f * r; }     // short pieces where it turns fast
    for (int i = 0; i < 256; i++) { float v = 0; for (int o = 0; o < 4; o++) { const int q = 16 >> o; const float f = (float)i / (float)q; const int j = (int)f; v += mixf(hashf((uint32_t)(j % (256 / q) + o * 512)), hashf((uint32_t)((j + 1) % (256 / q) + o * 512)), f - (float)j) * (o < 2 ? .3f : .2f); } fibre[i] = (uint8_t)(255 * clampf(v * 1.3f - .15f, 0, 1)); }
    { uint8_t* m = plat_fast(SKIN_W * SKIN_H); eye.open = eye.shut = 1; if (!m) return false; for (int y = 0; y < SKIN_H; y++) for (int x = 0; x < SKIN_W; x++) { float q; m[y * SKIN_W + x] = (uint8_t)(255 * eye_dark((float)x * 2 - 407, (float)y * 2 - 261, &q)); } skin_map = m; }
    return true;
}
