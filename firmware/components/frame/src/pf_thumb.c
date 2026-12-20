#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <jpeglib.h>

#include "pf_decode.h"
#include "pf_inner.h"

#define SIDE 320

typedef struct {
    struct jpeg_error_mgr pub;
    jmp_buf jump;
} error_exit;

static void on_error(j_common_ptr c) { longjmp(((error_exit *)c->err)->jump, 1); }
static void on_message(j_common_ptr c) { (void)c; }

static pf_err encode(const uint16_t *pixels, int w, int h, uint8_t **out, size_t *n)
{
    struct jpeg_compress_struct c;
    error_exit e;
    unsigned char *volatile data = NULL;
    unsigned long volatile size = 0;
    uint8_t *volatile row = malloc((size_t)w * 3);
    if (!row) return PF_ERR_NO_MEMORY;
    c.err = jpeg_std_error(&e.pub);
    e.pub.error_exit = on_error;
    e.pub.output_message = on_message;
    if (setjmp(e.jump)) {
        jpeg_destroy_compress(&c);
        free(data);
        free(row);
        return PF_ERR_NO_MEMORY;
    }
    jpeg_create_compress(&c);
    jpeg_mem_dest(&c, (unsigned char **)&data, (unsigned long *)&size);
    c.image_width = (JDIMENSION)w;
    c.image_height = (JDIMENSION)h;
    c.input_components = 3;
    c.in_color_space = JCS_RGB;
    jpeg_set_defaults(&c);
    jpeg_set_quality(&c, 80, TRUE);
    jpeg_start_compress(&c, TRUE);
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            unsigned v = pixels[y * w + x], r = v >> 11, g = v >> 5 & 63, b = v & 31;
            row[3 * x] = (uint8_t)(r << 3 | r >> 2);
            row[3 * x + 1] = (uint8_t)(g << 2 | g >> 4);
            row[3 * x + 2] = (uint8_t)(b << 3 | b >> 2);
        }
        JSAMPROW rows[1] = { row };
        jpeg_write_scanlines(&c, rows, 1);
    }
    jpeg_finish_compress(&c);
    jpeg_destroy_compress(&c);
    free(row);
    *out = data;
    *n = size;
    return PF_OK;
}

pf_err pf_thumb_make(const pf_source *src, uint16_t width, uint16_t height, size_t memory_limit,
                     uint8_t **out, size_t *n)
{
    uint32_t w = width, h = height, longest = w > h ? w : h;
    if (longest > SIDE) {
        w = (w * SIDE + longest / 2) / longest;
        h = (h * SIDE + longest / 2) / longest;
    }
    if (!w) w = 1;
    if (!h) h = 1;
    uint16_t *pixels = malloc(w * h * sizeof *pixels);
    if (!pixels) return PF_ERR_NO_MEMORY;
    const pf_decode_options options = { .view = { (uint16_t)w, (uint16_t)h, 0 }, .memory_limit = memory_limit };
    pf_decode_result result;
    pf_err err = pf_decode_jpeg(src, &options, pixels, &result);
    if (!err) err = encode(pixels, (int)w, (int)h, out, n);
    free(pixels);
    return err;
}
