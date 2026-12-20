/* Saves a picture as PNG. */
#pragma once

#include <stdbool.h>

#include "pf_draw.h"

/* As the viewer sees it. */
bool save_png(const char *path, const pf_canvas *c);
