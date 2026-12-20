/* Turns a JPEG of any size into a full screen, ready to show, without ever
 * holding the full-size picture in memory. Uses libjpeg-turbo.
 *
 * How: libjpeg-turbo can decode at 1/8 to 8/8 of the size, which skips most of
 * the work for a large photo. The last step to the exact size averages pixels,
 * or blends them if the photo is smaller than the screen, one row at a time.
 * Turning (EXIF, and the sideways panel) happens while
 * writing each pixel, so it needs no second picture either. */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "pf_err.h"
#include "pf_fs.h"

/* A rectangle on the screen as the viewer sees it. */
typedef struct {
    uint16_t left, top, width, height;
} pf_box;

/* Where a photo goes (section 3 of docs/interfaces.md): the whole photo, as
 * large as the screen allows, centred. The app's preview uses the same rule, so
 * a change here needs the same change there. width and height are the photo as
 * it is seen, after its EXIF turn. No size may be 0. */
pf_box pf_place(uint16_t width, uint16_t height, uint16_t screen_width, uint16_t screen_height);

typedef struct {
    /* The screen as the viewer sees it: 1280 x 800, or 800 x 1280 for a frame
     * that hangs portrait. */
    uint16_t screen_width, screen_height;
    /* Clockwise degrees from the viewer to the panel: 0, 90, 180, 270.
     * See PF_LCD_ROTATION_... in the board file. */
    uint16_t panel_rotation;
    /* Limit for multi-pass pictures, the same number the library was given. */
    size_t memory_limit;
} pf_decode_options;

typedef struct {
    pf_box box;              /* where the photo is, the rest is black */
    uint8_t scale_eighths;   /* what libjpeg-turbo decoded at */
    /* The file ended early. The missing part is black, so do not show it. */
    bool cut_off;
    long warnings;           /* small faults that libjpeg-turbo worked around */
} pf_decode_result;

/* Fills out with screen_width * screen_height pixels, RGB565 in the byte order
 * of the CPU, rows packed without gaps, already turned for the panel. At 90 and
 * 270 degrees a row is therefore screen_height pixels long. After an error, or
 * if cut_off is set, out holds an unfinished picture.
 *
 * PF_ERR_NOT_SHOWABLE: not a JPEG we can decode. PF_ERR_TOO_LARGE: needs more
 * than memory_limit. PF_ERR_IO: the card failed. */
pf_err pf_decode_jpeg(const pf_source *src, const pf_decode_options *options,
                      uint16_t *out, pf_decode_result *result);
