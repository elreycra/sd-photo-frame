/* Picks the board file. Each board has exactly one file in this folder, and
 * every pin and screen number in the firmware comes from it. */
#pragma once

#include "sdkconfig.h"

#if CONFIG_PF_BOARD_GUITION_JC8012P4A1
#include "guition_jc8012p4a1.h"
#elif CONFIG_PF_BOARD_WAVESHARE_P4_WIFI6_DSI_TOUCH_A_10_1
#include "waveshare_p4_wifi6_dsi_touch_a_10_1.h"
#elif CONFIG_PF_BOARD_WAVESHARE_P4_WIFI6_TOUCH_LCD_10_1
#include "waveshare_p4_wifi6_touch_lcd_10_1.h"
#else
#error "No board chosen. Run idf.py menuconfig and open the Photo frame menu."
#endif

/* Landscape has to come out wide and portrait tall. */
_Static_assert((PF_LCD_ROTATION_LANDSCAPE % 180 == 90) == (PF_LCD_NATIVE_WIDTH < PF_LCD_NATIVE_HEIGHT)
               && (PF_LCD_ROTATION_PORTRAIT % 180 == 90) == (PF_LCD_NATIVE_WIDTH > PF_LCD_NATIVE_HEIGHT),
               "the two PF_LCD_ROTATION_ values do not fit the panel");
