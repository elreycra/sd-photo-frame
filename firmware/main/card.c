/* Builds with ESP-IDF v6.0.3. NOT RUN ON A BOARD YET. */
#include "card.h"

#include "board.h"
#include "driver/sdmmc_host.h"
#include "esp_vfs_fat.h"
#include "sd_pwr_ctrl_by_on_chip_ldo.h"

esp_err_t pf_card_mount(sdmmc_card_t **card)
{
    static sd_pwr_ctrl_handle_t power;
    if (!power) {
        sd_pwr_ctrl_ldo_config_t ldo = { .ldo_chan_id = PF_SD_LDO_CHANNEL };
        esp_err_t err = sd_pwr_ctrl_new_on_chip_ldo(&ldo, &power);
        if (err != ESP_OK) return err;
    }

    sdmmc_host_t host = SDMMC_HOST_DEFAULT();
    host.slot = PF_SD_SLOT;
    host.max_freq_khz = PF_SD_MAX_FREQ_KHZ;
    host.pwr_ctrl_handle = power;

    sdmmc_slot_config_t slot = SDMMC_SLOT_CONFIG_DEFAULT();
    slot.width = PF_SD_BUS_WIDTH;
    slot.clk = PF_SD_CLK;
    slot.cmd = PF_SD_CMD;
    slot.d0 = PF_SD_D0;
    slot.d1 = PF_SD_D1;
    slot.d2 = PF_SD_D2;
    slot.d3 = PF_SD_D3;

    const esp_vfs_fat_sdmmc_mount_config_t mount = {
        .format_if_mount_failed = false,  /* must stay false: it would erase the owner's photos */
        .max_files = 8,
    };
    return esp_vfs_fat_sdmmc_mount(PF_CARD_MOUNT, &host, &slot, &mount, card);
}
