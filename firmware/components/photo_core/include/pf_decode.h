/* Turns a JPEG of any size into a picture that fits the screen, without ever
 * holding the full-size picture in memory. Uses libjpeg-turbo.
 *
 * How: libjpeg-turbo can decode at 1/8 to 8/8 of the size, which skips most of
 * the work for a large photo. The last step to the exact size averages pixels,
 * one row at a time. Turning (EXIF, and the sideways panel) happens while
 * writing each pixel, so it needs no second picture either. */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "pf_err.h"
#include "pf_fs.h"

typedef struct {
    /* The picture area as the viewer sees it, 1280 x 800. */
    uint16_t max_width, max_height;
    /* Clockwise quarter turns from the viewer to the panel: 0, 90, 180, 270.
     * See PF_LCD_ROTATION in the board file. */
    uint16_t panel_rotation;
    /* Limit for multi-pass pictures, the same number the library was given. */
    size_t memory_limit;
} pf_decode_options;

typedef struct {
    uint16_t width, height;  /* of the result as it lies in the buffer, after turning */
    uint8_t scale_eighths;   /* what libjpeg-turbo decoded at */
    /* The file ended early. The missing part is grey, so do not show it. */
    bool cut_off;
    long warnings;           /* small faults that libjpeg-turbo worked around */
} pf_decode_result;

/* Writes width x height pixels, RGB565 in the byte order of the CPU, rows
 * packed without gaps. out needs room for max_width * max_height pixels.
 * A small photo is never made larger.
 *
 * PF_ERR_NOT_SHOWABLE: not a JPEG we can decode. PF_ERR_TOO_LARGE: needs more
 * than memory_limit. PF_ERR_IO: the card failed. */
pf_err pf_decode_jpeg(const pf_source *src, const pf_decode_options *options,
                      uint16_t *out, pf_decode_result *result);
