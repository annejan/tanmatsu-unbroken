// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// Unbroken on the badge. No card, no files, no radio: all of it is in this program. The song is made ahead by a quiet
// task on core 1 while the film's first minute leaves room; its place at the codec is the film's clock. Both cores draw
// strips in internal RAM and write them into the panel's own frame buffers, turned: no PPA. Any key but the volume keys
// leaves for the launcher, and so does the end.
//
// TEST=1 (make build TEST=1) is for runs with nobody there, and at night: the amplifier stays off and the codec gets
// zeros, the numbers go to the console, and /int/unbroken/run.txt may hold "FROMBAR TOBAR BAR,BAR,..." with the
// moments to keep the panel's own picture of (/int/unbroken/shot-*.rle, tools/rle2png.py).
#ifndef TEST
#define TEST 0
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include "../src/film.h"
#include "../src/rate2.h"
#include "bsp/audio.h"
#include "bsp/device.h"
#include "bsp/display.h"
#include "bsp/input.h"
#include "bsp/led.h"
#include "driver/i2s_common.h"
#include "esp_app_desc.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/idf_additions.h"
#include "freertos/task.h"
#include "nvs.h"
#include "nvs_flash.h"
#include "panel.h"
#include "tpk_crashlog.h"
#if TEST
#include <dirent.h>
#include <unistd.h>
#include "esp_vfs_fat.h"
#endif
static const char TAG[] = "unbroken";
INLINE int64_t now_us(void) { return esp_timer_get_time(); }

// ---- what the drawing and the music need ----
void* plat_big(size_t n) { void* p = heap_caps_aligned_calloc(128, 1, (n + 127) & ~(size_t)127, MALLOC_CAP_SPIRAM); if (!p) ESP_LOGE(TAG, "%u bytes did not fit in PSRAM", (unsigned)n); return p; }
void* plat_fast(size_t n) { void* p = heap_caps_aligned_calloc(128, 1, (n + 127) & ~(size_t)127, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT); if (!p) ESP_LOGW(TAG, "%u bytes went to PSRAM", (unsigned)n); return p ? p : plat_big(n); }
int64_t plat_us(void) { return esp_timer_get_time(); }
static TaskHandle_t helper, film; static void (*volatile job)(int);
static void helper_task(void* arg) { (void)arg; for (;;) { ulTaskNotifyTake(pdTRUE, portMAX_DELAY); job(1); xTaskNotifyGive(film); } }
void plat_both(void (*work)(int)) { job = work; xTaskNotifyGive(helper); work(0); ulTaskNotifyTake(pdTRUE, portMAX_DELAY); }

// ---- the sound: the song at 22050 Hz, doubled ----
enum { HALF = 256 };
static i2s_chan_handle_t i2s; static volatile bool sound_run, clock_ok; static volatile int64_t clock_base; static volatile int song_from; static volatile uint32_t gaps; static TaskHandle_t sound_task_handle;
static void sound_task(void* arg) {
    (void)arg; static int16_t block[HALF * 4]; i2s_chan_info_t info = {0}; i2s_channel_get_info(i2s, &info); const int dma = (int)(info.total_dma_buf_size / 4); int64_t written = 0; int at = song_from; int blocks = 0;
    while (sound_run) {
        const int made = __atomic_load_n(&song.made, __ATOMIC_ACQUIRE); bool ok = at + HALF + 16 <= made || (made >= song.frames && at + HALF + 8 <= song.frames);
        if (ok && !TEST) rate2(song.stereo + at * 2 + 12, block, HALF); else memset(block, 0, sizeof block);     // six frames on: rate2 looks back
        if (!ok && at + HALF + 8 < song.frames) gaps++;
        at += HALF; size_t left = sizeof block; const uint8_t* p = (const uint8_t*)block;
        while (left && sound_run) { size_t w = 0; const esp_err_t r = i2s_channel_write(i2s, p, left, &w, 100); if (r != ESP_OK && !w) vTaskDelay(1); p += w; left -= w; }
        written += HALF * 2; blocks++;
        // when the song's first sample was heard, by the last write; smoothed
        const int64_t base = now_us() - (written - dma) * 1000000 / 44100 - (int64_t)song_from * 1000000 / RATE;
        if (blocks * HALF * 2 > dma + 4 * HALF) { if (!clock_ok) { clock_base = base; clock_ok = true; } else clock_base += (base - clock_base) / 64; }
    }
    sound_task_handle = NULL; vTaskDelete(NULL);
}
static float film_time(int64_t us) { return (float)(us - clock_base) / 1e6f; }
static int volume = 50;
static bool sound_start(void) {
    bsp_audio_set_amplifier(false); if (bsp_audio_get_i2s_handle(&i2s) != ESP_OK) return false;
    if (i2s_channel_disable(i2s) == ESP_OK) { bsp_audio_set_rate(44100); i2s_channel_enable(i2s); }
    bsp_audio_set_volume(TEST ? 0 : (float)volume); sound_run = true;
    if (xTaskCreatePinnedToCore(sound_task, "sound", 3072, NULL, 20, &sound_task_handle, 1) != pdPASS) return false;
    if (!TEST) bsp_audio_set_amplifier(true);
    return true;
}
static int launcher_volume(void) { nvs_handle_t h; uint8_t v = 50; bool phones = false; bsp_input_read_action(BSP_INPUT_ACTION_TYPE_AUDIO_JACK, &phones); if (nvs_open("system", NVS_READONLY, &h) == ESP_OK) { nvs_get_u8(h, phones ? "hp.volume" : "speaker.volume", &v); nvs_close(h); } return v < 40 ? 40 : v > 65 ? 65 : v; }

// ---- the song's maker ----
static volatile uint32_t song_ms;
static void maker_task(void* arg) { (void)arg; const int64_t a = now_us(); int k = 0; while (song_make()) if (!(++k & 63)) vTaskDelay(1); song_ms = (uint32_t)((now_us() - a) / 1000); ESP_LOGI(TAG, "The song is whole after %u ms", (unsigned)song_ms); vTaskDelete(NULL); }

// ---- the six LEDs and the light behind the keys: they hang on a slow bus ----
static lights_t lights; static volatile int leds_run;
static void leds_task(void* arg) {
    (void)arg; uint8_t shown[18] = {1}, own = 0; const bool have_keys = bsp_input_get_backlight_brightness(&own) == ESP_OK; uint8_t keys_shown = own; bsp_led_set_mode(false);
    while (leds_run == 1) {
        lights_t n = lights; if (have_keys && n.keys != keys_shown && bsp_input_set_backlight_brightness(n.keys) == ESP_OK) keys_shown = n.keys;
        if (memcmp(n.led, shown, 18)) { for (int i = 0; i < 6; i++) bsp_led_set_pixel_rgb((uint32_t)i, n.led[i][0], n.led[i][1], n.led[i][2]); if (bsp_led_send() != ESP_OK) break; memcpy(shown, n.led, 18); }
        vTaskDelay(pdMS_TO_TICKS(30));
    }
    bsp_led_clear(); bsp_led_send(); bsp_led_set_mode(true); if (have_keys) bsp_input_set_backlight_brightness(own); leds_run = 0; vTaskDelete(NULL);
}
static void leave(void) {
    tpk_crashlog_progress(); sound_run = false; for (int i = 0; i < 40 && sound_task_handle; i++) vTaskDelay(pdMS_TO_TICKS(10)); bsp_audio_set_amplifier(false);
    if (leds_run == 1) { leds_run = 2; for (int i = 0; i < 40 && leds_run; i++) vTaskDelay(pdMS_TO_TICKS(10)); }
    if (TEST) { ESP_LOGI(TAG, "AUTORUN done"); vTaskDelay(pdMS_TO_TICKS(1200)); }
    bsp_device_restart_to_launcher(); for (;;) vTaskDelay(1000);
}
static void keys(QueueHandle_t q) {
    bsp_input_event_t e;
    while (q && xQueueReceive(q, &e, 0) == pdTRUE) {
        if (e.type == INPUT_EVENT_TYPE_ACTION && e.args_action.type == BSP_INPUT_ACTION_TYPE_POWER_BUTTON && e.args_action.state) leave();
        if (e.type == INPUT_EVENT_TYPE_NAVIGATION && e.args_navigation.state) {
            const int k = e.args_navigation.key; if (k == BSP_INPUT_NAVIGATION_KEY_VOLUME_UP || k == BSP_INPUT_NAVIGATION_KEY_VOLUME_DOWN) { volume += k == BSP_INPUT_NAVIGATION_KEY_VOLUME_UP ? 5 : -5; volume = volume < 0 ? 0 : volume > 100 ? 100 : volume; if (!TEST) bsp_audio_set_volume((float)volume); } else leave();
        }
        if (e.type == INPUT_EVENT_TYPE_KEYBOARD) leave();
    }
    tpk_crashlog_progress();
}

// ---- how many refreshes a picture of each scene stays: one is 60 a second ----
static struct { uint32_t n, us, worst, points, draw, late; } sum[SCENES];
#if TEST
static float stops[16]; static int nstops; static uint16_t* kept[16];
#endif
#if TEST
static void save(const char* name, const uint16_t* p) {     // runs of 16-bit pixels: count, pixel
    FILE* f = fopen(name, "wb"); if (!f) { ESP_LOGE(TAG, "%s not written", name); return; }
    static uint16_t b[2048]; int k = 0; for (int i = 0; i < W * H;) { int j = i + 1; while (j < W * H && p[j] == p[i] && j - i < 65535) j++; b[k++] = (uint16_t)(j - i); b[k++] = p[i]; i = j; if (k == 2048) { fwrite(b, 2, 2048, f); k = 0; } } fwrite(b, 2, (size_t)k, f); fclose(f);
}
#endif
static void film_task(void* arg) {
    (void)arg; QueueHandle_t q = NULL; bsp_input_get_queue(&q); const int64_t a = now_us(); static drawn_t had[3]; float from = 0, to = 1e9f;
    if (!panel_init()) { ESP_LOGE(TAG, "No panel"); leave(); }
    if (!song_init() || !film_init()) { ESP_LOGE(TAG, "No memory"); leave(); }
    for (int i = 0; i < 3; i++) memset(panel_buffer(i), 0, W * H * 2);
    panel_show(panel_free(), 0);
#if TEST
    { wl_handle_t wl; const esp_vfs_fat_mount_config_t m = {.max_files = 3}; if (esp_vfs_fat_spiflash_mount_rw_wl("/int", "locfd", &m, &wl) != ESP_OK) ESP_LOGE(TAG, "No /int");
      { DIR* d = opendir("/int/unbroken"); struct dirent* e; char name[300]; if (d) { while ((e = readdir(d))) if (!strncasecmp(e->d_name, "shot-", 5)) { snprintf(name, sizeof name, "/int/unbroken/%s", e->d_name); remove(name); } closedir(d); } }      // the last run's

      ESP_LOGI(TAG, "RESULT vectors against C: %d of 256000 pixels differ", line_test());
      FILE* f = fopen("/int/unbroken/run.txt", "r"); char list[128] = "", first[8] = ""; if (f && fscanf(f, "%7s", first) == 1 && !strcmp(first, "bench")) {
          float b; while (song_make()) tpk_crashlog_progress(); ESP_LOGI(TAG, "RESULT the song alone: %u ms", (unsigned)((now_us() - a) / 1000));
          while (fscanf(f, "%f", &b) == 1) { uint32_t v[10] = {0}; for (int i = 0; i < 14; i++) { const int k = panel_free(); const int64_t x = now_us(); film_frame(b * BAR + (float)i * .0333f, panel_buffer(k), &had[k], NULL); const int64_t y = now_us(); panel_show(k, 0); const int64_t z = now_us(); if (i < 4) continue;
                  v[0] += (uint32_t)(y - x); v[1] += film_us_points; v[2] += line_stats.us_bin; v[3] += line_stats.us_draw; v[4] += line_stats.ink[0]; v[5] += line_stats.ink[1]; v[6] += line_stats.post[0]; v[7] += line_stats.colour[0]; v[8] += line_stats.colour[1]; v[9] += (uint32_t)(z - y); tpk_crashlog_progress(); }
              ESP_LOGI(TAG, "BENCH bar %5.1f %-7s %6.2f ms: points %5.2f bin %5.2f draw %6.2f (ink %6.2f %6.2f post %5.2f colour %5.2f %5.2f) flip %5.2f | %5u segs %7u px %4u cells", b, film_names[film_scene(b * BAR)], v[0] / 1e4f, v[1] / 1e4f, v[2] / 1e4f, v[3] / 1e4f, v[4] / 1e4f, v[5] / 1e4f, v[6] / 1e4f, v[7] / 1e4f, v[8] / 1e4f, v[9] / 1e4f, (unsigned)line_stats.segments, (unsigned)line_stats.pixels, (unsigned)line_stats.cells); }
          leave(); }
      if (!strcmp(first, "clean")) { fclose(f); remove("/int/unbroken/run.txt"); rmdir("/int/unbroken"); leave(); }      // nothing of the tests stays
      if (!strcmp(first, "crash")) abort();
      if (!strcmp(first, "hang")) for (;;) vTaskDelay(1);
      if (f) { rewind(f); if (fscanf(f, "%f %f %127s", &from, &to, list) >= 2) to *= BAR; else to = 1e9f; from *= BAR; fclose(f); for (char* c = list; *c && nstops < 16;) { char* e; stops[nstops] = strtof(c, &e); if (e == c) break; if ((kept[nstops] = plat_big(W * H * 2))) nstops++; c = *e == ',' ? e + 1 : e; } }
      ESP_LOGI(TAG, "AUTORUN from %.1f s to %.1f s, %d pictures kept", from, minf(to, T_END), nstops); }
#endif
    if (xTaskCreatePinnedToCore(maker_task, "maker", 6144, NULL, 2, NULL, 1) != pdPASS) leave();
    while (song.made < song.frames && song.made < (int)((from + .6f) * RATE)) { vTaskDelay(1); tpk_crashlog_progress(); }
    volume = launcher_volume(); song_from = (int)(from * RATE); if (!sound_start()) { ESP_LOGE(TAG, "No sound, so no clock"); leave(); }
    leds_run = 1; if (xTaskCreatePinnedToCore(leds_task, "leds", 3072, NULL, 2, NULL, 0) != pdPASS) leds_run = 0;
    while (!clock_ok) vTaskDelay(1);
    ESP_LOGI(TAG, "Ready in %d ms; refresh %u us; internal %u free, largest %u; PSRAM %u free", (int)((now_us() - a) / 1000), (unsigned)panel_period_us, (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL), (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL), (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
    uint32_t last = panel_refreshes() + 1, pictures = 0, sec = 0, all_late = 0; int64_t beat = now_us(), began = beat; float slowest = 1e9f; uint32_t sec_us = 0, sec_worst = 0, sec_pts = 0;
#if TEST
    int stop_i = 0;
#endif
    for (;;) {
        keys(q); const int i = panel_free(); const uint32_t c = panel_refreshes(); float t = film_time(panel_time(last));
        uint32_t want = last + film_pace(maxf(t, 0)); if ((int32_t)(want - c) < 2) want = c + 2; t = maxf(film_time(panel_time(want)), 0); if (t >= to || t >= T_END) break;
        const int64_t x = now_us(); film_frame(t, panel_buffer(i), &had[i], &lights); const uint32_t us = (uint32_t)(now_us() - x); const uint32_t got = panel_show(i, want); const int s = film_scene(t);
        const bool late = got != want && pictures > 3; sum[s].n++; sum[s].us += us; if (us > sum[s].worst) sum[s].worst = us; sum[s].points += film_us_points; sum[s].draw += line_stats.us_draw + line_stats.us_bin; sum[s].late += late; all_late += late; last = got; pictures++; sec++; sec_us += us; sec_pts += film_us_points; if (us > sec_worst) sec_worst = us;
#if TEST
        if (stop_i < nstops && t >= stops[stop_i] * BAR) memcpy(kept[stop_i++], panel_buffer(i), W * H * 2);
#endif
        const int64_t n = now_us(); if (n - beat >= 1000000) { const float fps = (float)sec * 1e6f / (float)(n - beat); if (fps < slowest && pictures > 80) slowest = fps; ESP_LOGI(TAG, "bar %5.1f %-7s %.1f fps, %.1f ms (points %.1f), worst %.1f, late %u; %u segs %u px %u cells; song %d s ahead, %u gaps", t / BAR, film_names[s], fps, sec_us / 1e3f / sec, sec_pts / 1e3f / sec, sec_worst / 1e3f, (unsigned)all_late, (unsigned)line_stats.segments, (unsigned)line_stats.pixels, (unsigned)line_stats.cells, (int)(song.made / RATE - t), (unsigned)gaps); beat = n; sec = sec_us = sec_worst = sec_pts = 0; }
    }
    const float took = (float)(now_us() - began) / 1e6f;
    ESP_LOGI(TAG, "RESULT %u pictures in %.1f s: %.2f a second, %u late, the slowest second %.1f; %u gaps in the sound; song %u ms", (unsigned)pictures, took, pictures / took, (unsigned)all_late, slowest, (unsigned)gaps, (unsigned)song_ms);
    for (int s = 0; s < SCENES; s++) if (sum[s].n) ESP_LOGI(TAG, "RESULT %-7s %4u pictures, %u late, mean %.2f ms (points %.2f, draw %.2f), worst %.2f", film_names[s], (unsigned)sum[s].n, (unsigned)sum[s].late, sum[s].us / 1e3f / sum[s].n, sum[s].points / 1e3f / sum[s].n, sum[s].draw / 1e3f / sum[s].n, sum[s].worst / 1e3f);
    ESP_LOGI(TAG, "RESULT internal %u free, %u at the least; PSRAM %u free; stacks: film %u, helper %u, sound %u", (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL), (unsigned)heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL), (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM), (unsigned)uxTaskGetStackHighWaterMark(film), (unsigned)uxTaskGetStackHighWaterMark(helper), (unsigned)(sound_task_handle ? uxTaskGetStackHighWaterMark(sound_task_handle) : 0));
#if TEST
    for (int i = 0; i < stop_i; i++) { char name[48]; snprintf(name, sizeof name, "/int/unbroken/shot-%05d.rle", (int)(stops[i] * 100 + .5f)); save(name, kept[i]); tpk_crashlog_progress(); }
#endif
    leave();
}
void app_main(void) {
    const bool crashed = tpk_crashlog_pending(); esp_err_t r = nvs_flash_init(); (void)r;
    const bsp_configuration_t cfg = {.display = {.requested_color_format = BSP_DISPLAY_COLOR_FORMAT_16_565RGB, .num_fbs = 3}};
    if ((r = bsp_device_initialize(&cfg)) != ESP_OK) { ESP_LOGE(TAG, "BSP: %s", esp_err_to_name(r)); vTaskDelay(100); bsp_device_restart_to_launcher(); return; }
    bsp_audio_set_amplifier(false); char elf[17]; esp_app_get_elf_sha256(elf, sizeof elf); ESP_LOGI(TAG, "Unbroken %s, ELF %s%s", esp_app_get_description()->version, elf, TEST ? ", a silent test build" : "");
    tpk_crashlog_report(); if (crashed) { ESP_LOGW(TAG, "The last run crashed: AUTORUN done, to the launcher"); vTaskDelay(pdMS_TO_TICKS(1200)); bsp_device_restart_to_launcher(); return; }
    tpk_crashlog_watch();
    if (xTaskCreatePinnedToCore(helper_task, "helper", 6144, NULL, 5, &helper, 1) != pdPASS || xTaskCreatePinnedToCore(film_task, "film", 12288, NULL, 5, &film, 0) != pdPASS) { ESP_LOGE(TAG, "No memory for the tasks"); bsp_device_restart_to_launcher(); }
}
