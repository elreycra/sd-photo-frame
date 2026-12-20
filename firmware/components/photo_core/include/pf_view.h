/* Which way the frame hangs, and everything that turns with it: the size of the
 * screen as the viewer sees it, the picture and the touch. */
#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef enum { PF_LANDSCAPE, PF_PORTRAIT } pf_hangs;

/* The words of docs/home-api.md, "landscape" and "portrait". */
const char *pf_hangs_name(pf_hangs hangs);
bool pf_hangs_parse(const char *name, pf_hangs *out);

/* The panel as it was made, and how far it is turned in the frame. From the
 * board file. */
typedef struct {
    uint16_t width, height;
    uint16_t landscape, portrait;  /* PF_LCD_ROTATION_... */
} pf_panel;

/* The screen as the viewer sees it: 1280 x 800, or 800 x 1280 in portrait. */
typedef struct {
    uint16_t width, height;
    uint16_t rotation;  /* clockwise degrees from the viewer to the panel: 0, 90, 180, 270 */
} pf_view;

typedef struct { int32_t x, y; } pf_point;

pf_view pf_view_of(const pf_panel *panel, pf_hangs hangs);
/* From a point the viewer sees to the same point on the panel, for pictures. */
pf_point pf_view_to_panel(const pf_view *view, pf_point p);
/* And back, for touch. */
pf_point pf_panel_to_view(const pf_view *view, pf_point p);
