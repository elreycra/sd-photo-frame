#include "pf_decode.h"

#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <jpeglib.h>
#include <jerror.h>

#include "pf_image.h"

/* Large reads are much faster on a card than small ones. */
#define READ_BUFFER 16384

/* A progressive file can hold thousands of passes over the whole picture in a
 * few kilobytes, to keep a decoder busy for hours. Real ones have about 10. */
#define MAX_PASSES 64

typedef struct {
    struct jpeg_error_mgr base;
    jmp_buf jump;
    pf_err err;
    bool ran_out;  /* picture data was missing where some was expected */
} error_state;

typedef struct {
    struct jpeg_source_mgr base;
    const pf_source *src;
    uint32_t pos;
    bool cut_off;
    JOCTET buf[READ_BUFFER];
} source_state;

static void on_error(j_common_ptr c)
{
    error_state *e = (error_state *)c->err;
    switch (c->err->msg_code) {
    case JERR_OUT_OF_MEMORY: e->err = PF_ERR_NO_MEMORY; break;
    case JERR_NO_BACKING_STORE: e->err = PF_ERR_TOO_LARGE; break;
    case JERR_FILE_READ: e->err = PF_ERR_IO; break;
    default: e->err = PF_ERR_NOT_SHOWABLE; break;
    }
    longjmp(e->jump, 1);
}

static void on_message(j_common_ptr c, int level)
{
    if (level >= 0) return;
    c->err->num_warnings++;
    if (c->err->msg_code == JWRN_HIT_MARKER) ((error_state *)c->err)->ran_out = true;
}

static void no_output(j_common_ptr c) { (void)c; }

static void source_start(j_decompress_ptr c) { (void)c; }

static boolean source_fill(j_decompress_ptr c)
{
    source_state *s = (source_state *)c->src;
    uint32_t left = s->src->size - s->pos;
    uint32_t n = left < READ_BUFFER ? left : READ_BUFFER;
    if (n == 0) {
        /* Nothing left: pretend the picture ends here. */
        s->cut_off = true;
        s->buf[0] = 0xFF;
        s->buf[1] = JPEG_EOI;
        n = 2;
    } else {
        if (s->src->read_at(s->src->ctx, s->pos, s->buf, n)) ERREXIT(c, JERR_FILE_READ);
        s->pos += n;
    }
    s->base.next_input_byte = s->buf;
    s->base.bytes_in_buffer = n;
    return TRUE;
}

static void source_skip(j_decompress_ptr c, long count)
{
    source_state *s = (source_state *)c->src;
    if (count <= 0) return;
    size_t n = (size_t)count;
    if (n <= s->base.bytes_in_buffer) {
        s->base.next_input_byte += n;
        s->base.bytes_in_buffer -= n;
        return;
    }
    n -= s->base.bytes_in_buffer;
    s->base.bytes_in_buffer = 0;
    uint32_t left = s->src->size - s->pos;
    s->pos += n < left ? (uint32_t)n : left;
}

static void source_end(j_decompress_ptr c) { (void)c; }

static void on_progress(j_common_ptr c)
{
    if (((j_decompress_ptr)c)->input_scan_number > MAX_PASSES) ERREXIT(c, JERR_BAD_PROGRESSION);
}

/* ---- turning ---- */

/* Where a decoded pixel (x, y) goes: start + x * per_x + y * per_y. */
typedef struct {
    int32_t start, per_x, per_y;
    uint16_t width, height;
} placement;

typedef struct { int32_t x, y; } point;

static point upright(point p, int orientation, int32_t w, int32_t h)
{
    switch (orientation) {
    case 2: return (point){ w - 1 - p.x, p.y };
    case 3: return (point){ w - 1 - p.x, h - 1 - p.y };
    case 4: return (point){ p.x, h - 1 - p.y };
    case 5: return (point){ p.y, p.x };
    case 6: return (point){ h - 1 - p.y, p.x };
    case 7: return (point){ h - 1 - p.y, w - 1 - p.x };
    case 8: return (point){ p.y, w - 1 - p.x };
    default: return p;
    }
}

static point turned(point p, int degrees, int32_t w, int32_t h)
{
    switch (degrees) {
    case 90: return (point){ h - 1 - p.y, p.x };
    case 180: return (point){ w - 1 - p.x, h - 1 - p.y };
    case 270: return (point){ p.y, w - 1 - p.x };
    default: return p;
    }
}

static placement place(int32_t w, int32_t h, int orientation, int degrees)
{
    bool side = orientation >= 5;
    int32_t uw = side ? h : w, uh = side ? w : h;
    bool quarter = degrees == 90 || degrees == 270;
    placement r = { .width = (uint16_t)(quarter ? uh : uw), .height = (uint16_t)(quarter ? uw : uh) };
    int32_t at[3];
    const point corners[3] = { { 0, 0 }, { 1, 0 }, { 0, 1 } };
    for (int i = 0; i < 3; i++) {
        point p = turned(upright(corners[i], orientation, w, h), degrees, uw, uh);
        at[i] = p.y * r.width + p.x;
    }
    r.start = at[0];
    r.per_x = at[1] - at[0];
    r.per_y = at[2] - at[0];
    return r;
}

/* ---- exact size ---- */

/* Averages every source pixel that falls under a result pixel, with parts of
 * pixels counted as parts. Values are kept times 256. */
typedef struct {
    uint32_t sw, sh, dw, dh;  /* source and result size, dw <= sw and dh <= sh */
    uint32_t *row;            /* one source row, shrunk sideways */
    uint32_t *sum;            /* rows added up so far */
    uint32_t filled;          /* how much of the result row is covered, in 1/dh of a source row */
    uint32_t y;               /* result row being built */
} shrinker;

static void shrink_sideways(const shrinker *s, const uint8_t *in, int comps, uint32_t *out)
{
    if (s->sw == s->dw) {
        for (uint32_t i = 0; i < s->dw * (uint32_t)comps; i++) out[i] = (uint32_t)in[i] << 8;
        return;
    }
    /* A source pixel is dw units wide, a result pixel sw units. */
    uint32_t left_in_source = s->dw;
    for (uint32_t x = 0; x < s->dw; x++) {
        uint32_t need = s->sw, acc[3] = { 0, 0, 0 };
        while (need) {
            uint32_t part = need < left_in_source ? need : left_in_source;
            for (int c = 0; c < comps; c++) acc[c] += in[c] * part;
            need -= part;
            left_in_source -= part;
            if (!left_in_source) {
                in += comps;
                left_in_source = s->dw;
            }
        }
        for (int c = 0; c < comps; c++) *out++ = ((acc[c] << 8) + s->sw / 2) / s->sw;
    }
}

static void put_row(const shrinker *s, int comps, const placement *at, uint16_t *out)
{
    int32_t i = at->start + (int32_t)s->y * at->per_y;
    const uint32_t *p = s->sum;
    uint32_t div = s->sh << 8, half = div / 2;
    for (uint32_t x = 0; x < s->dw; x++, p += comps, i += at->per_x) {
        uint32_t r = (p[0] + half) / div;
        uint32_t g = comps == 3 ? (p[1] + half) / div : r;
        uint32_t b = comps == 3 ? (p[2] + half) / div : r;
        out[i] = (uint16_t)((r * 31 + 127) / 255 << 11 | (g * 63 + 127) / 255 << 5 | (b * 31 + 127) / 255);
    }
}

static void add_row(shrinker *s, const uint8_t *in, int comps, const placement *at, uint16_t *out)
{
    uint32_t n = s->dw * (uint32_t)comps, left = s->dh;
    shrink_sideways(s, in, comps, s->row);
    while (left && s->y < s->dh) {
        uint32_t need = s->sh - s->filled;
        uint32_t part = left < need ? left : need;
        for (uint32_t i = 0; i < n; i++) s->sum[i] += s->row[i] * part;
        left -= part;
        s->filled += part;
        if (s->filled == s->sh) {
            put_row(s, comps, at, out);
            memset(s->sum, 0, n * sizeof *s->sum);
            s->filled = 0;
            s->y++;
        }
    }
}

/* The largest size with the same shape that fits in the box, never larger
 * than the photo. */
static void fit(uint32_t w, uint32_t h, uint32_t box_w, uint32_t box_h, uint32_t *fw, uint32_t *fh)
{
    if (w <= box_w && h <= box_h) {
        *fw = w;
        *fh = h;
    } else if ((uint64_t)w * box_h >= (uint64_t)h * box_w) {
        *fw = box_w;
        *fh = (uint32_t)(((uint64_t)h * box_w + w / 2) / w);
    } else {
        *fh = box_h;
        *fw = (uint32_t)(((uint64_t)w * box_h + h / 2) / h);
    }
    if (*fw == 0) *fw = 1;
    if (*fh == 0) *fh = 1;
}

/* Everything that has to be freed, kept out of the function that calls
 * setjmp() so no variable can be lost in the jump. */
typedef struct {
    struct jpeg_decompress_struct c;
    error_state error;
    source_state source;
    struct jpeg_progress_mgr progress;
    shrinker shrink;
    uint8_t *line;
} decoder;

static pf_err run(decoder *d, int orientation, const pf_decode_options *o, uint16_t *out, pf_decode_result *result)
{
    struct jpeg_decompress_struct *c = &d->c;

    c->err = jpeg_std_error(&d->error.base);
    d->error.base.error_exit = on_error;
    d->error.base.emit_message = on_message;
    d->error.base.output_message = no_output;
    if (setjmp(d->error.jump)) return d->error.err;

    jpeg_create_decompress(c);
    c->mem->max_memory_to_use = (long)o->memory_limit;
    c->src = &d->source.base;
    c->progress = &d->progress;
    d->progress.progress_monitor = on_progress;
    jpeg_read_header(c, TRUE);
    c->out_color_space = c->num_components == 1 ? JCS_GRAYSCALE : JCS_RGB;

    /* Fit the photo as it will be seen. */
    bool side = orientation >= 5;
    uint32_t w, h;
    if (side) fit(c->image_height, c->image_width, o->max_width, o->max_height, &h, &w);
    else fit(c->image_width, c->image_height, o->max_width, o->max_height, &w, &h);

    /* The smallest size libjpeg-turbo can make that is not below the result. */
    c->scale_denom = 8;
    for (c->scale_num = 1; c->scale_num < 8; c->scale_num++) {
        jpeg_calc_output_dimensions(c);
        if (c->output_width >= w && c->output_height >= h) break;
    }
    jpeg_start_decompress(c);

    int comps = c->output_components;
    shrinker *s = &d->shrink;
    *s = (shrinker){ .sw = c->output_width, .sh = c->output_height, .dw = w, .dh = h };
    d->line = malloc((size_t)s->sw * (size_t)comps);
    s->row = malloc((size_t)w * (size_t)comps * sizeof *s->row);
    s->sum = calloc((size_t)w * (size_t)comps, sizeof *s->sum);
    if (!d->line || !s->row || !s->sum) return PF_ERR_NO_MEMORY;

    placement at = place((int32_t)w, (int32_t)h, orientation, o->panel_rotation);
    while (c->output_scanline < c->output_height) {
        JSAMPROW row = d->line;
        if (jpeg_read_scanlines(c, &row, 1) == 1) add_row(s, d->line, comps, &at, out);
        /* The rest would only be grey. The end of the file alone is no proof:
         * some programs leave out the last two bytes of a complete photo. */
        if (d->source.cut_off && d->error.ran_out) break;
    }
    *result = (pf_decode_result){
        .width = at.width, .height = at.height, .scale_eighths = (uint8_t)c->scale_num,
        .cut_off = d->source.cut_off && d->error.ran_out, .warnings = d->error.base.num_warnings,
    };
    return PF_OK;
}

pf_err pf_decode_jpeg(const pf_source *src, const pf_decode_options *options,
                      uint16_t *out, pf_decode_result *result)
{
    pf_image_info info;
    pf_skip why;

    memset(result, 0, sizeof *result);
    pf_err err = pf_image_probe(src, options->memory_limit, &info, &why);
    if (err) return err;
    if (why == PF_SKIP_TOO_LARGE) return PF_ERR_TOO_LARGE;
    if (why) return PF_ERR_NOT_SHOWABLE;

    decoder *d = calloc(1, sizeof *d);
    if (!d) return PF_ERR_NO_MEMORY;
    d->source.src = src;
    d->source.base.init_source = source_start;
    d->source.base.fill_input_buffer = source_fill;
    d->source.base.skip_input_data = source_skip;
    d->source.base.resync_to_restart = jpeg_resync_to_restart;
    d->source.base.term_source = source_end;

    err = run(d, info.orientation, options, out, result);
    jpeg_destroy_decompress(&d->c);  /* also fine if it never got as far as being created */
    free(d->shrink.row);
    free(d->shrink.sum);
    free(d->line);
    free(d);
    return err;
}
