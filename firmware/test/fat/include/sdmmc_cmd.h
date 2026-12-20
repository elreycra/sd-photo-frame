#pragma once
#include "sd_protocol_types.h"
typedef int esp_err_t;
#define ESP_OK 0
#define ESP_FAIL (-1)
esp_err_t sdmmc_get_status(sdmmc_card_t *card);
