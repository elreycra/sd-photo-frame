#pragma once
#include "esp_cache.h"
static inline esp_err_t esp_cache_get_alignment(unsigned caps, size_t *out) { (void)caps; *out = 64; return ESP_OK; }
