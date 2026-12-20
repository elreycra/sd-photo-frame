#include "pf_json.h"

#include <stdio.h>
#include <string.h>

void pf_json_init(pf_json *j, pf_json_read_fn read, void *ctx)
{
    memset(j, 0, sizeof *j);
    j->read = read;
    j->ctx = ctx;
}

void pf_json_init_mem(pf_json *j, const void *data, size_t n)
{
    memset(j, 0, sizeof *j);
    j->mem = data;
    j->mem_left = n;
}

/* ---- bytes ---- */

static int peek_byte(pf_json *j)
{
    if (j->pos < j->len) return j->buf[j->pos];
    if (j->io_failed) return -1;
    j->pos = j->len = 0;
    if (j->read) {
        int got = j->read(j->ctx, j->buf, sizeof j->buf);
        if (got < 0) j->io_failed = j->failed = true;
        if (got <= 0) return -1;
        j->len = (size_t)got;
    } else {
        size_t n = j->mem_left < sizeof j->buf ? j->mem_left : sizeof j->buf;
        if (n == 0) return -1;
        memcpy(j->buf, j->mem, n);
        j->mem += n;
        j->mem_left -= n;
        j->len = n;
    }
    return j->buf[0];
}

static int next_byte(pf_json *j)
{
    int c = peek_byte(j);
    if (c >= 0) j->pos++;
    return c;
}

static bool fail(pf_json *j)
{
    j->failed = true;
    return false;
}

static int peek_token(pf_json *j)
{
    for (;;) {
        int c = peek_byte(j);
        if (c != ' ' && c != '\t' && c != '\n' && c != '\r') return c;
        j->pos++;
    }
}

static bool expect(pf_json *j, char want)
{
    if (j->failed) return false;
    if (peek_token(j) != want) return fail(j);
    j->pos++;
    return true;
}

static bool expect_word(pf_json *j, const char *word)
{
    for (; *word; word++)
        if (next_byte(j) != *word) return fail(j);
    return true;
}

/* ---- structure ---- */

static bool open_level(pf_json *j, char bracket)
{
    if (!expect(j, bracket)) return false;
    if (j->depth >= PF_JSON_DEPTH) return fail(j);
    j->depth++;
    j->not_first &= ~(1u << j->depth);
    return true;
}

/* true if another item follows, false at the closing bracket. */
static bool next_item(pf_json *j, char closing)
{
    if (j->failed || j->depth == 0) return fail(j);
    uint32_t bit = 1u << j->depth;
    int c = peek_token(j);
    if (c == closing) {
        j->pos++;
        j->depth--;
        return false;
    }
    if (j->not_first & bit) {
        if (c != ',') return fail(j);
        j->pos++;
    }
    j->not_first |= bit;
    return true;
}

bool pf_json_object_begin(pf_json *j) { return open_level(j, '{'); }
bool pf_json_array_begin(pf_json *j) { return open_level(j, '['); }
bool pf_json_array_next(pf_json *j) { return next_item(j, ']'); }

bool pf_json_object_next(pf_json *j, char *key, size_t cap)
{
    return next_item(j, '}') && pf_json_string(j, key, cap, NULL) && expect(j, ':');
}

pf_json_type pf_json_peek(pf_json *j)
{
    if (j->failed) return PF_JSON_NONE;
    int c = peek_token(j);
    switch (c) {
    case '{': return PF_JSON_OBJECT;
    case '[': return PF_JSON_ARRAY;
    case '"': return PF_JSON_STRING;
    case 't': case 'f': return PF_JSON_BOOL;
    case 'n': return PF_JSON_NULL;
    default: return (c == '-' || (c >= '0' && c <= '9')) ? PF_JSON_NUMBER : PF_JSON_NONE;
    }
}

/* ---- text ---- */

size_t pf_utf8_length(const uint8_t *p, size_t n)
{
    if (n == 0) return 0;
    uint8_t c = p[0];
    if (c < 0x80) return 1;
    size_t len;
    uint8_t low = 0x80, high = 0xBF;  /* allowed range of the second byte */
    if (c >= 0xC2 && c <= 0xDF) len = 2;
    else if (c >= 0xE0 && c <= 0xEF) {
        len = 3;
        if (c == 0xE0) low = 0xA0;   /* shorter form exists */
        if (c == 0xED) high = 0x9F;  /* surrogates */
    } else if (c >= 0xF0 && c <= 0xF4) {
        len = 4;
        if (c == 0xF0) low = 0x90;
        if (c == 0xF4) high = 0x8F;  /* above U+10FFFF */
    } else return 0;
    if (n < len || p[1] < low || p[1] > high) return 0;
    for (size_t i = 2; i < len; i++)
        if ((p[i] & 0xC0) != 0x80) return 0;
    return len;
}

static size_t encode_utf8(uint32_t cp, uint8_t out[4])
{
    if (cp < 0x80) { out[0] = (uint8_t)cp; return 1; }
    if (cp < 0x800) {
        out[0] = (uint8_t)(0xC0 | cp >> 6);
        out[1] = (uint8_t)(0x80 | (cp & 0x3F));
        return 2;
    }
    if (cp < 0x10000) {
        out[0] = (uint8_t)(0xE0 | cp >> 12);
        out[1] = (uint8_t)(0x80 | (cp >> 6 & 0x3F));
        out[2] = (uint8_t)(0x80 | (cp & 0x3F));
        return 3;
    }
    out[0] = (uint8_t)(0xF0 | cp >> 18);
    out[1] = (uint8_t)(0x80 | (cp >> 12 & 0x3F));
    out[2] = (uint8_t)(0x80 | (cp >> 6 & 0x3F));
    out[3] = (uint8_t)(0x80 | (cp & 0x3F));
    return 4;
}

static bool read_hex4(pf_json *j, uint32_t *out)
{
    uint32_t v = 0;
    for (int i = 0; i < 4; i++) {
        int c = next_byte(j);
        if (c >= '0' && c <= '9') c -= '0';
        else if (c >= 'a' && c <= 'f') c -= 'a' - 10;
        else if (c >= 'A' && c <= 'F') c -= 'A' - 10;
        else return fail(j);
        v = v << 4 | (uint32_t)c;
    }
    *out = v;
    return true;
}

bool pf_json_string(pf_json *j, char *out, size_t cap, bool *cut)
{
    const uint32_t REPLACEMENT = 0xFFFD;
    size_t used = 0;
    bool full = false;
    uint32_t high = 0;  /* first half of a surrogate pair, waiting for the second */

    if (cut) *cut = false;
    if (cap) out[0] = '\0';
    if (!expect(j, '"')) return false;

    for (;;) {
        uint8_t ch[8];
        size_t n = 0;
        int c = next_byte(j);
        if (c < 0x20) return fail(j);  /* end of data, or a bare control character */
        bool escaped_unit = false;
        uint32_t unit = 0;

        if (c == '\\') {
            c = next_byte(j);
            switch (c) {
            case '"': case '\\': case '/': unit = (uint32_t)c; break;
            case 'b': unit = '\b'; break;
            case 'f': unit = '\f'; break;
            case 'n': unit = '\n'; break;
            case 'r': unit = '\r'; break;
            case 't': unit = '\t'; break;
            case 'u':
                if (!read_hex4(j, &unit)) return false;
                escaped_unit = true;
                break;
            default: return fail(j);
            }
        }

        bool is_low = escaped_unit && unit >= 0xDC00 && unit <= 0xDFFF;
        if (high) {
            if (is_low) {
                n = encode_utf8(0x10000 + ((high - 0xD800) << 10) + (unit - 0xDC00), ch);
                high = 0;
                goto append;
            }
            n = encode_utf8(REPLACEMENT, ch);  /* half a pair on its own */
            high = 0;
        }
        if (c == '"' && !unit) {
            if (n && !full && used + n < cap) { memcpy(out + used, ch, n); used += n; }
            break;
        }
        if (escaped_unit && unit >= 0xD800 && unit <= 0xDBFF) {
            high = unit;
        } else if (is_low || (escaped_unit && unit == 0)) {
            n += encode_utf8(REPLACEMENT, ch + n);
        } else if (escaped_unit || unit) {
            n += encode_utf8(unit, ch + n);
        } else {
            uint8_t raw[4] = { (uint8_t)c };
            size_t want = c < 0x80 ? 1 : c < 0xE0 ? 2 : c < 0xF0 ? 3 : 4;
            for (size_t i = 1; i < want; i++) {
                int more = next_byte(j);
                if (more < 0) return fail(j);
                raw[i] = (uint8_t)more;
            }
            if (pf_utf8_length(raw, want) != want) return fail(j);
            memcpy(ch + n, raw, want);
            n += want;
        }
append:
        if (n == 0 || full) continue;
        if (used + n < cap) {
            memcpy(out + used, ch, n);
            used += n;
        } else {
            full = true;
        }
    }
    if (cap) out[used] = '\0';
    if (cut) *cut = full;
    return true;
}

/* ---- other values ---- */

static bool read_number(pf_json *j, int64_t *out, bool *whole)
{
    uint64_t v = 0;
    bool negative = false, fits = true;
    int digits = 0;

    *whole = true;
    if (j->failed) return false;
    if (peek_token(j) == '-') { negative = true; j->pos++; }
    if (peek_byte(j) == '0') {
        j->pos++;
        digits = 1;
        int c = peek_byte(j);
        if (c >= '0' && c <= '9') return fail(j);
    } else {
        for (int c; (c = peek_byte(j)) >= '0' && c <= '9'; j->pos++, digits++) {
            if (v > (uint64_t)INT64_MAX / 10) fits = false;
            else v = v * 10 + (uint64_t)(c - '0');
            if (v > (uint64_t)INT64_MAX) fits = false;
        }
    }
    if (!digits) return fail(j);
    if (peek_byte(j) == '.') {
        *whole = false;
        j->pos++;
        int n = 0;
        for (int c; (c = peek_byte(j)) >= '0' && c <= '9'; j->pos++) n++;
        if (!n) return fail(j);
    }
    if (peek_byte(j) == 'e' || peek_byte(j) == 'E') {
        *whole = false;
        j->pos++;
        if (peek_byte(j) == '+' || peek_byte(j) == '-') j->pos++;
        int n = 0;
        for (int c; (c = peek_byte(j)) >= '0' && c <= '9'; j->pos++) n++;
        if (!n) return fail(j);
    }
    if (!fits) *whole = false;
    *out = negative ? -(int64_t)v : (int64_t)v;
    return !j->failed;
}

bool pf_json_int(pf_json *j, int64_t *out)
{
    int64_t v;
    bool whole;
    if (!read_number(j, &v, &whole)) return false;
    if (!whole) return fail(j);
    *out = v;
    return true;
}

bool pf_json_bool(pf_json *j, bool *out)
{
    if (j->failed) return false;
    bool value = peek_token(j) == 't';
    if (!expect_word(j, value ? "true" : "false")) return false;
    *out = value;
    return true;
}

bool pf_json_skip(pf_json *j)
{
    char small[8];
    int64_t number;
    bool b;
    switch (pf_json_peek(j)) {
    case PF_JSON_STRING: return pf_json_string(j, small, sizeof small, NULL);
    case PF_JSON_NUMBER: return read_number(j, &number, &b);
    case PF_JSON_BOOL: return pf_json_bool(j, &b);
    case PF_JSON_NULL: return expect_word(j, "null");
    /* These call back into this function, at most PF_JSON_DEPTH deep. */
    case PF_JSON_OBJECT:
        if (!pf_json_object_begin(j)) return false;
        while (pf_json_object_next(j, small, sizeof small))
            if (!pf_json_skip(j)) return false;
        return !j->failed;
    case PF_JSON_ARRAY:
        if (!pf_json_array_begin(j)) return false;
        while (pf_json_array_next(j))
            if (!pf_json_skip(j)) return false;
        return !j->failed;
    case PF_JSON_NONE: break;
    }
    return fail(j);
}

bool pf_json_end(pf_json *j)
{
    if (j->failed || j->depth != 0) return false;
    return peek_token(j) < 0 && !j->io_failed;
}

/* ---- writer ---- */

void pf_jw_init(pf_json_writer *w, pf_err (*write)(void *, const void *, size_t), void *ctx)
{
    w->write = write;
    w->ctx = ctx;
    w->len = 0;
    w->err = PF_OK;
}

pf_err pf_jw_flush(pf_json_writer *w)
{
    if (!w->err && w->len) w->err = w->write(w->ctx, w->buf, w->len);
    w->len = 0;
    return w->err;
}

static void put(pf_json_writer *w, const void *data, size_t n)
{
    const char *p = data;
    while (n && !w->err) {
        size_t room = sizeof w->buf - w->len;
        size_t part = n < room ? n : room;
        memcpy(w->buf + w->len, p, part);
        w->len += part;
        p += part;
        n -= part;
        if (w->len == sizeof w->buf) pf_jw_flush(w);
    }
}

void pf_jw_raw(pf_json_writer *w, const char *text) { put(w, text, strlen(text)); }

void pf_jw_int(pf_json_writer *w, int64_t value)
{
    char text[24];
    put(w, text, (size_t)snprintf(text, sizeof text, "%lld", (long long)value));
}

void pf_jw_string(pf_json_writer *w, const char *text)
{
    const uint8_t *p = (const uint8_t *)text;
    size_t left = strlen(text);
    put(w, "\"", 1);
    while (left) {
        size_t n = pf_utf8_length(p, left);
        if (n == 0) {
            put(w, "\xEF\xBF\xBD", 3);  /* not valid UTF-8: U+FFFD, so the file stays readable */
            n = 1;
        } else if (*p == '"' || *p == '\\') {
            put(w, "\\", 1);
            put(w, p, 1);
        } else if (*p < 0x20) {
            char esc[8];
            put(w, esc, (size_t)snprintf(esc, sizeof esc, "\\u%04x", (unsigned)*p));
        } else {
            put(w, p, n);
        }
        p += n;
        left -= n;
    }
    put(w, "\"", 1);
}
