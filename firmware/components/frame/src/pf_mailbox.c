/* Collects photos from the owner's mailbox, sections 4 and 5 of
 * docs/interfaces.md. The frame always calls the mailbox, never the other way
 * round.
 *
 * An item is deleted from the mailbox only after its photo and its caption are
 * safe on the card. An item that cannot be opened or shown is deleted as well,
 * because nobody ever could: it was made with a key from before a reset, or it
 * is damaged. To be sure that it was not damaged on the way, it is fetched a
 * second time in a later round first. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pf_clock.h"
#include "pf_envelope.h"
#include "pf_inner.h"

#define MINUTE 60000u
#define LIST_MAX 32768
#define AT_ONCE 10      /* photos before library.json is written and they are deleted */
#define ROUNDS 20

const char *pf_mailbox_word(mailbox_state state)
{
    static const char *const words[] = { "off", "ok", "unreachable", "wrong_password" };
    return words[state];
}

static void set_state(pf_frame *f, mailbox_state state)
{
    int64_t now = pf_now(f);
    pthread_mutex_lock(&f->lock);
    f->mailbox = state;
    if (state == MAILBOX_OK && now) f->mailbox_checked = now;
    if (state == MAILBOX_OFF) f->mailbox_checked = 0;
    pthread_mutex_unlock(&f->lock);
}

static void call(pf_frame *f, pf_web_call *c)
{
    char agent[48];
    /* Of our own, because Cloudflare turns some usual ones away. */
    snprintf(agent, sizeof agent, "photoframe/%.31s", f->port->version);
    c->agent = agent;
    if (!c->timeout_ms) c->timeout_ms = 20000;
    c->got = 0;
    c->status = 0;
    f->port->web(f->port->ctx, c);
    c->agent = NULL;
}

static pf_err result(int status)
{
    if (status >= 200 && status < 300) return PF_OK;
    /* "Every call needs a token": the mailbox does not know ours, or the box is gone. */
    return status == 401 || status == 403 ? PF_ERR_AUTH : status == 404 ? PF_ERR_NOT_FOUND : PF_ERR_IO;
}

/* ---- setting up ---- */

/* "https://host" or "https://host:port", and nothing more. A / at the end is
 * taken off. */
static bool clean_url(const char *in, char out[PF_URL_MAX + 1], bool test)
{
    static const char secure[] = "https://", plain[] = "http://127.0.0.1:";
    size_t n = strlen(in);
    if (n && in[n - 1] == '/') n--;
    size_t start = sizeof secure - 1;
    if (strncmp(in, secure, start)) {
        if (!test || strncmp(in, plain, sizeof plain - 1)) return false;
        start = sizeof plain - 1;
    }
    if (n <= start || n > PF_URL_MAX) return false;
    for (size_t i = start; i < n; i++) {
        char c = in[i];
        bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '.' || c == '-' || c == ':';
        if (!ok) return false;
    }
    memcpy(out, in, n);
    out[n] = '\0';
    return true;
}

static pf_err register_tokens(pf_frame *f, const pf_mailbox_login *m)
{
    char url[PF_URL_MAX + 80], json[200], sender[PF_HASH_TEXT], frame[PF_HASH_TEXT];
    uint8_t answer[256];
    if (pf_hash_text(m->sender, sender) || pf_hash_text(m->frame, frame)) return PF_ERR_NO_MEMORY;
    snprintf(url, sizeof url, "%s/v1/box/%s/tokens", m->url, m->box);
    snprintf(json, sizeof json, "{\"sender\":\"%s\",\"frame\":\"%s\"}", sender, frame);
    pf_web_call c = { .method = "PUT", .url = url, .token = m->password, .json = json, .out = answer, .cap = sizeof answer };
    call(f, &c);
    pf_err err = result(c.status);
    return err == PF_ERR_NOT_FOUND ? PF_ERR_IO : err;  /* then this is not a mailbox */
}

/* Nobody should wait until a full mailbox is empty, so collecting stops between
 * two photos when someone asks for the lock. */
static void lock_mailbox(pf_frame *f)
{
    atomic_fetch_add(&f->mailbox_waiting, 1);
    pthread_mutex_lock(&f->mailbox_lock);
    atomic_fetch_sub(&f->mailbox_waiting, 1);
}

/* Writes down what the app may see, so that it never has to wait for the lock. */
static void publish(pf_frame *f)
{
    pthread_mutex_lock(&f->mailbox_lock);
    const pf_mailbox_login *m = &f->login;
    pthread_mutex_lock(&f->lock);
    strcpy(f->mailbox_url, m->url);
    if (m->url[0])
        snprintf(f->invite, sizeof f->invite, "%s/#b=%s&t=%s&k=%s", m->url, m->box, m->sender, m->key);
    else f->invite[0] = '\0';
    pthread_mutex_unlock(&f->lock);
    pthread_mutex_unlock(&f->mailbox_lock);
}

pf_err pf_mailbox_set_up(pf_frame *f, const char *url, const char *password)
{
    pf_mailbox_login m = { 0 };
    for (const char *p = password; *p; p++)
        if (*p < ' ' || *p > '~') return PF_ERR_BAD_ARG;  /* could not go into a header */
    if (!password[0] || strlen(password) >= sizeof m.password || !clean_url(url, m.url, f->port->http_test != NULL))
        return PF_ERR_BAD_ARG;
    strcpy(m.password, password);
    lock_mailbox(f);
    if (!strcmp(m.url, f->login.url)) {
        /* The same mailbox, perhaps with a new password. Keep the box, so that
         * photos in it still arrive and invites go on working. */
        strcpy(m.box, f->login.box);
        strcpy(m.sender, f->login.sender);
        strcpy(m.frame, f->login.frame);
        strcpy(m.key, f->login.key);
    } else {
        pf_new_token(f, m.box);
        pf_new_token(f, m.sender);
        pf_new_token(f, m.frame);
        pf_new_token(f, m.key);
    }
    pf_err err = register_tokens(f, &m);
    if (!err) err = pf_mailbox_save(f->port->store, &m);
    if (!err) f->login = m;
    pthread_mutex_unlock(&f->mailbox_lock);
    pf_wipe(&m, sizeof m);
    if (err) return err;
    publish(f);
    set_state(f, MAILBOX_OK);
    pf_sign_give(&f->mail_sign);
    return PF_OK;
}

void pf_mailbox_remove(pf_frame *f)
{
    char url[PF_URL_MAX + 80];
    uint8_t answer[256];
    lock_mailbox(f);
    if (f->login.url[0]) {
        snprintf(url, sizeof url, "%s/v1/box/%s", f->login.url, f->login.box);
        pf_web_call c = { .method = "DELETE", .url = url, .token = f->login.password, .out = answer, .cap = sizeof answer };
        call(f, &c);
    }
    pf_wipe(&f->login, sizeof f->login);
    pf_mailbox_save(f->port->store, &f->login);
    pthread_mutex_unlock(&f->mailbox_lock);
    publish(f);
    set_state(f, MAILBOX_OFF);
}

pf_err pf_mailbox_reset(pf_frame *f)
{
    lock_mailbox(f);
    pf_mailbox_login m = f->login;
    pf_err err = PF_OK;
    if (m.url[0]) {
        pf_new_token(f, m.sender);
        pf_new_token(f, m.frame);
        pf_new_token(f, m.key);
        err = register_tokens(f, &m);
        if (!err) err = pf_mailbox_save(f->port->store, &m);
        if (!err) f->login = m;
    }
    pthread_mutex_unlock(&f->mailbox_lock);
    pf_wipe(&m, sizeof m);
    publish(f);
    return err;
}

/* ---- collecting ---- */

typedef struct { char id[65]; uint32_t bytes; } item;

/* {"items":[{"id":"…","bytes":812345,"addedAt":"…"}]}. Returns how many, or -1. */
static int read_list(const uint8_t *json, size_t n, item *out, int max)
{
    pf_json j;
    char key[16];
    int count = 0;
    pf_json_init_mem(&j, json, n);
    if (!pf_json_object_begin(&j)) return -1;
    while (pf_json_object_next(&j, key, sizeof key)) {
        if (strcmp(key, "items")) {
            if (!pf_json_skip(&j)) return -1;
            continue;
        }
        if (!pf_json_array_begin(&j)) return -1;
        while (pf_json_array_next(&j)) {
            item it = { .bytes = 0 };
            bool cut = false;
            int64_t v = 0;
            if (!pf_json_object_begin(&j)) return -1;
            while (pf_json_object_next(&j, key, sizeof key)) {
                bool ok = true;
                if (!strcmp(key, "id")) ok = pf_json_string(&j, it.id, sizeof it.id, &cut);
                else if (!strcmp(key, "bytes")) ok = pf_json_int(&j, &v);
                else ok = pf_json_skip(&j);
                if (!ok) return -1;
            }
            /* The id becomes part of an address. */
            bool good = it.id[0] && !cut && v >= 0 && v <= UINT32_MAX;
            for (const char *p = it.id; *p; p++)
                good &= (*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') || (*p >= '0' && *p <= '9') || *p == '-' || *p == '_';
            it.bytes = (uint32_t)v;
            if (good && count < max) out[count++] = it;
        }
    }
    return pf_json_end(&j) ? count : -1;
}

/* Whether this item failed before. Remembers it if not. */
static bool failed_before(pf_frame *f, const char *id)
{
    uint32_t h = (uint32_t)pf_hash_path(id) | 1;
    int n = (int)(sizeof f->unreadable / sizeof *f->unreadable);
    for (int i = 0; i < n; i++)
        if (f->unreadable[i] == h) return true;
    memmove(f->unreadable + 1, f->unreadable, (size_t)(n - 1) * sizeof h);
    f->unreadable[0] = h;
    return false;
}

typedef enum { SAVED, HOPELESS, LATER, STOP } outcome;

static outcome save_item(pf_frame *f, const pf_envelope *e)
{
    pf_library *lib = pf_take_library(f);
    pf_incoming *in = NULL;
    pf_saved saved;
    char path[PF_PATH_MAX] = "";
    if (!lib) return STOP;
    pf_lock_library(f);
    pf_err err = pf_library_begin(lib, (uint32_t)e->jpeg_len, &in);
    pf_unlock_library(f);
    if (!err) {
        err = pf_incoming_write(in, e->jpeg, e->jpeg_len);
        pf_lock_library(f);
        if (err) {
            pf_incoming_abort(in);
        } else {
            err = pf_incoming_finish(in, &e->meta, pf_now(f), &saved);
            const pf_photo *p = err || saved.duplicate ? NULL : pf_library_at(lib, saved.index);
            if (p) snprintf(path, sizeof path, "%s", p->path);
        }
        pf_unlock_library(f);
    }
    if (path[0]) pf_photo_arrived(f, path);
    pf_give_library(f);
    if (err == PF_ERR_CARD_FULL) pf_tell(f, NEWS_CARD_FULL);
    return !err ? SAVED : err == PF_ERR_NOT_SHOWABLE ? HOPELESS : STOP;
}

static outcome fetch_item(pf_frame *f, const pf_mailbox_login *m, const item *it, pf_err *web_error)
{
    char url[PF_URL_MAX + 160];
    uint8_t key[PF_KEY_SIZE];
    size_t key_len;
    pf_envelope e;
    if (it->bytes > PF_ENVELOPE_MAX || it->bytes < PF_ENVELOPE_OVERHEAD) return HOPELESS;
    /* One more byte shows if the mailbox sends more than it said. */
    uint8_t *buf = malloc(it->bytes + 1);
    if (!buf) return STOP;
    snprintf(url, sizeof url, "%s/v1/box/%s/items/%s", m->url, m->box, it->id);
    pf_web_call c = { .method = "GET", .url = url, .token = m->frame, .out = buf, .cap = it->bytes + 1 };
    call(f, &c);
    *web_error = result(c.status);
    outcome o = LATER;
    if (!*web_error && c.got != it->bytes) *web_error = PF_ERR_IO;
    if (*web_error) {
        o = *web_error == PF_ERR_NOT_FOUND ? LATER : STOP;  /* it is gone, fine */
        if (o == LATER) *web_error = PF_OK;
    } else if (pf_base64url_decode(m->key, strlen(m->key), key, sizeof key, &key_len) || key_len != sizeof key) {
        o = STOP;
    } else {
        pf_err err = pf_envelope_open(key, buf, c.got, &e);
        o = err == PF_ERR_NO_MEMORY ? STOP : err ? HOPELESS : save_item(f, &e);
    }
    pf_wipe(key, sizeof key);
    free(buf);
    return o;
}

static pf_err delete_item(pf_frame *f, const pf_mailbox_login *m, const char *id)
{
    char url[PF_URL_MAX + 160];
    uint8_t answer[256];
    snprintf(url, sizeof url, "%s/v1/box/%s/items/%s", m->url, m->box, id);
    pf_web_call c = { .method = "DELETE", .url = url, .token = m->frame, .out = answer, .cap = sizeof answer };
    call(f, &c);
    pf_err err = result(c.status);
    return err == PF_ERR_NOT_FOUND ? PF_OK : err;
}

static bool save_captions(pf_frame *f)
{
    pf_library *lib = pf_take_library(f);
    if (!lib) return false;
    pf_lock_library(f);
    unsigned before = atomic_load(&f->unsaved);
    pf_err err = pf_library_save(lib);
    if (!err) atomic_compare_exchange_strong(&f->unsaved, &before, 0);
    pf_unlock_library(f);
    pf_give_library(f);
    return !err;
}

static bool may_collect(pf_frame *f)
{
    pthread_mutex_lock(&f->lock);
    /* The scan of a large card needs the memory that a photo would take. */
    bool yes = f->card == CARD_OK && !f->scanning;
    pthread_mutex_unlock(&f->lock);
    return yes;
}

/* One look into the mailbox. *more is set if there may be more items. */
static pf_err collect_round(pf_frame *f, const pf_mailbox_login *m, bool *more)
{
    char url[PF_URL_MAX + 80];
    item *items = malloc(100 * sizeof *items);
    uint8_t *list = malloc(LIST_MAX);
    pf_err err = items && list ? PF_OK : PF_ERR_NO_MEMORY;
    int n = 0;
    *more = false;
    if (!err) {
        snprintf(url, sizeof url, "%s/v1/box/%s/items", m->url, m->box);
        pf_web_call c = { .method = "GET", .url = url, .token = m->frame, .out = list, .cap = LIST_MAX };
        call(f, &c);
        err = result(c.status);
        if (err == PF_ERR_NOT_FOUND) err = PF_ERR_AUTH;  /* our box is gone */
        n = err ? 0 : read_list(list, c.got, items, 100);
        if (n < 0) err = PF_ERR_IO;
    }
    free(list);
    bool stop = false;
    int removed = 0;
    for (int i = 0; !err && !stop && i < n;) {
        int from = i;
        bool done[AT_ONCE] = { false };
        for (; !err && !stop && i < n && i < from + AT_ONCE; i++) {
            if (!may_collect(f) || atomic_load(&f->mailbox_waiting)) { stop = true; break; }
            outcome o = fetch_item(f, m, &items[i], &err);
            if (o == STOP) stop = true;
            done[i - from] = o == SAVED || (o == HOPELESS && failed_before(f, items[i].id));
        }
        if (!save_captions(f)) break;
        for (int k = 0; k < AT_ONCE && from + k < n; k++) {
            if (!done[k]) continue;
            pf_err gone = delete_item(f, m, items[from + k].id);
            if (gone && !err) err = gone;
            if (!gone) removed++;
        }
    }
    free(items);
    *more = !err && !stop && removed > 0 && n == 100;
    return err;
}

bool pf_mailbox_collect(pf_frame *f)
{
    pf_err err = PF_OK;
    bool more = true;
    for (int i = 0; i < ROUNDS && !err && more; i++) {
        pthread_mutex_lock(&f->mailbox_lock);
        if (!f->login.url[0]) {
            pthread_mutex_unlock(&f->mailbox_lock);
            return true;
        }
        err = collect_round(f, &f->login, &more);
        pthread_mutex_unlock(&f->mailbox_lock);
        set_state(f, !err ? MAILBOX_OK : err == PF_ERR_AUTH ? MAILBOX_WRONG_PASSWORD : MAILBOX_UNREACHABLE);
    }
    return !err;
}

void pf_mailbox_start(pf_frame *f)
{
    pthread_mutex_lock(&f->mailbox_lock);
    bool there = !pf_mailbox_load(f->port->store, &f->login);
    if (!there) memset(&f->login, 0, sizeof f->login);
    pthread_mutex_unlock(&f->mailbox_lock);
    publish(f);
    set_state(f, there ? MAILBOX_OK : MAILBOX_OFF);
}

void *pf_mailbox_thread(void *frame)
{
    pf_frame *f = frame;
    int failures = 0;
    for (;;) {
        /* Once a minute, and up to 15 minutes after several errors. */
        uint32_t wait = MINUTE << (failures < 4 ? failures : 4);
        if (wait > 15 * MINUTE) wait = 15 * MINUTE;
        bool asked = pf_sign_wait(&f->mail_sign, wait);
        pthread_mutex_lock(&f->lock);
        bool go = f->wifi_on && f->mailbox != MAILBOX_OFF;
        pthread_mutex_unlock(&f->lock);
        if (!go) continue;
        if (asked) failures = 0;
        if (pf_mailbox_collect(f)) failures = 0;
        else failures++;
    }
    return NULL;
}
