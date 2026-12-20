#include "samples.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <jpeglib.h>

uint32_t next_random(uint32_t *state)
{
    uint32_t x = *state ? *state : 1;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return *state = x;
}

size_t fake_jpeg(uint8_t *out, size_t n, uint16_t width, uint16_t height, unsigned seed)
{
    const uint8_t head[] = {
        0xFF, 0xD8,
        0xFF, 0xC0, 0, 17, 8, (uint8_t)(height >> 8), (uint8_t)height, (uint8_t)(width >> 8), (uint8_t)width,
        3, 1, 0x22, 0, 2, 0x11, 1, 3, 0x11, 1,
        0xFF, 0xDA, 0, 12, 3, 1, 0, 2, 0x11, 3, 0x11, 0, 63, 0,
    };
    uint32_t r = seed * 2654435761u + 1;
    memcpy(out, head, sizeof head);
    for (size_t i = sizeof head; i < n; i++) out[i] = (uint8_t)(next_random(&r) >> 8);
    if (n >= sizeof head + 2) {
        out[n - 2] = 0xFF;
        out[n - 1] = 0xD9;
    }
    return n;
}

typedef struct { const uint8_t *data; } memory_ctx;

static pf_err memory_read(void *ctx, uint32_t offset, void *buf, size_t n)
{
    memcpy(buf, ((memory_ctx *)ctx)->data + offset, n);
    return PF_OK;
}

pf_source memory_source(const uint8_t *data, size_t n)
{
    static memory_ctx ring[8];
    static int next;
    memory_ctx *m = &ring[next++ % 8];
    m->data = data;
    return (pf_source){ .ctx = m, .size = (uint32_t)n, .read_at = memory_read };
}

/* Soft shapes, edges and sensor-like noise, so the file size and the work for
 * the decoder are close to a real photo. */
static void scene_row(int y, const sample *s, uint32_t *seed, JSAMPLE *row)
{
    int comps = s->grey ? 1 : 3;
    double fy = (double)y / s->height;
    for (int x = 0; x < s->width; x++) {
        double fx = (double)x / s->width;
        int v[3];
        if (s->quadrants) {
            static const int colour[4][3] = { { 255, 0, 0 }, { 0, 255, 0 }, { 0, 0, 255 }, { 255, 255, 255 } };
            memcpy(v, colour[(y * 2 >= s->height) * 2 + (x * 2 >= s->width)], sizeof v);
        } else {
            double base = 120 + 70 * sin(fx * 9 + fy * 4) + 40 * sin(fy * 23 - fx * 7);
            double detail = 18 * sin(x * 0.35 + y * 0.11) * sin(y * 0.23) * sin(fx * 5);
            if (((int)(fx * 40) + (int)(fy * 30)) % 7 == 0) base = 230 - base * 0.6;
            uint32_t n = next_random(seed);
            v[0] = (int)(base + detail + (int)(n & 15) - 8);
            v[1] = (int)(base * 0.9 + detail + (int)(n >> 8 & 15) - 8);
            v[2] = (int)(200 - base * 0.5 + (int)(n >> 16 & 15) - 8);
        }
        for (int c = 0; c < comps; c++) row[x * comps + c] = (JSAMPLE)(v[c] < 0 ? 0 : v[c] > 255 ? 255 : v[c]);
    }
}

uint8_t *make_jpeg(const sample *s, size_t *size)
{
    struct jpeg_compress_struct c;
    struct jpeg_error_mgr e;
    unsigned char *out = NULL;
    unsigned long n = 0;
    uint32_t seed = 12345;

    c.err = jpeg_std_error(&e);
    jpeg_create_compress(&c);
    jpeg_mem_dest(&c, &out, &n);
    c.image_width = (JDIMENSION)s->width;
    c.image_height = (JDIMENSION)s->height;
    c.input_components = s->grey ? 1 : 3;
    c.in_color_space = s->grey ? JCS_GRAYSCALE : JCS_RGB;
    jpeg_set_defaults(&c);
    jpeg_set_quality(&c, s->quality, TRUE);
    if (!s->grey) {
        c.comp_info[0].h_samp_factor = s->h_samp ? s->h_samp : 2;
        c.comp_info[0].v_samp_factor = s->v_samp ? s->v_samp : 2;
    }
    if (s->progressive) jpeg_simple_progression(&c);
    static const jpeg_scan_info separate[3] = {
        { 1, { 0 }, 0, 63, 0, 0 }, { 1, { 1 }, 0, 63, 0, 0 }, { 1, { 2 }, 0, 63, 0, 0 },
    };
    if (s->one_pass_per_colour) {
        c.scan_info = separate;
        c.num_scans = 3;
    }
    jpeg_start_compress(&c, TRUE);
    if (s->orientation) {
        uint8_t exif[] = { 'E', 'x', 'i', 'f', 0, 0, 'M', 'M', 0, 42, 0, 0, 0, 8, 0, 1,
                           0x01, 0x12, 0, 3, 0, 0, 0, 1, 0, (uint8_t)s->orientation, 0, 0, 0, 0, 0, 0 };
        jpeg_write_marker(&c, JPEG_APP0 + 1, exif, sizeof exif);
    }
    JSAMPLE *row = malloc((size_t)s->width * 3);
    while (c.next_scanline < c.image_height) {
        scene_row((int)c.next_scanline, s, &seed, row);
        jpeg_write_scanlines(&c, &row, 1);
    }
    jpeg_finish_compress(&c);
    jpeg_destroy_compress(&c);
    free(row);
    *size = n;
    return out;
}
