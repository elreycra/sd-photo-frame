#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <jpeglib.h>

#include "check.h"
#include "pf_decode.h"
#include "samples.h"

#define MB (1024u * 1024u)
#define PIXELS (1280 * 800)
static uint16_t out[PIXELS + 1];
static pf_decode_options used;

/* The pixel a viewer sees at x, y. Found by standing the panel's picture up
 * again: the panel shows the screen turned clockwise by view.rotation. */
static uint16_t seen_at(int x, int y)
{
    int w = used.view.width, h = used.view.height;
    switch (used.view.rotation) {
    case 90: return out[x * h + (h - 1 - y)];
    case 180: return out[(h - 1 - y) * w + (w - 1 - x)];
    case 270: return out[(w - 1 - x) * h + y];
    default: return out[y * w + x];
    }
}

static pf_err decode(const uint8_t *data, size_t n, bool portrait, uint16_t rotation, size_t memory, pf_decode_result *r)
{
    pf_source src = memory_source(data, n);
    used = (pf_decode_options){ { portrait ? 800 : 1280, portrait ? 1280 : 800, rotation }, .memory_limit = memory };
    /* Whatever was on the screen before must not shine through. */
    for (int i = 0; i <= PIXELS; i++) out[i] = 0xABCD;
    pf_err err = pf_decode_jpeg(&src, &used, out, r);
    CHECK(out[PIXELS] == 0xABCD);
    if (!err && !r->cut_off) {
        int wrong = 0;
        for (int y = 0; y < used.view.height; y++)
            for (int x = 0; x < used.view.width; x++) {
                bool inside = x >= r->box.left && x < r->box.left + r->box.width
                              && y >= r->box.top && y < r->box.top + r->box.height;
                if (!inside && seen_at(x, y) != 0) wrong++;
            }
        CHECK(wrong == 0);
    }
    return err;
}

/* The examples the app is tested with, from app/shared/vectors.json on branch
 * app/phone-apps. Both sides must keep agreeing on these (spec Q11). */
void test_placing(void)
{
    static const struct { uint16_t w, h, sw, sh; pf_box want; } examples[] = {
        { 2560, 1600, 1280, 800, { 0, 0, 1280, 800 } },    { 2560, 1600, 800, 1280, { 0, 390, 800, 500 } },
        { 1600, 2560, 1280, 800, { 390, 0, 500, 800 } },   { 1600, 2560, 800, 1280, { 0, 0, 800, 1280 } },
        { 2560, 1920, 1280, 800, { 106, 0, 1067, 800 } },  { 2560, 1920, 800, 1280, { 0, 340, 800, 600 } },
        { 1920, 2560, 1280, 800, { 340, 0, 600, 800 } },   { 1920, 2560, 800, 1280, { 0, 106, 800, 1067 } },
        { 999, 777, 1280, 800, { 125, 0, 1029, 800 } },    { 999, 777, 800, 1280, { 0, 329, 800, 622 } },
        { 1, 1, 1280, 800, { 240, 0, 800, 800 } },         { 1, 1, 800, 1280, { 0, 240, 800, 800 } },
        { 2560, 256, 1280, 800, { 0, 336, 1280, 128 } },   { 2560, 256, 800, 1280, { 0, 600, 800, 80 } },
        { 8, 5, 1280, 800, { 0, 0, 1280, 800 } },          { 8, 5, 800, 1280, { 0, 390, 800, 500 } },
    };
    for (size_t i = 0; i < sizeof examples / sizeof *examples; i++) {
        pf_box got = pf_place(examples[i].w, examples[i].h, examples[i].sw, examples[i].sh), want = examples[i].want;
        CHECK(got.left == want.left && got.top == want.top && got.width == want.width && got.height == want.height);
    }

    /* Every shape stays on the screen, touches two opposite edges, and follows
     * the app's formula. */
    int wrong = 0;
    for (int w = 1; w <= 65500; w = w * 5 / 4 + 1)
        for (int h = 1; h <= 65500; h = h * 5 / 4 + 1)
            for (int portrait = 0; portrait < 2; portrait++) {
                int sw = portrait ? 800 : 1280, sh = portrait ? 1280 : 800;
                pf_box b = pf_place((uint16_t)w, (uint16_t)h, (uint16_t)sw, (uint16_t)sh);
                double scale = fmin((double)sw / w, (double)sh / h);
                double bw = fmax(1, floor(w * scale + 0.5)), bh = fmax(1, floor(h * scale + 0.5));
                if (fabs(b.width - bw) > 0 || fabs(b.height - bh) > 0) wrong++;
                if (b.left != (sw - b.width) / 2 || b.top != (sh - b.height) / 2) wrong++;
                if (b.width > sw || b.height > sh || (b.width != sw && b.height != sh)) wrong++;
            }
    CHECK(wrong == 0);
}

static char colour_at(const pf_box *b, int x4, int y4)
{
    uint16_t p = seen_at(b->left + b->width * x4 / 4, b->top + b->height * y4 / 4);
    int red = p >> 11, green = p >> 5 & 63, blue = p & 31;
    if (red > 25 && green > 50 && blue > 25) return 'W';
    if (red > 25 && green < 12 && blue < 6) return 'R';
    if (green > 50 && red < 6 && blue < 6) return 'G';
    if (blue > 25 && red < 6 && green < 12) return 'B';
    return '?';
}

/* The stored picture is R G over B W. What the viewer should see for each EXIF
 * value, read left to right and top to bottom. */
static const char *const seen[9] = { "", "RGBW", "GRWB", "WBGR", "BWRG", "RBGW", "BRWG", "WGBR", "GWRB" };

void test_turning(void)
{
    static const struct { int w, h; } sizes[] = { { 1600, 900 }, { 160, 90 } };  /* made smaller, made larger */
    for (int i = 0; i < 16; i++) {
        int orientation = i / 2 + 1, w = sizes[i % 2].w, h = sizes[i % 2].h;
        sample s = { .width = w, .height = h, .quality = 90, .orientation = orientation, .quadrants = true };
        size_t n;
        uint8_t *jpeg = make_jpeg(&s, &n);
        for (int hang = 0; hang < 8; hang++) {
            bool portrait = hang / 4;
            pf_decode_result r;
            CHECK_ERR(decode(jpeg, n, portrait, (uint16_t)(hang % 4 * 90), 16 * MB, &r), PF_OK);
            CHECK(!r.cut_off && !r.warnings);
            char got[5] = { colour_at(&r.box, 1, 1), colour_at(&r.box, 3, 1),
                            colour_at(&r.box, 1, 3), colour_at(&r.box, 3, 3), 0 };
            CHECK_TEXT(got, seen[orientation]);
            pf_box want = orientation < 5 ? pf_place(1600, 900, used.view.width, used.view.height)
                                          : pf_place(900, 1600, used.view.width, used.view.height);
            CHECK(!memcmp(&r.box, &want, sizeof want));
            /* The picture reaches all four edges of its box. */
            int x = r.box.left, y = r.box.top, x2 = x + r.box.width - 1, y2 = y + r.box.height - 1;
            CHECK(seen_at(x, y) && seen_at(x2, y) && seen_at(x, y2) && seen_at(x2, y2));
        }
        free(jpeg);
    }
}

/* Which source pixels make up result pixel i, worked out with fractions. */
typedef struct { int first, count; double part[16]; } mix;

static mix mix_for(int i, int from, int to)
{
    mix m = { 0 };
    if (from >= to) {
        double step = (double)from / to, start = i * step, end = start + step;
        m.first = (int)start;
        for (int at = m.first; at < from && at < end - 1e-9 && m.count < 16; at++)
            m.part[m.count++] = (fmin(at + 1, end) - fmax(at, start)) / step;
    } else {
        double at = fmin(fmax((i + 0.5) * from / to - 0.5, 0), from - 1);
        m.first = (int)at;
        m.part[0] = 1 - (at - m.first);
        m.part[1] = at - m.first;
        m.count = m.first + 1 < from ? 2 : 1;
    }
    return m;
}

/* Compares with a slow, exact version that decodes everything first. */
static double quality(const sample *s, uint8_t *eighths)
{
    size_t n;
    uint8_t *jpeg = make_jpeg(s, &n);
    pf_decode_result r;
    CHECK_ERR(decode(jpeg, n, false, 0, 64 * MB, &r), PF_OK);
    *eighths = r.scale_eighths;

    struct jpeg_decompress_struct c;
    struct jpeg_error_mgr e;
    c.err = jpeg_std_error(&e);
    jpeg_create_decompress(&c);
    jpeg_mem_src(&c, jpeg, n);
    jpeg_read_header(&c, TRUE);
    c.out_color_space = JCS_RGB;
    jpeg_start_decompress(&c);
    int w = (int)c.output_width, h = (int)c.output_height;
    uint8_t *full = malloc((size_t)w * (size_t)h * 3);
    while (c.output_scanline < c.output_height) {
        JSAMPROW row = full + (size_t)c.output_scanline * (size_t)w * 3;
        jpeg_read_scanlines(&c, &row, 1);
    }
    jpeg_destroy_decompress(&c);

    double error = 0;
    mix *across = malloc(r.box.width * sizeof *across);
    for (int x = 0; x < r.box.width; x++) across[x] = mix_for(x, w, r.box.width);
    for (int y = 0; y < r.box.height; y++) {
        mix down = mix_for(y, h, r.box.height);
        for (int x = 0; x < r.box.width; x++) {
            double want[3] = { 0, 0, 0 };
            for (int j = 0; j < down.count; j++)
                for (int i = 0; i < across[x].count; i++)
                    for (int k = 0; k < 3; k++)
                        want[k] += full[((size_t)(down.first + j) * (size_t)w + (size_t)(across[x].first + i)) * 3 + (size_t)k]
                                   * down.part[j] * across[x].part[i];
            uint16_t p = seen_at(r.box.left + x, r.box.top + y);
            double got[3] = { (p >> 11) * 255 / 31.0, (p >> 5 & 63) * 255 / 63.0, (p & 31) * 255 / 31.0 };
            for (int k = 0; k < 3; k++) error += (want[k] - got[k]) * (want[k] - got[k]);
        }
    }
    free(across);
    free(full);
    free(jpeg);
    return 10 * log10(255 * 255 / (error / (r.box.width * r.box.height * 3.0)));
}

void test_decode(void)
{
    static const sample kinds[] = {
        { .width = 2560, .height = 1920, .quality = 85 },                       /* from the app */
        { .width = 2561, .height = 1707, .quality = 92, .h_samp = 2, .v_samp = 1 },
        { .width = 1921, .height = 1279, .quality = 92, .h_samp = 1, .v_samp = 1 },
        { .width = 1500, .height = 2001, .quality = 92, .h_samp = 1, .v_samp = 2 },
        { .width = 2000, .height = 1500, .quality = 90, .grey = true },
        { .width = 2560, .height = 1920, .quality = 85, .progressive = true },
        { .width = 1700, .height = 1100, .quality = 85, .one_pass_per_colour = true },
        { .width = 1280, .height = 800, .quality = 90 },
        { .width = 1279, .height = 799, .quality = 90 },                        /* one step larger */
        { .width = 1280, .height = 640, .quality = 90 },
        { .width = 640, .height = 480, .quality = 90 },
        { .width = 333, .height = 77, .quality = 90 },
        { .width = 90, .height = 200, .quality = 90, .grey = true },
        { .width = 2, .height = 2, .quality = 90 },
        { .width = 1, .height = 1, .quality = 90 },
    };
    for (size_t i = 0; i < sizeof kinds / sizeof *kinds; i++) {
        uint8_t eighths;
        double db = quality(&kinds[i], &eighths);
        /* 16 bit colour alone costs about 40 dB. */
        if (db < 32) fprintf(stderr, "  %d x %d: %.1f dB at %d/8\n", kinds[i].width, kinds[i].height, db, eighths);
        CHECK(db >= 32);
    }

    /* A small photo, whole and cut off. */
    pf_decode_result r;
    size_t n;
    sample s = { .width = 333, .height = 77, .quality = 90 };
    uint8_t *jpeg = make_jpeg(&s, &n);
    CHECK_ERR(decode(jpeg, n, false, 90, 16 * MB, &r), PF_OK);
    CHECK(!r.cut_off && r.box.width == 1280 && r.box.height == 296 && r.scale_eighths == 8);
    /* Complete but without the end marker: still a good photo. */
    CHECK_ERR(decode(jpeg, n - 2, false, 0, 16 * MB, &r), PF_OK);
    CHECK(!r.cut_off);
    CHECK_ERR(decode(jpeg, n / 2, false, 0, 16 * MB, &r), PF_OK);
    CHECK(r.cut_off);
    free(jpeg);

    /* Not a photo anyone takes, but it must do no harm. */
    s = (sample){ .width = 5000, .height = 3, .quality = 90 };
    jpeg = make_jpeg(&s, &n);
    CHECK_ERR(decode(jpeg, n, false, 270, 16 * MB, &r), PF_OK);
    CHECK(r.box.width == 1280 && r.box.height == 1);
    free(jpeg);

    /* A progressive photo over the limit is refused before any work is done. */
    s = (sample){ .width = 2560, .height = 1920, .quality = 80, .progressive = true };
    jpeg = make_jpeg(&s, &n);
    CHECK_ERR(decode(jpeg, n, false, 0, 15 * MB, &r), PF_ERR_TOO_LARGE);
    CHECK_ERR(decode(jpeg, n, false, 0, 16 * MB, &r), PF_OK);
    free(jpeg);
}
