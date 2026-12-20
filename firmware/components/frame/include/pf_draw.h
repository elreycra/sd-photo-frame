/* Draws boxes, text and codes to scan straight into a picture for the panel.
 *
 * Everything is given as the viewer sees it. The panel lies sideways in the
 * frame, so a canvas knows how far it is in memory to the next pixel on the
 * right and to the next one below. */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "pf_view.h"

typedef struct {
    uint16_t *origin;       /* top left for the viewer */
    ptrdiff_t right, down;  /* in pixels of memory */
    int width, height;      /* as the viewer sees it */
} pf_canvas;

/* picture has panel->width * panel->height pixels, RGB565. */
pf_canvas pf_canvas_of(uint16_t *picture, const pf_panel *panel, pf_hangs hangs);

typedef uint32_t pf_colour;  /* 0xRRGGBB */

/* All of these leave out what is outside the canvas. */
void pf_fill(const pf_canvas *c, int x, int y, int w, int h, pf_colour colour);
void pf_fill_round(const pf_canvas *c, int x, int y, int w, int h, int radius, pf_colour colour);

typedef enum { PF_SMALL, PF_BODY, PF_BOLD, PF_TITLE, PF_DIGITS } pf_size;

int pf_line_height(pf_size size);
/* In pixels, up to n bytes. A letter the font does not have is drawn as a box. */
int pf_text_width_n(pf_size size, const char *text, size_t n);
int pf_text_width(pf_size size, const char *text);
/* y is the top of the line. */
void pf_text_n(const pf_canvas *c, pf_size size, int x, int y, const char *text, size_t n, pf_colour colour);
void pf_text(const pf_canvas *c, pf_size size, int x, int y, const char *text, pf_colour colour);

/* How many bytes of text fit on one line of this width, broken at a space if
 * there is one. *next is where the following line starts. */
size_t pf_text_break(pf_size size, const char *text, int width, size_t *next);

/* A code to scan (QR code), up to 53 bytes of text. Black on white with the
 * white edge that phones need, side pixels wide and high. false if the text is
 * too long or side is too small. */
#define PF_QR_SIZE 29
bool pf_qr_squares(const char *text, bool out[PF_QR_SIZE][PF_QR_SIZE]);
bool pf_qr(const pf_canvas *c, int x, int y, int side, const char *text);

/* A line with round ends, and a filled circle. Both with smooth edges. */
void pf_stroke(const pf_canvas *c, float x0, float y0, float x1, float y1, float thick, pf_colour colour);
void pf_disc(const pf_canvas *c, float x, float y, float radius, pf_colour colour);
