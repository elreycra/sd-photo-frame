#pragma once
#include <stdint.h>
#include "esp_err.h"
#define ESP_CLK_TREE_SRC_FREQ_PRECISION_CACHED 0
#define esp_clk_tree_enable_src(source, on) ((void)(source), ESP_OK)
#define esp_clk_tree_src_get_freq_hz(source, how, out) ((void)(source), *(out) = 160000000, ESP_OK)
