// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// The song and the film's cues. 110 beats a minute, a bar is 2.18 s, the film is 80 bars and a tail.
#pragma once
#include "plat.h"
#define RATE 22050
#define BPM  110.0f
#define BEAT (60.0f / BPM)
#define BAR  (4 * BEAT)
enum { B_DOT = 0, B_WAVE = 4, B_TITLE = 8, B_WALK = 12, B_BIKE = 18, B_RECORD = 24, B_SPRING = 32, B_KNIT = 44, B_PULL = 52, B_FILL = 56, B_EYE = 64, B_CLOSE = 74, B_OUT = 76, B_END = 80 };
#define T_END (B_END * BAR + 5.0f)          // the last sound has gone
// the curve that fills the picture gets finer at these bars, and the arpeggio twice as fast
static const float fill_bar[6] = {56, 57, 58, 60, 62, 64};

enum { LEAD_DIV = 2, GROOVE_DIV = 50 };     // the line's own voice and the place in its period at 11025 Hz, and all of the music under 150 Hz at 441 Hz
typedef struct { int16_t* stereo; int8_t* lead; int8_t* groove; uint8_t* phase; volatile int made; int frames; } song_t;
extern song_t song;
bool  song_init(void);
bool  song_make(void);                      // 1/86 s more of it. False: it is whole
float song_kick(float t);                   // 1 on a kick drum, then down to 0
float song_snare(float t);
