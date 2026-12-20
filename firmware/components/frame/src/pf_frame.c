/* What runs beside the screen: the card, the Wi-Fi and the start of everything.
 * The screen itself is in pf_screen.c. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pf_inner.h"

#define CARD_RETRY_MS 2500
#define CARD_CHECK_MS 3000
#define SAVE_AFTER_MS 3000
#define WIFI_CHECK_MS 5000

/* ---- small things all parts use ---- */

void pf_tell(pf_frame *f, unsigned news)
{
    pthread_mutex_lock(&f->lock);
    f->news |= news;
    pthread_mutex_unlock(&f->lock);
    atomic_store(&f->urgent, true);
    pf_sign_give(&f->wake);
}

int64_t pf_now(pf_frame *f) { return f->port->time(f->port->ctx); }

/* FNV-1a. Not secret, only short: it is the name of a photo in the web API. */
uint64_t pf_hash_path(const char *path)
{
    uint64_t h = 0xcbf29ce484222325u;
    for (; *path; path++) h = (h ^ (uint8_t)*path) * 0x100000001b3u;
    return h;
}

void pf_new_token(pf_frame *f, char out[PF_TOKEN_TEXT])
{
    uint8_t bytes[32];
    f->port->random(f->port->ctx, bytes, sizeof bytes);
    pf_token_text(bytes, out);
    pf_wipe(bytes, sizeof bytes);
}

void pf_new_code(pf_frame *f)
{
    f->wrong_codes = 0;
    if (f->port->test_code) {
        snprintf(f->code, sizeof f->code, "%s", f->port->test_code);
        return;
    }
    uint32_t n;
    /* 4,294,000,000 is a multiple of 1,000,000, so every code is as likely. */
    do f->port->random(f->port->ctx, &n, sizeof n);
    while (n >= 4294000000u);
    snprintf(f->code, sizeof f->code, "%06lu", (unsigned long)(n % 1000000));
}

/* ---- the library and who uses it ---- */

pf_library *pf_take_library(pf_frame *f)
{
    pthread_mutex_lock(&f->lock);
    pf_library *lib = f->card == CARD_OK ? f->library : NULL;
    if (lib) f->card_users++;
    pthread_mutex_unlock(&f->lock);
    return lib;
}

void pf_give_library(pf_frame *f)
{
    pthread_mutex_lock(&f->lock);
    f->card_users--;
    pthread_mutex_unlock(&f->lock);
}

bool pf_card_ok(pf_frame *f)
{
    pthread_mutex_lock(&f->lock);
    bool ok = f->card == CARD_OK;
    pthread_mutex_unlock(&f->lock);
    return ok;
}

void pf_lock_library(pf_frame *f)
{
    atomic_fetch_add(&f->library_waiting, 1);
    pthread_mutex_lock(&f->library_lock);
    atomic_fetch_sub(&f->library_waiting, 1);
}

void pf_unlock_library(pf_frame *f) { pthread_mutex_unlock(&f->library_lock); }

static void changed(pf_frame *f) { atomic_store(&f->unsaved, pf_ms() | 1); }

void pf_photo_arrived(pf_frame *f, const char *path)
{
    changed(f);
    if (!path) return;
    pthread_mutex_lock(&f->lock);
    if (f->arrived_count == ARRIVED_MAX) {
        memmove(f->arrived, f->arrived + 1, sizeof f->arrived - sizeof *f->arrived);
        f->arrived_count--;
    }
    snprintf(f->arrived[f->arrived_count++], PF_PATH_MAX, "%s", path);
    pthread_mutex_unlock(&f->lock);
    pf_tell(f, 0);
}

void pf_photo_deleted(pf_frame *f, const char *path)
{
    changed(f);
    pthread_mutex_lock(&f->lock);
    if (f->deleted_count == ARRIVED_MAX) {
        memmove(f->deleted, f->deleted + 1, sizeof f->deleted - sizeof *f->deleted);
        f->deleted_count--;
    }
    snprintf(f->deleted[f->deleted_count++], PF_PATH_MAX, "%s", path);
    pthread_mutex_unlock(&f->lock);
    pf_tell(f, 0);
}

/* ---- the card ---- */

static void set_card(pf_frame *f, card_state state)
{
    pthread_mutex_lock(&f->lock);
    bool new = f->card != state;
    f->card = state;
    pthread_mutex_unlock(&f->lock);
    if (new) pf_tell(f, 0);
}

/* Called by a scan between two files, with the library locked. */
static void breathe(void *ctx)
{
    pf_frame *f = ctx;
    uint32_t found = (uint32_t)pf_library_found(f->library);
    pthread_mutex_lock(&f->lock);
    bool first = !f->found && found;
    f->found = found;
    pthread_mutex_unlock(&f->lock);
    if (first) pf_sign_give(&f->wake);
    if (!atomic_load(&f->library_waiting)) return;
    pf_unlock_library(f);
    while (atomic_load(&f->library_waiting)) pf_sleep_ms(1);
    pthread_mutex_lock(&f->library_lock);
}

static void scan(pf_frame *f)
{
    pthread_mutex_lock(&f->lock);
    f->scanning = true;
    f->scan_wanted = false;
    f->found = 0;
    pthread_mutex_unlock(&f->lock);
    pthread_mutex_lock(&f->library_lock);
    if (!pf_library_scan(f->library)) changed(f);
    pthread_mutex_unlock(&f->library_lock);
    pthread_mutex_lock(&f->lock);
    f->scanning = false;
    f->scans++;
    pthread_mutex_unlock(&f->lock);
    pf_tell(f, 0);
    pf_sign_give(&f->mail_sign);
}

static void save_library(pf_frame *f)
{
    unsigned before = atomic_load(&f->unsaved);
    if (!before || pf_ms() - before < SAVE_AFTER_MS) return;
    pf_lock_library(f);
    if (!pf_library_save(f->library)) atomic_compare_exchange_strong(&f->unsaved, &before, 0);
    else atomic_compare_exchange_strong(&f->unsaved, &before, pf_ms() | 1);  /* later again */
    pf_unlock_library(f);
}

static void let_go_of_card(pf_frame *f, card_state state)
{
    const pf_port *port = f->port;
    set_card(f, state);
    for (;;) {
        pthread_mutex_lock(&f->lock);
        int users = f->card_users;
        pthread_mutex_unlock(&f->lock);
        if (!users) break;
        pf_sleep_ms(10);
    }
    if (atomic_load(&f->unsaved)) pf_library_save(f->library);
    atomic_store(&f->unsaved, 0);
    pf_library_close(f->library);
    pthread_mutex_lock(&f->lock);
    f->library = NULL;
    f->arrived_count = f->deleted_count = 0;
    f->new_version[0] = '\0';
    f->update_wanted = false;
    pthread_mutex_unlock(&f->lock);
    port->card_unmount(port->ctx);
}

static bool get_card(pf_frame *f)
{
    const pf_port *port = f->port;
    const pf_fs *fs = NULL;
    pf_library *lib = NULL;
    pf_card_found found = port->card_mount(port->ctx, &fs);
    if (found != PF_CARD_OK) {
        set_card(f, found == PF_CARD_MISSING ? CARD_MISSING : found == PF_CARD_WRONG ? CARD_WRONG : CARD_SILENT);
        return false;
    }
    const pf_library_config config = { .fs = fs, .decode_memory = port->decode_memory, .breathe = breathe, .breathe_ctx = f };
    if (pf_library_open(&config, &lib)) {
        port->card_unmount(port->ctx);
        set_card(f, CARD_SILENT);
        return false;
    }
    pthread_mutex_lock(&f->lock);
    f->fs = fs;
    f->library = lib;
    f->card = CARD_OK;
    f->mounts++;
    f->scanning = true;  /* at once, so that nobody says that there are no photos */
    pthread_mutex_unlock(&f->lock);
    scan(f);
    pf_update_look(f, fs);
    return true;
}

static void erase_card(pf_frame *f)
{
    const pf_port *port = f->port;
    bool open = pf_card_ok(f);
    if (open) let_go_of_card(f, CARD_ERASING);
    else set_card(f, CARD_ERASING);
    pf_err err = port->card_erase(port->ctx);
    pf_tell(f, err ? NEWS_ERASE_FAILED : NEWS_ERASED);
}

static void *card_thread(void *frame)
{
    pf_frame *f = frame;
    const pf_port *port = f->port;
    uint32_t checked = pf_ms();
    for (;;) {
        pthread_mutex_lock(&f->lock);
        bool erase = f->erase_wanted, look = f->scan_wanted, install = f->update_wanted, open = f->card == CARD_OK;
        f->erase_wanted = f->update_wanted = false;
        pthread_mutex_unlock(&f->lock);
        if (erase) {
            erase_card(f);
        } else if (!open) {
            if (!get_card(f)) pf_sign_wait(&f->card_sign, CARD_RETRY_MS);
        } else {
            if (install) pf_update_install(f, f->fs);
            if (look) scan(f);
            save_library(f);
            if (pf_sign_wait(&f->card_sign, 1000) || pf_ms() - checked > CARD_CHECK_MS) {
                checked = pf_ms();
                if (!port->card_there(port->ctx)) let_go_of_card(f, CARD_LOOKING);
            }
        }
    }
    return NULL;
}

/* ---- Wi-Fi ---- */

static void announce(pf_frame *f)
{
    char name[65], id[7], host[33] = "photoframe";
    pthread_mutex_lock(&f->lock);
    strcpy(name, f->options.name);
    strcpy(id, f->id);
    pthread_mutex_unlock(&f->lock);
    f->port->announce(f->port->ctx, id, name, host);
    pthread_mutex_lock(&f->lock);
    strcpy(f->host, host);
    pthread_mutex_unlock(&f->lock);
}

static void set_wifi(pf_frame *f, bool on, int rssi)
{
    pthread_mutex_lock(&f->lock);
    bool new = f->wifi_on != on;
    f->wifi_on = on;
    f->rssi = rssi;
    pthread_mutex_unlock(&f->lock);
    if (!new) return;
    if (on) announce(f);
    pf_tell(f, 0);
    pf_sign_give(&f->mail_sign);
}

/* A new login is saved only after it worked, so a typing mistake cannot lock
 * the frame out of the Wi-Fi it had before. */
static void join(pf_frame *f, const pf_wifi_login *login)
{
    const pf_port *port = f->port;
    int rssi = 0;
    set_wifi(f, false, 0);
    pf_wifi_result result = port->wifi_join(port->ctx, login->name, login->password, &f->net_stop);
    if (result == PF_WIFI_JOINED) {
        pf_wifi_save(port->store, login);
        port->wifi_status(port->ctx, &rssi);
    }
    pthread_mutex_lock(&f->lock);
    if (result == PF_WIFI_JOINED) f->wifi = *login;
    f->join_result = result;
    pthread_mutex_unlock(&f->lock);
    if (result == PF_WIFI_JOINED) set_wifi(f, true, rssi);
    pf_tell(f, NEWS_WIFI);
}

static void *net_thread(void *frame)
{
    pf_frame *f = frame;
    const pf_port *port = f->port;
    pf_network *found = malloc(PF_NETWORKS_MAX * sizeof *found);
    uint32_t pause = 0, tried = pf_ms();
    char announced[65];
    pthread_mutex_lock(&f->lock);
    strcpy(announced, f->options.name);
    pthread_mutex_unlock(&f->lock);
    for (;;) {
        pthread_mutex_lock(&f->lock);
        bool look = f->scan_networks, try = f->join_wanted;
        f->scan_networks = f->join_wanted = false;
        pf_wifi_login login = try ? f->join : f->wifi;
        bool renamed = f->wifi_on && strcmp(announced, f->options.name);
        strcpy(announced, f->options.name);
        pthread_mutex_unlock(&f->lock);
        atomic_store(&f->net_stop, false);

        if (look) {
            int n = found ? port->wifi_scan(port->ctx, found, PF_NETWORKS_MAX) : -1;
            pthread_mutex_lock(&f->lock);
            f->network_count = n;
            if (n > 0) memcpy(f->networks, found, (size_t)n * sizeof *found);
            pthread_mutex_unlock(&f->lock);
            pf_tell(f, NEWS_NETWORKS);
        }
        int rssi = 0;
        if (try) {
            join(f, &login);
            pause = 0;
            tried = pf_ms();
        } else if (login.name[0]) {
            bool on = port->wifi_status(port->ctx, &rssi);
            set_wifi(f, on, on ? rssi : 0);
            if (on) {
                pause = 0;
                if (renamed) announce(f);
            } else if (!look && pf_ms() - tried >= pause) {
                /* The router was off, or a new login did not work. */
                if (port->wifi_join(port->ctx, login.name, login.password, &f->net_stop) == PF_WIFI_JOINED) {
                    port->wifi_status(port->ctx, &rssi);
                    set_wifi(f, true, rssi);
                }
                tried = pf_ms();
                pause = pause ? pause * 2 : 5000;
                if (pause > 60000) pause = 60000;
            }
        }
        pf_wipe(&login, sizeof login);
        pf_sign_wait(&f->net_sign, WIFI_CHECK_MS);
    }
    return NULL;
}

/* ---- touch ---- */

/* Only where a finger lands and where it leaves. */
static void *touch_thread(void *frame)
{
    pf_frame *f = frame;
    bool down = false;
    uint16_t x = 0, y = 0;
    int missing = 0;
    for (;;) {
        uint16_t nx = x, ny = y;
        bool now = f->port->touch(f->port->ctx, &nx, &ny);
        if (now) {
            x = nx;
            y = ny;
            missing = 0;
        }
        /* One missed reading is not a lifted finger. */
        bool is_down = now || (down && ++missing < 2);
        if (is_down != down) {
            down = is_down;
            pthread_mutex_lock(&f->lock);
            if (f->touch_count < TOUCHES_MAX) f->touches[f->touch_count++] = (touch_event){ down, x, y, pf_ms() };
            pthread_mutex_unlock(&f->lock);
            pf_tell(f, 0);
        }
        pf_sleep_ms(20);
    }
    return NULL;
}

/* ---- start ---- */

static void load(pf_frame *f)
{
    const pf_store *store = f->port->store;
    char text[16];
    pf_options_load(store, &f->options);
    pf_phones_load(store, &f->phones);
    if (pf_wifi_load(store, &f->wifi)) memset(&f->wifi, 0, sizeof f->wifi);
    f->greeted = !store->get(store->ctx, "greeted", text, sizeof text) && text[0];
    if (store->get(store->ctx, "id", text, sizeof text) || strlen(text) != 6) {
        uint8_t r[3];
        f->port->random(f->port->ctx, r, sizeof r);
        snprintf(text, sizeof text, "%02x%02x%02x", r[0], r[1], r[2]);
        store->set(store->ctx, "id", text);
    }
    snprintf(f->id, sizeof f->id, "%s", text);
    f->port->random(f->port->ctx, &f->seed, sizeof f->seed);
    strcpy(f->host, "photoframe");
}

bool pf_screen_init(pf_frame *f);

pf_err pf_frame_start(pf_port *port, pf_frame **out)
{
    pf_frame *f = calloc(1, sizeof *f);
    if (!f) return PF_ERR_NO_MEMORY;
    f->port = port;
    pf_sign_init(&f->wake);
    pf_sign_init(&f->card_sign);
    pf_sign_init(&f->net_sign);
    pf_sign_init(&f->mail_sign);
    pthread_mutex_init(&f->lock, NULL);
    pthread_mutex_init(&f->library_lock, NULL);
    pthread_mutex_init(&f->decode_lock, NULL);
    pthread_mutex_init(&f->mailbox_lock, NULL);
    load(f);
    pf_new_code(f);
    pf_screen_init(f);
    pf_mailbox_start(f);
    pf_update_check_in(f);
    if (port->http_test) f->http = *(const pf_http_config *)port->http_test;
    f->http.ctx = f;
    f->http.handle = pf_api_handle;
    pf_err err = pf_http_start(&f->http, &port->http_port, port->workers, port->only_this_computer);
    bool all = pf_start_thread("card", 12288, card_thread, f) && pf_start_thread("net", 8192, net_thread, f) &&
               pf_start_thread("touch", 4096, touch_thread, f) && pf_start_thread("mailbox", 16384, pf_mailbox_thread, f);
    *out = f;
    return err ? err : all ? PF_OK : PF_ERR_NO_MEMORY;
}

/* ---- for the tests ---- */

void pf_frame_look(pf_frame *f, pf_ui *out, pf_hangs *hangs)
{
    pthread_mutex_lock(&f->lock);
    *out = f->seen;
    *hangs = f->seen_hangs;
    pthread_mutex_unlock(&f->lock);
}

void pf_frame_scan(pf_frame *f)
{
    pthread_mutex_lock(&f->lock);
    uint32_t before = f->scans;
    f->scan_wanted = true;
    pthread_mutex_unlock(&f->lock);
    pf_sign_give(&f->card_sign);
    for (bool done = false; !done;) {
        pf_sleep_ms(2);
        pthread_mutex_lock(&f->lock);
        done = (f->scans != before && !f->scan_wanted && !f->scanning) || f->card != CARD_OK;
        pthread_mutex_unlock(&f->lock);
    }
}

void pf_frame_forget_phones(pf_frame *f)
{
    pthread_mutex_lock(&f->lock);
    f->phones.count = 0;
    pf_phones_save(f->port->store, &f->phones);
    pthread_mutex_unlock(&f->lock);
}

void pf_frame_collect(pf_frame *f) { pf_mailbox_collect(f); }
