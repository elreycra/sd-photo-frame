/* First program for a new board: mounts the card, scans it, decodes photos and
 * reports time and memory over USB. It does not touch the screen yet.
 *
 * Builds with ESP-IDF v6.0.3. NOT RUN ON A BOARD YET. */
#include <inttypes.h>

#include "board.h"
#include "card.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "pf_decode.h"
#include "pf_fs_fatfs.h"
#include "pf_library.h"

static const char *TAG = "frame";

#define DECODE_MEMORY ((size_t)CONFIG_PF_DECODE_MEMORY_MB * 1024 * 1024)
#define SCREEN_PIXELS (PF_LCD_NATIVE_WIDTH * PF_LCD_NATIVE_HEIGHT)

static int64_t ms_since(int64_t start) { return (esp_timer_get_time() - start) / 1000; }

static size_t free_psram(void) { return heap_caps_get_free_size(MALLOC_CAP_SPIRAM); }

static void try_photos(const pf_fs *fs, const pf_library *lib)
{
    uint16_t *picture = heap_caps_malloc(SCREEN_PIXELS * sizeof *picture, MALLOC_CAP_SPIRAM);
    if (!picture) {
        ESP_LOGE(TAG, "no memory for one picture");
        return;
    }
    size_t count = pf_library_count(lib);
    for (size_t i = 0; i < count && i < 30; i++) {
        const pf_photo *p = pf_library_at(lib, i);
        const pf_decode_options options = {
            .screen_width = PF_LCD_NATIVE_HEIGHT, .screen_height = PF_LCD_NATIVE_WIDTH,  /* landscape */
            .panel_rotation = PF_LCD_ROTATION_LANDSCAPE, .memory_limit = DECODE_MEMORY,
        };
        pf_decode_result result;
        pf_file_source state;
        pf_source src;
        int64_t start = esp_timer_get_time();
        pf_err err = pf_source_open_file(&state, &src, fs, p->path);
        if (!err) {
            err = pf_decode_jpeg(&src, &options, picture, &result);
            pf_source_close_file(&state);
        }
        if (err) ESP_LOGW(TAG, "%s: %s", p->path, pf_err_name(err));
        else ESP_LOGI(TAG, "%s: %ux%u to %ux%u in %" PRId64 " ms%s", p->path, (unsigned)p->width,
                      (unsigned)p->height, (unsigned)result.box.width, (unsigned)result.box.height,
                      ms_since(start), result.cut_off ? ", file is cut off" : "");
    }
    free(picture);
}

void app_main(void)
{
    ESP_LOGI(TAG, "%s, %u KB of PSRAM free", PF_BOARD_NAME, (unsigned)(free_psram() / 1024));

    sdmmc_card_t *card = NULL;
    esp_err_t mounted = pf_card_mount(&card);
    if (mounted == ESP_FAIL) {
        ESP_LOGE(TAG, "This card is not FAT32. Nothing on it was changed.");
        return;
    }
    if (mounted != ESP_OK) {
        ESP_LOGE(TAG, "No card, or it does not answer: %s", esp_err_to_name(mounted));
        return;
    }

    static pf_fs fs;
    static pf_fat_card fat;
    pf_fs_fatfs_init(&fs, &fat, card);

    const pf_library_config config = { .fs = &fs, .decode_memory = DECODE_MEMORY };
    pf_library *lib;
    int64_t start = esp_timer_get_time();
    pf_err err = pf_library_open(&config, &lib);
    if (err) {
        ESP_LOGE(TAG, "library: %s", pf_err_name(err));
        return;
    }
    ESP_LOGI(TAG, "%u photos known after %" PRId64 " ms", (unsigned)pf_library_count(lib), ms_since(start));

    start = esp_timer_get_time();
    err = pf_library_scan(lib);
    ESP_LOGI(TAG, "scan: %s, %u photos, %" PRId64 " ms", pf_err_name(err),
             (unsigned)pf_library_count(lib), ms_since(start));
    for (int why = 1; why < PF_SKIP_COUNT; why++)
        if (pf_library_skipped(lib, (pf_skip)why))
            ESP_LOGI(TAG, "skipped, %s: %" PRIu32, pf_skip_name((pf_skip)why), pf_library_skipped(lib, (pf_skip)why));

    uint64_t total = 0, left = 0;
    start = esp_timer_get_time();
    err = pf_library_space(lib, &total, &left);
    ESP_LOGI(TAG, "card: %s, %" PRIu64 " of %" PRIu64 " MB free, %" PRId64 " ms", pf_err_name(err),
             left / 1000000, total / 1000000, ms_since(start));

    start = esp_timer_get_time();
    err = pf_library_save(lib);
    ESP_LOGI(TAG, "library.json: %s, %" PRId64 " ms", pf_err_name(err), ms_since(start));

    size_t before = free_psram();
    heap_caps_monitor_local_minimum_free_size_start();
    try_photos(&fs, lib);
    size_t lowest = heap_caps_get_minimum_free_size(MALLOC_CAP_SPIRAM);
    heap_caps_monitor_local_minimum_free_size_stop();
    ESP_LOGI(TAG, "most PSRAM used by one photo, its picture included: %u KB", (unsigned)((before - lowest) / 1024));
}
