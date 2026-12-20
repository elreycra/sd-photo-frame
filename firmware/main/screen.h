/* The screen: picture, light and touch. */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"

/* Takes about 1.5 seconds. pictures are three buffers of the whole panel. */
esp_err_t pf_screen_start(uint16_t *pictures[3]);
/* picture is one of the three. Returns when the one before it is free. */
void pf_screen_show(const uint16_t *picture);
/* 0 is off, 100 as bright as it gets. */
void pf_screen_light(int percent);
/* true while a finger is on the screen. x and y as the panel counts them. */
bool pf_screen_touch(uint16_t *x, uint16_t *y);
