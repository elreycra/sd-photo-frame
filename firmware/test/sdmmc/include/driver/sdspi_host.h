/* Cards over SPI. Named by ESP-IDF's mount code, never used by the frame. */
#pragma once
#include "esp_err.h"
typedef struct { int host_id; } sdspi_device_config_t;
#define sdspi_host_init_device(config, out) ((void)(config), (void)(out), ESP_FAIL)
