// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// The wrap of the driver's callbacks is tanmatsu-port-kit's tpk_panel_refresh.c (MIT), here with a counter and a
// time for each refresh in place of a semaphore only. Below chip revision 3 on_refresh_done comes from the DMA
// interrupt that restarts the refresh with the buffer that was selected last.
#include "panel.h"
#include "bsp/display.h"
#include "esp_attr.h"
#include "esp_cache.h"
#include "esp_lcd_mipi_dsi.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

static const char TAG[] = "panel";
esp_err_t __real_esp_lcd_dpi_panel_register_event_callbacks(esp_lcd_panel_handle_t panel, const esp_lcd_dpi_panel_event_callbacks_t* cbs, void* ctx);
static DRAM_ATTR esp_lcd_dpi_panel_color_trans_done_cb_t bsp_done;
static DRAM_ATTR esp_lcd_dpi_panel_refresh_done_cb_t bsp_refresh;
static DRAM_ATTR void* bsp_ctx;
static DRAM_ATTR SemaphoreHandle_t tick; static StaticSemaphore_t tick_buffer;
static DRAM_ATTR volatile uint32_t count; static DRAM_ATTR volatile int64_t count_at; static DRAM_ATTR volatile int selected = 0, scanned = 0;
static uint16_t* fb[3]; uint32_t panel_period_us = 16700; static bool active;

static IRAM_ATTR bool on_done(esp_lcd_panel_handle_t p, esp_lcd_dpi_panel_event_data_t* e, void* c) { (void)c; return bsp_done && bsp_done(p, e, bsp_ctx); }
static IRAM_ATTR bool on_refresh(esp_lcd_panel_handle_t p, esp_lcd_dpi_panel_event_data_t* e, void* c) {
    (void)c; const bool y = bsp_refresh && bsp_refresh(p, e, bsp_ctx); BaseType_t woken = pdFALSE;
    count_at = esp_timer_get_time(); count = count + 1; scanned = selected; xSemaphoreGiveFromISR(tick, &woken); return y || woken == pdTRUE;
}
esp_err_t __wrap_esp_lcd_dpi_panel_register_event_callbacks(esp_lcd_panel_handle_t panel, const esp_lcd_dpi_panel_event_callbacks_t* cbs, void* ctx) {
    if (!tick) tick = xSemaphoreCreateBinaryStatic(&tick_buffer);
    bsp_done = cbs ? cbs->on_color_trans_done : NULL; bsp_refresh = cbs ? cbs->on_refresh_done : NULL; bsp_ctx = ctx;
    const esp_lcd_dpi_panel_event_callbacks_t ours = {.on_color_trans_done = on_done, .on_refresh_done = on_refresh};
    const esp_err_t r = __real_esp_lcd_dpi_panel_register_event_callbacks(panel, &ours, NULL); active = r == ESP_OK;
    if (!active) { ESP_LOGE(TAG, "No refresh callback: %s", esp_err_to_name(r)); return __real_esp_lcd_dpi_panel_register_event_callbacks(panel, cbs, ctx); }
    return r;
}
bool panel_init(void) {
    esp_lcd_panel_handle_t p = NULL; if (bsp_display_get_panel(&p) != ESP_OK || !p || !active) return false;
    if (esp_lcd_dpi_panel_get_frame_buffer(p, 3, (void**)&fb[0], (void**)&fb[1], (void**)&fb[2]) != ESP_OK) return false;
    const uint32_t c0 = count; const int64_t t0 = esp_timer_get_time(); while (count - c0 < 12) { if (esp_timer_get_time() - t0 > 1000000) return false; vTaskDelay(1); }
    // the period: over ten whole refreshes
    uint32_t c1; int64_t a, b; do { c1 = count; a = count_at; } while (c1 != count); while (count < c1 + 10) vTaskDelay(1); uint32_t c2; do { c2 = count; b = count_at; } while (c2 != count);
    panel_period_us = (uint32_t)((b - a) / (c2 - c1)); return true;
}
uint16_t* panel_buffer(int i) { return fb[i]; }
uint32_t panel_refreshes(void) { return count; }
int panel_shown(void) { return scanned; }
int64_t panel_time(uint32_t refresh) { uint32_t c; int64_t a; do { c = count; a = count_at; } while (c != count); return a + (int64_t)(int32_t)(refresh - c) * panel_period_us; }
int panel_free(void) { for (int k = 0;; k++) { for (int i = 0; i < 3; i++) if (i != selected && i != scanned) return i; xSemaphoreTake(tick, pdMS_TO_TICKS(40)); if (k > 100) return (selected + 1) % 3; } }
uint32_t panel_show(int i, uint32_t refresh) {
    esp_cache_msync(fb[i], 480 * 800 * 2, ESP_CACHE_MSYNC_FLAG_DIR_C2M);
    for (int k = 0; k < 20 && (scanned != selected || (int32_t)(count + 1 - refresh) < 0); k++) xSemaphoreTake(tick, pdMS_TO_TICKS(40));
    bsp_display_blit(0, 0, 480, 1, fb[i]); selected = i;    // one row: the cache is written back already
    return count + 1;
}
