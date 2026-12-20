/* Photos made up for the tests. */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "pf_fs.h"

/* The start of a JPEG that the header check accepts, followed by n - header
 * bytes made from seed. Not decodable, and far quicker than a real one. */
size_t fake_jpeg(uint8_t *out, size_t n, uint16_t width, uint16_t height, unsigned seed);

typedef struct {
    int width, height, quality;
    int h_samp, v_samp;    /* 2, 2 is 4:2:0 */
    bool grey, progressive;
    bool one_pass_per_colour;  /* baseline, but each colour on its own */
    int orientation;       /* 0 for no EXIF */
    bool quadrants;        /* red, green, blue, white corners instead of a fake scene */
} sample;

/* A real JPEG made with libjpeg-turbo. The caller frees the result. */
uint8_t *make_jpeg(const sample *s, size_t *size);

pf_source memory_source(const uint8_t *data, size_t n);  /* keeps up to 8 alive */

uint32_t next_random(uint32_t *state);
