// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// The line. One polyline of round, soft-edged, glowing segments, drawn at the panel's own 800x480 into strips of
// 16 columns in internal RAM and from there straight into the panel's frame buffer, turned on the way: no
// PPA, no picture in between. A pixel in a strip is 16 bits: the high byte is how much line there is (0 to 255),
// the low byte which part of the line it is. Two parts of the line meet as the larger of the two numbers. So a
// joint has no bead and a glow no seams. Colour comes last, from a table of 64 x 256 entries.
#pragma once
#include "plat.h"
enum { W = 800, H = 480, STRIP = 16, STRIPS = W / STRIP, CELL = 32, CELLS = H / CELL, MAXP = 16000 };

typedef struct { float x, y, r, b, c, z; } pt;  // place, half the thickness, how bright (0 to 1), which colour (0 to 255), depth (small: near)

enum { OVER = 1, SORT = 2 };        // OVER: covers what lies under it, with a dark edge. SORT: far parts first

// A pixel of a strip: how much line there is in the upper 7 bits, its colour in the next 7, two spare. So the two together are a place in
// the table of colours, and the larger pixel is the one with more line
enum { LUT = 128 * 128 };
#define INK_COLOUR(c) ((uint16_t)((c) >> 1 << 2))       // c: 0 to 255, 255 is the words' own
#define INK(v, c) ((uint16_t)(((v) << 8 & 0xfe00) | INK_COLOUR(c)))
void line_init(void);
void line_begin(void);
void line_glow(float core, float halo, float reach);    // the profile of what follows: halo (0 to 1) at the edge, reach in pixels
void line_add(const pt* p, int n, int flags);
void line_text(float x, float y, int scale, const char* s, int chars, int value, int colour, bool over);    // unscii-16, `chars` letters of it (-1: all)
void line_plate(int x0, int y0, int x1, int y1, float k);    // the line is dimmed here, for words to stand on
int  text_width(const char* s, int scale);
typedef void (*strip_fn)(uint16_t* strip, int x0);      // strip[(x - x0) * H + y]
void line_post(strip_fn f, int y0, int y1);             // a pass over rows y0 to y1 of every strip before the colours

typedef struct { uint16_t cells[STRIPS]; uint16_t ground; bool known; } drawn_t;    // what a frame buffer holds already
uint16_t* line_lut(void);                               // the table to fill
int  line_test(void);                                   // vector code against C: how many pixels differ. The vectors are used only when none does
void line_draw(uint16_t* panel, drawn_t* had);          // panel: 480 wide, 800 high, as the glass wants it

typedef struct { uint32_t us_bin, us_draw, segments, pixels, cells, ink[2], post[2], colour[2]; } line_stats_t;
extern line_stats_t line_stats;
INLINE uint16_t rgb565(int r, int g, int b) { r = r < 0 ? 0 : r > 255 ? 255 : r; g = g < 0 ? 0 : g > 255 ? 255 : g; b = b < 0 ? 0 : b > 255 ? 255 : b; return (uint16_t)((r & 248) << 8 | (g & 252) << 3 | b >> 3); }
