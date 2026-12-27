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
INLINE float fract(float x) { return x - floorf(x); }
INLINE uint32_t hash(uint32_t x) { x ^= x >> 16; x *= 0x7feb352d; x ^= x >> 15; x *= 0x846ca68b; return x ^ x >> 16; }
INLINE float hashf(uint32_t x) { return (float)(hash(x) >> 8) / 16777216.0f; }
