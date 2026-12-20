/* Picks the board file. Each board has exactly one file in this folder, and
 * every pin and screen number in the firmware comes from it.
 *
 * For another board, write a file like the one below and include it here. */
#pragma once

#include "waveshare_p4_wifi6_dsi_touch_a_10_1.h"

/* Landscape has to come out wide and portrait tall. */
_Static_assert((PF_LCD_ROTATION_LANDSCAPE % 180 == 90) == (PF_LCD_NATIVE_WIDTH < PF_LCD_NATIVE_HEIGHT)
               && (PF_LCD_ROTATION_PORTRAIT % 180 == 90) == (PF_LCD_NATIVE_WIDTH > PF_LCD_NATIVE_HEIGHT),
               "the two PF_LCD_ROTATION_ values do not fit the panel");
