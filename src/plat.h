// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// What the drawing and the music need from the machine: main/main.c on the badge, desktop/main.c on a PC.
#pragma once
#include <math.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#ifdef ESP_PLATFORM
#include "esp_attr.h"
#define HOT IRAM_ATTR __attribute__((noinline))
#define FASTDATA DRAM_ATTR
#else
#define HOT __attribute__((noinline))
#define FASTDATA
#endif
#define INLINE static inline __attribute__((always_inline))

void* plat_big(size_t n);           // zeroed, 128-byte lines, PSRAM on the badge
void* plat_fast(size_t n);          // the same in internal RAM
void  plat_both(void (*work)(int)); // work(0) and work(1), a core each; back when both are done
int64_t plat_us(void);

#define PI2 6.2831853f
INLINE float clampf(float x, float a, float b) { return x < a ? a : x > b ? b : x; }
INLINE float mixf(float a, float b, float k) { return a + (b - a) * k; }
INLINE float maxf(float a, float b) { return a > b ? a : b; }
INLINE float minf(float a, float b) { return a < b ? a : b; }
INLINE float smooth(float a, float b, float x) { x = clampf((x - a) / (b - a), 0, 1); return x * x * (3 - 2 * x); }
INLINE float fract(float x) { const int i = (int)x; const float f = x - (float)i; return f < 0 ? f + 1 : f; }
INLINE uint32_t hash(uint32_t x) { x ^= x >> 16; x *= 0x7feb352d; x ^= x >> 15; x *= 0x846ca68b; return x ^ x >> 16; }
INLINE float hashf(uint32_t x) { return (float)(hash(x) >> 8) / 16777216.0f; }

// The C library's sinf() takes some hundreds of cycles on the badge; these take some tens. A straight line between 1024 places: 5e-6 off at most
extern float sine_table[1026];
void sine_init(void);
INLINE float turn_sin(float p) { const float x = p * 1024; int i = (int)x; if (x < (float)i) i--; const float f = x - (float)i; i &= 1023; return sine_table[i] + (sine_table[i + 1] - sine_table[i]) * f; }  // of whole turns
INLINE float fsin(float a) { return turn_sin(a * .15915494f); }
INLINE float fcos(float a) { return turn_sin(a * .15915494f + .25f); }
INLINE float fexpn(float x) { x = 1 - x * .0625f; if (x <= 0) return 0; x *= x; x *= x; x *= x; return x * x; }    // near enough to exp(-x), x from 0
INLINE float fatan2(float y, float x) { const float ax = x < 0 ? -x : x, ay = y < 0 ? -y : y, a = (ax < ay ? ax : ay) / (ax > ay ? ax : ay + 1e-9f), s = a * a; float r = ((-.0464964749f * s + .15931422f) * s - .327622764f) * s * a + a; if (ay > ax) r = 1.57079637f - r; if (x < 0) r = 3.14159274f - r; return y < 0 ? -r : r; }
