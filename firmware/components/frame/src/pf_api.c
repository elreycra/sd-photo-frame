/* The calls of docs/home-api.md. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pf_clock.h"
#include "pf_decode.h"
#include "pf_envelope.h"
#include "pf_inner.h"

#define JSON "application/json; charset=utf-8"
#define PIECE 16384
#define JSON_BODY_MAX 8192
/* A new code after every 5 wrong tries does not stop anybody who keeps guessing:
 * each guess is as good as the one before. So after this many codes in a row
 * joining stops until someone touches "Add a phone". That makes 30 guesses, a
 * chance of 1 in 33,000. */
#define WRONG_TRIES 5
#define WRONG_ROUNDS 6

pf_err pf_buffer_write(void *ctx, const void *data, size_t n)
{
    pf_buffer *b = ctx;
    if (b->cap - b->n < n) {
        size_t cap = (b->n + n) * 3 / 2 + 512;
        char *more = realloc(b->data, cap);
        if (!more) return PF_ERR_NO_MEMORY;
        b->data = more;
        b->cap = cap;
    }
    memcpy(b->data + b->n, data, n);
    b->n += n;
    return PF_OK;
}

static void fail(pf_request *r, int status, const char *code, const char *message)
{
    char text[200];
    int n = snprintf(text, sizeof text, "{\"error\":{\"code\":\"%s\",\"message\":\"%s\"}}", code, message);
    pf_answer(r, status, JSON, text, (size_t)n);
}

static void fail_with(pf_request *r, pf_err err)
{
    switch (err) {
    case PF_ERR_CARD_FULL: fail(r, 507, "card_full", "not enough space on the card"); break;
    case PF_ERR_NOT_SHOWABLE: fail(r, 422, "not_showable", "the frame cannot show this picture"); break;
    case PF_ERR_TOO_LARGE: fail(r, 413, "too_large", "too large"); break;
    case PF_ERR_NOT_FOUND: fail(r, 404, "not_found", "no such photo"); break;
    case PF_ERR_BAD_ARG: case PF_ERR_BAD_FORMAT: case PF_ERR_INCOMPLETE: fail(r, 400, "bad_request", pf_err_name(err)); break;
    default: fail(r, 500, "internal", pf_err_name(err)); break;
    }
}

static void no_card(pf_request *r) { fail(r, 503, "card_missing", "there is no usable card in the frame"); }

typedef struct { pf_buffer b; pf_json_writer w; } answer;

static void answer_start(answer *a)
{
    a->b = (pf_buffer){ 0 };
    pf_jw_init(&a->w, pf_buffer_write, &a->b);
}

static void answer_send(answer *a, pf_request *r, int status)
{
    if (pf_jw_flush(&a->w)) fail(r, 500, "internal", "no memory");
    else pf_answer(r, status, JSON, a->b.data, a->b.n);
    free(a->b.data);
}

static void member(pf_json_writer *w, const char *before, const char *text)
{
    pf_jw_raw(w, before);
    pf_jw_string(w, text);
}

static void count(pf_json_writer *w, const char *before, int64_t value)
{
    pf_jw_raw(w, before);
    pf_jw_int(w, value);
}

/* The body as text. NULL if it was answered or lost already. Free it. */
static char *read_json(pf_request *r, size_t *n)
{
    if (r->left > JSON_BODY_MAX) {
        fail(r, 413, "too_large", "too much JSON");
        return NULL;
    }
    char *text = malloc(r->left + 3);
    if (!text) {
        fail(r, 500, "internal", "no memory");
        return NULL;
    }
    size_t got = 0;
    for (long part; r->left; got += (size_t)part)
        if ((part = pf_request_read(r, text + got, r->left)) <= 0) {
            free(text);
            return NULL;
        }
    if (!got) {
        memcpy(text, "{}", 2);
        got = 2;
    }
    text[got] = '\0';
    *n = got;
    return text;
}

/* Reads up to three texts from an object. Others are skipped. false if it is not
 * an object or one of them is not a text or too long. A number is taken as text. */
typedef struct { const char *key; char *out; size_t cap; } want;

static bool read_texts(const char *json, size_t n, const want *wants, int count_)
{
    pf_json j;
    char key[16];
    bool cut;
    pf_json_init_mem(&j, json, n);
    if (!pf_json_object_begin(&j)) return false;
    while (pf_json_object_next(&j, key, sizeof key)) {
        int i = 0;
        while (i < count_ && strcmp(key, wants[i].key)) i++;
        bool ok;
        if (i == count_) ok = pf_json_skip(&j);
        else ok = pf_json_string(&j, wants[i].out, wants[i].cap, &cut) && !cut;
        if (!ok) return false;
    }
    return pf_json_end(&j);
}

/* ---- joining ---- */

static void pair(pf_frame *f, pf_request *r)
{
    char code[16] = "", right[sizeof code] = "", device[65] = "", token[PF_TOKEN_TEXT];
    const want wants[] = { { "code", code, sizeof code }, { "device", device, sizeof device } };
    size_t n;
    char *json = read_json(r, &n);
    if (!json) return;
    read_texts(json, n, wants, 2);
    free(json);

    pthread_mutex_lock(&f->lock);
    /* Only while the digits can be seen, or could a moment ago. Otherwise
     * anybody on the Wi-Fi could try all of them at night. */
    bool open = !f->pair_shut && (f->code_on_screen || (f->code_seen && pf_ms() - f->code_seen < 120000));
    strcpy(right, f->code);
    if (!open || !pf_same(code, right, sizeof right)) {
        bool changed = open && ++f->wrong_codes >= WRONG_TRIES;
        if (changed) {
            pf_new_code(f);
            f->pair_shut = ++f->wrong_rounds >= WRONG_ROUNDS;
        }
        bool shut = changed && f->pair_shut;
        pthread_mutex_unlock(&f->lock);
        if (shut) pf_tell(f, NEWS_PAIR_SHUT);
        else pf_sign_give(&f->wake);
        if (changed) fail(r, 403, "code_changed", "the code on the frame has changed");
        else fail(r, 403, "wrong_code", "that is not the code on the frame");
        return;
    }
    f->wrong_codes = f->wrong_rounds = 0;
    pf_phones phones = f->phones;
    pf_new_token(f, token);
    pf_err err = pf_phones_add(&phones, token);
    if (!err) err = pf_phones_save(f->port->store, &phones);
    if (!err) {
        f->phones = phones;
        strcpy(f->phone, device);
    }
    answer a;
    answer_start(&a);
    member(&a.w, "{\"token\":", token);
    member(&a.w, ",\"frame\":{\"id\":", f->id);
    member(&a.w, ",\"name\":", f->options.name);
    pf_jw_raw(&a.w, "}}");
    pthread_mutex_unlock(&f->lock);
    if (err) {
        free(a.b.data);
        fail_with(r, err);
        return;
    }
    pf_tell(f, NEWS_PHONE);
    answer_send(&a, r, 200);
}

static bool is_known(pf_frame *f, const pf_request *r)
{
    pthread_mutex_lock(&f->lock);
    bool known = pf_phones_know(&f->phones, r->token);
    pthread_mutex_unlock(&f->lock);
    return known;
}

static void reset_invite(pf_frame *f, pf_request *r)
{
    /* The mailbox first: if it cannot be reached nothing changes, and the owner
     * does not believe that old invites are blocked. */
    pf_err err = pf_mailbox_reset(f);
    if (err) {
        if (err == PF_ERR_AUTH) fail(r, 403, "mailbox_password", "the mailbox refused the password");
        else fail(r, 502, "mailbox_unreachable", "the mailbox did not answer");
        return;
    }
    char token[PF_TOKEN_TEXT];
    pf_phones phones = { .count = 0 };
    pf_new_token(f, token);
    err = pf_phones_add(&phones, token);
    /* All in one go. If a phone joined between saving and taking over, the old
     * list would be saved again and the blocked phones come back with a restart. */
    pthread_mutex_lock(&f->lock);
    if (!err) err = pf_phones_save(f->port->store, &phones);
    if (!err) {
        f->phones = phones;
        /* Whoever saw the digits a moment ago is not invited any more either. */
        pf_new_code(f);
        f->code_seen = 0;
    }
    pthread_mutex_unlock(&f->lock);
    if (err) {
        fail_with(r, err);
        return;
    }
    pf_sign_give(&f->wake);
    answer a;
    answer_start(&a);
    member(&a.w, "{\"token\":", token);
    pf_jw_raw(&a.w, "}");
    answer_send(&a, r, 200);
}

/* ---- status and settings ---- */

static const char *card_word(const pf_frame *f)
{
    if (f->erase_asked) return "waiting_for_button";
    switch (f->card) {
    case CARD_OK: return "ok";
    case CARD_WRONG: return "wrong_format";
    case CARD_SILENT: return "unreadable";
    case CARD_ERASING: return "erasing";
    default: return "missing";
    }
}

static void status(pf_frame *f, pf_request *r)
{
    uint64_t total = 0, left = 0;
    size_t photos = 0;
    uint32_t skipped[PF_SKIP_COUNT] = { 0 };
    pf_library *lib = pf_take_library(f);
    if (lib) {
        pf_lock_library(f);
        photos = pf_library_count(lib);
        for (int i = 1; i < PF_SKIP_COUNT; i++) skipped[i] = pf_library_skipped(lib, (pf_skip)i);
        if (pf_library_space(lib, &total, &left)) total = left = 0;
        pf_unlock_library(f);
        pf_give_library(f);
    }
    answer a;
    answer_start(&a);
    pf_json_writer *w = &a.w;
    pthread_mutex_lock(&f->lock);
    member(w, "{\"id\":", f->id);
    member(w, ",\"name\":", f->options.name);
    member(w, ",\"version\":", f->port->version);
    member(w, ",\"card\":{\"state\":", card_word(f));
    count(w, ",\"totalBytes\":", (int64_t)total);
    count(w, ",\"freeBytes\":", (int64_t)left);
    count(w, ",\"photos\":", (int64_t)photos);
    member(w, "},\"wifi\":{\"ssid\":", f->wifi.name);
    count(w, ",\"rssi\":", f->rssi);
    member(w, "},\"mailbox\":{\"state\":", pf_mailbox_word(f->mailbox));
    pf_jw_raw(w, "},\"skipped\":[");
    /* In the order of the alphabet, which the fake frame uses too. */
    static const pf_skip order[] = { PF_SKIP_DAMAGED, PF_SKIP_HEIC, PF_SKIP_NAME_TOO_LONG, PF_SKIP_OTHER_TYPE, PF_SKIP_PNG,
                                     PF_SKIP_TOO_LARGE, PF_SKIP_UNREADABLE, PF_SKIP_UNSUPPORTED_JPEG };
    _Static_assert(sizeof order / sizeof *order == PF_SKIP_COUNT - 1, "a reason is missing here");
    bool more = false;
    for (size_t i = 0; i < sizeof order / sizeof *order; i++) {
        if (!skipped[order[i]]) continue;
        member(w, more ? ",{\"why\":" : "{\"why\":", pf_skip_name(order[i]));
        count(w, ",\"count\":", skipped[order[i]]);
        pf_jw_raw(w, "}");
        more = true;
    }
    count(w, "],\"display\":{\"width\":", f->port->panel.height > f->port->panel.width ? f->port->panel.height : f->port->panel.width);
    count(w, ",\"height\":", f->port->panel.height > f->port->panel.width ? f->port->panel.width : f->port->panel.height);
    member(w, ",\"hangs\":", pf_hangs_name(f->options.hangs));
    pf_jw_raw(w, "}}");
    pthread_mutex_unlock(&f->lock);
    answer_send(&a, r, 200);
}

static void send_settings(pf_frame *f, pf_request *r)
{
    answer a;
    answer_start(&a);
    pthread_mutex_lock(&f->lock);
    pf_options_write(&a.w, &f->options);
    pthread_mutex_unlock(&f->lock);
    answer_send(&a, r, 200);
}

static void change_settings(pf_frame *f, pf_request *r)
{
    size_t n;
    char *json = read_json(r, &n);
    if (!json) return;
    pthread_mutex_lock(&f->lock);
    pf_options old = f->options, new = old;
    pf_err err = pf_options_change(&new, json, n);
    if (!err && memcmp(&old, &new, sizeof old)) {
        err = pf_options_save(f->port->store, &new);
        if (!err && new.hangs != old.hangs) err = pf_slideshow_hang(&f->show, f->port->store, pf_hangs_name(new.hangs));
        if (err) pf_options_save(f->port->store, &old);
        else f->options = new;
    }
    pthread_mutex_unlock(&f->lock);
    free(json);
    if (err) {
        fail_with(r, err);
        return;
    }
    pf_tell(f, NEWS_OPTIONS);
    if (strcmp(old.name, new.name)) pf_sign_give(&f->net_sign);
    send_settings(f, r);
}

/* ---- photos ---- */

static void photo_id(const char *path, char out[17])
{
    snprintf(out, 17, "%016llx", (unsigned long long)pf_hash_path(path));
}

/* library_lock is held. pf_library_count() if there is none. */
static size_t find_photo(const pf_library *lib, const char *id)
{
    char text[17];
    size_t n = pf_library_count(lib);
    for (size_t i = 0; i < n; i++) {
        photo_id(pf_library_at(lib, i)->path, text);
        if (!strcmp(text, id)) return i;
    }
    return n;
}

static void write_photo(pf_json_writer *w, const pf_photo *p)
{
    char id[17], album[PF_PATH_MAX];
    const char *slash = strrchr(p->path, '/');
    bool sideways = p->orientation >= 5;
    photo_id(p->path, id);
    member(w, "{\"id\":", id);
    member(w, ",\"name\":", slash + 1);
    snprintf(album, sizeof album, "%.*s", (int)(slash - p->path), p->path);
    member(w, ",\"album\":", album[0] ? album + 1 : ".");
    count(w, ",\"width\":", sideways ? p->height : p->width);
    count(w, ",\"height\":", sideways ? p->width : p->height);
    count(w, ",\"bytes\":", p->size);
    if (p->received) {
        const char *n = slash + 1;  /* 20261220-153012-a1b2c3d4.jpg */
        char when[PF_TIME_TEXT];
        snprintf(when, sizeof when, "%.4s-%.2s-%.2sT%.2s:%.2s:%.2sZ", n, n + 4, n + 6, n + 9, n + 11, n + 13);
        member(w, ",\"receivedAt\":", when);
    }
    /* Without a Z it is the camera's own clock, and nobody knows where it was. */
    if (strchr(p->taken, 'Z')) member(w, ",\"takenAt\":", p->taken);
    member(w, ",\"caption\":", p->caption);
    member(w, ",\"sender\":", p->sender);
    pf_jw_raw(w, "}");
}

/* Received photos first, newest first, then the others in the library's order. */
static bool step_photo(const pf_library *lib, size_t *i, bool *received)
{
    size_t n = pf_library_count(lib);
    if (*received) {
        while (*i > 0)
            if (pf_library_at(lib, --*i)->received) return true;
        *received = false;
        *i = (size_t)-1;
    }
    while (++*i < n)
        if (!pf_library_at(lib, *i)->received) return true;
    return false;
}

static void list_photos(pf_frame *f, pf_request *r)
{
    char text[80];
    int limit = 100;
    if (pf_request_query(r, "limit", text, sizeof text)) {
        char *end;
        long v = strtol(text, &end, 10);
        limit = *end || v < 1 || v > 100 ? 0 : (int)v;
    }
    if (!limit) {
        fail(r, 400, "bad_request", "limit must be 1 to 100");
        return;
    }
    bool after = pf_request_query(r, "after", text, sizeof text);
    pf_library *lib = pf_take_library(f);
    if (!lib) {
        no_card(r);
        return;
    }
    answer a;
    answer_start(&a);
    pf_lock_library(f);
    size_t i = pf_library_count(lib);
    bool received = true, good = true;
    if (after) {
        i = find_photo(lib, text);
        good = i < pf_library_count(lib);
        if (good) received = pf_library_at(lib, i)->received;
    }
    if (good) {
        char last[17] = "";
        pf_jw_raw(&a.w, "{\"photos\":[");
        int n = 0;
        bool more = step_photo(lib, &i, &received);
        for (; more && n < limit; n++, more = step_photo(lib, &i, &received)) {
            const pf_photo *p = pf_library_at(lib, i);
            if (n) pf_jw_raw(&a.w, ",");
            write_photo(&a.w, p);
            photo_id(p->path, last);
        }
        if (more) {
            member(&a.w, "],\"next\":", last);
            pf_jw_raw(&a.w, "}");
        } else {
            pf_jw_raw(&a.w, "],\"next\":null}");
        }
    }
    pf_unlock_library(f);
    pf_give_library(f);
    if (good) {
        answer_send(&a, r, 200);
    } else {
        free(a.b.data);
        fail(r, 404, "not_found", "the photo in 'after' is gone, start again");
    }
}

static bool read_meta(const pf_request *r, pf_photo_meta *out)
{
    memset(out, 0, sizeof *out);
    if (r->meta_too_long) return false;
    size_t len = strlen(r->meta), n = 0;
    if (!len) return true;
    uint8_t *json = malloc(len);
    bool ok = json && !pf_base64url_decode(r->meta, len, json, len, &n) && !pf_meta_parse(json, n, out);
    free(json);
    return ok;
}

/* Saves the body as a photo. id stays "" if that did not work. */
static pf_err save_body(pf_frame *f, pf_request *r, pf_library *lib, const pf_photo_meta *meta, char id[17], bool *duplicate)
{
    pf_incoming *in = NULL;
    pf_saved saved = { 0 };
    char path[PF_PATH_MAX] = "";
    pf_lock_library(f);
    pf_err err = pf_library_begin(lib, r->length, &in);
    pf_unlock_library(f);
    if (err) return err;
    uint8_t *buf = malloc(PIECE);
    if (!buf) err = PF_ERR_NO_MEMORY;
    while (!err && r->left) {
        long got = pf_request_read(r, buf, PIECE);
        err = got <= 0 ? PF_ERR_INCOMPLETE : !pf_card_ok(f) ? PF_ERR_IO : pf_incoming_write(in, buf, (size_t)got);
    }
    free(buf);
    pf_lock_library(f);
    if (err) {
        pf_incoming_abort(in);
    } else {
        err = pf_incoming_finish(in, meta, pf_now(f), &saved);
        const pf_photo *p = err ? NULL : pf_library_at(lib, saved.index);
        if (p) snprintf(path, sizeof path, "%s", p->path);
    }
    pf_unlock_library(f);
    if (!path[0]) return err;
    photo_id(path, id);
    *duplicate = saved.duplicate;
    pf_photo_arrived(f, saved.duplicate ? NULL : path);
    return err;
}

static void receive_photo(pf_frame *f, pf_request *r)
{
    pf_photo_meta meta;
    if (!pf_card_ok(f)) {
        no_card(r);
    } else if (!r->length) {
        fail(r, 400, "bad_request", "no photo, or no Content-Length");
    } else if (r->length > PF_PHOTO_BYTES_MAX) {
        fail(r, 413, "too_large", "over 30 MB");
    } else if (!read_meta(r, &meta)) {
        fail(r, 400, "bad_request", "X-Photo-Meta cannot be read");
    } else {
        char text[80], id[17] = "";
        bool duplicate = false;
        pf_library *lib = pf_take_library(f);
        pf_err err = lib ? save_body(f, r, lib, &meta, id, &duplicate) : PF_ERR_IO;
        /* Given back before the answer, because that can wait for the rest of a
         * slow upload, and the card has to be free to be erased. */
        if (lib) pf_give_library(f);
        if (err == PF_ERR_CARD_FULL) pf_tell(f, NEWS_CARD_FULL);
        if (err == PF_ERR_IO) {
            pf_sign_give(&f->card_sign);  /* pulled out? */
            no_card(r);
        } else if (err) {
            fail_with(r, err);
        } else {
            int n = snprintf(text, sizeof text, "{\"id\":\"%s\",\"duplicate\":%s}", id, duplicate ? "true" : "false");
            pf_answer(r, duplicate ? 200 : 201, JSON, text, (size_t)n);
        }
    }
}

static void send_file(pf_frame *f, pf_request *r, const char *path)
{
    const pf_fs *fs = f->fs;
    pf_dirent d;
    void *file = NULL;
    uint8_t *buf = malloc(PIECE);
    pf_err err = buf ? fs->stat(fs->ctx, path, &d) : PF_ERR_NO_MEMORY;
    if (!err) err = fs->open(fs->ctx, path, PF_OPEN_READ, &file);
    if (err) {
        fail_with(r, err);
    } else if (pf_answer_begin(r, 200, "image/jpeg", d.size)) {
        uint32_t left = d.size;
        while (left) {
            size_t got = 0;
            if (!pf_card_ok(f) || fs->read(fs->ctx, file, buf, left < PIECE ? left : PIECE, &got) || !got) {
                pf_hang_up(r);  /* the phone must not take half a photo for a whole one */
                break;
            }
            if (!pf_answer_more(r, buf, got)) break;
            left -= (uint32_t)got;
        }
    }
    if (file) fs->close(fs->ctx, file);
    free(buf);
}

/* Small pictures are kept in /.frame/cache, which can be emptied at any time. */
static void send_thumb(pf_frame *f, pf_request *r, const pf_photo *p, const char *path)
{
    const pf_fs *fs = f->fs;
    char id[17], cached[64];
    pf_dirent d;
    photo_id(path, id);
    snprintf(cached, sizeof cached, "/.frame/cache/%s-%lx-%lx.jpg", id, (unsigned long)p->size, (unsigned long)p->mtime);
    if (!fs->stat(fs->ctx, cached, &d) && d.size) {
        send_file(f, r, cached);
        return;
    }
    uint8_t *jpeg = NULL;
    size_t n = 0;
    pf_file_source state;
    pf_source src;
    bool sideways = p->orientation >= 5;
    pthread_mutex_lock(&f->decode_lock);
    pf_err err = pf_source_open_file(&state, &src, fs, path);
    if (!err) {
        err = pf_thumb_make(&src, sideways ? p->height : p->width, sideways ? p->width : p->height, f->port->decode_memory, &jpeg, &n);
        pf_source_close_file(&state);
    }
    pthread_mutex_unlock(&f->decode_lock);
    if (err) {
        fail_with(r, err);
        return;
    }
    void *file;
    uint64_t total, left;
    if (!fs->space(fs->ctx, &total, &left) && left > 32u * 1024 * 1024 && !fs->open(fs->ctx, cached, PF_OPEN_CREATE, &file)) {
        err = fs->write(fs->ctx, file, jpeg, n);
        if (fs->close(fs->ctx, file) || err) fs->remove(fs->ctx, cached);
    }
    pf_answer(r, 200, "image/jpeg", jpeg, n);
    free(jpeg);
}

static void one_photo(pf_frame *f, pf_request *r, const char *id)
{
    bool get = !strcmp(r->method, "GET");
    char path[PF_PATH_MAX] = "", size[16] = "";
    pf_photo p = { 0 };
    pf_err err = PF_ERR_NOT_FOUND;
    pf_library *lib = pf_take_library(f);
    if (!lib) {
        no_card(r);
        return;
    }
    pf_lock_library(f);
    size_t i = find_photo(lib, id);
    if (i < pf_library_count(lib)) {
        p = *pf_library_at(lib, i);
        snprintf(path, sizeof path, "%s", p.path);
        err = get ? PF_OK : pf_library_delete(lib, i);
    }
    pf_unlock_library(f);
    if (err == PF_ERR_IO) {
        pf_sign_give(&f->card_sign);
        no_card(r);
    } else if (err) {
        fail_with(r, err);
    } else if (!get) {
        pf_photo_deleted(f, path);
        pf_answer(r, 204, NULL, "", 0);
    } else {
        pf_request_query(r, "size", size, sizeof size);
        if (!strcmp(size, "thumb")) send_thumb(f, r, &p, path);
        else send_file(f, r, path);
    }
    pf_give_library(f);
}

/* ---- card ---- */

static void ask_to_erase(pf_frame *f, pf_request *r)
{
    char confirm[16] = "";
    const want wants[] = { { "confirm", confirm, sizeof confirm } };
    size_t n;
    char *json = read_json(r, &n);
    if (!json) return;
    bool good = read_texts(json, n, wants, 1) && !strcmp(confirm, "ERASE");
    free(json);
    if (!good) {
        fail(r, 400, "bad_request", "needs the word ERASE to confirm");
        return;
    }
    pthread_mutex_lock(&f->lock);
    bool there = f->card == CARD_OK || f->card == CARD_WRONG || f->card == CARD_SILENT;
    if (there) f->erase_asked = pf_ms() | 1;
    pthread_mutex_unlock(&f->lock);
    if (!there) {
        no_card(r);
        return;
    }
    pf_tell(f, NEWS_ASK_ERASE);
    static const char text[] = "{\"state\":\"waiting_for_button\"}";
    pf_answer(r, 202, JSON, text, sizeof text - 1);
}

/* ---- mailbox ---- */

static void send_mailbox(pf_frame *f, pf_request *r)
{
    answer a;
    answer_start(&a);
    pthread_mutex_lock(&f->lock);
    member(&a.w, "{\"state\":", pf_mailbox_word(f->mailbox));
    if (f->mailbox != MAILBOX_OFF) {
        char text[sizeof f->invite + 16], when[PF_TIME_TEXT];
        member(&a.w, ",\"url\":", f->mailbox_url);
        if (f->mailbox_checked) {
            pf_time_text(f->mailbox_checked, when);
            member(&a.w, ",\"lastCheck\":", when);
        }
        snprintf(text, sizeof text, "%s&d=%s", f->invite, f->options.hangs == PF_PORTRAIT ? "800x1280" : "1280x800");
        member(&a.w, ",\"invite\":", text);
    }
    pf_jw_raw(&a.w, "}");
    pthread_mutex_unlock(&f->lock);
    answer_send(&a, r, 200);
}

static void set_up_mailbox(pf_frame *f, pf_request *r)
{
    char url[PF_URL_MAX + 2] = "", password[202] = "";
    const want wants[] = { { "url", url, sizeof url }, { "password", password, sizeof password } };
    size_t n;
    char *json = read_json(r, &n);
    if (!json) return;
    bool good = read_texts(json, n, wants, 2);
    pf_wipe(json, n);
    free(json);
    pf_err err = good ? pf_mailbox_set_up(f, url, password) : PF_ERR_BAD_ARG;
    pf_wipe(password, sizeof password);
    if (err == PF_ERR_BAD_ARG) fail(r, 400, "bad_request", "needs an https address without a path, and the password of the mailbox");
    else if (err == PF_ERR_AUTH) fail(r, 403, "mailbox_password", "the mailbox refused the password");
    else if (err) fail(r, 502, "mailbox_unreachable", "nothing answered like a mailbox at this address");
    else send_mailbox(f, r);
}

/* ---- all calls ---- */

static const char page[] =
    "<!doctype html><html lang=en><meta charset=utf-8><meta name=viewport content=\"width=device-width\">"
    "<title>SD Photo Frame</title>"
    "<style>body{font:20px/1.5 system-ui;margin:12vw auto;max-width:30em;padding:0 1em;background:#f6f2ea;color:#23201c}</style>"
    "<h1>This is your photo frame</h1>"
    "<p>To send photos to it, use the app <b>SD Photo Frame</b> on your phone."
    "<p>Open the app and scan the code on the frame again there, or type the 6 digits.</html>";

void pf_api_handle(void *ctx, pf_request *r)
{
    pf_frame *f = ctx;
    static const char base[] = "/api/v1/";
    bool get = !strcmp(r->method, "GET"), put = !strcmp(r->method, "PUT"), post = !strcmp(r->method, "POST");
    bool del = !strcmp(r->method, "DELETE");
    if (get && !strcmp(r->path, "/")) {
        pf_answer(r, 200, "text/html; charset=utf-8", page, sizeof page - 1);
        return;
    }
    if (strncmp(r->path, base, sizeof base - 1)) {
        fail(r, 404, "not_found", "no such address");
        return;
    }
    const char *call = r->path + sizeof base - 1;
#define IS(text) (!strcmp(call, text))
    if (post && IS("pair")) {
        pair(f, r);
        return;
    }
    if (!is_known(f, r)) {
        fail(r, 401, "bad_token", "join the frame first");
        return;
    }
    pf_request_trust(r);
    if (get && IS("status")) status(f, r);
    else if (get && IS("photos")) list_photos(f, r);
    else if (post && IS("photos")) receive_photo(f, r);
    else if ((get || del) && !strncmp(call, "photos/", 7)) one_photo(f, r, call + 7);
    else if (get && IS("settings")) send_settings(f, r);
    else if (put && IS("settings")) change_settings(f, r);
    else if (post && IS("invite/reset")) reset_invite(f, r);
    else if (post && IS("card/format")) ask_to_erase(f, r);
    else if (get && IS("mailbox")) send_mailbox(f, r);
    else if (put && IS("mailbox")) set_up_mailbox(f, r);
    else if (del && IS("mailbox")) {
        pf_mailbox_remove(f);
        pf_answer(r, 204, NULL, "", 0);
    } else fail(r, 404, "not_found", "no such call");
#undef IS
}
