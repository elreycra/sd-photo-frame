#include "pf_draw.h"

#include <math.h>
#include <string.h>

#include "pf_font.h"
#include "pf_json.h"

pf_canvas pf_canvas_of(uint16_t *picture, const pf_panel *panel, pf_hangs hangs)
{
    pf_view view = pf_view_of(panel, hangs);
    pf_point o = pf_view_to_panel(&view, (pf_point){ 0, 0 });
    pf_point r = pf_view_to_panel(&view, (pf_point){ 1, 0 });
    pf_point d = pf_view_to_panel(&view, (pf_point){ 0, 1 });
    ptrdiff_t w = panel->width;
    return (pf_canvas){
        .origin = picture + o.y * w + o.x,
        .right = (r.y - o.y) * w + (r.x - o.x),
        .down = (d.y - o.y) * w + (d.x - o.x),
        .width = view.width, .height = view.height,
    };
}

static uint16_t to_565(pf_colour c)
{
    return (uint16_t)((c >> 8 & 0xF800) | (c >> 5 & 0x07E0) | (c >> 3 & 0x001F));
}

void pf_fill(const pf_canvas *c, int x, int y, int w, int h, pf_colour colour)
{
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (w > c->width - x) w = c->width - x;
    if (h > c->height - y) h = c->height - y;
    if (w <= 0 || h <= 0) return;
    uint16_t v = to_565(colour);
    /* Along the rows of the memory, which is many times faster than across. */
    ptrdiff_t along = c->right, across = c->down;
    int n = w, rows = h;
    if (along != 1 && along != -1) {
        along = c->down;
        across = c->right;
        n = h;
        rows = w;
    }
    uint16_t *row = c->origin + x * c->right + y * c->down;
    for (; rows > 0; rows--, row += across) {
        uint16_t *p = row;
        for (int i = 0; i < n; i++, p += along) *p = v;
    }
}

/* level 0 to 15 */
static void blend(uint16_t *p, pf_colour colour, unsigned level)
{
    unsigned old = *p;
    unsigned r = (old >> 11 & 31) << 3 | 4, g = (old >> 5 & 63) << 2 | 2, b = (old & 31) << 3 | 4;
    r = (r * (15 - level) + (colour >> 16 & 255) * level) / 15;
    g = (g * (15 - level) + (colour >> 8 & 255) * level) / 15;
    b = (b * (15 - level) + (colour & 255) * level) / 15;
    *p = (uint16_t)((r & 0xF8) << 8 | (g & 0xFC) << 3 | b >> 3);
}

static void dot(const pf_canvas *c, int x, int y, pf_colour colour, unsigned level)
{
    if (x < 0 || y < 0 || x >= c->width || y >= c->height || !level) return;
    uint16_t *p = c->origin + x * c->right + y * c->down;
    if (level >= 15) *p = to_565(colour);
    else blend(p, colour, level);
}

/* How much of the pixel is inside a circle around (0, 0), 0 to 15. Counts 4 x 4
 * points in it. */
static unsigned inside(int x, int y, int radius)
{
    unsigned n = 0;
    int r = radius * 8;
    for (int i = 1; i < 8; i += 2)
        for (int k = 1; k < 8; k += 2)
            n += (x * 8 + i) * (x * 8 + i) + (y * 8 + k) * (y * 8 + k) <= r * r;
    return n * 15 / 16;
}

void pf_fill_round(const pf_canvas *c, int x, int y, int w, int h, int radius, pf_colour colour)
{
    if (radius > w / 2) radius = w / 2;
    if (radius > h / 2) radius = h / 2;
    pf_fill(c, x, y + radius, w, h - 2 * radius, colour);
    pf_fill(c, x + radius, y, w - 2 * radius, radius, colour);
    pf_fill(c, x + radius, y + h - radius, w - 2 * radius, radius, colour);
    for (int i = 0; i < radius; i++)
        for (int k = 0; k < radius; k++) {
            unsigned level = inside(i, k, radius);
            dot(c, x + radius - 1 - i, y + radius - 1 - k, colour, level);
            dot(c, x + w - radius + i, y + radius - 1 - k, colour, level);
            dot(c, x + radius - 1 - i, y + h - radius + k, colour, level);
            dot(c, x + w - radius + i, y + h - radius + k, colour, level);
        }
}

void pf_stroke(const pf_canvas *c, float x0, float y0, float x1, float y1, float thick, pf_colour colour)
{
    float r = thick / 2, dx = x1 - x0, dy = y1 - y0, length = dx * dx + dy * dy;
    int left = (int)floorf(fminf(x0, x1) - r) - 1, right = (int)ceilf(fmaxf(x0, x1) + r) + 1;
    int top = (int)floorf(fminf(y0, y1) - r) - 1, bottom = (int)ceilf(fmaxf(y0, y1) + r) + 1;
    for (int y = top; y <= bottom; y++)
        for (int x = left; x <= right; x++) {
            float px = (float)x + 0.5f - x0, py = (float)y + 0.5f - y0;
            float t = length > 0 ? fminf(1, fmaxf(0, (px * dx + py * dy) / length)) : 0;
            float away = hypotf(px - t * dx, py - t * dy), level = r - away + 0.5f;
            if (level > 0) dot(c, x, y, colour, level >= 1 ? 15 : (unsigned)(level * 15));
        }
}

void pf_disc(const pf_canvas *c, float x, float y, float radius, pf_colour colour)
{
    pf_stroke(c, x, y, x, y, 2 * radius, colour);
}

/* ---- text ---- */

static const pf_font *font_of(pf_size size)
{
    static const pf_font *const fonts[] = { &pf_font_small, &pf_font_body, &pf_font_bold, &pf_font_title, &pf_font_digits };
    return fonts[size];
}

static const pf_glyph *find(const pf_font *f, uint32_t code)
{
    size_t low = 0, high = f->count;
    while (low < high) {
        size_t mid = (low + high) / 2;
        if (f->glyphs[mid].code < code) low = mid + 1;
        else high = mid;
    }
    return low < f->count && f->glyphs[low].code == code ? &f->glyphs[low] : NULL;
}

/* The next letter of UTF-8. Broken bytes count as one unknown letter each. */
static uint32_t next_code(const char *text, size_t n, size_t *at)
{
    const uint8_t *p = (const uint8_t *)text + *at;
    size_t len = pf_utf8_length(p, n - *at);
    if (len <= 1) {
        *at += 1;
        return len ? p[0] : 0xFFFD;
    }
    uint32_t code = p[0] & (0x7Fu >> len);
    for (size_t i = 1; i < len; i++) code = code << 6 | (p[i] & 0x3Fu);
    *at += len;
    return code;
}

/* Joiners and the marks that only change how an emoji looks take no room. */
static bool is_silent(uint32_t code)
{
    return code < 0x20 || (code >= 0x200B && code <= 0x200F) || (code >= 0xFE00 && code <= 0xFE0F);
}

static int box_width(const pf_font *f) { return f->ascent * 2 / 3; }

int pf_line_height(pf_size size) { return font_of(size)->line; }

int pf_text_width_n(pf_size size, const char *text, size_t n)
{
    const pf_font *f = font_of(size);
    int width = 0;
    for (size_t at = 0; at < n;) {
        uint32_t code = next_code(text, n, &at);
        if (is_silent(code)) continue;
        const pf_glyph *g = find(f, code);
        width += g ? g->advance : box_width(f);
    }
    return width;
}

int pf_text_width(pf_size size, const char *text) { return pf_text_width_n(size, text, strlen(text)); }

static void draw_glyph(const pf_canvas *c, const pf_font *f, const pf_glyph *g, int x, int y, pf_colour colour)
{
    const uint8_t *p = f->bits + g->offset;
    int total = (g->width * g->height + 1) / 2, px = 0, py = 0;
    for (int done = 0; done < total;) {
        int skip = *p ? 0 : p[1];
        if (skip) {
            p += 2;
            done += skip;
            px += 2 * skip;
            if (g->width) {
                py += px / g->width;
                px %= g->width;
            }
            continue;
        }
        unsigned two = *p++;
        done++;
        for (int i = 0; i < 2; i++) {
            if (py < g->height) dot(c, x + px, y + py, colour, i ? two & 15 : two >> 4);
            if (++px == g->width) { px = 0; py++; }
        }
    }
}

void pf_text_n(const pf_canvas *c, pf_size size, int x, int y, const char *text, size_t n, pf_colour colour)
{
    const pf_font *f = font_of(size);
    int base = y + f->ascent;
    for (size_t at = 0; at < n;) {
        uint32_t code = next_code(text, n, &at);
        if (is_silent(code)) continue;
        const pf_glyph *g = find(f, code);
        if (g) {
            draw_glyph(c, f, g, x + g->left, base + g->top, colour);
            x += g->advance;
            continue;
        }
        int w = box_width(f), h = f->ascent * 3 / 4, t = f->ascent / 14 + 1;
        pf_fill(c, x + 2, base - h, w - 4, t, colour);
        pf_fill(c, x + 2, base - t, w - 4, t, colour);
        pf_fill(c, x + 2, base - h, t, h, colour);
        pf_fill(c, x + w - 2 - t, base - h, t, h, colour);
        x += w;
    }
}

void pf_text(const pf_canvas *c, pf_size size, int x, int y, const char *text, pf_colour colour)
{
    pf_text_n(c, size, x, y, text, strlen(text), colour);
}

size_t pf_text_break(pf_size size, const char *text, int width, size_t *next)
{
    size_t n = strlen(text), fits = 0, space = 0;
    bool has_space = false;
    for (size_t at = 0; at < n;) {
        size_t before = at;
        uint32_t code = next_code(text, n, &at);
        if (code == '\n') {
            *next = at;
            return before;
        }
        if (code == ' ') {
            space = before;
            has_space = true;
        }
        if (pf_text_width_n(size, text, at) > width) {
            if (code == ' ') fits = before;
            size_t end = has_space ? space : fits ? fits : at;
            *next = has_space ? end + 1 : end;
            return end;
        }
        fits = at;
    }
    *next = n;
    return n;
}
