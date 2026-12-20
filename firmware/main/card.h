#pragma once

#include <stdbool.h>

#include "esp_err.h"
#include "sd_protocol_types.h"

#define PF_CARD_MOUNT "/card"

/* Never formats a card, whatever is wrong with it.
 * ESP_FAIL: the card answers, but has no FAT32 on it (exFAT or blank).
 * Anything else: no card, or it does not answer. */
esp_err_t pf_card_mount(sdmmc_card_t **card);
