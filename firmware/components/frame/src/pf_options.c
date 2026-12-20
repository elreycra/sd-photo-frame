#include "pf_options.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pf_clock.h"
#include "pf_envelope.h"

/* ---- one JSON text per key ---- */

typedef struct { char *out; size_t cap, n; } text_out;

static pf_err to_text(void *ctx, const void *buf, size_t n)
{
    text_out *t = ctx;
    if (n >= t->cap - t->n) return PF_ERR_TOO_LARGE;
    memcpy(t->out + t->n, buf, n);
    t->out[t->n += n] = '\0';
    return PF_OK;
}

#define TEXT_MAX 2048

/* ---- settings ---- */

void pf_options_default(pf_options *o)
{
    *o = (pf_options){
        .name = "Photo frame", .hangs = PF_LANDSCAPE, .seconds = 30,
        .on = 7 * 60, .off = 22 * 60, .zone = "UTC", .brightness = 80,
    };
}

static bool read_between(pf_json *j, int64_t low, int64_t high, int64_t *out)
{
    return pf_json_int(j, out) && *out >= low && *out <= high;
}

static bool read_time(pf_json *j, int *out)
{
    char text[8];
    bool cut;
    return pf_json_string(j, text, sizeof text, &cut) && !cut && (*out = pf_minutes(text)) >= 0;
}

static bool read_part(pf_json *j, pf_options *o, bool slideshow)
{
    char key[16], word[16];
    int64_t v;
    bool cut;
    if (!pf_json_object_begin(j)) return false;
    while (pf_json_object_next(j, key, sizeof key)) {
        if (slideshow && !strcmp(key, "seconds")) {
            if (!read_between(j, 5, 86400, &v)) return false;
            o->seconds = (uint32_t)v;
        } else if (slideshow && !strcmp(key, "order")) {
            if (!pf_json_string(j, word, sizeof word, &cut) || cut) return false;
            o->in_order = !strcmp(word, "in_order");
            if (!o->in_order && strcmp(word, "shuffled")) return false;
        } else if (!slideshow && !strcmp(key, "enabled")) {
            if (!pf_json_bool(j, &o->schedule)) return false;
        } else if (!slideshow && !strcmp(key, "on")) {
            if (!read_time(j, &o->on)) return false;
        } else if (!slideshow && !strcmp(key, "off")) {
            if (!read_time(j, &o->off)) return false;
        } else if (!pf_json_skip(j)) {
            return false;
        }
    }
    return !j->failed;
}

static bool read_options(pf_json *j, pf_options *o)
{
    char key[16], word[16];
    int64_t v;
    bool cut = false;
    if (!pf_json_object_begin(j)) return false;
    while (pf_json_object_next(j, key, sizeof key)) {
        bool ok = true;
        if (!strcmp(key, "name")) {
            ok = pf_json_string(j, o->name, sizeof o->name, &cut) && !cut && o->name[0];
        } else if (!strcmp(key, "hangs")) {
            ok = pf_json_string(j, word, sizeof word, &cut) && !cut && pf_hangs_parse(word, &o->hangs);
        } else if (!strcmp(key, "timeZone")) {
            ok = pf_json_string(j, o->zone, sizeof o->zone, &cut) && !cut && pf_zone_rule(o->zone);
        } else if (!strcmp(key, "brightness")) {
            ok = read_between(j, 1, 100, &v);
            if (ok) o->brightness = (int)v;
        } else if (!strcmp(key, "slideshow") || !strcmp(key, "schedule")) {
            ok = read_part(j, o, key[1] == 'l');
        } else {
            ok = pf_json_skip(j);
        }
        if (!ok) return false;
    }
    return pf_json_end(j);
}

pf_err pf_options_change(pf_options *o, const void *json, size_t n)
{
    pf_options new = *o;
    pf_json j;
    pf_json_init_mem(&j, json, n);
    if (!read_options(&j, &new)) return PF_ERR_BAD_FORMAT;
    *o = new;
    return PF_OK;
}

static void write_time(pf_json_writer *w, int minutes)
{
    char text[24];
    snprintf(text, sizeof text, "\"%02d:%02d\"", minutes / 60, minutes % 60);
    pf_jw_raw(w, text);
}

void pf_options_write(pf_json_writer *w, const pf_options *o)
{
    pf_jw_raw(w, "{\"name\":");
    pf_jw_string(w, o->name);
    pf_jw_raw(w, ",\"hangs\":");
    pf_jw_string(w, pf_hangs_name(o->hangs));
    pf_jw_raw(w, ",\"slideshow\":{\"seconds\":");
    pf_jw_int(w, o->seconds);
    pf_jw_raw(w, ",\"order\":");
    pf_jw_string(w, o->in_order ? "in_order" : "shuffled");
    pf_jw_raw(w, "},\"schedule\":{\"enabled\":");
    pf_jw_raw(w, o->schedule ? "true" : "false");
    pf_jw_raw(w, ",\"on\":");
    write_time(w, o->on);
    pf_jw_raw(w, ",\"off\":");
    write_time(w, o->off);
    pf_jw_raw(w, "},\"timeZone\":");
    pf_jw_string(w, o->zone);
    pf_jw_raw(w, ",\"brightness\":");
    pf_jw_int(w, o->brightness);
    pf_jw_raw(w, "}");
}

void pf_options_load(const pf_store *store, pf_options *o)
{
    char text[TEXT_MAX];
    pf_options_default(o);
    if (!store->get(store->ctx, "settings", text, sizeof text)) pf_options_change(o, text, strlen(text));
    /* The way it hangs has a key of its own, see pf_slideshow_hang(). */
    pf_settings_load_hangs(store, &o->hangs);
}

pf_err pf_options_save(const pf_store *store, const pf_options *o)
{
    char text[TEXT_MAX];
    text_out t = { text, sizeof text, 0 };
    pf_json_writer w;
    pf_jw_init(&w, to_text, &t);
    pf_options_write(&w, o);
    pf_err err = pf_jw_flush(&w);
    return err ? err : store->set(store->ctx, "settings", text);
}

/* ---- phones ---- */

static pf_err hash_of(const char *text, uint8_t out[PF_SHA256_SIZE])
{
    pf_sha256 *s = pf_sha256_new();
    if (!s) return PF_ERR_NO_MEMORY;
    pf_err err = pf_sha256_update(s, text, strlen(text));
    if (!err) err = pf_sha256_finish(s, out);
    pf_sha256_free(s);
    return err;
}

static void to_hex(const uint8_t *in, size_t n, char *out)
{
    static const char digits[] = "0123456789abcdef";
    for (size_t i = 0; i < n; i++) {
        out[2 * i] = digits[in[i] >> 4];
        out[2 * i + 1] = digits[in[i] & 15];
    }
    out[2 * n] = '\0';
}

pf_err pf_hash_text(const char *text, char out[PF_HASH_TEXT])
{
    uint8_t hash[PF_SHA256_SIZE];
    pf_err err = hash_of(text, hash);
    if (!err) to_hex(hash, sizeof hash, out);
    return err;
}

static int hex_value(char c)
{
    return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
}

void pf_phones_load(const pf_store *store, pf_phones *p)
{
    char text[TEXT_MAX];
    memset(p, 0, sizeof *p);
    if (store->get(store->ctx, "phones", text, sizeof text)) return;
    for (const char *s = text; p->count < PF_PHONES_MAX; p->count++)
        for (int i = 0; i < PF_SHA256_SIZE; i++, s += 2) {
            int a = hex_value(s[0]), b = a < 0 ? -1 : hex_value(s[1]);
            if (b < 0) return;
            p->hash[p->count][i] = (uint8_t)(a << 4 | b);
        }
}

pf_err pf_phones_save(const pf_store *store, const pf_phones *p)
{
    char text[TEXT_MAX] = "";
    for (int i = 0; i < p->count; i++) to_hex(p->hash[i], PF_SHA256_SIZE, text + i * 2 * PF_SHA256_SIZE);
    return store->set(store->ctx, "phones", text);
}

pf_err pf_phones_add(pf_phones *p, const char *token)
{
    uint8_t hash[PF_SHA256_SIZE];
    pf_err err = hash_of(token, hash);
    if (err) return err;
    if (p->count == PF_PHONES_MAX) memmove(p->hash[0], p->hash[1], (size_t)--p->count * sizeof hash);
    memcpy(p->hash[p->count++], hash, sizeof hash);
    return PF_OK;
}

bool pf_same(const void *a, const void *b, size_t n)
{
    const volatile uint8_t *x = a, *y = b;
    uint8_t differs = 0;
    for (size_t i = 0; i < n; i++) differs |= x[i] ^ y[i];
    return !differs;
}

bool pf_phones_know(const pf_phones *p, const char *token)
{
    uint8_t hash[PF_SHA256_SIZE];
    bool known = false;
    if (!token[0] || hash_of(token, hash)) return false;
    for (int i = 0; i < p->count; i++) known |= pf_same(p->hash[i], hash, sizeof hash);
    return known;
}

void pf_token_text(const uint8_t random[32], char out[PF_TOKEN_TEXT])
{
    pf_base64url_encode(random, 32, out, PF_TOKEN_TEXT);
}

/* ---- Wi-Fi and mailbox, as one small object each, so that a power cut never
 * leaves an old password with a new name ---- */

typedef struct { const char *key; char *text; size_t cap; } field;

static pf_err load_fields(const pf_store *store, const char *key, const field *fields, size_t n)
{
    char *text = malloc(TEXT_MAX), name[16];
    pf_json j;
    if (!text) return PF_ERR_NO_MEMORY;
    for (size_t i = 0; i < n; i++) fields[i].text[0] = '\0';
    pf_err err = store->get(store->ctx, key, text, TEXT_MAX);
    if (!err && !text[0]) err = PF_ERR_NOT_FOUND;
    if (!err) {
        pf_json_init_mem(&j, text, strlen(text));
        bool ok = pf_json_object_begin(&j);
        while (ok && pf_json_object_next(&j, name, sizeof name)) {
            size_t i = 0;
            while (i < n && strcmp(name, fields[i].key)) i++;
            ok = i < n ? pf_json_string(&j, fields[i].text, fields[i].cap, NULL) : pf_json_skip(&j);
        }
        if (!pf_json_end(&j)) {
            for (size_t i = 0; i < n; i++) fields[i].text[0] = '\0';
            err = PF_ERR_BAD_FORMAT;
        }
        pf_wipe(text, TEXT_MAX);
        pf_wipe(&j, sizeof j);
    }
    free(text);
    return err;
}

static pf_err save_fields(const pf_store *store, const char *key, const field *fields, size_t n)
{
    char *text = malloc(TEXT_MAX);
    if (!text) return PF_ERR_NO_MEMORY;
    text_out t = { text, TEXT_MAX, 0 };
    pf_json_writer w;
    pf_jw_init(&w, to_text, &t);
    for (size_t i = 0; i < n; i++) {
        pf_jw_raw(&w, i ? ",\"" : "{\"");
        pf_jw_raw(&w, fields[i].key);
        pf_jw_raw(&w, "\":");
        pf_jw_string(&w, fields[i].text);
    }
    pf_jw_raw(&w, "}");
    pf_err err = pf_jw_flush(&w);
    if (!err) err = store->set(store->ctx, key, text);
    pf_wipe(text, TEXT_MAX);
    pf_wipe(&w, sizeof w);
    free(text);
    return err;
}

/* The name of a Wi-Fi can be any 32 bytes, not only text, so it is kept as base64url. */
#define NAME_TEXT 48
#define WIFI_FIELDS(n, w) { { "name", n, sizeof n }, { "password", (w)->password, sizeof (w)->password } }

pf_err pf_wifi_load(const pf_store *store, pf_wifi_login *w)
{
    char name[NAME_TEXT];
    size_t len = 0;
    const field f[] = WIFI_FIELDS(name, w);
    memset(w, 0, sizeof *w);
    pf_err err = load_fields(store, "wifi", f, 2);
    if (!err) err = pf_base64url_decode(name, strlen(name), (uint8_t *)w->name, sizeof w->name - 1, &len);
    return err ? err : w->name[0] ? PF_OK : PF_ERR_NOT_FOUND;
}

pf_err pf_wifi_save(const pf_store *store, const pf_wifi_login *w)
{
    pf_wifi_login copy = *w;
    char name[NAME_TEXT];
    if (!pf_base64url_encode((const uint8_t *)w->name, strlen(w->name), name, sizeof name)) return PF_ERR_BAD_ARG;
    const field f[] = WIFI_FIELDS(name, &copy);
    pf_err err = save_fields(store, "wifi", f, 2);
    pf_wipe(&copy, sizeof copy);
    return err;
}

#define MAILBOX_FIELDS(m) { { "url", (m)->url, sizeof (m)->url }, { "password", (m)->password, sizeof (m)->password }, \
    { "box", (m)->box, sizeof (m)->box }, { "sender", (m)->sender, sizeof (m)->sender }, \
    { "frame", (m)->frame, sizeof (m)->frame }, { "key", (m)->key, sizeof (m)->key }, \
    { "old", (m)->old_key, sizeof (m)->old_key } }

pf_err pf_mailbox_load(const pf_store *store, const char *which, pf_mailbox_login *m)
{
    memset(m, 0, sizeof *m);
    const field f[] = MAILBOX_FIELDS(m);
    pf_err err = load_fields(store, which, f, 7);
    return err ? err : m->url[0] ? PF_OK : PF_ERR_NOT_FOUND;
}

pf_err pf_mailbox_save(const pf_store *store, const char *which, const pf_mailbox_login *m)
{
    if (!m->url[0]) return store->set(store->ctx, which, "");
    pf_mailbox_login copy = *m;
    const field f[] = MAILBOX_FIELDS(&copy);
    pf_err err = save_fields(store, which, f, 7);
    pf_wipe(&copy, sizeof copy);
    return err;
}
