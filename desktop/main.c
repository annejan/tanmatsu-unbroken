// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// The film on a PC, with the badge's own drawing code: the panel's buffer, turned back upright.
//   film wav out.wav                  the song, 22050 Hz
//   film video FPS FROMBAR TOBAR      raw rgb565 pictures to stdout
//   film stills out-dir BAR...        out-dir/BAR.ppm
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include "../src/film.h"
void* plat_big(size_t n) { void* p = aligned_alloc(128, (n + 127) & ~(size_t)127); memset(p, 0, n); return p; }
void* plat_fast(size_t n) { return plat_big(n); }
void plat_both(void (*work)(int)) { work(0); work(1); }
int64_t plat_us(void) { struct timespec s; clock_gettime(CLOCK_MONOTONIC, &s); return s.tv_sec * 1000000ll + s.tv_nsec / 1000; }
static uint16_t *panel, *up; static drawn_t had;
static void turn(void) { for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) up[y * W + x] = panel[x * H + H - 1 - y]; }
static void w32(FILE* f, uint32_t v) { fwrite(&v, 4, 1, f); }
int main(int n, char** v) {
    if (n < 2) return 1;
    if (!song_init()) return 1;
    const int64_t a = plat_us(); while (song_make()) {} fprintf(stderr, "song %d frames in %d ms\n", song.made, (int)((plat_us() - a) / 1000));
    if (!strcmp(v[1], "wav")) { FILE* f = fopen(v[2], "wb"); const uint32_t b = (uint32_t)song.made * 4; fwrite("RIFF", 4, 1, f); w32(f, b + 36); fwrite("WAVEfmt ", 8, 1, f); w32(f, 16); w32(f, 1 | 2 << 16); w32(f, RATE); w32(f, RATE * 4); w32(f, 4 | 16 << 16); fwrite("data", 4, 1, f); w32(f, b); fwrite(song.stereo, 4, (size_t)song.made, f); fclose(f); return 0; }
    panel = plat_big(W * H * 2); up = plat_big(W * H * 2); if (!film_init()) return 1;
    if (!strcmp(v[1], "video")) { const float fps = (float)atof(v[2]); const double t0 = atof(v[3]) * BAR, t1 = atof(v[4]) * BAR; for (int i = 0;; i++) { const double t = t0 + i / (double)fps; if (t >= t1) break; film_frame((float)t, panel, &had, NULL); turn(); fwrite(up, 2, W * H, stdout); } return 0; }
    if (!strcmp(v[1], "cost")) { double sum[SCENES] = {0}, seg[SCENES] = {0}, pix[SCENES] = {0}, pts[SCENES] = {0}, cel[SCENES] = {0}; int c[SCENES] = {0}; for (float t = 0; t < T_END; t += 1 / 15.0f) { const int s = film_scene(t); film_frame(t, panel, &had, NULL); sum[s] += line_stats.us_draw + line_stats.us_bin; seg[s] += line_stats.segments; pix[s] += line_stats.pixels; pts[s] += film_us_points; cel[s] += line_stats.cells; c[s]++; } for (int s = 0; s < SCENES; s++) printf("%-8s points %.2f ms, draw %.2f ms, %5.0f segments, %6.0f pixels, %3.0f cells\n", film_names[s], pts[s] / c[s] / 1e3, sum[s] / c[s] / 1e3, seg[s] / c[s], pix[s] / c[s], cel[s] / c[s]); return 0; }
    if (!strcmp(v[1], "stills")) for (int i = 3; i < n; i++) { char name[256]; snprintf(name, sizeof name, "%s/%06.2f.ppm", v[2], atof(v[i])); film_frame((float)(atof(v[i]) * BAR), panel, &had, NULL); turn(); FILE* f = fopen(name, "wb"); fprintf(f, "P6 %d %d 255\n", W, H); for (int k = 0; k < W * H; k++) { const int q = up[k]; const uint8_t c[3] = {(uint8_t)((q >> 11) * 255 / 31), (uint8_t)((q >> 5 & 63) * 255 / 63), (uint8_t)((q & 31) * 255 / 31)}; fwrite(c, 3, 1, f); } fclose(f); }
    return 0;
}
