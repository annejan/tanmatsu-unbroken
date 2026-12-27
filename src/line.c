// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// See line.h. A picture: the scene gives its points, line_add() makes segments and puts each in the lists of
// the strips it touches, then both cores take strips until none is left.
#include "line.h"
#include "font.h"

#define DEEP 24                     // pixels of the profile inside the line's edge
#define FINE 8                      // steps of the profile for a pixel
#define FAR  26                     // pixels of the profile outside
#define PROFILE ((DEEP + FAR) * FINE)
enum { STYLES = 6, MAXS = 20000, MAXREF = 60000, TEXTS = 12 };

typedef struct { float x, y, ux, uy, len, r, dr, e0, e1, reach; uint8_t c, bright, style, flags; } seg_t;  // 44 bytes
static seg_t* seg; static int nseg;
static uint16_t *refs, *ref_seg; static uint8_t* ref_strip; static int nref;
static uint32_t starts[STRIPS + 1];
static FASTDATA uint8_t profile[STYLES][PROFILE + 8]; static float style_reach[STYLES]; static int nstyle;
static uint16_t* tile[2]; static uint16_t* lut;
static struct { int x, y, scale, chars; char s[52]; uint16_t v; bool over; } texts[TEXTS]; static int ntext;
static strip_fn post; static int post0, post1;
static uint16_t* out; static drawn_t* before; static volatile int next_strip;
static bool ground_new; static uint16_t ground;
static uint16_t* order; static uint32_t count_pixels[2], count_cells[2];
line_stats_t line_stats;

void line_init(void) {
    seg = plat_big(MAXS * sizeof *seg); refs = plat_big(MAXREF * 2); ref_seg = plat_big(MAXREF * 2); ref_strip = plat_big(MAXREF); order = plat_big(MAXS * 2);
    for (int i = 0; i < 2; i++) tile[i] = plat_fast(STRIP * H * 2);
    lut = plat_fast(64 * 256 * 2);
}
uint16_t* line_lut(void) { return lut; }
void line_begin(void) { nseg = nref = nstyle = ntext = 0; post = NULL; line_glow(1, 0, 0); }
void line_post(strip_fn f, int y0, int y1) { post = f; post0 = y0; post1 = y1; }
void line_glow(float core, float halo, float reach) {
    if (nstyle == STYLES) nstyle--;
    if (reach > FAR - 2) reach = FAR - 2;
    uint8_t* p = profile[nstyle]; style_reach[nstyle] = reach < 1 ? 1 : reach;
    for (int i = 0; i < PROFILE + 8; i++) {
        const float d = (float)i / FINE - DEEP;                             // pixels from the line's edge, outside is above 0
        float v = clampf(.5f - d, 0, 1) * (core * (.80f + .20f * smooth(0, 5, -d)));    // the heart is a little brighter than the edge
        if (halo > 0 && reach > 0 && d > -1) { const float k = clampf(1 - (d + 1) / (reach + 1), 0, 1), g = halo * k * k * k; if (g > v) v = g; }
        p[i] = (uint8_t)(255 * clampf(v, 0, 1));
    }
    nstyle++;
}
static void add_seg(const pt* a, const pt* b, float e0, float e1, int flags) {
    const float dx = b->x - a->x, dy = b->y - a->y, l2 = dx * dx + dy * dy; const int st = nstyle - 1;
    float bright = (a->b + b->b) * 127.5f; if (bright < 3 && !(flags & OVER)) return; if (bright > 255) bright = 255;
    const float len = sqrtf(l2), ra = minf(a->r, DEEP - 1), rb = minf(b->r, DEEP - 1), R = maxf(ra, rb) + style_reach[st];
    const float x0 = minf(a->x, b->x) - R, x1 = maxf(a->x, b->x) + R, y0 = minf(a->y, b->y) - R, y1 = maxf(a->y, b->y) + R;
    if (x1 < 0 || x0 >= W || y1 < 0 || y0 >= H || nseg == MAXS) return;
    seg_t* s = &seg[nseg]; s->x = a->x; s->y = a->y; s->len = len; s->r = ra; s->reach = style_reach[st]; s->c = (uint8_t)a->c; s->bright = (uint8_t)bright; s->style = (uint8_t)st; s->flags = (uint8_t)flags;
    if (len < 1e-3f) { s->ux = 1; s->uy = 0; s->dr = 0; s->e0 = s->e1 = -1; }
    else { const float k = 1 / len; s->ux = dx * k; s->uy = dy * k; s->dr = (rb - ra) * k; s->e0 = e0; s->e1 = e1; }
    int i0 = (int)maxf(x0, 0) / STRIP, i1 = (int)minf(x1, W - 1) / STRIP; if (nref + i1 - i0 + 1 > MAXREF) return;
    for (int i = i0; i <= i1; i++) { ref_seg[nref] = (uint16_t)nseg; ref_strip[nref++] = (uint8_t)i; }
    nseg++;
}
void line_add(const pt* p, int n, int flags) {
    if (n < 1) return;
    if (n == 1) { add_seg(p, p, 0, 0, flags | 128); return; }
    const float reach = style_reach[nstyle - 1];
    #define ONE(i, first, last) do { const pt *a = &p[i], *b = &p[(i) + 1]; \
        float e0 = 0, e1 = 0; int cap = 0; const float dx = b->x - a->x, dy = b->y - a->y; \
        if (first) cap |= 128; else { const float px = a->x - p[(i) - 1].x, py = a->y - p[(i) - 1].y, cr = px * dy - py * dx, dt = px * dx + py * dy; if (dt <= fabsf(cr) * 1.6f) { if (cr || dt) cap |= 128; } else e0 = minf(fabsf(cr) / dt * .5f, 1) * (a->r + reach) + .3f; } \
        if (last) cap |= 64; else { const float nx = p[(i) + 2].x - b->x, ny = p[(i) + 2].y - b->y, cr = dx * ny - dy * nx, dt = dx * nx + dy * ny; if (dt > fabsf(cr) * 1.6f) e1 = minf(fabsf(cr) / dt * .5f, 1) * (b->r + reach) + .3f; } \
        add_seg(a, b, e0, e1, (flags & OVER) | cap); } while (0)
    if (!(flags & SORT)) { for (int i = 0; i < n - 1; i++) ONE(i, i == 0, i == n - 2); return; }
    float lo = 1e9f, hi = -1e9f; for (int i = 0; i < n; i++) { if (p[i].z < lo) lo = p[i].z; if (p[i].z > hi) hi = p[i].z; }
    enum { B = 256 }; static uint32_t c[B + 1]; memset(c, 0, sizeof c); const float k = (B - 1) / maxf(hi - lo, 1e-6f);
    #define BUCKET(i) (B - 1 - (int)((minf(p[i].z, p[(i) + 1].z) - lo) * k))
    for (int i = 0; i < n - 1; i++) c[BUCKET(i) + 1]++;
    for (int i = 0; i < B; i++) c[i + 1] += c[i];
    for (int i = 0; i < n - 1; i++) order[c[BUCKET(i)]++] = (uint16_t)i;
    for (int j = 0; j < n - 1; j++) { const int i = order[j]; ONE(i, i == 0, i == n - 2); }
}
int text_width(const char* s, int scale) { return (int)strlen(s) * 8 * scale; }
void line_text(float x, float y, int scale, const char* s, int chars, int value, int colour, bool over) {
    if (ntext == TEXTS || value < 4) return;
    const int n = (int)strlen(s); texts[ntext].x = (int)lrintf(x); texts[ntext].y = (int)lrintf(y); texts[ntext].scale = scale; texts[ntext].chars = chars < 0 || chars > n ? n : chars;
    strncpy(texts[ntext].s, s, 51); texts[ntext].v = (uint16_t)((value > 255 ? 255 : value) << 8 | colour); texts[ntext++].over = over;
}

// One column of one segment's body: a straight run down the strip
INLINE void run(uint16_t* restrict p, int n, int32_t d, int32_t dd, int32_t r, int32_t rr, const uint8_t* prof, uint32_t bright, uint32_t c) {
    do {
        const int32_t a = d >> 31; int32_t e = ((d ^ a) - a) - r; d += dd; r += rr;
        e >>= 13; if (e < 0) e = 0;
        const uint32_t v = ((prof[e] * bright) & 0xff00) | c; if (v > *p) *p = (uint16_t)v; p++;
    } while (--n);
}
INLINE void run_over(uint16_t* restrict p, int n, int32_t d, int32_t dd, int32_t r, int32_t rr, const uint8_t* prof, uint32_t bright, uint32_t c) {
    do {
        const int32_t a = d >> 31; int32_t e = ((d ^ a) - a) - r; d += dd; r += rr;
        e >>= 13; if (e < 0) e = 0;
        const uint32_t v = ((prof[e] * bright) & 0xff00) | c; if (v > *p || e < (DEEP + 2) * FINE) *p = (uint16_t)v; p++;
    } while (--n);
}
INLINE uint32_t cells_of(int y0, int y1) { return (2u << (y1 / CELL)) - (1u << (y0 / CELL)); }
static HOT uint32_t disc(uint16_t* t, int X0, const seg_t* s, float cx, float cy, float r) {
    const float R = r + s->reach; int xa = (int)ceilf(cx - R), xb = (int)floorf(cx + R), ya = (int)ceilf(cy - R), yb = (int)floorf(cy + R);
    if (xa < X0) xa = X0; if (xb > X0 + STRIP - 1) xb = X0 + STRIP - 1; if (ya < 0) ya = 0; if (yb > H - 1) yb = H - 1; if (xa > xb || ya > yb) return 0;
    const uint8_t* prof = profile[s->style]; const uint32_t br = (uint32_t)s->bright + 1, c = s->c;
    for (int x = xa; x <= xb; x++) { uint16_t* p = t + (x - X0) * H + ya; const float dx2 = ((float)x - cx) * ((float)x - cx);
        for (int y = ya; y <= yb; y++, p++) { const float dy = (float)y - cy; const float d = sqrtf(dx2 + dy * dy) - r; if (d >= s->reach) continue; int e = (int)((d + DEEP) * FINE); if (e < 0) e = 0; const uint32_t v = ((prof[e] * br) & 0xff00) | c; if (v > *p || ((s->flags & OVER) && d < 0)) *p = (uint16_t)v; } }
    return cells_of(ya, yb);
}
static HOT uint32_t body(uint16_t* t, int X0, const seg_t* s, uint32_t* pixels) {
    const float ux = s->ux, uy = s->uy, rm = maxf(s->r, s->r + s->dr * s->len), R = rm + s->reach - .2f, ta = -s->e0, tb = s->len + s->e1; uint32_t mask = 0;
    const float xs = s->x + ux * ta, xe = s->x + ux * tb, wx = fabsf(uy) * R;
    int xa = (int)ceilf(minf(xs, xe) - wx), xb = (int)floorf(maxf(xs, xe) + wx); if (xa < X0) xa = X0; if (xb > X0 + STRIP - 1) xb = X0 + STRIP - 1; if (xa > xb) return 0;
    const bool steep = fabsf(ux) < .004f, flat = fabsf(uy) < .004f; const float iux = steep ? 0 : 1 / ux, iuy = flat ? 0 : 1 / uy;
    const uint8_t* prof = profile[s->style]; const uint32_t br = (uint32_t)s->bright + 1, c = s->c; const int32_t dd = (int32_t)(ux * 65536), rr = (int32_t)(s->dr * uy * 65536); const bool over = s->flags & OVER;
    for (int x = xa; x <= xb; x++) {
        const float X = (float)x - s->x; float lo = -1e9f, hi = 1e9f;
        if (steep) { if (fabsf(X * uy) > R) continue; } else { const float m = X * uy * iux, h = R * fabsf(iux); lo = m - h; hi = m + h; }
        if (flat) { const float u = X * ux; if (u < ta || u > tb) continue; } else { float a = (ta - X * ux) * iuy, b = (tb - X * ux) * iuy; if (a > b) { const float q = a; a = b; b = q; } if (a > lo) lo = a; if (b < hi) hi = b; }
        lo += s->y; hi += s->y; if (lo < 0) lo = 0; if (hi > H - 1) hi = H - 1; if (hi < lo) continue;
        const int ya = (int)ceilf(lo), n = (int)hi - ya + 1; if (n <= 0) continue;
        const float Y = (float)ya - s->y, u = X * ux + Y * uy, d = Y * ux - X * uy, r = s->r + s->dr * u + DEEP * -1.0f;
        mask |= cells_of(ya, ya + n - 1); *pixels += (uint32_t)n; uint16_t* p = t + (x - X0) * H + ya;
        // r here is the radius less the depth of the profile, so that e counts from the profile's start
        if (over) run_over(p, n, (int32_t)(d * 65536), dd, (int32_t)(r * 65536), rr, prof, br, c); else run(p, n, (int32_t)(d * 65536), dd, (int32_t)(r * 65536), rr, prof, br, c);
    }
    return mask;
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
    static const FASTDATA uint16_t dither[4] = {0x000, 0x200, 0x300, 0x100}; const int y0 = cell * CELL; const uint16_t* restrict L = lut;
    for (int x = 0; x < STRIP; x++) {
        const uint16_t* p = t + x * H + y0; uint32_t* q = (uint32_t*)(out + (X0 + x) * H + (H - 1 - y0 - 1));
        const uint32_t d0 = dither[(x & 1) * 2], d1 = dither[(x & 1) * 2 + 1];
        for (int i = 0; i < CELL / 2; i++, p += 2) {
            uint32_t a = p[0] + d0, b = p[1] + d1; a -= (a >> 16) << 10; b -= (b >> 16) << 10;
            *q-- = (uint32_t)L[(a >> 2 & 0x3f00) | (a & 255)] << 16 | L[(b >> 2 & 0x3f00) | (b & 255)];
        }
    }
}
static void blank(int X0, int cell) {
    const uint32_t g = (uint32_t)ground << 16 | ground; for (int x = 0; x < STRIP; x++) { uint32_t* q = (uint32_t*)(out + (X0 + x) * H + (H - (cell + 1) * CELL)); for (int i = 0; i < CELL / 2; i++) q[i] = g; }
}
static HOT void work(int who) {
    uint16_t* t = tile[who]; uint32_t pixels = 0, cells = 0;
    for (;;) {
        const int k = __atomic_fetch_add(&next_strip, 1, __ATOMIC_RELAXED); if (k >= STRIPS) break;
        const int X0 = k * STRIP; uint32_t mask = 0;
        for (uint32_t i = starts[k]; i < starts[k + 1]; i++) {
            const seg_t* s = &seg[refs[i]];
            if (s->e0 >= 0) mask |= body(t, X0, s, &pixels);
            if (s->flags & 128) mask |= disc(t, X0, s, s->x, s->y, s->r);
            if (s->flags & 64) mask |= disc(t, X0, s, s->x + s->ux * s->len, s->y + s->uy * s->len, s->r + s->dr * s->len);
        }
        if (post) { post(t, X0); mask |= cells_of(post0, post1 - 1); }
        for (int i = 0; i < ntext; i++) mask |= text(t, X0, i);
        const uint32_t old = before->known && !ground_new ? before->cells[k] : 0x7fff;
        for (int c = 0; c < CELLS; c++) {
            if (mask >> c & 1) { colours(t, X0, c); for (int x = 0; x < STRIP; x++) memset(t + x * H + c * CELL, 0, CELL * 2); cells++; }
            else if (old >> c & 1) { blank(X0, c); cells++; }
        }
        before->cells[k] = (uint16_t)mask;
    }
    count_pixels[who] = pixels; count_cells[who] = cells;
}
void line_draw(uint16_t* panel, drawn_t* had) {
    const int64_t a = plat_us(); uint32_t c[STRIPS + 1] = {0};
    for (int i = 0; i < nref; i++) c[ref_strip[i] + 1]++;
    for (int i = 0; i < STRIPS; i++) c[i + 1] += c[i];
    memcpy(starts, c, sizeof starts); for (int i = 0; i < nref; i++) refs[c[ref_strip[i]]++] = ref_seg[i];
    const int64_t b = plat_us(); out = panel; before = had; ground = lut[0]; ground_new = had->ground != ground; next_strip = 0;
    plat_both(work); had->known = true; had->ground = ground;
    line_stats.us_bin = (uint32_t)(b - a); line_stats.us_draw = (uint32_t)(plat_us() - b); line_stats.segments = (uint32_t)nseg; line_stats.pixels = count_pixels[0] + count_pixels[1]; line_stats.cells = count_cells[0] + count_cells[1];
}
