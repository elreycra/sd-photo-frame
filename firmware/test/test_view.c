/* Turning the screen: the picture and the touch have to agree. */
#include <stdlib.h>

#include "check.h"
#include "pf_decode.h"
#include "samples.h"

#define MB (1024u * 1024u)

/* Puts a photo with four colours on the panel, touches the panel at a grid of
 * points, and checks that each touch is in the quarter with that colour. */
static void touch_follows_picture(const pf_panel *panel, pf_hangs hangs, const uint8_t *jpeg, size_t n)
{
    static uint16_t out[1280 * 800];
    pf_view v = pf_view_of(panel, hangs);
    pf_decode_options o = { .view = v, .memory_limit = 16 * MB };
    pf_decode_result r;
    pf_source src = memory_source(jpeg, n);
    CHECK_ERR(pf_decode_jpeg(&src, &o, out, &r), PF_OK);
    int wrong = 0, seen = 0;
    for (int y = 0; y < panel->height; y += 7)
        for (int x = 0; x < panel->width; x += 7) {
            pf_point p = pf_panel_to_view(&v, (pf_point){ x, y });
            if (p.x < 0 || p.y < 0 || p.x >= v.width || p.y >= v.height) { wrong++; continue; }
            int fx = p.x - r.box.left, fy = p.y - r.box.top, w = r.box.width, h = r.box.height;
            uint16_t c = out[y * panel->width + x];
            if (fx < 0 || fy < 0 || fx >= w || fy >= h) { wrong += c != 0; continue; }
            /* Colours run into each other around the middle. */
            if (abs(2 * fx - w) < w / 8 || abs(2 * fy - h) < h / 8) continue;
            bool right = 2 * fx > w, down = 2 * fy > h;
            bool red = c >> 11 > 15, green = (c >> 5 & 63) > 31, blue = (c & 31) > 15;
            wrong += red != (right == down) || green != right || blue != down;
            seen++;
        }
    CHECK(wrong == 0 && seen > 1000);
}

void test_view(void)
{
    pf_hangs h = PF_LANDSCAPE;
    CHECK_TEXT(pf_hangs_name(PF_LANDSCAPE), "landscape");
    CHECK_TEXT(pf_hangs_name(PF_PORTRAIT), "portrait");
    CHECK(pf_hangs_parse("portrait", &h) && h == PF_PORTRAIT);
    CHECK(pf_hangs_parse("landscape", &h) && h == PF_LANDSCAPE);
    h = PF_PORTRAIT;
    CHECK(!pf_hangs_parse("", &h) && !pf_hangs_parse("LANDSCAPE", &h) && h == PF_PORTRAIT);

    sample s = { .width = 640, .height = 400, .quality = 90, .quadrants = true };
    size_t n;
    uint8_t *jpeg = make_jpeg(&s, &n);
    /* Both ways round in the frame, and a panel that is made wide. */
    static const pf_panel panels[] = { { 800, 1280, 90, 180 }, { 800, 1280, 270, 0 }, { 1280, 800, 0, 90 }, { 1280, 800, 180, 270 } };
    for (size_t i = 0; i < 4; i++) {
        pf_view l = pf_view_of(&panels[i], PF_LANDSCAPE), p = pf_view_of(&panels[i], PF_PORTRAIT);
        CHECK(l.width == 1280 && l.height == 800 && l.rotation == panels[i].landscape);
        CHECK(p.width == 800 && p.height == 1280 && p.rotation == panels[i].portrait);
        touch_follows_picture(&panels[i], PF_LANDSCAPE, jpeg, n);
        touch_follows_picture(&panels[i], PF_PORTRAIT, jpeg, n);
        int wrong = 0;
        for (int y = 0; y < p.height; y++)
            for (int x = 0; x < p.width; x++) {
                pf_point back = pf_panel_to_view(&p, pf_view_to_panel(&p, (pf_point){ x, y }));
                wrong += back.x != x || back.y != y;
            }
        CHECK(wrong == 0);
    }
    free(jpeg);
}
