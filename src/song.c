// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// The song, made by code ahead of the film: a small synthesizer in floats and its score. One voice, the lead, never
// stops from bar 2 to the last bar; it glides from note to note and is the line's own voice. All else comes and goes.
#include "song.h"

song_t song;
enum { BLOCK = 256, CTL = 32 };
#define DT (1.0f / RATE)

// ---- the score ----
// chords: the bass note, then four notes from low to high
typedef struct { int8_t bass, n[4]; } chord_t;
enum { Dm, Bb, F_, C_, Gm, Am, A7, D_ };
static const chord_t chords[] = {
    [Dm] = {38, {62, 65, 69, 76}}, [Bb] = {34, {62, 65, 70, 74}}, [F_] = {41, {60, 65, 69, 72}}, [C_] = {36, {60, 64, 67, 74}},
    [Gm] = {43, {58, 62, 67, 69}}, [Am] = {45, {60, 64, 69, 71}}, [A7] = {45, {61, 64, 67, 69}}, [D_] = {38, {62, 66, 69, 76}},
};
static const uint8_t prog[B_END] = {
    Dm, Dm, Dm, Dm,  Dm, Bb, F_, C_,                                    // the dot, the wave
    Dm, Bb, F_, C_,                                                     // the title
    Dm, Bb, F_, C_,  Dm, Bb,  F_, C_, Dm, Bb, F_, C_,                   // the walk, the bicycle
    Dm, Bb, F_, C_,  Gm, Bb, F_, A7,                                    // the record
    Dm, Bb, F_, C_,  Dm, Bb, F_, C_,  Gm, Am, Bb, A7,                   // the spring
    Dm, Bb, F_, C_,  Gm, Dm, Bb, C_,  Gm, Am, Bb, A7,                   // the jumper, and the thread is pulled
    Dm, Bb, F_, C_,  Gm, Am, Bb, A7,                                    // it fills the picture
    Dm, Bb, F_, C_,  Gm, Dm, Bb, C_,  Gm, Bb, C_, C_,                   // the eye
    D_, D_, D_, D_,
};
// the lead: pairs of 16ths and note, bar after bar
typedef struct { uint8_t len, note; } note_t;
#define THEME_A {6,69},{2,74},{4,77},{4,76}, {6,74},{2,72},{4,74},{4,65}, {6,69},{2,72},{4,77},{4,79}, {8,76},{4,74},{4,72}
#define THEME_B {6,69},{2,74},{4,77},{4,81}, {6,79},{2,77},{4,74},{4,77}, {6,81},{2,79},{4,77},{4,72}, {6,76},{2,77},{4,79},{4,76}
#define THEME_G {6,74},{2,70},{4,74},{4,79}, {6,76},{2,72},{4,76},{4,81}, {6,82},{2,81},{4,77},{4,74}, {8,73},{4,76},{4,79}
#define STROLL  {2,74},{2,77},{2,81},{2,77},{4,74},{4,69}, {2,74},{2,77},{2,82},{2,77},{4,74},{4,70}, {2,72},{2,77},{2,81},{2,77},{4,72},{4,69}, {2,76},{2,79},{2,84},{2,79},{4,76},{4,74}
static const note_t lead_notes[] = {
    {32, 50}, {32, 50},                                                 // it wakes on a low D
    {16, 50}, {16, 53}, {16, 57}, {16, 55},
    THEME_A,
    STROLL, {2,74},{2,77},{2,81},{2,77},{4,74},{4,69}, {2,74},{2,77},{2,82},{2,86},{4,84},{4,82},
    {6,81},{2,77},{4,72},{4,77}, {6,79},{2,76},{4,72},{4,76}, THEME_A,
    {16,69}, {8,70},{8,74}, {16,72}, {8,67},{8,72}, {16,74}, {8,77},{8,74}, {16,72}, {8,73},{4,76},{4,79},    // the record
    THEME_A, THEME_B, THEME_G,
    {16,69}, {16,74}, {16,72}, {16,67}, {16,70}, {16,69}, {8,74},{8,77}, {16,76},                             // the jumper
    {16,74}, {16,76}, {16,77}, {8,79},{8,81},
    THEME_B, THEME_G,
    {12,69},{4,74}, {8,77},{8,74}, {12,72},{4,77}, {8,76},{8,79}, {12,82},{4,79}, {8,77},{8,81}, {12,79},{4,77}, {8,76},{8,72},
    {16,74}, {16,70}, {8,72},{8,67}, {16,64},
    {64, 62},
};
enum { NOTES = sizeof lead_notes / sizeof *lead_notes };

static int bar_in(int bar, int a, int b) { return bar >= a && bar < b; }
static bool kick_on(int bar, int s16) {
    if (bar_in(bar, B_WALK, B_BIKE)) return s16 == 0 || s16 == 8 || (s16 == 14 && (bar & 1));
    if (bar_in(bar, B_BIKE, B_RECORD - 1)) return !(s16 & 3);
    if (bar == B_RECORD - 1) return s16 < 8 && !(s16 & 3);
    if (bar_in(bar, B_RECORD, B_SPRING - 1)) return s16 == 0 || s16 == 7 || s16 == 10;
    if (bar_in(bar, B_SPRING, B_KNIT)) return !(s16 & 3) && !(bar == B_KNIT - 1 && s16 >= 12);
    if (bar_in(bar, B_KNIT + 4, B_PULL)) return s16 == 0 || s16 == 10;
    if (bar_in(bar, B_FILL + 1, B_EYE)) return !(s16 & 3) && !(bar == B_EYE - 1 && s16 >= 8);
    if (bar_in(bar, B_EYE, B_CLOSE)) return s16 == 0 || (s16 == 10 && (bar & 1));
    return false;
}
static bool snare_on(int bar, int s16) {
    if (bar_in(bar, B_WALK + 2, B_BIKE)) return s16 == 4 || s16 == 12;
    if (bar_in(bar, B_BIKE, B_RECORD - 1)) return s16 == 4 || s16 == 12;
    if (bar_in(bar, B_RECORD + 2, B_SPRING - 1)) return s16 == 4 || s16 == 12;
    if (bar == B_SPRING - 1 || bar == B_KNIT - 1) return s16 >= 8 && (s16 & 1) == 0;
    if (bar_in(bar, B_SPRING, B_KNIT)) return s16 == 4 || s16 == 12;
    if (bar_in(bar, B_FILL + 2, B_EYE - 1)) return s16 == 4 || s16 == 12;
    if (bar == B_EYE - 1) return s16 < 8 ? !(s16 & 1) : s16 < 14;
    if (bar_in(bar, B_EYE, B_CLOSE)) return s16 == 8;
    return false;
}
#define S16 (BEAT / 4)
static float since(float t, bool (*on)(int, int)) { const int k = (int)floorf(t / S16); for (int i = k; i >= 0 && i > k - 9; i--) if (i / 16 < B_END && on(i / 16, i & 15)) return t - (float)i * S16; return 9; }
float song_kick(float t) { const float d = since(t, kick_on); return d < 1 ? expf(-d * 9) : 0; }
float song_snare(float t) { const float d = since(t, snare_on); return d < 1 ? expf(-d * 9) : 0; }

// ---- the instruments ----
#define sin1 turn_sin
static float hz(float note) { return 440 * exp2f((note - 69) / 12); }
INLINE float blep(float p, float d) { if (p < d) { p = p / d; return p + p - p * p - 1; } if (p > 1 - d) { p = (p - 1) / d; return p * p + p + p + 1; } return 0; }
INLINE float saw(float* p, float d) { *p += d; if (*p >= 1) *p -= 1; return 2 * *p - 1 - blep(*p, d); }
typedef struct { float lo, bd; } svf_t;
INLINE float lowpass(svf_t* s, float x, float f, float q) { const float hi = x - s->lo - q * s->bd; s->bd += f * hi; s->lo += f * s->bd; return s->lo; }
static float cut(float h) { return 2 * sinf(3.14159f * minf(h, RATE * .22f) / RATE); }
static uint32_t rnd = 1; INLINE float noise(void) { rnd = rnd * 1664525u + 1013904223u; return (float)(int32_t)rnd / 2147483648.0f; }

enum { PLUCKS = 14 };
static struct { float p, f, env, dec, idx, pan, vol, ratio, mp; } pluck[PLUCKS]; static int pluck_i;
static void pluck_note(float note, float vol, float pan, float dec, float idx, float ratio) { typeof(pluck[0])* v = &pluck[pluck_i = (pluck_i + 1) % PLUCKS]; v->p = v->mp = 0; v->f = hz(note) * DT; v->env = 1; v->dec = expf(-DT / dec); v->idx = idx; v->pan = pan; v->vol = vol; v->ratio = ratio; }
static float pad_p[4][3], pad_f[4]; static svf_t pad_l, pad_r;
static float lead_p[3], lead_f = 0, lead_vib; static svf_t lead_s;
static float bass_p, bass_q, bass_f, bass_env, bass_len; static svf_t bass_s;
static float kick_t = 9, kick_p, kick_e, kick_f, sn_e, sn_f, snare_t = 9, snare_p, hat_e, hat_dec, hat_vol, hat_h, sn_b; static svf_t sn_s;
static float *echo_l, *echo_r; enum { ECHO = 16384 }; static int echo_i;
enum { LINES = 6 }; static const int room_n[LINES] = {1123, 1291, 1493, 1709, 1931, 2203}; static float* room[LINES]; static int room_i[LINES]; static float room_lp[LINES];
static float duck = 1, scope_lp1, scope_lp2, crack, pop, hp_l, hp_r; static int step_done, note_i, note_end; static float cur_note, blip_env, blip_p, blip_f, rise_p;

FASTDATA float sine_table[1026];
void sine_init(void) { for (int i = 0; i < 1026; i++) sine_table[i] = sinf(PI2 * (float)i / 1024); }
bool song_init(void) {
    sine_init();
    song.frames = (int)(T_END * RATE) + 64;
    song.stereo = plat_big((size_t)(song.frames + 16) * 4); song.lead = plat_big((size_t)song.frames / LEAD_DIV + 64); song.phase = plat_big((size_t)song.frames / LEAD_DIV + 64); song.groove = plat_big((size_t)song.frames / GROOVE_DIV + 64);
    echo_l = plat_big(ECHO * 4); echo_r = plat_big(ECHO * 4); if (!song.stereo || !song.lead || !song.phase || !song.groove || !echo_l || !echo_r) return false;
    for (int i = 0; i < LINES; i++) if (!(room[i] = plat_fast((size_t)room_n[i] * 4))) return false;
    step_done = -1; note_i = -1; note_end = 0; cur_note = 50; lead_f = hz(38) * DT; return true;
}
static void step(int k) {               // a new 16th
    const int bar = k / 16, s = k & 15; if (bar >= B_END) {        // home: one last chord, and the dot's own blips again
        if (k == B_END * 16) { const chord_t* e = &chords[prog[B_END - 1]]; for (int i = 0; i < 4; i++) pluck_note((float)e->n[i] + (i & 1 ? 12 : 0), .085f, .25f + .17f * (float)i, 1.3f, .7f, 1); bass_f = hz((float)e->bass) * DT; bass_len = 1.4f; bass_env = .8f; }
        if (!(s & 7) && k > B_END * 16) { blip_env = 1; blip_f = hz(s ? 86 : 81) * DT; } return;
    }
    const chord_t* c = &chords[prog[bar]];
    while (k >= note_end && note_i + 1 < NOTES) { note_i++; cur_note = lead_notes[note_i].note; note_end += lead_notes[note_i].len; }
    if (kick_on(bar, s)) { kick_t = 0; kick_p = 0; kick_e = kick_f = 1; }
    if (snare_on(bar, s)) { snare_t = 0; sn_e = sn_f = bar == B_SPRING - 1 || bar == B_KNIT - 1 || bar == B_EYE - 1 ? .42f + .03f * (float)s : 1; }
    // the bicycle's bell: when it sets off, and for the cat on the way home
    if ((bar == B_BIKE && (s == 6 || s == 7)) || (bar == B_OUT + 2 && (s == 4 || s == 5))) { pluck_note(100, .085f, .6f, .34f, 1.2f, 2.76f); pluck_note(107, .04f, .4f, .22f, .8f, 1.51f); }
    // the dot's blips, before there is a line
    if (bar < 2 && (s == 0 || s == 8) && k >= 8) { blip_env = 1; blip_f = hz(s ? 86 : 81) * DT; }
    // hats
    hat_vol = 0;
    if (bar_in(bar, B_WALK, B_BIKE)) { if (!(s & 1)) hat_vol = s & 2 ? .5f : .25f; }
    else if (bar_in(bar, B_BIKE, B_RECORD - 1) || bar_in(bar, B_SPRING, B_KNIT) || bar_in(bar, B_FILL + 3, B_EYE)) hat_vol = (s & 3) == 2 ? .9f : s & 1 ? .28f : .4f;
    else if (bar_in(bar, B_RECORD + 1, B_SPRING - 1)) { if (!(s & 1)) hat_vol = .4f; }
    else if (bar_in(bar, B_EYE, B_CLOSE)) { if (!(s & 1)) hat_vol = .22f; }
    if (hat_vol > 0) { hat_e = 1; hat_dec = expf(-DT / (hat_vol > .8f ? .07f : .025f)); }
    // the needles
    if (bar_in(bar, B_KNIT, B_PULL) && !(s & 1)) pluck_note(s & 2 ? 98 : 93, .035f, s & 2 ? .3f : .7f, .02f, 3, 3.7f);
    // the plucks: chord notes up and down
    static const uint8_t up[16] = {0, 1, 2, 3, 2, 1, 2, 3, 0, 1, 2, 3, 2, 3, 2, 1}; int every = 0; float vol = .1f, dec = .22f, idx = 1.6f, oct = 12, ratio = 2;
    if (bar_in(bar, B_TITLE, B_WALK)) { every = 2; vol = .10f; dec = .5f; idx = .8f; }
    if (bar_in(bar, B_WALK, B_BIKE)) { every = 4; vol = .13f; dec = .12f; oct = 0; }
    if (bar_in(bar, B_BIKE, B_RECORD)) { every = 2; vol = .12f; dec = .14f; oct = 0; }
    if (bar_in(bar, B_RECORD, B_SPRING)) { every = 4; vol = .10f; dec = .9f; idx = .5f; ratio = 1; }
    if (bar_in(bar, B_SPRING, B_KNIT)) { every = 1; vol = .085f; dec = .16f; idx = 1.2f + 1.4f * (.5f + .5f * sinf((float)k * .05f)); }
    if (bar_in(bar, B_KNIT, B_PULL)) { every = 2; vol = .12f; dec = .7f; idx = 1.1f; ratio = 4; }
    if (bar_in(bar, B_PULL, B_FILL)) { every = 1; vol = .06f + .02f * (float)(bar - B_PULL); dec = .1f; idx = .6f + .5f * (float)(bar - B_PULL); }
    if (bar_in(bar, B_FILL, B_EYE)) { every = (float)bar < fill_bar[1] ? 4 : (float)bar < fill_bar[2] ? 2 : 1; vol = .11f; dec = every == 4 ? .5f : every == 2 ? .3f : .15f; idx = 1.6f; }
    if (bar_in(bar, B_EYE, B_CLOSE)) { every = 2; vol = .075f; dec = .6f; idx = .7f; }
    if (bar > B_OUT) { every = 2; vol = .10f; dec = .16f; oct = 0; }
    else if (bar >= B_CLOSE) { every = 4; vol = .06f * (float)(B_END - bar) / 6; dec = .9f; idx = .5f; }
    if (every && s % every == 0) { const int i = up[(s / every) & 15], hi = bar_in(bar, B_SPRING, B_KNIT) && s >= 8 ? 12 : 0; pluck_note((float)c->n[i] + oct + (float)hi, vol * (s & 3 ? .8f : 1), .5f + .34f * sinf((float)k * 1.9f), dec, idx, ratio); }
    // the bass
    float bl = 0; int bo = 0;
    if (bar_in(bar, B_WAVE, B_TITLE)) { if (s == 0) bl = 1.9f; }
    else if (bar_in(bar, B_TITLE, B_WALK)) { if (s == 0) bl = 1.9f; }
    else if (bar_in(bar, B_WALK, B_BIKE)) { if (s == 0 || s == 8) bl = .16f; if (s == 4 || s == 12) { bl = .1f; bo = 12; } }
    else if (bar_in(bar, B_BIKE, B_RECORD)) { if ((s & 3) == 2) bl = .17f; if ((s & 3) == 0 && s) { bl = .08f; bo = 12; } }
    else if (bar_in(bar, B_RECORD, B_SPRING)) { if (s == 0) bl = .7f; if (s == 7) { bl = .3f; bo = 12; } if (s == 10) bl = .5f; }
    else if (bar_in(bar, B_SPRING, B_KNIT) || bar_in(bar, B_FILL + 2, B_EYE)) { if (s & 3) { bl = .1f; bo = (s & 3) == 3 ? 12 : 0; } }
    else if (bar_in(bar, B_KNIT + 4, B_PULL)) { if (s == 0) bl = 1.2f; if (s == 10) bl = .5f; }
    else if (bar_in(bar, B_PULL, B_FILL)) { if (!(s & 1)) bl = .1f; }
    else if (bar_in(bar, B_EYE, B_CLOSE)) { if (s == 0) bl = 1.1f; if (s == 10) { bl = .5f; bo = 12; } }
    else if (bar == B_CLOSE || bar == B_CLOSE + 1 || bar == B_OUT) { if (s == 0) bl = 1.9f; }
    else if (bar > B_OUT) { if ((s & 3) == 2) bl = .15f; if ((s & 7) == 4) { bl = .08f; bo = 12; } }
    if (bl > 0) { bass_f = hz((float)(c->bass + bo)) * DT; bass_len = bl; bass_env = 1; }
}
static float section(float bar, float a, float b, float in, float over) { return smooth(a - in, a, bar) * (1 - smooth(b - over, b, bar)); }
HOT bool song_make(void) {
    const int at = song.made; if (at >= song.frames) return false;
    const int n = song.frames - at < BLOCK ? song.frames - at : BLOCK; int16_t* o = song.stereo + at * 2;
    static float kick_fk, kick_ek, sn_ek, sn_fk; if (!at) { kick_fk = expf(-38 * DT); kick_ek = expf(-10 * DT); sn_ek = expf(-20 * DT); sn_fk = expf(-34 * DT); }
    static float lead_oct; const int echo_n = (int)(BEAT * .75f * RATE);
    float cl = 0, cp = 0, cb = 0, vl = 0, vp = 0, lead_send = 0, crk = 0, rise = 0, lead_sub = 0, target = 0, wide = 0, fade = 1, drums = 1;
    for (int i = 0; i < n; i++) {
        const int f = at + i;
        if (!(i % CTL)) {
            const float t = (float)f * DT, bar = t / BAR; const int k = (int)(t / S16 + .0005f); if (k != step_done) { step_done = k; step(k); }
            const int b = (int)bar; lead_oct = 0; target = hz(cur_note + lead_oct) * DT;
            // how loud and how open the lead and the pad are along the song
            vl = bar < 2 ? 0 : bar < 4 ? .16f * smooth(2, 3.5f, bar) : bar < 8 ? .16f + .08f * (bar - 4) / 4 : bar < 12 ? .20f : bar < 24 ? .17f : bar < 32 ? .15f : bar < 44 ? .20f : bar < 52 ? .15f : bar < 56 ? .15f + .04f * (bar - 52) / 4 : bar < 64 ? .20f : bar < 74 ? .19f : bar < 76 ? .17f : .15f * (1 - .4f * smooth(76.5f, 77.5f, bar)) * (1 - smooth(79.6f, 80.8f, bar));
            cl = bar < 4 ? 300 + 500 * (bar - 2) / 2 : bar < 8 ? 800 + 1000 * (bar - 4) / 4 : bar < 12 ? 2000 : bar < 18 ? 1500 : bar < 24 ? 2200 : bar < 32 ? 1100 + 900 * smooth(28, 32, bar) : bar < 44 ? 3200 : bar < 52 ? 1200 : bar < 56 ? 1400 + 1800 * (bar - 52) / 4 : bar < 64 ? 3400 : bar < 74 ? 1900 : 1600 - 1200 * smooth(74, 80, bar);
            lead_sub = bar < 8 ? .9f : .45f; lead_send = bar < 24 ? .35f : .45f;
            vp = .055f * section(bar, 4, 12.3f, 1.5f, .4f) + .030f * section(bar, 18, 24, .3f, .5f) + .060f * section(bar, 24, 32, .5f, .1f) + .050f * section(bar, 32, 44, .1f, .3f) + .066f * section(bar, 44, 56, .5f, .1f) + .052f * section(bar, 56, 64, .1f, .1f) + .066f * section(bar, 64, 80.6f, .1f, 1.2f);
            cp = 700 + 500 * sinf(bar * .9f) + (bar >= 32 && bar < 44 ? 1300 : 0) + (bar >= 52 && bar < 64 ? 350 * (bar - 52) / 2 : 0) + (bar >= 64 && bar < 74 ? 500 : 0);
            crk = bar >= 24 && bar < 32 ? 1 - smooth(31, 32, bar) : 0; rise = bar >= 52 && bar < 56 ? (bar - 52) / 4 : bar >= 30 && bar < 32 ? (bar - 30) / 2 * .8f : bar >= 62 && bar < 64 ? (bar - 62) / 2 * .8f : 0; if (rise > .985f) rise = 0;
            cb = cut(350 + 900 * bass_env * bass_env + (b >= 32 && b < 44 ? 400 : 0)); cl = cut(maxf(cl, 150)); cp = cut(maxf(cp, 300)); fade = 1 - smooth(B_END * BAR + 2, T_END - .2f, t); wide = bar < 4 ? 0 : 1; drums = b >= 24 && b < 32 ? .8f : 1;
            const chord_t* c = &chords[prog[b < B_END ? b : B_END - 1]]; for (int v = 0; v < 4; v++) pad_f[v] = hz((float)c->n[v]) * DT;
        }
        duck += ((kick_t < .16f ? .35f : 1) - duck) * (kick_t < .16f ? .02f : .0011f);
        // the lead
        lead_f += (target - lead_f) * .0032f; lead_vib += 5.2f * DT; if (lead_vib >= 1) lead_vib -= 1; const float lf = lead_f * (1 + .0045f * sin1(lead_vib));
        const float l1 = saw(&lead_p[0], lf * 1.0022f), l2 = saw(&lead_p[1], lf * .9978f); lead_p[2] += lf; if (lead_p[2] >= 1) lead_p[2] -= 1;
        const float lead = lowpass(&lead_s, (l1 + l2) * .42f + lead_sub * sin1(lead_p[2]), cl, .9f) * vl;
        // the pad
        float pl = 0, pr = 0; if (vp > .001f) { for (int v = 0; v < 4; v++) { const float a = saw(&pad_p[v][0], pad_f[v] * 1.004f), b2 = saw(&pad_p[v][1], pad_f[v] * .996f), c2 = saw(&pad_p[v][2], pad_f[v] * .5f); pl += a + .6f * c2; pr += b2 + .6f * c2; } }
        pl = lowpass(&pad_l, pl, cp, 1.1f) * vp * duck; pr = lowpass(&pad_r, pr, cp, 1.1f) * vp * duck;
        // the plucks
        float kl = 0, kr = 0; for (int v = 0; v < PLUCKS; v++) { typeof(pluck[0])* q = &pluck[v]; if (q->env < .002f) continue; q->env *= q->dec; q->p += q->f; if (q->p >= 1) q->p -= 1; q->mp += q->f * q->ratio; if (q->mp >= 1) q->mp -= 1; const float s = sin1(q->p + q->idx * q->env * .159f * sin1(q->mp)) * q->env * q->vol; kl += s * (1 - q->pan); kr += s * q->pan; }
        if (blip_env > .002f) { blip_env *= .9994f; blip_p += blip_f; if (blip_p >= 1) blip_p -= 1; const float s = sin1(blip_p) * blip_env * .10f; kl += s; kr += s; }
        kl *= 1.5f; kr *= 1.5f;
        // the bass: with a hard edge, for a speaker that has nothing under 300 Hz
        bass_len -= DT; bass_env *= bass_len > 0 ? .99995f : .9955f; const float bs = saw(&bass_p, bass_f), bq = saw(&bass_q, bass_f * 1.006f); float bass = lowpass(&bass_s, (bs + bq) * .5f, cb, .6f) * bass_env; bass = bass * 2.2f / (1 + fabsf(bass * 2.2f)) * .30f * (.35f + .65f * duck);
        // the drums
        float dr = 0; kick_t += DT; snare_t += DT;
        if (kick_t < .4f) { kick_p += (46 + 190 * kick_f) * DT; kick_f *= kick_fk; kick_e *= kick_ek; if (kick_p >= 1) kick_p -= 1; float s = sin1(kick_p) * kick_e * 1.5f; s = s / (1 + fabsf(s) * .5f); dr += s * .50f + (kick_t < .004f ? noise() * .12f : 0); }
        const float ns = noise();
        if (snare_t < .35f) { snare_p += 188 * DT; if (snare_p >= 1) snare_p -= 1; lowpass(&sn_s, ns, .95f, .8f); dr += sn_s.bd * sn_e * .26f + sin1(snare_p) * sn_f * .22f; sn_e *= sn_ek; sn_f *= sn_fk; }
        sn_b = ns - hat_h; hat_h = ns; float hat = 0; if (hat_e > .002f) { hat_e *= hat_dec; hat = sn_b * hat_e * hat_vol * .085f; }
        dr *= drums;
        if (crk > 0) { if ((rnd >> 8 & 0xffff) < 14) pop = .5f + .5f * noise(); pop *= -.72f; crack += (ns - crack) * .12f; dr += (pop * .10f + crack * .011f) * crk; }
        if (rise > 0) { rise_p += (180 + 1500 * rise * rise) * DT; if (rise_p >= 1) rise_p -= 1; lowpass(&sn_s, ns, .15f + .9f * rise, .5f); const float s = sn_s.bd * rise * rise * .032f + sin1(rise_p) * rise * .018f; pl += s; pr += s; }
        // the echo from side to side, and the room
        const int er = (echo_i - echo_n) & (ECHO - 1); const float el = echo_l[er], ee = echo_r[er]; const float sl = kl * .45f + lead * lead_send, sr = kr * .45f + lead * lead_send * .6f;
        echo_l[echo_i] = sl + ee * .42f; echo_r[echo_i] = sr * .5f + el * .42f; echo_i = (echo_i + 1) & (ECHO - 1);
        float rin = (kl + kr) * .30f + lead * .35f + (pl + pr) * .25f + (snare_t < .3f ? dr * .12f : 0) + (el + ee) * .2f, sum = 0, out[LINES];
        for (int q = 0; q < LINES; q++) { out[q] = room[q][room_i[q]]; room_lp[q] += (out[q] - room_lp[q]) * .45f; sum += room_lp[q]; } sum *= 2.0f / LINES;
        for (int q = 0; q < LINES; q++) { room[q][room_i[q]] = rin + (room_lp[q] - sum) * .86f; if (++room_i[q] == room_n[q]) room_i[q] = 0; }
        const float rl = (out[0] + out[2] - out[4]) * .22f, rr = (out[1] + out[3] - out[5]) * .22f;
        const float dlead = lead * (.55f + .45f * duck); float L = dlead + pl + kl + bass + dr + hat * .8f + el * .5f + rl, R = dlead + pr + kr + bass + dr + hat * 1.1f + ee * .5f + rr; (void)wide;
        hp_l += (L - hp_l) * .006f; hp_r += (R - hp_r) * .006f; L -= hp_l * .8f; R -= hp_r * .8f;         // little under 25 Hz
        L *= 1.25f * fade; R *= 1.25f * fade;
        #define SOFT(x) do { const float a = fabsf(x); if (a > .6f) x = (x > 0 ? 1 : -1) * (.6f + .37f * (1 - expf(-(a - .6f) / .37f))); } while (0)
        SOFT(L); SOFT(R); o[i * 2] = (int16_t)(L * 32000); o[i * 2 + 1] = (int16_t)(R * 32000);
        if (!(f % LEAD_DIV)) { song.lead[f / LEAD_DIV] = (int8_t)clampf(lead * 480, -127, 127); song.phase[f / LEAD_DIV] = (uint8_t)(int)(lead_p[2] * 255.99f); }
        scope_lp1 += (bass * 1.2f + dr + lead * .5f - scope_lp1) * .045f; scope_lp2 += (scope_lp1 - scope_lp2) * .045f; if (!(f % GROOVE_DIV)) song.groove[f / GROOVE_DIV] = (int8_t)clampf(scope_lp2 * 380, -127, 127);
    }
    __atomic_store_n(&song.made, at + n, __ATOMIC_RELEASE); return at + n < song.frames;
}
