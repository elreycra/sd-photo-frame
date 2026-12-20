#include "pf_view.h"

#include <string.h>

static const char *const names[] = { [PF_LANDSCAPE] = "landscape", [PF_PORTRAIT] = "portrait" };

const char *pf_hangs_name(pf_hangs hangs) { return names[hangs == PF_PORTRAIT]; }

bool pf_hangs_parse(const char *name, pf_hangs *out)
{
    for (int i = 0; i < 2; i++)
        if (!strcmp(name, names[i])) {
            *out = (pf_hangs)i;
            return true;
        }
    return false;
}

pf_view pf_view_of(const pf_panel *panel, pf_hangs hangs)
{
    uint16_t rotation = hangs == PF_PORTRAIT ? panel->portrait : panel->landscape;
    bool quarter = rotation % 180 == 90;
    return (pf_view){ quarter ? panel->height : panel->width, quarter ? panel->width : panel->height, rotation };
}

/* Turns a point clockwise together with the w x h area it is in. */
static pf_point turned(pf_point p, int degrees, int32_t w, int32_t h)
{
    switch (degrees) {
    case 90: return (pf_point){ h - 1 - p.y, p.x };
    case 180: return (pf_point){ w - 1 - p.x, h - 1 - p.y };
    case 270: return (pf_point){ p.y, w - 1 - p.x };
    default: return p;
    }
}

pf_point pf_view_to_panel(const pf_view *view, pf_point p)
{
    return turned(p, view->rotation, view->width, view->height);
}

pf_point pf_panel_to_view(const pf_view *view, pf_point p)
{
    bool quarter = view->rotation % 180 == 90;
    return turned(p, (360 - view->rotation) % 360, quarter ? view->height : view->width,
                  quarter ? view->width : view->height);
}
