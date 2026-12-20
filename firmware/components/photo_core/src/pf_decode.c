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

/* w and h are the size of the result before the EXIF turn. */
static placement steps(int32_t w, int32_t h, int orientation, const pf_box *box, const pf_decode_options *o)
{
    bool quarter = o->panel_rotation == 90 || o->panel_rotation == 270;
    int32_t stride = quarter ? o->screen_height : o->screen_width, at[3];
    const point corners[3] = { { 0, 0 }, { 1, 0 }, { 0, 1 } };
    for (int i = 0; i < 3; i++) {
        point p = upright(corners[i], orientation, w, h);
        p = (point){ p.x + box->left, p.y + box->top };
        p = turned(p, o->panel_rotation, o->screen_width, o->screen_height);
        at[i] = p.y * stride + p.x;
    }
    return (placement){ .start = at[0], .per_x = at[1] - at[0], .per_y = at[2] - at[0] };
}

pf_box pf_place(uint16_t width, uint16_t height, uint16_t screen_width, uint16_t screen_height)
{
    uint32_t w = width, h = height, sw = screen_width, sh = screen_height, fw = sw, fh = sh;
    if ((uint64_t)w * sh >= (uint64_t)h * sw) fh = (uint32_t)(((uint64_t)h * sw + w / 2) / w);
    else fw = (uint32_t)(((uint64_t)w * sh + h / 2) / h);
    if (fw == 0) fw = 1;
    if (fh == 0) fh = 1;
    return (pf_box){ (uint16_t)((sw - fw) / 2), (uint16_t)((sh - fh) / 2), (uint16_t)fw, (uint16_t)fh };
}

/* ---- exact size ---- */

/* Makes the result one row at a time. Width and height are handled apart from
 * each other, because rounding can make one a little larger and leave the other
 * alone.
 *   Smaller: averages every source pixel under a result pixel, with parts of
 *   pixels counted as parts.
 *   Larger: blends the two nearest source pixels, measured between centres.
 * Values in row, before and sum are colours times 256. */
typedef struct {
    uint32_t sw, sh, dw, dh;  /* source and result size */
    uint32_t *row;            /* the newest source row at the width of the result */
    uint32_t *before;         /* the one before it, only when making it taller */
    uint32_t *sum;            /* the result row being built, times its divisor */
    uint32_t filled;          /* how much of it is covered, in 1/dh of a source row */
    uint32_t y;               /* its number */
    uint32_t seen;            /* source rows so far */
} scaler;

/* Where the centre of result pixel i falls in the source: between pixel *first
 * and the next one, *part of 2 * to along the way. */
static void between(uint32_t i, uint32_t from, uint32_t to, uint32_t *first, uint32_t *part)
{
    uint32_t at = (2 * i + 1) * from;
    at = at > to ? at - to : 0;
    *first = at / (2 * to);
    *part = at % (2 * to);
    if (*first >= from - 1) {
        *first = from - 1;
        *part = 0;
    }
}

static void shrink_sideways(const scaler *s, const uint8_t *in, int comps, uint32_t *out)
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

static void grow_sideways(const scaler *s, const uint8_t *in, int comps, uint32_t *out)
{
    uint32_t whole = 2 * s->dw;
    for (uint32_t x = 0; x < s->dw; x++) {
        uint32_t first, part;
        between(x, s->sw, s->dw, &first, &part);
        const uint8_t *a = in + first * (uint32_t)comps, *b = part ? a + comps : a;
        for (int c = 0; c < comps; c++) *out++ = ((a[c] * (whole - part) + b[c] * part) * 256 + s->dw) / whole;
    }
}

static void put_row(const scaler *s, uint32_t divisor, int comps, const placement *at, uint16_t *out)
{
    int32_t i = at->start + (int32_t)s->y * at->per_y;
    const uint32_t *p = s->sum;
    uint32_t div = divisor << 8, half = div / 2;
    for (uint32_t x = 0; x < s->dw; x++, p += comps, i += at->per_x) {
        uint32_t r = (p[0] + half) / div;
        uint32_t g = comps == 3 ? (p[1] + half) / div : r;
        uint32_t b = comps == 3 ? (p[2] + half) / div : r;
        out[i] = (uint16_t)((r * 31 + 127) / 255 << 11 | (g * 63 + 127) / 255 << 5 | (b * 31 + 127) / 255);
    }
}

static void shrink_down(scaler *s, int comps, const placement *at, uint16_t *out)
{
    uint32_t n = s->dw * (uint32_t)comps, left = s->dh;
    while (left && s->y < s->dh) {
        uint32_t need = s->sh - s->filled;
        uint32_t part = left < need ? left : need;
        for (uint32_t i = 0; i < n; i++) s->sum[i] += s->row[i] * part;
        left -= part;
        s->filled += part;
        if (s->filled == s->sh) {
            put_row(s, s->sh, comps, at, out);
            memset(s->sum, 0, n * sizeof *s->sum);
            s->filled = 0;
            s->y++;
        }
    }
}

/* Writes every result row that lies between the two newest source rows. */
static void grow_down(scaler *s, int comps, const placement *at, uint16_t *out)
{
    uint32_t n = s->dw * (uint32_t)comps, whole = 2 * s->dh, newest = s->seen - 1;
    for (; s->y < s->dh; s->y++) {
        uint32_t first, part;
        between(s->y, s->sh, s->dh, &first, &part);
        if (first + (part ? 1 : 0) > newest) return;
        const uint32_t *a = first == newest ? s->row : s->before;
        for (uint32_t i = 0; i < n; i++) s->sum[i] = a[i] * (whole - part) + s->row[i] * part;
        put_row(s, whole, comps, at, out);
    }
}

static void add_row(scaler *s, const uint8_t *in, int comps, const placement *at, uint16_t *out)
{
    if (s->before) {
        uint32_t *swap = s->before;
        s->before = s->row;
        s->row = swap;
    }
    if (s->sw < s->dw) grow_sideways(s, in, comps, s->row);
    else shrink_sideways(s, in, comps, s->row);
    s->seen++;
    if (s->before) grow_down(s, comps, at, out);
    else shrink_down(s, comps, at, out);
}

/* Everything that has to be freed, kept out of the function that calls
 * setjmp() so no variable can be lost in the jump. */
typedef struct {
    struct jpeg_decompress_struct c;
    error_state error;
    source_state source;
    struct jpeg_progress_mgr progress;
    scaler scale;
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

    /* Place the photo as it will be seen, w and h are its size before the turn. */
    bool side = orientation >= 5;
    uint16_t seen_w = (uint16_t)(side ? c->image_height : c->image_width);
    uint16_t seen_h = (uint16_t)(side ? c->image_width : c->image_height);
    pf_box box = pf_place(seen_w, seen_h, o->screen_width, o->screen_height);
    uint32_t w = side ? box.height : box.width, h = side ? box.width : box.height;

    /* The smallest size libjpeg-turbo can make that is not below the result. */
    c->scale_denom = 8;
    for (c->scale_num = 1; c->scale_num < 8; c->scale_num++) {
        jpeg_calc_output_dimensions(c);
        if (c->output_width >= w && c->output_height >= h) break;
    }
    jpeg_start_decompress(c);

    int comps = c->output_components;
    scaler *s = &d->scale;
    *s = (scaler){ .sw = c->output_width, .sh = c->output_height, .dw = w, .dh = h };
    d->line = malloc((size_t)s->sw * (size_t)comps);
    s->row = malloc((size_t)w * (size_t)comps * sizeof *s->row);
    s->sum = calloc((size_t)w * (size_t)comps, sizeof *s->sum);
    if (s->sh < h) s->before = malloc((size_t)w * (size_t)comps * sizeof *s->before);
    if (!d->line || !s->row || !s->sum || (s->sh < h && !s->before)) return PF_ERR_NO_MEMORY;

    memset(out, 0, (size_t)o->screen_width * o->screen_height * sizeof *out);
    placement at = steps((int32_t)w, (int32_t)h, orientation, &box, o);
    while (c->output_scanline < c->output_height) {
        JSAMPROW row = d->line;
        if (jpeg_read_scanlines(c, &row, 1) == 1) add_row(s, d->line, comps, &at, out);
        /* The rest would only be made up. The end of the file alone is no proof:
         * some programs leave out the last two bytes of a complete photo. */
        if (d->source.cut_off && d->error.ran_out) break;
    }
    *result = (pf_decode_result){
        .box = box, .scale_eighths = (uint8_t)c->scale_num,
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
    free(d->scale.row);
    free(d->scale.before);
    free(d->scale.sum);
    free(d->line);
    free(d);
    return err;
}
