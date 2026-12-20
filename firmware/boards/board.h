/* Picks the board file. Each board has exactly one file in this folder, and
 * every pin and screen number in the firmware comes from it. */
#pragma once

#include "sdkconfig.h"

#if CONFIG_PF_BOARD_WAVESHARE_P4_WIFI6_DSI_TOUCH_A_10_1
#include "waveshare_p4_wifi6_dsi_touch_a_10_1.h"
#elif CONFIG_PF_BOARD_WAVESHARE_P4_WIFI6_TOUCH_LCD_10_1
#include "waveshare_p4_wifi6_touch_lcd_10_1.h"
#else
#error "No board chosen. Run idf.py menuconfig and open the Photo frame menu."
#endif
