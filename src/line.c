// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// See line.h. A picture: the scene gives its points, line_add() makes segments and puts each in the lists of
// the strips it touches, then both cores take strips until none is left.
#include "line.h"
#include <stdio.h>
#include "font.h"

#define MAXR 23.0f                  // half the thickest line
#define MAXREACH 24.0f              // the widest glow
enum { STYLES = 6, MAXS = 10000, MAXREF = 40000, TEXTS = 12 };

// n0 and n1: a segment ends where the next one begins, on the line that halves the corner between them. So the edges and the glow of
// two pieces meet without a gap, without a bead and without a pixel drawn twice
typedef struct { float x, y, ux, uy, len, r, dr, reach, wide, n0x, n0y, n1x, n1y; uint8_t c, bright, style, flags; } seg_t;
// each core makes its own half of the segments and of the strips' lists; the strips draw the first half first
static seg_t* segs[2]; static int nsegs[2];
static uint16_t *refss[2], *ref_segs[2]; static uint8_t* ref_strips[2]; static int nrefs[2];
static uint32_t starts[2][STRIPS + 1];
static float style_reach[STYLES]; static int nstyle;
static uint16_t* tile[2]; static uint16_t* lut;
static struct { int x0, y0, x1, y1; uint32_t k; } plate; static bool plated;
void line_plate(int x0, int y0, int x1, int y1, float k) { plate.x0 = x0; plate.y0 = y0; plate.x1 = x1; plate.y1 = y1; plate.k = (uint32_t)(256 - 214 * k); plated = k > .01f; }
static struct { int x, y, scale, chars; char s[52]; uint16_t v; bool over; } texts[TEXTS]; static int ntext;
static uint16_t heads[8][8] __attribute__((aligned(16))), tails[8][8] __attribute__((aligned(16)));   // masks: from pixel i on, up to pixel i
static strip_fn post; static int post0, post1;
static uint16_t* out; static drawn_t* before; static volatile int next_strip;
static bool ground_new; static uint16_t ground;
static uint16_t* order; static uint32_t count_pixels[2], count_cells[2];
line_stats_t line_stats;

void line_init(void) {
    for (int i = 0; i < 2; i++) { segs[i] = plat_big(MAXS * sizeof(seg_t)); refss[i] = plat_big(MAXREF * 2); ref_segs[i] = plat_big(MAXREF * 2); ref_strips[i] = plat_big(MAXREF); }
    order = plat_big(MAXP * 2);
    for (int i = 0; i < 2; i++) tile[i] = plat_fast(STRIP * H * 2);
    lut = plat_fast(LUT * 2);
    for (int i = 0; i < 8; i++) for (int j = 0; j < 8; j++) { heads[i][j] = j >= i ? 65535 : 0; tails[i][j] = j <= i ? 65535 : 0; }
}
uint16_t* line_lut(void) { return lut; }
void line_begin(void) { nsegs[0] = nsegs[1] = nrefs[0] = nrefs[1] = nstyle = ntext = 0; post = NULL; plated = false; line_glow(1, 0, 0); }
void line_post(strip_fn f, int y0, int y1) { post = f; post0 = y0; post1 = y1; }
static FASTDATA struct { uint16_t k[6]; } inks[STYLES];       // half a pixel, core, 10, 51, reach, 1 / reach
void line_glow(float core, float halo, float reach) {
    if (nstyle == STYLES) nstyle--;
    if (reach > MAXREACH) reach = MAXREACH; if (reach < 1) { reach = 1; halo = 0; }
    uint16_t* k = inks[nstyle].k; k[0] = 128; k[1] = (uint16_t)(204 * core); k[2] = 10; k[3] = (uint16_t)(51 * core); k[4] = (uint16_t)(reach * 256); k[5] = (uint16_t)(256 * 255 * cbrtf(halo) / (reach * 256)); style_reach[nstyle] = reach; nstyle++;
}
INLINE void add_seg(int who, const pt* a, const pt* b, const float n[4], float wide, int flags) {
    const float dx = b->x - a->x, dy = b->y - a->y, l2 = dx * dx + dy * dy; const int st = nstyle - 1;
    float bright = (a->b + b->b) * 127.5f; if (bright < 3 && !(flags & OVER)) return; if (bright > 255) bright = 255;
    const float len = sqrtf(l2), ra = minf(a->r, MAXR), rb = minf(b->r, MAXR), R = (maxf(ra, rb) + style_reach[st]) * wide;
    const float x0 = minf(a->x, b->x) - R, x1 = maxf(a->x, b->x) + R, y0 = minf(a->y, b->y) - R, y1 = maxf(a->y, b->y) + R;
    if (x1 < 0 || x0 >= W || y1 < 0 || y0 >= H || nsegs[who] == MAXS) return;
    seg_t* s = &segs[who][nsegs[who]]; s->x = a->x; s->y = a->y; s->len = len; s->r = ra; s->reach = style_reach[st]; s->c = (uint8_t)a->c; s->bright = (uint8_t)bright; s->style = (uint8_t)st; s->flags = (uint8_t)flags;
    if (len < 1e-3f) { s->ux = 1; s->uy = 0; s->dr = 0; s->wide = 0; }
    else { const float k = 1 / len; s->ux = dx * k; s->uy = dy * k; s->dr = (rb - ra) * k; s->wide = wide; s->n0x = n[0]; s->n0y = n[1]; s->n1x = n[2]; s->n1y = n[3]; }
    int i0 = (int)maxf(x0, 0) / STRIP, i1 = (int)minf(x1, W - 1) / STRIP; int k = nrefs[who]; if (k + i1 - i0 + 1 > MAXREF) return;
    for (int i = i0; i <= i1; i++) { ref_segs[who][k] = (uint16_t)nsegs[who]; ref_strips[who][k++] = (uint8_t)i; }
    nrefs[who] = k; nsegs[who]++;
}
static struct { const pt* p; int n, flags; } todo;
// The corner between directions a and b: the normal of the line that halves it. False: too sharp for that, or two points in one place
INLINE bool corner(float ax, float ay, float bx, float by, float* nx, float* ny, float* wide) {
    const float la = ax * ax + ay * ay, lb = bx * bx + by * by; if (la < 1e-6f || lb < 1e-6f) return false;
    const float ka = 1 / sqrtf(la), kb = 1 / sqrtf(lb), x = ax * ka + bx * kb, y = ay * ka + by * kb, l = x * x + y * y; if (l < 1.0f) return false;     // more than 120 degrees
    const float k = 1 / sqrtf(l); *nx = x * k; *ny = y * k; if (2 * k > *wide) *wide = 2 * k; return true;
}
static HOT void add_half(int who) {
    const pt* p = todo.p; const int n = todo.n, flags = todo.flags, a_ = who ? (n - 1) / 2 : 0, b_ = who ? n - 1 : (n - 1) / 2; float nx = 0, ny = 0, nw = 1; bool nc = false; int known = -1;
    for (int j = a_; j < b_; j++) {
        const int i = flags & SORT ? order[j] : j; const pt *a = &p[i], *b = &p[i + 1]; int cap = 0; const float dx = b->x - a->x, dy = b->y - a->y; float wide = 1, m[4] = {dx, dy, dx, dy};
        if ((a->y < -60 && b->y < -60) || (a->y > H + 60 && b->y > H + 60) || (a->x < -60 && b->x < -60) || (a->x > W + 60 && b->x > W + 60) || a->b + b->b < .02f) { known = -1; continue; }
        if (known == i) { m[0] = nx; m[1] = ny; if (nw > wide) wide = nw; if (nc) cap = 128; }        // the last one's end is this one's start
        else if (i == 0 || !corner(a->x - p[i - 1].x, a->y - p[i - 1].y, dx, dy, &m[0], &m[1], &wide)) cap = 128;
        if (i == n - 2) cap |= 64; else { nw = 1; nc = !corner(dx, dy, p[i + 2].x - b->x, p[i + 2].y - b->y, &m[2], &m[3], &nw); nx = nc ? p[i + 2].x - b->x : m[2]; ny = nc ? p[i + 2].y - b->y : m[3]; const float ex = p[i + 2].x - b->x, ey = p[i + 2].y - b->y; known = dx * dx + dy * dy > 1e-6f && ex * ex + ey * ey > 1e-6f ? i + 1 : -1; if (nw > wide) wide = nw; }
        add_seg(who, a, b, m, wide, (flags & OVER) | cap);
    }
}
void line_add(const pt* p, int n, int flags) {
    if (n < 1) return; if (n > MAXP) n = MAXP;
    if (n == 1) { add_seg(0, p, p, (const float[4]){0}, 1, flags | 128); return; }
    if (flags & SORT) {
        float lo = 1e9f, hi = -1e9f; for (int i = 0; i < n; i++) { if (p[i].z < lo) lo = p[i].z; if (p[i].z > hi) hi = p[i].z; }
        enum { B = 256 }; static uint32_t c[B + 1]; memset(c, 0, sizeof c); const float k = (B - 1) / maxf(hi - lo, 1e-6f);
        #define BUCKET(i) (B - 1 - (int)((minf(p[i].z, p[(i) + 1].z) - lo) * k))
        for (int i = 0; i < n - 1; i++) c[BUCKET(i) + 1]++;
        for (int i = 0; i < B; i++) c[i + 1] += c[i];
        for (int i = 0; i < n - 1; i++) order[c[BUCKET(i)]++] = (uint16_t)i;
    }
    todo.p = p; todo.n = n; todo.flags = flags; plat_both(add_half);
}
static HOT void bin_half(int who) {
    uint32_t c[STRIPS + 1] = {0}; const int n = nrefs[who]; const uint8_t* st = ref_strips[who]; const uint16_t* sg = ref_segs[who]; uint16_t* o = refss[who];
    for (int i = 0; i < n; i++) c[st[i] + 1]++; for (int i = 0; i < STRIPS; i++) c[i + 1] += c[i]; memcpy(starts[who], c, sizeof c); for (int i = 0; i < n; i++) o[c[st[i]]++] = sg[i];
}
int text_width(const char* s, int scale) { return (int)strlen(s) * 8 * scale; }
void line_text(float x, float y, int scale, const char* s, int chars, int value, int colour, bool over) {
    if (ntext == TEXTS || value < 4) return;
    const int n = (int)strlen(s); texts[ntext].x = (int)lrintf(x); texts[ntext].y = (int)lrintf(y); texts[ntext].scale = scale; texts[ntext].chars = chars < 0 || chars > n ? n : chars;
    strncpy(texts[ntext].s, s, 51); texts[ntext].v = INK(value > 255 ? 255 : value, colour); texts[ntext++].over = over;
}

INLINE uint32_t cells_of(int y0, int y1) { return (2u << (y1 / CELL)) - (1u << (y0 / CELL)); }

// ---- the pixels: how much line is there at a distance d from its heart, for a line of radius r. All in 1/256 pixel ----
// x = |d| - r is the distance from the edge. The heart: 128 - x, from 0 to `core`, and up to 51 more in the middle. The glow: the cube
// of what is left of its reach. The two meet as the larger one, and so do the line and what the strip has already.
typedef struct {
    uint16_t k[16];             // in the order the vector code reads them: half a pixel, core, 10, 51, reach, 1 / reach, bright, 0xfe00, colour, gap, 8 steps of d, 8 steps of r
    int16_t  dl[8], rl[8];      // d and r of the eight pixels of a vector, from the first one
    uint16_t y[14];             // the same for a line without a glow: core, 128, 10, 51, bright, 0xfe00, colour, -384 (not OVER: left out), steps of r + d, r - d
    bool     bare;
} __attribute__((aligned(16))) ink_t;
INLINE uint32_t ink(int32_t d, int32_t r, const ink_t* q, int32_t* edge) {
    const int32_t x = (d < 0 ? -d : d) - r, in = x < 0 ? -x : 0, out = x > 0 ? x : 0; *edge = out;
    int32_t v = 128 - x; if (v < 0) v = 0; if (v > q->k[1]) v = q->k[1]; int32_t m = in * q->k[2] >> 8; if (m > q->k[3]) m = q->k[3]; v += m;
    int32_t h = q->k[4] - out; if (h < 0) h = 0; h = h * q->k[5] >> 8; h = (h * h >> 8) * h >> 8; if (h > v) v = h;
    return ((uint32_t)v * q->k[6] >> 8 & 0xfe00) | q->k[8];
}
INLINE void ink_set(ink_t* q, const seg_t* s, int32_t dd, int32_t rr) {
    memcpy(q->k, inks[s->style].k, 12); q->k[6] = (uint16_t)(s->bright << 8); q->k[7] = 0xfe00; q->k[8] = INK_COLOUR(s->c); q->k[9] = 2 * 256; q->k[10] = (uint16_t)(dd >> 5); q->k[11] = (uint16_t)(rr >> 5);
    for (int i = 0; i < 8; i++) { q->dl[i] = (int16_t)(dd * i >> 8); q->rl[i] = (int16_t)(rr * i >> 8); }        // dd and rr: 1/65536 pixel
}
static void column_c(uint16_t* p0, int nv, int32_t d, int32_t r, const ink_t* q, const uint16_t* head, const uint16_t* tail, bool over) {
    int32_t D[8], R[8]; for (int i = 0; i < 8; i++) { D[i] = d + q->dl[i]; R[i] = r + q->rl[i]; }
    for (int v = 0; v < nv; v++, p0 += 8) for (int i = 0; i < 8; i++) {
        const uint32_t m = (v ? 0xffff : head[i]) & (v < nv - 1 ? 0xffff : tail[i]); int32_t e; const uint32_t o = ink(D[i], R[i], q, &e) & m; D[i] = (int16_t)(D[i] + (int16_t)q->k[10]); R[i] = (int16_t)(R[i] + (int16_t)q->k[11]);
        if (over) { if (m && e < q->k[9]) p0[i] = (uint16_t)o; else if (o > p0[i]) p0[i] = (uint16_t)o; } else if (o > p0[i]) p0[i] = (uint16_t)o;
    }
}
#if defined(__riscv) && defined(ESP_PLATFORM)
#define USE_PIE 1
// q0 d, q1 r; the rest is work. Addresses in x8 to x15 only. SAR is 8 throughout: vmul.u16 shifts its products down by it
#define BC(q) "esp.vldbc.16.ip " q ", %[k], 2\n"
#define FULL \
    "esp.zero.q q3\n esp.vsub.s16 q2, q3, q0\n esp.vmax.s16 q2, q2, q0\n esp.vsub.s16 q2, q2, q1\n" /* x */ \
    "esp.vsub.s16 q4, q3, q2\n" BC("q5") "esp.vadd.s16 q5, q4, q5\n esp.vmax.s16 q5, q5, q3\n" BC("q6") "esp.vmin.s16 q5, q5, q6\n" \
    "esp.vmax.s16 q4, q4, q3\n" BC("q6") "esp.vmul.u16 q4, q4, q6\n" BC("q6") "esp.vmin.s16 q4, q4, q6\n esp.vadd.s16 q5, q5, q4\n" \
    "esp.vmax.s16 q2, q2, q3\n" BC("q6") "esp.vsub.s16 q4, q6, q2\n esp.vmax.s16 q4, q4, q3\n" BC("q6") "esp.vmul.u16 q4, q4, q6\n esp.vmul.u16 q6, q4, q4\n esp.vmul.u16 q4, q6, q4\n esp.vmax.s16 q5, q5, q4\n" \
    BC("q6") "esp.vmul.u16 q5, q5, q6\n" BC("q6") "esp.andq q5, q5, q6\n" BC("q6") "esp.orq q5, q5, q6\n"
#define MASK "esp.vld.128.ip q6, %[h], 0\n esp.vld.128.ip q7, %[t], 0\n esp.andq q7, q7, q6\n esp.andq q5, q5, q7\n"
#define MERGE "esp.vld.128.ip q6, %[p], 0\n esp.vmax.u16 q5, q5, q6\n"
#define SKIP "addi %[k], %[k], 2\n"
#define HIDE BC("q4") "esp.vcmp.lt.s16 q4, q2, q4\n"
#define COVER "esp.vld.128.ip q6, %[p], 0\n esp.notq q4, q4\n esp.andq q6, q6, q4\n esp.vmax.u16 q5, q5, q6\n"
#define ONWARD "esp.vst.128.ip q5, %[p], 16\n" BC("q6") "esp.vadd.s16 q0, q0, q6\n" BC("q6") "esp.vadd.s16 q1, q1, q6\n addi %[k], %[k], -24\n"
#define EDGE(x) __asm__ volatile(x : [p] "+cr"(p), [k] "+cr"(k), [h] "+cr"(h), [t] "+cr"(t) : : "memory")
#define MIDDLE(x) __asm__ volatile(x : [p] "+cr"(p), [k] "+cr"(k) : : "memory")
static FASTDATA const uint16_t ones[8] __attribute__((aligned(16))) = {65535, 65535, 65535, 65535, 65535, 65535, 65535, 65535};
INLINE void column_p(uint16_t* p, int nv, int32_t d, int32_t r, const ink_t* q, const uint16_t* head, const uint16_t* tail, bool over) {
    const uint16_t* k = q->k; const uint16_t *h = head, *t = nv == 1 ? tail : ones;
    { const int16_t* l = q->dl; int32_t dr[1] = {(d & 0xffff) | r << 16}; const int16_t* b = (const int16_t*)dr; __asm__ volatile("esp.vld.128.ip q0, %[l], 16\n esp.vld.128.ip q1, %[l], 16\n esp.vldbc.16.ip q2, %[b], 2\n esp.vldbc.16.ip q3, %[b], 2\n esp.vadd.s16 q0, q0, q2\n esp.vadd.s16 q1, q1, q3\n" : [l] "+cr"(l), [b] "+cr"(b) : : "memory"); }
    if (over) {
        EDGE(FULL MASK HIDE "esp.andq q4, q4, q7\n" COVER ONWARD); if (nv == 1) return;
        for (int i = nv - 2; i > 0; i--) MIDDLE(FULL HIDE COVER ONWARD);
        h = ones; t = tail; EDGE(FULL MASK HIDE "esp.andq q4, q4, q7\n" COVER ONWARD);
    } else {
        EDGE(FULL MASK MERGE SKIP ONWARD); if (nv == 1) return;
        for (int i = nv - 2; i > 0; i--) MIDDLE(FULL MERGE SKIP ONWARD);
        h = ones; t = tail; EDGE(FULL MASK MERGE SKIP ONWARD);
    }
}
INLINE void pie_ready(void) { int sar = 8; __asm__ volatile("esp.movx.w.sar %[s]\n" : : [s] "cr"(sar)); }
static bool pie = true;
#define column(...) do { if (pie) column_p(__VA_ARGS__); else column_c(__VA_ARGS__); } while (0)
#else
#define USE_PIE 0
#define pie_ready() (void)0
#define column column_c
#endif
INLINE void ink_bare(ink_t* q, const seg_t* s) {      // after ink_set()
    q->bare = inks[s->style].k[5] == 0; if (!q->bare) return;
    uint16_t* y = q->y; const bool over = s->flags & OVER; *y++ = q->k[1]; *y++ = 128; *y++ = q->k[2]; *y++ = q->k[3]; *y++ = q->k[6]; *y++ = q->k[7]; *y++ = q->k[8]; if (over) *y++ = (uint16_t)-384; *y++ = (uint16_t)(q->k[11] + q->k[10]); *y++ = (uint16_t)(q->k[11] - q->k[10]);
}
#if USE_PIE
// The two edges run straight: q0 is 128 + r + d and q1 is 128 + r - d, and the smaller one is how far inside the pixel is
#define BARE "esp.zero.q q3\n esp.vmin.s16 q2, q0, q1\n esp.vmax.s16 q5, q2, q3\n" BC("q6") "esp.vmin.s16 q5, q5, q6\n" BC("q6") "esp.vsub.s16 q4, q2, q6\n esp.vmax.s16 q4, q4, q3\n" BC("q6") "esp.vmul.u16 q4, q4, q6\n" BC("q6") "esp.vmin.s16 q4, q4, q6\n esp.vadd.s16 q5, q5, q4\n" \
    BC("q6") "esp.vmul.u16 q5, q5, q6\n" BC("q6") "esp.andq q5, q5, q6\n" BC("q6") "esp.orq q5, q5, q6\n"
#define BARE_HIDE BC("q4") "esp.vcmp.gt.s16 q4, q2, q4\n"
#define BARE_ON(n) "esp.vst.128.ip q5, %[p], 16\n" BC("q6") "esp.vadd.s16 q0, q0, q6\n" BC("q6") "esp.vadd.s16 q1, q1, q6\n addi %[k], %[k], -" n "\n"
INLINE void bare_p(uint16_t* p, int nv, int32_t d, int32_t r, const ink_t* q, const uint16_t* head, const uint16_t* tail, bool over) {
    const uint16_t* k = q->y; const uint16_t *h = head, *t = nv == 1 ? tail : ones;
    { const int16_t* l = q->dl; int32_t dr[1] = {(d & 0xffff) | (r + 128) << 16}; const int16_t* b = (const int16_t*)dr; __asm__ volatile("esp.vld.128.ip q0, %[l], 16\n esp.vld.128.ip q1, %[l], 16\n esp.vldbc.16.ip q2, %[b], 2\n esp.vldbc.16.ip q3, %[b], 2\n esp.vadd.s16 q2, q0, q2\n esp.vadd.s16 q3, q1, q3\n esp.vadd.s16 q0, q3, q2\n esp.vsub.s16 q1, q3, q2\n" : [l] "+cr"(l), [b] "+cr"(b) : : "memory"); }
    if (over) {
        EDGE(BARE MASK BARE_HIDE "esp.andq q4, q4, q7\n" COVER BARE_ON("20")); if (nv == 1) return;
        for (int i = nv - 2; i > 0; i--) MIDDLE(BARE BARE_HIDE COVER BARE_ON("20"));
        h = ones; t = tail; EDGE(BARE MASK BARE_HIDE "esp.andq q4, q4, q7\n" COVER BARE_ON("20"));
    } else {
        EDGE(BARE MASK MERGE BARE_ON("18")); if (nv == 1) return;
        for (int i = nv - 2; i > 0; i--) MIDDLE(BARE MERGE BARE_ON("18"));
        h = ones; t = tail; EDGE(BARE MASK MERGE BARE_ON("18"));
    }
}
#define any_column(p, nv, d, r, q, h, t, o) do { if (pie && (q)->bare) bare_p(p, nv, d, r, q, h, t, o); else column(p, nv, d, r, q, h, t, o); } while (0)
#else
#define any_column column
#endif

static HOT uint32_t disc(uint16_t* t, int X0, const seg_t* s, float cx, float cy, float r) {
    const float R = r + s->reach; int xa = (int)ceilf(cx - R), xb = (int)floorf(cx + R), ya = (int)ceilf(cy - R), yb = (int)floorf(cy + R);
    if (xa < X0) xa = X0; if (xb > X0 + STRIP - 1) xb = X0 + STRIP - 1; if (ya < 0) ya = 0; if (yb > H - 1) yb = H - 1; if (xa > xb || ya > yb) return 0;
    ink_t q; ink_set(&q, s, 0, 0); const int32_t ri = (int32_t)(r * 256); const float R2 = R * R;
    for (int x = xa; x <= xb; x++) { uint16_t* p = t + (x - X0) * H + ya; const float dx2 = ((float)x - cx) * ((float)x - cx);
        for (int y = ya; y <= yb; y++, p++) { const float dy = (float)y - cy, d2 = dx2 + dy * dy; if (d2 >= R2) continue; int32_t e; const uint32_t v = ink((int32_t)(sqrtf(d2) * 256), ri, &q, &e); if (v > *p || ((s->flags & OVER) && !e)) *p = (uint16_t)v; } }
    return cells_of(ya, yb);
}
#define FIX(x) ((int32_t)((x) * 1024))
// The end at (x, y), seen from the start of the segment: only points p with sign * ((p - (x, y)) . n) > -0.55 are drawn. In every column that is a
// limit from above or from below, and for an upright cut it is a limit to the columns
INLINE void cut(float nx, float ny, float x, float y, float sign, float sx, float sy, int* xa, int* xb, int32_t* lo, int32_t* lo_step, int32_t* hi, int32_t* hi_step) {
    nx *= sign; ny *= sign; const float l = nx * nx + ny * ny, room = .55f * sqrtf(l) - nx * x;
    if (ny * ny > 1.6e-5f * l) { const float k = 1 / ny, slope = -nx * k, at = y - room * k + sy + ((float)*xa - sx) * slope; if (ny > 0) { *lo = FIX(at); *lo_step = FIX(slope); } else { *hi = FIX(at); *hi_step = FIX(slope); } }
    else { const float X = sx - room / nx; if (nx > 0) { const int q = (int)(X + 1); if (q > *xa) *xa = q; } else { const int q = X < 0 ? -1 : (int)X; if (q < *xb) *xb = q; } }
}
static HOT uint32_t body(uint16_t* t, int X0, const seg_t* s, uint32_t* pixels) {
    const float ux = s->ux, uy = s->uy, sx = s->x, sy = s->y, rb = s->r + s->dr * s->len, R = (s->r > rb ? s->r : rb) + s->reach, xe = sx + ux * s->len; int xa = X0, xb = X0 + STRIP - 1;
    const bool steep = ux < .004f && ux > -.004f; const float far = steep ? R + .1f : R * s->wide + 1, left = (sx < xe ? sx : xe) - far, right = (sx > xe ? sx : xe) + far; if (left > (float)xa) xa = (int)(left + .9999f); if (right < (float)xb) xb = right < 0 ? -1 : (int)right; if (xa > xb) return 0;
    int32_t lo[3] = {-(1 << 28), -(1 << 28), -(1 << 28)}, hi[3] = {1 << 28, 1 << 28, 1 << 28}, ls[3] = {0}, hs[3] = {0};
    if (s->n0x * s->n0x > 6e4f * s->n0y * s->n0y || s->n1x * s->n1x > 6e4f * s->n1y * s->n1y) {        // upright cuts first: they move xa
        int32_t z; if (s->n0x * s->n0x > 6e4f * s->n0y * s->n0y) cut(s->n0x, 0, 0, 0, 1, sx, sy, &xa, &xb, &z, &z, &z, &z); if (s->n1x * s->n1x > 6e4f * s->n1y * s->n1y) cut(s->n1x, 0, ux * s->len, uy * s->len, -1, sx, sy, &xa, &xb, &z, &z, &z, &z); if (xa > xb) return 0;
    }
    if (!steep) { const float iux = 1 / ux, half = R * (iux < 0 ? -iux : iux), slope = uy * iux, m = sy + ((float)xa - sx) * slope; lo[0] = FIX(m - half); hi[0] = FIX(m + half); ls[0] = hs[0] = FIX(slope); }
    if (s->n0x * s->n0x <= 6e4f * s->n0y * s->n0y) cut(s->n0x, s->n0y, 0, 0, 1, sx, sy, &xa, &xb, &lo[1], &ls[1], &hi[1], &hs[1]);
    if (s->n1x * s->n1x <= 6e4f * s->n1y * s->n1y) cut(s->n1x, s->n1y, ux * s->len, uy * s->len, -1, sx, sy, &xa, &xb, &lo[2], &ls[2], &hi[2], &hs[2]);
    ink_t q; const int32_t dd = (int32_t)(ux * 65536), rr = (int32_t)(s->dr * uy * 65536); ink_set(&q, s, dd, rr); ink_bare(&q, s); const bool over = s->flags & OVER;
    const float X = (float)xa - sx; uint32_t d = (uint32_t)(int32_t)((-sy * ux - X * uy) * 65536), r = (uint32_t)(int32_t)((s->r + s->dr * (X * ux - sy * uy)) * 65536); const uint32_t ds = (uint32_t)(int32_t)(-uy * 65536), rs = (uint32_t)(int32_t)(s->dr * ux * 65536);
    int32_t l0 = lo[0], l1 = lo[1], l2 = lo[2], h0 = hi[0], h1 = hi[1], h2 = hi[2]; const int32_t ls0 = ls[0], ls1 = ls[1], ls2 = ls[2], hs0 = hs[0], hs1 = hs[1], hs2 = hs[2]; int top = H, bottom = -1; uint32_t count = 0; uint16_t* p = t + (xa - X0) * H;
    for (int x = xa; x <= xb; x++, p += H, d += ds, r += rs, l0 += ls0, l1 += ls1, l2 += ls2, h0 += hs0, h1 += hs1, h2 += hs2) {
        int32_t a = l0 > l1 ? l0 : l1, b = h0 < h1 ? h0 : h1; if (l2 > a) a = l2; if (h2 < b) b = h2; if (a < 0) a = 0; if (b > (H - 1) * 1024) b = (H - 1) * 1024; if (b < 0) continue;
        const int ya = (a + 1023) >> 10, yb = b >> 10; if (yb < ya) continue;
        const int y0 = ya & ~7, nv = (yb >> 3) - (ya >> 3) + 1; if (ya < top) top = ya; if (yb > bottom) bottom = yb; count += (uint32_t)(yb - ya + 1);
        any_column(p + y0, nv, (int32_t)(d + (uint32_t)y0 * (uint32_t)dd) >> 8, (int32_t)(r + (uint32_t)y0 * (uint32_t)rr) >> 8, &q, heads[ya & 7], tails[yb & 7], over);
    }
    *pixels += count; return bottom < 0 ? 0 : cells_of(top, bottom);
}
static uint32_t text(uint16_t* t, int X0, int k) {
    const int sc = texts[k].scale, x0 = texts[k].x, x1 = x0 + texts[k].chars * 8 * sc, y0 = texts[k].y; if (x1 <= X0 || x0 >= X0 + STRIP) return 0;
    for (int x = x0 > X0 ? x0 : X0; x < x1 && x < X0 + STRIP; x++) {
        const int col = (x - x0) / sc; const uint8_t* g = unscii16[(uint8_t)texts[k].s[col >> 3] - 32]; const int bit = 0x80 >> (col & 7);
        for (int row = 0; row < 16; row++) if (g[row] & bit) for (int q = 0; q < sc; q++) { const int y = y0 + row * sc + q; if (y >= 0 && y < H) { uint16_t* p = t + (x - X0) * H + y; if (texts[k].over || texts[k].v > *p) *p = texts[k].v; } }
    }
    const int a = y0 < 0 ? 0 : y0, b = y0 + 16 * sc - 1 > H - 1 ? H - 1 : y0 + 16 * sc - 1; return a > b ? 0 : cells_of(a, b);
}
// A cell of 32 x 32 to the panel: x of the picture is the panel's row, y runs against the panel's x
static HOT void colours(const uint16_t* t, int X0, int cell) {
    const int y0 = cell * CELL; const uint16_t* restrict L = lut; const uint32_t g = (uint32_t)ground << 16 | ground;
    for (int x = 0; x < STRIP; x++) {
        const uint32_t* p = (const uint32_t*)(t + x * H + y0); uint32_t* q = (uint32_t*)(out + (X0 + x) * H + (H - 1 - y0 - 1));
        for (int i = 0; i < CELL / 4; i++, p += 2, q -= 2) {
            const uint32_t a = p[0], b = p[1]; if (!(a | b)) { q[0] = g; q[-1] = g; continue; }     // nothing here: the usual case
            q[0] = (uint32_t)L[a >> 2 & 0x3fff] << 16 | L[a >> 18]; q[-1] = (uint32_t)L[b >> 2 & 0x3fff] << 16 | L[b >> 18];
        }
    }
}
static void blank(int X0, int cell) {
    const uint32_t g = (uint32_t)ground << 16 | ground; for (int x = 0; x < STRIP; x++) { uint32_t* q = (uint32_t*)(out + (X0 + x) * H + (H - (cell + 1) * CELL)); for (int i = 0; i < CELL / 2; i++) q[i] = g; }
}
static HOT void work(int who) {
    uint16_t* t = tile[who]; uint32_t pixels = 0, cells = 0; int64_t t_ink = 0, t_post = 0, t_colour = 0, a = plat_us(), b; pie_ready();
    for (;;) {
        const int k = __atomic_fetch_add(&next_strip, 1, __ATOMIC_RELAXED); if (k >= STRIPS) break;
        const int X0 = k * STRIP; uint32_t mask = 0;
        for (int h = 0; h < 2; h++) for (uint32_t i = starts[h][k]; i < starts[h][k + 1]; i++) {
            const seg_t* s = &segs[h][refss[h][i]];
            if (s->wide > 0) mask |= body(t, X0, s, &pixels);
            if (s->flags & 128) mask |= disc(t, X0, s, s->x, s->y, s->r);
            if (s->flags & 64) mask |= disc(t, X0, s, s->x + s->ux * s->len, s->y + s->uy * s->len, s->r + s->dr * s->len);
        }
        b = plat_us(); t_ink += b - a; a = b;
        if (post) { post(t, X0); mask |= cells_of(post0, post1 - 1); }
        if (plated) for (int x = 0; x < STRIP; x++) if (X0 + x >= plate.x0 && X0 + x < plate.x1) for (int y = plate.y0; y < plate.y1; y++) { uint16_t* p = t + x * H + y; *p = (uint16_t)(((*p >> 9) * plate.k >> 8) << 9 | (*p & 0x1fc)); }
        for (int i = 0; i < ntext; i++) mask |= text(t, X0, i);
        b = plat_us(); t_post += b - a; a = b;
        const uint32_t old = before->known && !ground_new ? before->cells[k] : 0x7fff;
        for (int c = 0; c < CELLS; c++) {
            if (mask >> c & 1) { colours(t, X0, c); for (int x = 0; x < STRIP; x++) memset(t + x * H + c * CELL, 0, CELL * 2); cells++; }
            else if (old >> c & 1) { blank(X0, c); cells++; }
        }
        before->cells[k] = (uint16_t)mask; b = plat_us(); t_colour += b - a; a = b;
    }
    line_stats.ink[who] = (uint32_t)t_ink; line_stats.post[who] = (uint32_t)t_post; line_stats.colour[who] = (uint32_t)t_colour; count_pixels[who] = pixels; count_cells[who] = cells;
}
void line_draw(uint16_t* panel, drawn_t* had) {
    const int64_t a = plat_us(); plat_both(bin_half);
    const int64_t b = plat_us(); out = panel; before = had; ground = lut[0]; ground_new = had->ground != ground; next_strip = 0;
    plat_both(work); had->known = true; had->ground = ground;
    line_stats.us_bin = (uint32_t)(b - a); line_stats.us_draw = (uint32_t)(plat_us() - b); line_stats.segments = (uint32_t)(nsegs[0] + nsegs[1]); line_stats.pixels = count_pixels[0] + count_pixels[1]; line_stats.cells = count_cells[0] + count_cells[1];
}
int line_test(void) {
#if USE_PIE
    static uint16_t a[64] __attribute__((aligned(16))), b[64] __attribute__((aligned(16))); int bad = 0; seg_t s = {0}; pie_ready(); line_begin(); line_glow(1, 0, 1); line_glow(.9f, .5f, 14);
    for (uint32_t n = 0; n < 4000; n++) {
        const uint32_t h = hash(n); s.bright = (uint8_t)(h >> 8); s.c = (uint8_t)h; s.style = (uint8_t)(h >> 16 & 1); const float th = hashf(n + 5000) * PI2, dr = (hashf(n + 9000) - .5f) * .4f; s.flags = n & 1; ink_t q; ink_set(&q, &s, (int32_t)(cosf(th) * 65536), (int32_t)(dr * 65536)); ink_bare(&q, &s);
        for (int i = 0; i < 64; i++) a[i] = b[i] = (uint16_t)(hash(n * 64 + (uint32_t)i) & hash((uint32_t)i + n * 3)); const int nv = 1 + (int)(h >> 20 & 7); const int32_t d = (int32_t)((hashf(n + 20000) - .5f) * 100 * 256), r = (int32_t)(hashf(n + 30000) * 23 * 256);
        column_c(a, nv, d, r, &q, heads[h >> 24 & 7], tails[h >> 27 & 7], n & 1); any_column(b, nv, d, r, &q, heads[h >> 24 & 7], tails[h >> 27 & 7], n & 1); for (int i = 0; i < 64; i++) { if (a[i] != b[i] && bad < 6) printf("DIFF n %u px %d nv %d over %u: C %04x P %04x d %d r %d dd %d rr %d bright %d c %d style %d\n", (unsigned)n, i, nv, (unsigned)n & 1, a[i], b[i], (int)d, (int)r, (int16_t)q.k[10], (int16_t)q.k[11], s.bright, s.c, s.style); bad += a[i] != b[i]; }
    }
    line_begin(); pie = !bad; return bad;
#else
    return 0;
#endif
}
