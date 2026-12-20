#include "pf_envelope.h"

#include <string.h>

#include "pf_json.h"

bool pf_taken_valid(const char *s)
{
    static const char shape[] = "dddd-dd-ddTdd:dd:ddZ";
    size_t n = strlen(s);
    if (n != 19 && n != 20) return false;
    for (size_t i = 0; i < n; i++) {
        bool digit = s[i] >= '0' && s[i] <= '9';
        if (shape[i] == 'd' ? !digit : s[i] != shape[i]) return false;
    }
#define TWO(i) ((s[i] - '0') * 10 + (s[(i) + 1] - '0'))
    static const uint8_t days[] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    int year = TWO(0) * 100 + TWO(2), month = TWO(5), day = TWO(8);
    if (year < 1800 || month < 1 || month > 12) return false;
    bool leap = (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
    int last = days[month - 1] + (month == 2 && leap);
    return day >= 1 && day <= last && TWO(11) <= 23 && TWO(14) <= 59 && TWO(17) <= 59;
#undef TWO
}

/* Browsers write "15:30:12.000Z". */
static void drop_fraction(char *s)
{
    if (strlen(s) < 21 || s[19] != '.') return;
    size_t end = 20;
    while (s[end] >= '0' && s[end] <= '9') end++;
    if (end > 20) memmove(s + 19, s + end, strlen(s + end) + 1);
}

pf_err pf_meta_parse(const void *json, size_t len, pf_photo_meta *out)
{
    pf_json j;
    char key[16];

    memset(out, 0, sizeof *out);
    pf_json_init_mem(&j, json, len);
    if (!pf_json_object_begin(&j)) return PF_ERR_BAD_FORMAT;
    while (pf_json_object_next(&j, key, sizeof key)) {
        bool text = pf_json_peek(&j) == PF_JSON_STRING;
        if (text && !strcmp(key, "caption")) {
            pf_json_string(&j, out->caption, sizeof out->caption, NULL);
        } else if (text && !strcmp(key, "sender")) {
            pf_json_string(&j, out->sender, sizeof out->sender, NULL);
        } else if (text && !strcmp(key, "takenAt")) {
            char t[40];
            bool cut;
            if (pf_json_string(&j, t, sizeof t, &cut) && !cut) {
                drop_fraction(t);
                if (pf_taken_valid(t)) strcpy(out->taken, t);  /* valid means 20 characters at most */
            }
        } else {
            pf_json_skip(&j);
        }
    }
    if (!pf_json_end(&j)) {
        memset(out, 0, sizeof *out);
        return PF_ERR_BAD_FORMAT;
    }
    return PF_OK;
}

pf_err pf_envelope_open(const uint8_t key[PF_KEY_SIZE], uint8_t *buf, size_t len, pf_envelope *out)
{
    memset(out, 0, sizeof *out);
    if (len < PF_ENVELOPE_OVERHEAD) return PF_ERR_TOO_SHORT;
    if (len > PF_ENVELOPE_MAX) return PF_ERR_TOO_LARGE;
    if (buf[0] != 0x01) return PF_ERR_BAD_VERSION;

    uint8_t *text = buf + 1 + PF_IV_SIZE;
    size_t text_len = len - PF_ENVELOPE_OVERHEAD;
    pf_err err = pf_aes256gcm_open(key, buf + 1, buf, 1, text, text_len, text + text_len);
    if (err) return err;

    err = PF_ERR_BAD_FORMAT;
    if (text_len >= 4) {
        uint32_t json_len = (uint32_t)text[0] << 24 | (uint32_t)text[1] << 16 |
                            (uint32_t)text[2] << 8 | text[3];
        /* At least one byte of photo has to follow. */
        if (json_len < text_len - 4) err = pf_meta_parse(text + 4, json_len, &out->meta);
        if (!err) {
            out->jpeg = text + 4 + json_len;
            out->jpeg_len = text_len - 4 - json_len;
        }
    }
    if (err) pf_wipe(text, text_len);
    return err;
}

/* ---- base64url ---- */

static const char ALPHABET[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";

size_t pf_base64url_encode(const uint8_t *in, size_t n, char *out, size_t cap)
{
    size_t need = n / 3 * 4 + (n % 3 ? n % 3 + 1 : 0), o = 0;
    if (cap < need + 1) return 0;
    for (size_t i = 0; i < n; i += 3) {
        uint32_t v = (uint32_t)in[i] << 16;
        if (i + 1 < n) v |= (uint32_t)in[i + 1] << 8;
        if (i + 2 < n) v |= in[i + 2];
        size_t chars = n - i >= 3 ? 4 : n - i + 1;
        for (size_t c = 0; c < chars; c++) out[o++] = ALPHABET[v >> (18 - 6 * c) & 63];
    }
    out[o] = '\0';
    return o;
}

pf_err pf_base64url_decode(const char *in, size_t n, uint8_t *out, size_t cap, size_t *out_len)
{
    uint32_t bits = 0;
    int have = 0;
    size_t o = 0;
    *out_len = 0;
    if (n % 4 == 1) return PF_ERR_BAD_FORMAT;
    for (size_t i = 0; i < n; i++) {
        const char *p = in[i] ? strchr(ALPHABET, in[i]) : NULL;
        if (!p) return PF_ERR_BAD_FORMAT;
        bits = bits << 6 | (uint32_t)(p - ALPHABET);
        have += 6;
        if (have >= 8) {
            have -= 8;
            if (o == cap) return PF_ERR_TOO_LARGE;
            out[o++] = (uint8_t)(bits >> have);
            bits &= (1u << have) - 1;
        }
    }
    if (bits) return PF_ERR_BAD_FORMAT;  /* left over bits must be zero, so each value has one spelling */
    *out_len = o;
    return PF_OK;
}
