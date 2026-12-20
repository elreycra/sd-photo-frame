/* The photo frame on its board. Everything that thinks is in components/, and
 * runs in the computer tests too. Here is what touches the hardware: pf_port of
 * pf_frame.h, filled in.
 *
 * Builds with ESP-IDF v6.0.3. NOT RUN ON A BOARD YET. */
#include <stdio.h>

#include "board.h"
#include "bootloader_random.h"
#include "card.h"
#include "esp_app_desc.h"
#include "esp_chip_info.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_ota_ops.h"
#include "esp_random.h"
#include "esp_system.h"
#include "esp_task_wdt.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "net.h"
#include "pf_frame.h"
#include "pf_fs_fatfs.h"
#include "pf_store_nvs.h"
#include "screen.h"

static const char *TAG = "frame";

static pf_err as_pf(esp_err_t err) { return err == ESP_OK ? PF_OK : err == ESP_ERR_NO_MEM ? PF_ERR_NO_MEMORY : PF_ERR_IO; }

/* ---- screen ---- */

static void show(void *ctx, const uint16_t *picture) { (void)ctx; pf_screen_show(picture); }
static void light(void *ctx, int percent) { (void)ctx; pf_screen_light(percent); }
static bool touch(void *ctx, uint16_t *x, uint16_t *y) { (void)ctx; return pf_screen_touch(x, y); }

/* ---- card ---- */

static sdmmc_card_t *card;
static pf_fs card_fs;
static pf_fat_card fat;

static pf_card_found card_mount(void *ctx, const pf_fs **fs)
{
    (void)ctx;
    esp_err_t err = pf_card_mount(&card);
    if (err == ESP_FAIL) return PF_CARD_WRONG;
    /* Nobody answers: no card. Anything else: there is one, but it has trouble. */
    if (err == ESP_ERR_TIMEOUT || err == ESP_ERR_NOT_FOUND) return PF_CARD_MISSING;
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "card: %s", esp_err_to_name(err));
        return PF_CARD_SILENT;
    }
    pf_fs_fatfs_init(&card_fs, &fat, card);
    *fs = &card_fs;
    return PF_CARD_OK;
}

static bool card_there(void *ctx)
{
    (void)ctx;
    pf_dirent d;
    return card_fs.stat(card_fs.ctx, "/", &d) == PF_OK;
}

static void card_unmount(void *ctx) { (void)ctx; pf_card_unmount(card); }
static pf_err card_erase(void *ctx) { (void)ctx; return as_pf(pf_card_erase()); }

/* ---- network ---- */

static int wifi_scan(void *ctx, pf_network *out, int max) { (void)ctx; return pf_net_scan(out, max); }
static pf_wifi_result wifi_join(void *ctx, const char *name, const char *password, const atomic_bool *stop)
{
    (void)ctx;
    return pf_net_join(name, password, stop);
}
static bool wifi_status(void *ctx, int *rssi) { (void)ctx; return pf_net_status(rssi); }
static void announce(void *ctx, const char *id, const char *name, char host[33]) { (void)ctx; pf_net_announce(id, name, host); }
static void web(void *ctx, pf_web_call *call) { (void)ctx; pf_net_web(call); }
static int64_t now(void *ctx) { (void)ctx; return pf_net_time(); }

/* Keys need real chance. Usually that comes from the radio, but here the radio is
 * on the other chip. So app_main() switches on the second source, the noise of
 * the analogue converter, which nothing else uses. */
static void chance(void *ctx, void *out, size_t n) { (void)ctx; esp_fill_random(out, n); }

/* ---- new software ---- */

static esp_ota_handle_t update;
static const esp_partition_t *update_place;

static pf_err update_begin(void *ctx, uint32_t size)
{
    (void)ctx;
    update_place = esp_ota_get_next_update_partition(NULL);
    if (!update_place || size > update_place->size) return PF_ERR_TOO_LARGE;
    return as_pf(esp_ota_begin(update_place, size, &update));
}

static pf_err update_write(void *ctx, const void *data, size_t n) { (void)ctx; return as_pf(esp_ota_write(update, data, n)); }

static pf_err update_finish(void *ctx)
{
    (void)ctx;
    esp_err_t err = esp_ota_end(update);  /* checks the sum over everything */
    if (err == ESP_OK) err = esp_ota_set_boot_partition(update_place);
    return as_pf(err);
}

static void update_keep(void *ctx)
{
    (void)ctx;
    esp_ota_mark_app_valid_cancel_rollback();
    ESP_LOGI(TAG, "running well, free memory: %u KB fast, %u KB large", (unsigned)(heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024),
             (unsigned)(heap_caps_get_free_size(MALLOC_CAP_SPIRAM) / 1024));
}

static void restart(void *ctx) { (void)ctx; esp_restart(); }

/* ---- start ---- */

static void alive(void *ctx) { (void)ctx; esp_task_wdt_reset(); }

/* Without a screen nobody can say what is wrong. If this version has only just
 * been installed, the old one comes back. Otherwise try again, perhaps a cable
 * gets pushed in. Never leave a version that has proved itself: the old one
 * would not find the cable either. */
static void give_up(const char *what, esp_err_t err)
{
    ESP_LOGE(TAG, "%s: %s", what, esp_err_to_name(err));
    esp_ota_img_states_t state;
    if (esp_ota_get_state_partition(esp_ota_get_running_partition(), &state) == ESP_OK && state == ESP_OTA_IMG_PENDING_VERIFY)
        esp_ota_mark_app_invalid_rollback_and_reboot();
    vTaskDelay(pdMS_TO_TICKS(10000));
    esp_restart();
}

void app_main(void)
{
    static pf_port port = {
        .decode_memory = (size_t)CONFIG_PF_DECODE_MEMORY_MB * 1024 * 1024,
        .panel = { PF_LCD_NATIVE_WIDTH, PF_LCD_NATIVE_HEIGHT, PF_LCD_ROTATION_LANDSCAPE, PF_LCD_ROTATION_PORTRAIT },
        .show = show, .light = light, .touch = touch, .card_mount = card_mount, .card_there = card_there,
        .card_unmount = card_unmount, .card_erase = card_erase, .wifi_scan = wifi_scan, .wifi_join = wifi_join,
        .wifi_status = wifi_status, .announce = announce, .web = web, .random = chance, .time = now,
        .update_begin = update_begin, .update_write = update_write, .update_finish = update_finish,
        .update_keep = update_keep, .restart = restart, .alive = alive, .http_port = 80, .workers = 4,
    };
    static pf_store store;
    static pf_nvs nvs;
    pf_frame *frame;
    esp_chip_info_t chip;

    bootloader_random_enable();
    esp_chip_info(&chip);
    port.chip_revision = chip.revision;
    port.version = esp_app_get_description()->version;
    ESP_LOGI(TAG, "version %s on %s, chip %d.%d", port.version, PF_BOARD_NAME, chip.revision / 100, chip.revision % 100);

    pf_err stored = pf_store_nvs_open(&store, &nvs);
    if (stored) ESP_LOGE(TAG, "storage on the chip: %s", pf_err_name(stored));
    port.store = &store;
    esp_err_t err = pf_screen_start(port.pictures);
    if (err != ESP_OK) give_up("screen", err);
    err = pf_net_start();
    if (err != ESP_OK) give_up("network", err);
    /* The card is tried every few seconds. That is no news for the log. */
    esp_log_level_set("vfs_fat_sdmmc", ESP_LOG_NONE);
    esp_log_level_set("sdmmc_common", ESP_LOG_NONE);
    esp_log_level_set("sdmmc_sd", ESP_LOG_NONE);
    pf_err started = pf_frame_start(&port, &frame);
    if (started) give_up(pf_err_name(started), ESP_FAIL);

    /* If the screen stands still for a minute, the frame starts again. */
    vTaskPrioritySet(NULL, 5);
    ESP_ERROR_CHECK(esp_task_wdt_add(NULL));
    pf_frame_run(frame);
}
