#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include <jpeglib.h>

#include "check.h"
#include "pf_decode.h"
#include "samples.h"

#define MB (1024u * 1024u)
static uint16_t out[1280 * 800 + 1];

static pf_err decode(const uint8_t *data, size_t n, uint16_t rotation, size_t memory, pf_decode_result *r)
{
    pf_source src = memory_source(data, n);
    pf_decode_options o = { 1280, 800, rotation, memory };
    out[1280 * 800] = 0xABCD;
    pf_err err = pf_decode_jpeg(&src, &o, out, r);
    CHECK(out[1280 * 800] == 0xABCD);
    return err;
}

static char colour_at(const pf_decode_result *r, int x4, int y4)
{
    uint16_t p = out[(r->height * y4 / 4) * r->width + r->width * x4 / 4];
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

static void turning(void)
{
    for (int orientation = 1; orientation <= 8; orientation++) {
        sample s = { .width = 1600, .height = 900, .quality = 90, .orientation = orientation, .quadrants = true };
        size_t n;
        uint8_t *jpeg = make_jpeg(&s, &n);
        for (uint16_t turn = 0; turn < 360; turn += 90) {
            pf_decode_result r;
            CHECK_ERR(decode(jpeg, n, turn, 16 * MB, &r), PF_OK);
            CHECK(!r.cut_off && !r.warnings);
            char got[5] = { colour_at(&r, 1, 1), colour_at(&r, 3, 1), colour_at(&r, 1, 3), colour_at(&r, 3, 3), 0 };
            const char *v = seen[orientation];
            /* A quarter clockwise puts the bottom left corner on top left. */
            const char want[4][5] = { { v[0], v[1], v[2], v[3], 0 }, { v[2], v[0], v[3], v[1], 0 },
                                      { v[3], v[2], v[1], v[0], 0 }, { v[1], v[3], v[0], v[2], 0 } };
            CHECK_TEXT(got, want[turn / 90]);
            int w = orientation < 5 ? 1280 : 450, h = orientation < 5 ? 720 : 800;
            CHECK(turn % 180 ? r.width == h && r.height == w : r.width == w && r.height == h);
        }
        free(jpeg);
    }
}

/* Compares with a slow, exact version: decode everything, then average. */
static double quality(const sample *s, uint8_t *eighths)
{
    size_t n;
    uint8_t *jpeg = make_jpeg(s, &n);
    pf_decode_result r;
    CHECK_ERR(decode(jpeg, n, 0, 64 * MB, &r), PF_OK);
    *eighths = r.scale_eighths;

    struct jpeg_decompress_struct c;
    struct jpeg_error_mgr e;
    c.err = jpeg_std_error(&e);
    jpeg_create_decompress(&c);
    jpeg_mem_src(&c, jpeg, n);
    jpeg_read_header(&c, TRUE);
    c.out_color_space = JCS_RGB;
    jpeg_start_decompress(&c);
    double *sum = calloc((size_t)r.width * r.height * 3, sizeof *sum);
    uint8_t *row = malloc(c.output_width * 3u);
    double sx = (double)c.output_width / r.width, sy = (double)c.output_height / r.height;
    while (c.output_scanline < c.output_height) {
        double y = c.output_scanline;
        jpeg_read_scanlines(&c, &row, 1);
        for (int ry = (int)(y / sy); ry < r.height && ry * sy < y + 1; ry++) {
            double wy = fmin(y + 1, (ry + 1) * sy) - fmax(y, ry * sy);
            if (wy <= 0) continue;
            for (int rx = 0; rx < r.width; rx++)
                for (int x = (int)(rx * sx); x < (int)c.output_width && x < (rx + 1) * sx; x++) {
                    double wx = fmin(x + 1, (rx + 1) * sx) - fmax(x, rx * sx);
                    for (int k = 0; k < 3; k++) sum[(ry * r.width + rx) * 3 + k] += row[x * 3 + k] * wx * wy;
                }
        }
    }
    jpeg_destroy_decompress(&c);
    double error = 0;
    for (int i = 0; i < r.width * r.height; i++) {
        double want[3] = { sum[i * 3] / (sx * sy), sum[i * 3 + 1] / (sx * sy), sum[i * 3 + 2] / (sx * sy) };
        double got[3] = { (out[i] >> 11) * 255 / 31.0, (out[i] >> 5 & 63) * 255 / 63.0, (out[i] & 31) * 255 / 31.0 };
        for (int k = 0; k < 3; k++) error += (want[k] - got[k]) * (want[k] - got[k]);
    }
    free(sum);
    free(row);
    free(jpeg);
    return 10 * log10(255 * 255 / (error / (r.width * r.height * 3.0)));
}

void test_decode(void)
{
    turning();

    static const sample kinds[] = {
        { .width = 2560, .height = 1920, .quality = 85 },                       /* from the app */
        { .width = 2561, .height = 1707, .quality = 92, .h_samp = 2, .v_samp = 1 },
        { .width = 1921, .height = 1279, .quality = 92, .h_samp = 1, .v_samp = 1 },
        { .width = 1500, .height = 2001, .quality = 92, .h_samp = 1, .v_samp = 2 },
        { .width = 2000, .height = 1500, .quality = 90, .grey = true },
        { .width = 2560, .height = 1920, .quality = 85, .progressive = true },
        { .width = 1700, .height = 1100, .quality = 85, .one_pass_per_colour = true },
        { .width = 1280, .height = 800, .quality = 90 },
        { .width = 333, .height = 77, .quality = 90 },
        { .width = 1, .height = 1, .quality = 90 },
    };
    for (size_t i = 0; i < sizeof kinds / sizeof *kinds; i++) {
        uint8_t eighths;
        double db = quality(&kinds[i], &eighths);
        /* 16 bit colour alone costs about 40 dB. */
        if (db < 32) fprintf(stderr, "  %d x %d: %.1f dB at %d/8\n", kinds[i].width, kinds[i].height, db, eighths);
        CHECK(db >= 32);
    }

    /* Small photos stay small, everything keeps its shape. */
    pf_decode_result r;
    size_t n;
    sample s = { .width = 333, .height = 77, .quality = 90 };
    uint8_t *jpeg = make_jpeg(&s, &n);
    CHECK_ERR(decode(jpeg, n, 90, 16 * MB, &r), PF_OK);
    CHECK(r.width == 77 && r.height == 333 && r.scale_eighths == 8);
    /* Complete but without the end marker: still a good photo. */
    CHECK_ERR(decode(jpeg, n - 2, 0, 16 * MB, &r), PF_OK);
    CHECK(!r.cut_off);
    CHECK_ERR(decode(jpeg, n / 2, 0, 16 * MB, &r), PF_OK);
    CHECK(r.cut_off);
    free(jpeg);

    /* Not a photo anyone takes, but it must do no harm. */
    s = (sample){ .width = 5000, .height = 3, .quality = 90 };
    jpeg = make_jpeg(&s, &n);
    CHECK_ERR(decode(jpeg, n, 270, 16 * MB, &r), PF_OK);
    CHECK(r.width == 1 && r.height == 1280);
    free(jpeg);

    /* A progressive photo over the limit is refused before any work is done. */
    s = (sample){ .width = 2560, .height = 1920, .quality = 80, .progressive = true };
    jpeg = make_jpeg(&s, &n);
    CHECK_ERR(decode(jpeg, n, 0, 15 * MB, &r), PF_ERR_TOO_LARGE);
    CHECK_ERR(decode(jpeg, n, 0, 16 * MB, &r), PF_OK);
    free(jpeg);
}
