// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// The director: which scene, how one becomes the next, the colours and the words.
#include "scenes.h"

const char* const film_names[SCENES] = {"wave", "title", "walk", "record", "spring", "jumper", "fill", "eye", "out"};
uint32_t film_us_points;
static pt *pa, *pb, *pm;

// ---- colours: a table of 64 covers x 256 parts of the line for each world, mixed at the borders ----
enum { NIGHT, DUSK, VINYL, NEON, WOOL, SPECTRUM, PAPER, WORLDS };
static uint16_t* worlds[WORLDS]; static int lut_a = -1, lut_b = -1, lut_k = -1;
typedef struct { float r, g, b; } rgb_t;
static rgb_t mix3(rgb_t a, rgb_t b, float k) { return (rgb_t){mixf(a.r, b.r, k), mixf(a.g, b.g, k), mixf(a.b, b.b, k)}; }
static rgb_t hue(float h, float s, float v) { h = fract(h) * 6; const float x[3] = {fabsf(h - 3) - 1, 2 - fabsf(h - 2), 2 - fabsf(h - 4)}; float o[3]; for (int i = 0; i < 3; i++) o[i] = 255 * v * (1 - s + s * clampf(x[i], 0, 1)); return (rgb_t){o[0], o[1], o[2]}; }
static rgb_t stops(const rgb_t* s, int n, float k) { k = clampf(k, 0, .9999f) * (float)(n - 1); const int i = (int)k; return mix3(s[i], s[i + 1], k - (float)i); }
static const rgb_t ground[WORLDS] = {{3, 4, 12}, {22, 14, 52}, {10, 6, 8}, {3, 3, 16}, {34, 7, 14}, {5, 3, 12}, {244, 234, 210}};
static rgb_t colour(int w, int c) {
    const float k = (float)c / 256;
    switch (w) {
        case NIGHT: { static const rgb_t s[] = {{255, 196, 120}, {255, 120, 110}, {190, 110, 255}, {90, 170, 255}, {110, 245, 225}}; return c == 255 ? (rgb_t){205, 215, 240} : stops(s, 5, k); }
        case DUSK: { static const rgb_t s[] = {{255, 214, 150}, {255, 160, 120}, {255, 120, 150}}, u[] = {{70, 150, 200}, {90, 110, 210}, {150, 90, 200}}; return c == 255 ? (rgb_t){255, 225, 190} : c < 128 ? stops(s, 3, k * 2) : stops(u, 3, k * 2 - 1); }
        case VINYL: { static const rgb_t s[] = {{255, 236, 190}, {255, 176, 60}, {250, 96, 44}, {200, 44, 70}, {130, 36, 110}, {84, 46, 130}}; return c == 255 ? (rgb_t){240, 220, 200} : stops(s, 6, k * 1.02f); }
        case NEON: return c == 255 ? (rgb_t){210, 235, 255} : hue(.48f + .42f * (.5f - .5f * cosf(PI2 * k)), .86f, 1);
        case WOOL: { static const rgb_t y[] = {{214, 38, 46}, {246, 232, 208}, {38, 120, 98}, {244, 178, 60}}; return c == 255 ? (rgb_t){250, 235, 215} : y[(c >> 6) & 3]; }
        case SPECTRUM: return c == 255 ? (rgb_t){255, 255, 255} : hue(k * 256 / 255, .80f, 1);
        default: { static const rgb_t s[] = {{24, 24, 44}, {18, 74, 110}, {20, 120, 130}, {150, 60, 44}, {24, 24, 44}}; return c == 255 ? s[0] : stops(s, 5, k); }
    }
}
static void make_world(int w) {
    for (int c = 0; c < 128; c++) for (int v = 0; v < 128; v++) {
        const float x = (float)v / 127; const rgb_t col = colour(w, c == 127 ? 255 : 2 * c); rgb_t o;
        if (w == PAPER) o = mix3(ground[w], col, minf(x * 1.15f, 1));
        else if (w == WOOL) o = x < .55f ? mix3(ground[w], mix3(ground[w], col, .75f), x / .55f) : mix3(mix3(ground[w], col, .75f), mix3(col, (rgb_t){255, 250, 240}, .16f), (x - .55f) / .45f);
        else { const float h = w == VINYL ? .45f : .62f; o = x < .62f ? mix3(ground[w], col, powf(x / .62f, 1.15f)) : mix3(col, (rgb_t){255, 255, 255}, (x - .62f) / .38f * h); }
        worlds[w][v << 7 | c] = rgb565((int)(o.r + .5f), (int)(o.g + .5f), (int)(o.b + .5f));
    }
}
static HOT void mix_worlds(const uint16_t* a, const uint16_t* b, uint32_t k, uint16_t* o) { for (int i = 0; i < LUT; i++) { const uint32_t x = (a[i] | (uint32_t)a[i] << 16) & 0x07e0f81f, y = (b[i] | (uint32_t)b[i] << 16) & 0x07e0f81f, m = (x + (((y - x) * k) >> 5)) & 0x07e0f81f; o[i] = (uint16_t)(m | m >> 16); } }
// as finely as the panel can show: for the long fade at the end
static HOT void mix_finely(const uint16_t* a, const uint16_t* b, int k, uint16_t* o) { for (int i = 0; i < LUT; i++) { const int x = a[i], y = b[i], r = (x >> 11 << 8) + ((y >> 11) - (x >> 11)) * k, g = ((x >> 5 & 63) << 8) + ((y >> 5 & 63) - (x >> 5 & 63)) * k, l = ((x & 31) << 8) + ((y & 31) - (x & 31)) * k; o[i] = (uint16_t)((r + 128) >> 8 << 11 | (g + 128) >> 8 << 5 | (l + 128) >> 8); } }
static void palette(int a, int b, float k) {
    if (b == NIGHT && a == PAPER && k > 0 && k < 1) { lut_a = -1; mix_finely(worlds[a], worlds[b], (int)(256 * k), line_lut()); return; }
    const int q = (int)(32 * k + .5f); if (a == lut_a && b == lut_b && q == lut_k) return;
    lut_a = a; lut_b = b; lut_k = q; uint16_t* o = line_lut();
    if (q == 0) memcpy(o, worlds[a], LUT * 2); else if (q == 32) memcpy(o, worlds[b], LUT * 2); else mix_worlds(worlds[a], worlds[b], (uint32_t)q, o);
}

// ---- the plan: a scene runs from its bar to the next one's, and takes `turn` bars from the last one's shape to its own ----
static const struct { float bar, turn, spread; scene_fn fn; int world, flags; float core, halo, reach; } plan[SCENES] = {
    {B_DOT, 0, 0, scene_wave, NIGHT, 0, 1, .55f, 20},
    {B_TITLE, 2.4f, 2.2f, scene_title, NIGHT, 0, 1, .50f, 16},
    {B_WALK, 1.3f, 1.2f, scene_walk, DUSK, 0, .96f, .34f, 11},
    {B_RECORD, 0, 0, scene_record, VINYL, 0, 1, .30f, 7},
    {B_SPRING, .7f, .5f, scene_spring, NEON, 0, 1, .42f, 9},
    {B_KNIT, .9f, .8f, scene_knit, WOOL, OVER | SORT, 1, 0, 1},
    {B_FILL, .5f, .4f, scene_fill, SPECTRUM, 0, 1, .34f, 7},
    {B_EYE, .5f, .4f, scene_eye, PAPER, 0, 1, 0, 1},
    {B_OUT, .8f, .3f, scene_out, NIGHT, 0, 1, .55f, 20},
};
int film_pace(float t) { const float bar = t / BAR; const int s = film_scene(t); return s == 0 ? 1 : plan[s].fn == scene_eye && bar < plan[s].bar + plan[s].turn ? 3 : plan[s].fn == scene_out && bar > 76.3f && bar < 76.85f ? 3 : 2; }
int film_scene(float t) { int s = SCENES - 1; while (s && t < plan[s].bar * BAR) s--; return s; }

// ---- the words ----
static const struct { float from, to; int x, y; const char* s; bool plate; } words[] = {
    {.75f, 1.95f, 0, 384, "no card in the slot.", false},
    {2.4f, 3.9f, 0, 384, "no files.", false},
    {4.6f, 7.5f, 0, 384, "there is only a line.", false},
    {10.4f, 11.7f, 0, 392, "a demo in one line", false},
    {12.8f, 15.6f, 0, 34, "it goes for a walk.", false},
    {25.0f, 28.6f, 40, 34, "a record is one line.", false},
    {33.0f, 35.6f, 40, 34, "so is a spring.", true},
    {45.2f, 48.0f, 40, 34, "so is a jumper.", true},
    {52.3f, 54.6f, 40, 34, "don't pull.", true},
    {57.0f, 59.8f, 0, 224, "fold it, and it fills everything.", true},
    {65.2f, 67.6f, 30, 34, "it was looking at you", true},
    {67.9f, 70.2f, 30, 34, "all the time.", true},
    {80.45f, 81.95f, 0, 384, "still no card in the slot.", false},
};
static void say(float bar) {
    for (int i = 0; i < (int)(sizeof words / sizeof *words); i++) {
        if (bar < words[i].from || bar > words[i].to) continue;
        const float on = (bar - words[i].from) * BAR, off = (words[i].to - bar) * BAR; const int n = (int)(on * 26), len = (int)strlen(words[i].s); const float a = smooth(0, .3f, off);
        const int x = words[i].x ? words[i].x : W / 2 - text_width(words[i].s, 2) / 2; if (words[i].plate) line_plate(x - 14, words[i].y - 6, x + text_width(words[i].s, 2) + 14, words[i].y + 36, smooth(0, .25f, on) * a);
        line_text((float)x, (float)words[i].y, 2, words[i].s, n, (int)(158 * a), 255, false);
        if (n < len) line_text((float)(x + n * 16), (float)words[i].y, 2, "_", 1, 158, 255, false);
    }
    if (bar > 76.9f && bar < 80) {
        static const char* const end[] = {"unbroken", "one line, one night, no card", "code, picture and sound: Claude, for Anne Jan", "letters: unscii-16 by Viznut", "hello badge.team"}; static const int y[] = {14, 60, 312, 352, 392}; static const float from[] = {76.9f, 77.1f, 77.3f, 77.5f, 77.7f};
        for (int i = 0; i < 5; i++) { const int sc = i ? 2 : 3; const float a = smooth(from[i], from[i] + .3f, bar) * (1 - smooth(79.6f, 79.95f, bar)); line_text((float)(W / 2 - text_width(end[i], sc) / 2), (float)y[i], sc, end[i], -1, (int)((i ? 140 : 190) * a), i ? 255 : 30, false); }
    }
}

// ---- the water under the walk: every column mirrors itself ----
enum { SHORE = 338 }; static float water_t, water_on, water_x[2], water_push; static int16_t swell[H - SHORE], near_[H - SHORE];
static HOT void water(uint16_t* s, int x0) {
    for (int x = 0; x < STRIP; x++) {
        uint16_t* p = s + x * H; const float X = (float)(x0 + x);
        float rings = 0; for (int i = 0; i < 2; i++) { const float d = X > water_x[i] ? X - water_x[i] : water_x[i] - X; rings += fsin(d * .17f - water_t * 13) * fexpn(d * .014f); }     // from each wheel, or each step
        const int32_t ring = (int32_t)(256 * water_push * rings);
        const int32_t wa = (int32_t)(256 * fsin(X * .021f + water_t * 1.3f)), wb = (int32_t)(256 * fsin(X * .047f - water_t * 1.9f));
        for (int y = SHORE; y < H; y++) {
            const int d = y - SHORE; int src = SHORE - 1 - d - ((swell[d] * 3 + (ring * near_[d] >> 8) + wa * (d >> 2) / 24 + wb * (d >> 2) / 40) >> 8);
            if (src > SHORE - 1) src = 2 * (SHORE - 1) - src; if (src < 0) src = 0;
            const uint32_t v = p[src], k = (uint32_t)(150 - d * 70 / (H - SHORE)); const uint32_t w = v ? ((v >> 9) * k >> 8) << 9 | 256 | (v & 0xfc) : 0; if (w > p[y]) p[y] = (uint16_t)w;
        }
    }
}

bool film_init(void) {
    line_init(); pa = plat_big(MAXP * sizeof(pt)); pb = plat_big(MAXP * sizeof(pt)); pm = plat_big(MAXP * sizeof(pt)); if (!pa || !pb || !pm) return false;
    for (int w = 0; w < WORLDS; w++) { if (!(worlds[w] = plat_big(LUT * 2))) return false; make_world(w); }
    return scenes_init();
}
enum { MORPH_MAX = 2200 };
static struct { const pt *a, *b; int na, nb, n; float k, spread; pt* o; } M;
static HOT void morph_half(int who) {
    const pt *a = M.a, *b = M.b; pt* o = M.o; const int na = M.na, nb = M.nb, n = M.n; const float k = M.k, spread = M.spread; const float fa = (float)(na - 1) / (float)(n - 1), fb = (float)(nb - 1) / (float)(n - 1), one = 1.0f / (float)(n - 1), run = k * (1 + spread);
    for (int i = who ? n / 2 : 0; i < (who ? n : n / 2); i++) {
        float q = clampf(run - spread * (float)i * one, 0, 1); q = q * q * (3 - 2 * q); const float ia = (float)i * fa, ib = (float)i * fb; const int ja = (int)ia, jb = (int)ib;
        const pt *a0 = &a[ja], *a1 = &a[ja + 1 < na ? ja + 1 : ja], *b0 = &b[jb], *b1 = &b[jb + 1 < nb ? jb + 1 : jb]; const float ka = ia - (float)ja, kb = ib - (float)jb, u = 1 - q;
        const float swing = 90 * q * u * fsin((float)i * one * 19);         // it swings out on its way, it is a thread
        o[i].x = (a0->x + (a1->x - a0->x) * ka) * u + (b0->x + (b1->x - b0->x) * kb) * q + swing * .4f; o[i].y = (a0->y + (a1->y - a0->y) * ka) * u + (b0->y + (b1->y - b0->y) * kb) * q + swing;
        o[i].r = a0->r * u + b0->r * q; o[i].b = a0->b * u + b0->b * q; o[i].c = q < .5f ? a0->c : b0->c; o[i].z = a0->z * u + b0->z * q;
    }
}
static int morph(const pt* a, int na, const pt* b, int nb, float k, float spread, int most, pt* o) { int n = na > nb ? na : nb; if (n > most) n = most; M = (typeof(M)){a, b, na, nb, n, k, spread, o}; plat_both(morph_half); return M.n; }
void film_frame(float t, uint16_t* panel, drawn_t* had, lights_t* lights) {
    const int64_t began = plat_us(); const float bar = t / BAR; const int s = film_scene(t); const float k = s && plan[s].turn > 0 ? (bar - plan[s].bar) / plan[s].turn : 1; const bool turning = s && k < 1;
    line_begin(); scene_reach = 0; int n; const pt* p;
    if (turning) { const int na = plan[s - 1].fn(t, pa), nb = plan[s].fn(t, pb); n = morph(pa, na, pb, nb, k, plan[s].spread, plan[s].fn == scene_eye ? na : plan[s].fn == scene_out ? na / 2 : MORPH_MAX, pm); p = pm; }
    else { n = plan[s].fn(t, pa); p = pa; }
    const int last = turning && k < .5f ? s - 1 : s; float reach = scene_reach > 0 && last < SCENES - 1 ? scene_reach : plan[last].reach;
    if (turning) reach = mixf(plan[s - 1].reach, plan[s].reach, k * k * k * k); if (turning && plan[s].fn == scene_eye) reach = 1.5f; line_glow(plan[last].core, plan[last].halo, minf(reach, plan[last].halo > 0 ? 99 : 1));
    line_add(p, n, turning && k < .8f ? 0 : plan[s].flags);
    float wk = turning ? smooth(.1f, .7f, k) : s == 3 ? smooth(24, 24.5f, bar) : 1; if (s == SCENES - 1) wk = smooth(76.0f, 77.2f, bar);
    if (s) palette(plan[s - 1].world, plan[s].world, wk); else palette(NIGHT, NIGHT, 0);
    water_on = smooth(12.6f, 13.6f, bar) * (1 - smooth(23.0f, 23.4f, bar));
    if (water_on > .5f) { water_t = t; walk_wet(t, water_x, &water_push); for (int d = 0; d < H - SHORE; d++) near_[d] = (int16_t)(256 * smooth(0, 10, (float)d) * fexpn((float)d * .035f)); for (int d = 0; d < H - SHORE; d++) swell[d] = (int16_t)(256 * fsin((float)d * .32f - t * 4.1f + 9 / (1 + (float)d * .05f)) * (.3f + (float)d * .012f)); line_post(water, SHORE, H); }
    say(bar); film_us_points = (uint32_t)(plat_us() - began);
    line_draw(panel, had);
    if (lights) {       // the light runs along the six LEDs, and the drums are in it
        const float kick = song_kick(t), level = (bar < 2 ? .1f : bar > 77 ? .25f * (1 - smooth(78, 80, bar)) : .30f + .5f * kick); const uint16_t* L = line_lut();
        for (int i = 0; i < 6; i++) { const float c = fract((float)i / 6 * .5f + t * .11f), on = level * (.45f + .55f * sinf(t * 2.2f + (float)i)); const uint16_t v = L[80 << 7 | (int)(c * 125)]; const float o = maxf(on, .03f) * .5f; lights->led[i][0] = (uint8_t)((v >> 11) * 8 * o); lights->led[i][1] = (uint8_t)((v >> 5 & 63) * 4 * o); lights->led[i][2] = (uint8_t)((v & 31) * 8 * o); }
        lights->keys = (uint8_t)(bar < 2 ? 0 : 10 + 30 * kick);
    }
}
