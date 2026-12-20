/* First program for a new board: mounts the card, scans it, decodes photos and
 * reports time and memory over USB. Then it runs the slideshow, but only in the
 * log, because it does not use the screen yet. The BOOT button turns the frame
 * between landscape and portrait, as the app will do later.
 *
 * Builds with ESP-IDF v6.0.3. NOT RUN ON A BOARD YET. */
#include <inttypes.h>

#include "board.h"
#include "card.h"
#include "driver/gpio.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "pf_decode.h"
#include "pf_fs_fatfs.h"
#include "pf_library.h"
#include "pf_slideshow.h"
#include "pf_store_nvs.h"

static const char *TAG = "frame";

#define DECODE_MEMORY ((size_t)CONFIG_PF_DECODE_MEMORY_MB * 1024 * 1024)
#define SCREEN_PIXELS (PF_LCD_NATIVE_WIDTH * PF_LCD_NATIVE_HEIGHT)

static int64_t ms_since(int64_t start) { return (esp_timer_get_time() - start) / 1000; }

static size_t free_psram(void) { return heap_caps_get_free_size(MALLOC_CAP_SPIRAM); }

static const pf_panel panel = { PF_LCD_NATIVE_WIDTH, PF_LCD_NATIVE_HEIGHT,
                                PF_LCD_ROTATION_LANDSCAPE, PF_LCD_ROTATION_PORTRAIT };

static void try_photos(const pf_fs *fs, const pf_library *lib, pf_hangs hangs)
{
    uint16_t *picture = heap_caps_malloc(SCREEN_PIXELS * sizeof *picture, MALLOC_CAP_SPIRAM);
    if (!picture) {
        ESP_LOGE(TAG, "no memory for one picture");
        return;
    }
    size_t count = pf_library_count(lib);
    for (size_t i = 0; i < count && i < 30; i++) {
        const pf_photo *p = pf_library_at(lib, i);
        const pf_decode_options options = { .view = pf_view_of(&panel, hangs), .memory_limit = DECODE_MEMORY };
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

/* ---- the slideshow, for now without a screen ---- */

static pf_slideshow show;
static pf_store store;
static TaskHandle_t show_task;
static _Atomic int64_t pressed_at;

typedef struct { const pf_library *lib; size_t at; } photo_list;

static bool next_photo(void *ctx, char path[PF_PATH_MAX])
{
    photo_list *l = ctx;
    size_t n = pf_library_count(l->lib);
    if (!n) return false;
    strlcpy(path, pf_library_at(l->lib, l->at++ % n)->path, PF_PATH_MAX);
    return true;
}

static void show_picture(void *ctx, const uint16_t *picture)
{
    (void)ctx;
    (void)picture;
    int64_t start = atomic_exchange(&pressed_at, 0);
    ESP_LOGI(TAG, "a picture is ready, %s", pf_hangs_name(show.made));
    if (start) ESP_LOGI(TAG, "%" PRId64 " ms after the button", ms_since(start));
}

static void button_task(void *arg)
{
    (void)arg;
    const gpio_config_t pin = { .pin_bit_mask = 1ull << PF_BUTTON_BOOT, .mode = GPIO_MODE_INPUT,
                                .pull_up_en = GPIO_PULLUP_ENABLE };
    ESP_ERROR_CHECK(gpio_config(&pin));
    pf_hangs hangs;
    pf_settings_load_hangs(&store, &hangs);
    for (bool was_down = false;; vTaskDelay(pdMS_TO_TICKS(30))) {
        bool down = gpio_get_level(PF_BUTTON_BOOT) == 0;
        if (down && !was_down) {
            pf_hangs other = hangs == PF_PORTRAIT ? PF_LANDSCAPE : PF_PORTRAIT;
            int64_t start = esp_timer_get_time();
            pf_err err = pf_slideshow_hang(&show, &store, pf_hangs_name(other));
            ESP_LOGI(TAG, "%s: %s, saved in %" PRId64 " ms", pf_hangs_name(other), pf_err_name(err), ms_since(start));
            if (!err) {
                hangs = other;
                atomic_store(&pressed_at, start);
                xTaskNotifyGive(show_task);
            }
        }
        was_down = down;
    }
}

static void run_slideshow(const pf_fs *fs, const pf_library *lib, pf_hangs hangs)
{
    static photo_list list;
    list.lib = lib;
    pf_slideshow_config config = {
        .fs = fs, .panel = panel, .decode_memory = DECODE_MEMORY, .seconds = 10,
        .ctx = &list, .next = next_photo, .show = show_picture,
    };
    for (int i = 0; i < 2; i++) {
        config.pictures[i] = heap_caps_malloc(SCREEN_PIXELS * sizeof(uint16_t), MALLOC_CAP_SPIRAM);
        if (!config.pictures[i]) {
            ESP_LOGE(TAG, "no memory for two pictures");
            return;
        }
    }
    pf_slideshow_init(&show, &config, hangs);
    show_task = xTaskGetCurrentTaskHandle();
    if (xTaskCreate(button_task, "button", 4096, NULL, 5, NULL) != pdPASS) ESP_LOGE(TAG, "no memory for the button");
    for (;;) {
        uint32_t wait = pf_slideshow_step(&show, (uint32_t)(esp_timer_get_time() / 1000));
        if (wait) ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(wait) + 1);
    }
}

void app_main(void)
{
    ESP_LOGI(TAG, "%s, %u KB of PSRAM free", PF_BOARD_NAME, (unsigned)(free_psram() / 1024));

    static pf_nvs nvs;
    pf_hangs hangs;
    pf_err stored = pf_store_nvs_open(&store, &nvs);
    if (stored) ESP_LOGE(TAG, "storage on the chip: %s", pf_err_name(stored));
    stored = pf_settings_load_hangs(&store, &hangs);
    ESP_LOGI(TAG, "hangs: %s (%s)", pf_hangs_name(hangs), pf_err_name(stored));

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
    try_photos(&fs, lib, hangs);
    size_t lowest = heap_caps_get_minimum_free_size(MALLOC_CAP_SPIRAM);
    heap_caps_monitor_local_minimum_free_size_stop();
    ESP_LOGI(TAG, "most PSRAM used by one photo, its picture included: %u KB", (unsigned)((before - lowest) / 1024));

    run_slideshow(&fs, lib, hangs);
}
