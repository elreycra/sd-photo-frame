/* Builds with ESP-IDF v6.0.3. NOT RUN ON A BOARD YET. */
#include "card.h"

#include "board.h"
#include "driver/gpio.h"
#include "driver/sdmmc_host.h"
#include "esp_vfs_fat.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sd_protocol_defs.h"
#include "sd_pwr_ctrl_by_on_chip_ldo.h"

/* The card and the Wi-Fi chip share one controller. Its interrupt handler looks
 * up the slot that was used last, even when that slot is gone. After a failed
 * mount that is the card's, and the next sign of life from the Wi-Fi chip then
 * crashes the frame on ESP-IDF v6.0.3. Newer versions do not crash, but throw
 * that sign away, and Wi-Fi may wait for it for ever.
 *
 * So use the Wi-Fi chip's slot once before letting go of the card's. This only
 * reads a version number, and it does not matter whether the chip answers.
 * ../test/sdmmc tries it with ESP-IDF's own driver. */
static esp_err_t let_go_of_slot(int slot)
{
    sdmmc_host_state_t host = { 0 };
    sdmmc_host_get_state(&host);
    if (host.num_of_init_slots > 1) {
        sdmmc_command_t read_version = {
            .opcode = SD_IO_RW_DIRECT,
            .flags = SCF_CMD_AC | SCF_RSP_R5,
            .timeout_ms = 1000,
        };
        sdmmc_host_do_transaction(PF_C6_SLOT, &read_version);
    }
    return sdmmc_host_deinit_slot(slot);
}

/* Feeds the resistors that hold the card's lines up. It stays on. */
static sd_pwr_ctrl_handle_t power;

static esp_err_t lines_on(void)
{
    if (power) return ESP_OK;
    const sd_pwr_ctrl_ldo_config_t ldo = { .ldo_chan_id = PF_SD_LDO_CHANNEL };
    return sd_pwr_ctrl_new_on_chip_ldo(&ldo, &power);
}

/* A card that got stuck only listens again after its power was off, and a
 * restart of the frame does not do that. So every mount begins with the power
 * off. The lines are held low meanwhile, or the card would go on living on what
 * comes through them.
 *
 * The times were not measured yet. */
#define POWER_OFF_MS 200
#define POWER_ON_MS 20

static esp_err_t fresh_power(void)
{
    static const int lines[] = { PF_SD_CLK, PF_SD_CMD, PF_SD_D0, PF_SD_D1, PF_SD_D2, PF_SD_D3 };
    const size_t n = sizeof lines / sizeof *lines;
    esp_err_t err = lines_on();
    if (err == ESP_OK) err = gpio_set_level(PF_SD_POWER_SWITCH, 1);  /* off */
    if (err == ESP_OK) err = gpio_set_direction(PF_SD_POWER_SWITCH, GPIO_MODE_OUTPUT);
    for (size_t i = 0; err == ESP_OK && i < n; i++) {
        err = gpio_reset_pin(lines[i]);
        if (err == ESP_OK) err = gpio_set_level(lines[i], 0);
        if (err == ESP_OK) err = gpio_set_direction(lines[i], GPIO_MODE_OUTPUT_OD);
    }
    if (err == ESP_OK) vTaskDelay(pdMS_TO_TICKS(POWER_OFF_MS));
    for (size_t i = 0; i < n; i++) gpio_reset_pin(lines[i]);
    if (err == ESP_OK) err = gpio_set_level(PF_SD_POWER_SWITCH, 0);  /* on */
    if (err == ESP_OK) vTaskDelay(pdMS_TO_TICKS(POWER_ON_MS));
    return err;
}

/* 32 KB pieces, as computers use on large cards. Small ones would make the list
 * of pieces so long that the frame needs seconds to find free space. */
#define PIECE_BYTES (32 * 1024)

static esp_err_t mount_card(sdmmc_card_t **card, bool erase_if_wrong)
{
    esp_err_t err = fresh_power();
    if (err != ESP_OK) return err;

    sdmmc_host_t host = SDMMC_HOST_DEFAULT();
    host.slot = PF_SD_SLOT;
    host.max_freq_khz = PF_SD_MAX_FREQ_KHZ;
    host.pwr_ctrl_handle = power;
    host.deinit_p = let_go_of_slot;  /* used by a failed mount and by unmount */

    sdmmc_slot_config_t slot = SDMMC_SLOT_CONFIG_DEFAULT();
    slot.width = PF_SD_BUS_WIDTH;
    slot.clk = PF_SD_CLK;
    slot.cmd = PF_SD_CMD;
    slot.d0 = PF_SD_D0;
    slot.d1 = PF_SD_D1;
    slot.d2 = PF_SD_D2;
    slot.d3 = PF_SD_D3;

    const esp_vfs_fat_sdmmc_mount_config_t mount = {
        .format_if_mount_failed = erase_if_wrong,
        .max_files = 8,
        .allocation_unit_size = PIECE_BYTES,
    };
    return esp_vfs_fat_sdmmc_mount(PF_CARD_MOUNT, &host, &slot, &mount, card);
}

esp_err_t pf_card_mount(sdmmc_card_t **card)
{
    return mount_card(card, false);  /* must stay false: it would erase the owner's photos */
}

esp_err_t pf_card_erase(void)
{
    sdmmc_card_t *card;
    esp_vfs_fat_mount_config_t format = { .max_files = 8, .allocation_unit_size = PIECE_BYTES };
    esp_err_t err = mount_card(&card, false);
    if (err == ESP_OK) {
        err = esp_vfs_fat_sdcard_format_cfg(PF_CARD_MOUNT, card, &format);
        /* After an error ESP-IDF has let go of the card in some cases only. To
         * ask again does no harm. */
        pf_card_unmount(card);
    } else if (err == ESP_FAIL) {
        err = mount_card(&card, true);  /* not FAT32 yet */
        if (err == ESP_OK) pf_card_unmount(card);
    }
    return err;
}

void pf_card_unmount(sdmmc_card_t *card)
{
    esp_vfs_fat_sdcard_unmount(PF_CARD_MOUNT, card);
}
