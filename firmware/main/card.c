/* Builds with ESP-IDF v6.0.3. NOT RUN ON A BOARD YET. */
#include "card.h"

#include "board.h"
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

static sd_pwr_ctrl_handle_t power;

static esp_err_t power_on(void)
{
    if (power) return ESP_OK;
    const sd_pwr_ctrl_ldo_config_t ldo = { .ldo_chan_id = PF_SD_LDO_CHANNEL };
    return sd_pwr_ctrl_new_on_chip_ldo(&ldo, &power);
}

/* A card that got stuck only listens again after its power was off, and a
 * restart of the frame does not do that. Where the chip feeds the card itself,
 * every mount therefore begins with the power off. The first call has to switch
 * it on before it can switch it off.
 *
 * The time was not measured yet. It has to be long enough for the capacitors at
 * the card, 21 uF on the Guition unit, to run empty. */
#define POWER_OFF_MS 200

static esp_err_t fresh_power(void)
{
    esp_err_t err = power_on();
#if PF_SD_LDO_POWERS_CARD
    if (err == ESP_OK) err = sd_pwr_ctrl_del_on_chip_ldo(power);
    if (err != ESP_OK) return err;
    power = NULL;
    vTaskDelay(pdMS_TO_TICKS(POWER_OFF_MS));
    err = power_on();
#endif
    return err;
}

esp_err_t pf_card_mount(sdmmc_card_t **card)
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
    if (PF_SD_INTERNAL_PULLUPS) slot.flags |= SDMMC_SLOT_FLAG_INTERNAL_PULLUP;

    const esp_vfs_fat_sdmmc_mount_config_t mount = {
        .format_if_mount_failed = false,  /* must stay false: it would erase the owner's photos */
        .max_files = 8,
    };
    return esp_vfs_fat_sdmmc_mount(PF_CARD_MOUNT, &host, &slot, &mount, card);
}

void pf_card_unmount(sdmmc_card_t *card)
{
    esp_vfs_fat_sdcard_unmount(PF_CARD_MOUNT, card);
}
