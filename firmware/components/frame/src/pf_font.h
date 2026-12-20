/* Letters as pictures, made by tools/make_font.py. */
#pragma once

#include <stdint.h>

typedef struct {
    uint16_t code;       /* Unicode */
    uint8_t advance;     /* to the next letter */
    int8_t left, top;    /* from the pen on the base line to the picture */
    uint8_t width, height;
    uint32_t offset;     /* into bits: 4 bits per pixel, empty bytes counted */
} pf_glyph;

typedef struct {
    uint8_t ascent, line;  /* base line below the top, and height of one line */
    uint16_t count;
    const pf_glyph *glyphs;  /* sorted by code */
    const uint8_t *bits;
} pf_font;

extern const pf_font pf_font_small, pf_font_body, pf_font_bold, pf_font_title, pf_font_digits;
