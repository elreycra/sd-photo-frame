#include "png.h"

#include <stdio.h>
#include <stdlib.h>
#include <zlib.h>

static void chunk(FILE *f, const char *kind, const uint8_t *data, uint32_t n)
{
    uint8_t head[8] = { (uint8_t)(n >> 24), (uint8_t)(n >> 16), (uint8_t)(n >> 8), (uint8_t)n,
                        (uint8_t)kind[0], (uint8_t)kind[1], (uint8_t)kind[2], (uint8_t)kind[3] };
    uLong crc = crc32(crc32(0, head + 4, 4), data, n);
    uint8_t tail[4] = { (uint8_t)(crc >> 24), (uint8_t)(crc >> 16), (uint8_t)(crc >> 8), (uint8_t)crc };
    fwrite(head, 1, 8, f);
    if (n) fwrite(data, 1, n, f);
    fwrite(tail, 1, 4, f);
}

bool save_png(const char *path, const pf_canvas *c)
{
    size_t row = 1 + (size_t)c->width * 3, raw_size = row * (size_t)c->height;
    uLongf packed = compressBound((uLong)raw_size);
    uint8_t *raw = malloc(raw_size), *out = malloc(packed);
    FILE *f = fopen(path, "wb");
    if (!raw || !out || !f) return false;
    for (int y = 0; y < c->height; y++) {
        uint8_t *p = raw + row * (size_t)y;
        *p++ = 0;
        for (int x = 0; x < c->width; x++) {
            unsigned v = c->origin[x * c->right + y * c->down], r = v >> 11, g = v >> 5 & 63, b = v & 31;
            *p++ = (uint8_t)(r << 3 | r >> 2);
            *p++ = (uint8_t)(g << 2 | g >> 4);
            *p++ = (uint8_t)(b << 3 | b >> 2);
        }
    }
    compress2(out, &packed, raw, (uLong)raw_size, 9);
    const uint32_t w = (uint32_t)c->width, h = (uint32_t)c->height;
    const uint8_t size[13] = { (uint8_t)(w >> 24), (uint8_t)(w >> 16), (uint8_t)(w >> 8), (uint8_t)w,
                               (uint8_t)(h >> 24), (uint8_t)(h >> 16), (uint8_t)(h >> 8), (uint8_t)h, 8, 2, 0, 0, 0 };
    fwrite("\x89PNG\r\n\x1a\n", 1, 8, f);
    chunk(f, "IHDR", size, 13);
    chunk(f, "IDAT", out, (uint32_t)packed);
    chunk(f, "IEND", NULL, 0);
    free(raw);
    free(out);
    return fclose(f) == 0;
}
