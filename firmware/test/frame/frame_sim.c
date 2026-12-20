/* The whole frame on a computer: the real web server, screens, slideshow,
 * library, mailbox and update code. Only the hardware is pretended, and that is
 * what this file does. A folder plays the memory card.
 *
 *   build/frame_sim --card DIR --memory FILE [--port N] [--control N] [--code 123456] [--speed N]
 *
 * It prints the two ports it got. The second one is for the tests: it looks at
 * the screen, puts a finger on it, pulls out the card and so on. */
#include <arpa/inet.h>
#include <dirent.h>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include "pf_crypto.h"
#include "pf_frame.h"
#include "pf_fs_posix.h"
#include "pf_http.h"
#include "pf_json.h"
#include "pf_time.h"
#include "png.h"

#define W 800
#define H 1280

static struct {
    pthread_mutex_t lock;
    char card_dir[700], memory[700], update_file[700];
    pf_card_found card;
    uint64_t free_bytes;       /* pretend this is left on the card, UINT64_MAX for the truth */
    int light;
    const uint16_t *visible;
    uint64_t visible_sum;
    long shown, trouble;
    char trouble_text[200];
    bool finger;
    uint16_t x, y;
    char wifi[33];             /* joined */
    char wifi_there[33];       /* the network that answers, its password is "correct horse" */
    bool wifi_broken;
    char announced[65];
    int announcements;
    int64_t clock;             /* 0: not known, -1: the real one */
    bool offline, lose_answer, drop_next;
    long bytes_per_second;
    long update_written, update_limit;
    int kept, restarts;
    FILE *update;
} sim = { .lock = PTHREAD_MUTEX_INITIALIZER, .free_bytes = UINT64_MAX, .light = -1, .clock = -1, .wifi_there = "Home", .update_limit = -1 };

#define LOCK pthread_mutex_lock(&sim.lock)
#define UNLOCK pthread_mutex_unlock(&sim.lock)

static pf_frame *frame;
static uint16_t *pictures[3];

static void trouble(const char *text)
{
    sim.trouble++;
    snprintf(sim.trouble_text, sizeof sim.trouble_text, "%s", text);
    fprintf(stderr, "TROUBLE: %s\n", text);
}

/* ---- screen ---- */

static uint64_t sum(const uint16_t *p)
{
    uint64_t h = 1469598103934665603u, v;
    for (size_t i = 0; i < W * H / 4; i++) {
        memcpy(&v, p + i * 4, 8);
        h = (h ^ v) * 1099511628211u;
    }
    return h;
}

static void show(void *ctx, const uint16_t *picture)
{
    (void)ctx;
    LOCK;
    /* What is on the screen must not be drawn on while it can be seen. */
    if (sim.visible && sim.visible != picture && sum(sim.visible) != sim.visible_sum) trouble("a picture changed while it was on the screen");
    if (sim.visible == picture && sum(picture) != sim.visible_sum) trouble("drew into the picture on the screen");
    sim.visible = picture;
    sim.visible_sum = sum(picture);
    sim.shown++;
    UNLOCK;
    pf_sleep_ms(5);
}

static void light(void *ctx, int percent) { (void)ctx; LOCK; sim.light = percent; UNLOCK; }

static bool touch(void *ctx, uint16_t *x, uint16_t *y)
{
    (void)ctx;
    LOCK;
    bool down = sim.finger;
    *x = sim.x;
    *y = sim.y;
    UNLOCK;
    return down;
}

/* ---- card ---- */

static pf_posix_card folder;
static pf_fs real, card;

static bool gone(void)
{
    LOCK;
    bool yes = sim.card != PF_CARD_OK;
    UNLOCK;
    return yes;
}
static uint64_t pretend_free(void) { LOCK; uint64_t n = sim.free_bytes; UNLOCK; return n; }

#define IF_THERE(call) (gone() ? PF_ERR_IO : (call))
static pf_err c_open(void *c, const char *p, pf_open_mode m, void **f) { return IF_THERE(real.open(c, p, m, f)); }
static pf_err c_read(void *c, void *f, void *b, size_t n, size_t *g) { return IF_THERE(real.read(c, f, b, n, g)); }
static pf_err c_write(void *c, void *f, const void *b, size_t n) { return IF_THERE(real.write(c, f, b, n)); }
static pf_err c_seek(void *c, void *f, uint32_t o) { return IF_THERE(real.seek(c, f, o)); }
static pf_err c_sync(void *c, void *f) { return IF_THERE(real.sync(c, f)); }
static pf_err c_close(void *c, void *f) { pf_err e = real.close(c, f); return IF_THERE(e); }
static pf_err c_stat(void *c, const char *p, pf_dirent *d) { return IF_THERE(real.stat(c, p, d)); }
static pf_err c_rename(void *c, const char *a, const char *b) { return IF_THERE(real.rename(c, a, b)); }
static pf_err c_remove(void *c, const char *p) { return IF_THERE(real.remove(c, p)); }
static pf_err c_mkdir(void *c, const char *p) { return IF_THERE(real.mkdir(c, p)); }
static pf_err c_opendir(void *c, const char *p, void **d) { return IF_THERE(real.opendir(c, p, d)); }
static pf_err c_readdir(void *c, void *d, pf_dirent *o) { return IF_THERE(real.readdir(c, d, o)); }
static void c_closedir(void *c, void *d) { real.closedir(c, d); }
static pf_err c_space(void *c, uint64_t *t, uint64_t *f)
{
    pf_err e = IF_THERE(real.space(c, t, f));
    uint64_t n = pretend_free();
    if (!e && n != UINT64_MAX) *f = n + 8u * 1024 * 1024;  /* the library keeps 8 MB for itself */
    return e;
}

static pf_card_found card_mount(void *ctx, const pf_fs **fs)
{
    (void)ctx;
    LOCK;
    pf_card_found found = sim.card;
    UNLOCK;
    if (found) return found;
    pf_fs_posix_init(&real, &folder, sim.card_dir);
    card = (pf_fs){ .ctx = real.ctx, .open = c_open, .read = c_read, .write = c_write, .seek = c_seek, .sync = c_sync,
                    .close = c_close, .stat = c_stat, .rename = c_rename, .remove = c_remove, .mkdir = c_mkdir,
                    .opendir = c_opendir, .readdir = c_readdir, .closedir = c_closedir, .space = c_space };
    *fs = &card;
    return PF_CARD_OK;
}

static bool card_there(void *ctx) { (void)ctx; return !gone(); }
static void card_unmount(void *ctx) { (void)ctx; }

/* Only ever used on the folder that a test made for itself. */
static void empty_folder(const char *path)
{
    DIR *d = opendir(path);
    char inside[1800];
    for (struct dirent *e; d && (e = readdir(d));) {
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
        snprintf(inside, sizeof inside, "%s/%s", path, e->d_name);
        struct stat s;
        if (lstat(inside, &s)) continue;
        if (S_ISDIR(s.st_mode)) {
            empty_folder(inside);
            rmdir(inside);
        } else {
            unlink(inside);
        }
    }
    if (d) closedir(d);
}

static pf_err card_erase(void *ctx)
{
    (void)ctx;
    LOCK;
    bool dead = sim.card == PF_CARD_MISSING || sim.card == PF_CARD_SILENT;
    UNLOCK;
    if (dead) return PF_ERR_IO;
    char mark[800];
    snprintf(mark, sizeof mark, "%s/.this-is-a-test-card", sim.card_dir);
    if (access(mark, F_OK)) {
        trouble("will not empty a folder that no test made");
        return PF_ERR_IO;
    }
    empty_folder(sim.card_dir);
    close(open(mark, O_CREAT | O_WRONLY, 0600));
    LOCK;
    sim.card = PF_CARD_OK;
    UNLOCK;
    return PF_OK;
}

/* ---- Wi-Fi ---- */

static int wifi_scan(void *ctx, pf_network *out, int max)
{
    static const pf_network around[] = {
        { "Home", -48, true }, { "Garcia family", -60, true }, { "Library guests", -68, false },
        { "TP-Link_4F2A", -74, true }, { "Café Zoë", -81, true }, { "DIRECT-printer", -84, true },
    };
    (void)ctx;
    LOCK;
    bool broken = sim.wifi_broken;
    UNLOCK;
    pf_sleep_ms(30);
    int n = (int)(sizeof around / sizeof *around);
    if (n > max) n = max;
    memcpy(out, around, (size_t)n * sizeof *out);
    return broken ? -1 : n;
}

static pf_wifi_result wifi_join(void *ctx, const char *name, const char *password, const atomic_bool *stop)
{
    (void)ctx;
    for (int i = 0; i < 10 && !atomic_load(stop); i++) pf_sleep_ms(10);
    LOCK;
    pf_wifi_result r = sim.wifi_broken ? PF_WIFI_BROKEN : strcmp(name, sim.wifi_there) ? PF_WIFI_NO_ANSWER :
                       strcmp(password, "correct horse") ? PF_WIFI_WRONG_PASSWORD : PF_WIFI_JOINED;
    snprintf(sim.wifi, sizeof sim.wifi, "%s", r ? "" : name);
    UNLOCK;
    return r;
}

static bool wifi_status(void *ctx, int *rssi)
{
    (void)ctx;
    LOCK;
    bool on = sim.wifi[0] && !strcmp(sim.wifi, sim.wifi_there) && !sim.wifi_broken;
    UNLOCK;
    *rssi = on ? -52 : 0;
    return on;
}

static void announce(void *ctx, const char *id, const char *name, char host[33])
{
    (void)ctx; (void)id;
    strcpy(host, "photoframe");
    LOCK;
    snprintf(sim.announced, sizeof sim.announced, "%s", name);
    sim.announcements++;
    UNLOCK;
}

/* Only what the tests' mailbox on this computer needs: no encryption. */
static void web(void *ctx, pf_web_call *c)
{
    (void)ctx;
    char host[64], head[2048];
    const char *at = strncmp(c->url, "http://", 7) ? NULL : c->url + 7, *path = at ? strchr(at, '/') : NULL;
    c->status = 0;
    c->got = 0;
    if (!path || (size_t)(path - at) >= sizeof host) return;
    memcpy(host, at, (size_t)(path - at));
    host[path - at] = '\0';
    char *colon = strchr(host, ':');
    struct sockaddr_in a = { .sin_family = AF_INET, .sin_port = htons((uint16_t)(colon ? atoi(colon + 1) : 80)) };
    a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (connect(fd, (struct sockaddr *)&a, sizeof a)) { close(fd); return; }
    size_t body = c->json ? strlen(c->json) : 0;
    int n = snprintf(head, sizeof head, "%s %s HTTP/1.1\r\nHost: %s\r\nUser-Agent: %s\r\nAuthorization: Bearer %s\r\nConnection: close\r\nContent-Length: %zu\r\n\r\n%s",
                     c->method, path, host, c->agent, c->token, body, c->json ? c->json : "");
    send(fd, head, (size_t)n, 0);
    size_t cap = c->cap + 8192, got = 0;
    char *all = malloc(cap + 1);
    for (ssize_t part; got < cap && (part = recv(fd, all + got, cap - got, 0)) > 0;) got += (size_t)part;
    close(fd);
    all[got] = '\0';
    char *end = strstr(all, "\r\n\r\n");
    if (end) {
        c->status = atoi(all + 9);
        size_t left = got - (size_t)(end + 4 - all);
        c->got = left < c->cap ? left : c->cap;
        memcpy(c->out, end + 4, c->got);
    }
    free(all);
}

/* ---- memory, chance, time, updates ---- */

static pf_store store;
static struct { char key[16], text[6000]; } kept[24];

static pf_err store_get(void *ctx, const char *key, char *out, size_t cap)
{
    (void)ctx;
    for (size_t i = 0; i < sizeof kept / sizeof *kept; i++)
        if (!strcmp(kept[i].key, key)) return (size_t)snprintf(out, cap, "%s", kept[i].text) < cap ? PF_OK : PF_ERR_TOO_LARGE;
    return PF_ERR_NOT_FOUND;
}

static void store_load(void)
{
    FILE *f = fopen(sim.memory, "rb");
    char line[6100];
    for (size_t i = 0; f && i < sizeof kept / sizeof *kept && fgets(line, sizeof line, f); i++) {
        line[strcspn(line, "\n")] = '\0';
        char *tab = strchr(line, '\t');
        if (!tab) break;
        snprintf(kept[i].key, sizeof kept[i].key, "%.*s", (int)(tab - line), line);
        snprintf(kept[i].text, sizeof kept[i].text, "%s", tab + 1);
    }
    if (f) fclose(f);
}

static pf_err store_set(void *ctx, const char *key, const char *text)
{
    (void)ctx;
    size_t n = sizeof kept / sizeof *kept, i = 0;
    LOCK;
    /* As on the chip: short keys, and no more than 4000 bytes in one text. */
    if (strlen(key) > 15 || strlen(text) >= 4000) trouble("too long for the memory of the chip");
    while (i < n && kept[i].key[0] && strcmp(kept[i].key, key)) i++;
    if (i < n) {
        snprintf(kept[i].key, sizeof kept[i].key, "%s", key);
        snprintf(kept[i].text, sizeof kept[i].text, "%s", text);
    }
    FILE *f = fopen(sim.memory, "wb");
    for (i = 0; f && i < n && kept[i].key[0]; i++) fprintf(f, "%s\t%s\n", kept[i].key, kept[i].text);
    if (f) fclose(f);
    UNLOCK;
    pf_sleep_ms(5);  /* flash is slow, and others go on meanwhile */
    return f ? PF_OK : PF_ERR_IO;
}

static void chance(void *ctx, void *out, size_t n)
{
    (void)ctx;
    FILE *f = fopen("/dev/urandom", "rb");
    if (!f || fread(out, 1, n, f) != n) abort();
    fclose(f);
}

static int64_t clock_now(void *ctx)
{
    (void)ctx;
    LOCK;
    int64_t t = sim.clock;
    UNLOCK;
    return t < 0 ? (int64_t)time(NULL) : t;
}

static pf_err update_begin(void *ctx, uint32_t size)
{
    (void)ctx; (void)size;
    sim.update = fopen(sim.update_file, "wb");
    sim.update_written = 0;
    return sim.update ? PF_OK : PF_ERR_IO;
}
static pf_err update_write(void *ctx, const void *data, size_t n)
{
    (void)ctx;
    if (sim.update_limit >= 0 && sim.update_written + (long)n > sim.update_limit) return PF_ERR_IO;
    sim.update_written += (long)n;
    return fwrite(data, 1, n, sim.update) == n ? PF_OK : PF_ERR_IO;
}
static pf_err update_finish(void *ctx) { (void)ctx; return fclose(sim.update) ? PF_ERR_IO : PF_OK; }
static void update_keep(void *ctx) { (void)ctx; LOCK; sim.kept++; UNLOCK; }
static void restart(void *ctx)
{
    (void)ctx;
    LOCK;
    sim.restarts++;
    UNLOCK;
    for (;;) pf_sleep_ms(1000);
}
static void alive(void *ctx) { (void)ctx; }

/* ---- a bad network ---- */

static long receive(void *ctx, pf_request *r, void *buf, size_t n)
{
    (void)ctx;
    LOCK;
    bool off = sim.offline, drop = sim.drop_next && r->length > 100000 && r->left < r->length / 2;
    long speed = sim.bytes_per_second;
    if (drop) sim.drop_next = false;
    UNLOCK;
    if (off || drop) return -1;
    if (speed && n > (size_t)speed / 20) n = (size_t)speed / 20;
    long got = (long)recv(r->fd, buf, n, 0);
    if (speed) pf_sleep_ms(50);
    return got;
}

static bool may_answer(void *ctx, pf_request *r)
{
    (void)ctx;
    LOCK;
    bool yes = !sim.offline;
    if (sim.lose_answer && !strcmp(r->method, "POST") && !strcmp(r->path, "/api/v1/photos")) yes = sim.lose_answer = false;
    UNLOCK;
    return yes;
}

/* ---- the remote control for the tests ---- */

static void finger(bool down, pf_point viewer, pf_hangs hangs, const pf_panel *panel)
{
    pf_view view = pf_view_of(panel, hangs);
    pf_point p = pf_view_to_panel(&view, viewer);
    LOCK;
    sim.x = (uint16_t)p.x;
    sim.y = (uint16_t)p.y;
    sim.finger = down;
    UNLOCK;
    pf_sleep_ms(70);
}

static void answer_text(pf_request *r, int status, const char *text) { pf_answer(r, status, "text/plain", text, strlen(text)); }

static pf_err collect_json(void *ctx, const void *data, size_t n)
{
    char *out = ctx;
    size_t have = strlen(out);
    if (have + n >= 65536) return PF_ERR_TOO_LARGE;
    memcpy(out + have, data, n);
    out[have + n] = '\0';
    return PF_OK;
}

static const pf_panel panel = { W, H, 90, 180 };

static void state(pf_request *r)
{
    pf_ui ui;
    pf_hangs hangs;
    static pf_element e[PF_ELEMENTS_MAX];
    char *out = calloc(1, 65536);
    pf_json_writer w;
    pf_frame_look(frame, &ui, &hangs);
    pf_view view = pf_view_of(&panel, hangs);
    int n = ui.screen == PF_UI_PHOTOS ? 0 : pf_ui_layout(&ui, view.width, view.height, e);
    pf_jw_init(&w, collect_json, out);
    pf_jw_raw(&w, "{\"screen\":"); pf_jw_string(&w, pf_ui_name(ui.screen));
    pf_jw_raw(&w, ",\"hangs\":"); pf_jw_string(&w, pf_hangs_name(hangs));
    pf_jw_raw(&w, ",\"code\":"); pf_jw_string(&w, ui.code);
    pf_jw_raw(&w, ",\"link\":"); pf_jw_string(&w, ui.link);
    pf_jw_raw(&w, ",\"typed\":"); pf_jw_string(&w, ui.typed);
    LOCK;
    pf_jw_raw(&w, ",\"light\":"); pf_jw_int(&w, sim.light);
    pf_jw_raw(&w, ",\"shown\":"); pf_jw_int(&w, sim.shown);
    pf_jw_raw(&w, ",\"sum\":"); pf_jw_int(&w, (int64_t)(sim.visible_sum >> 1));
    pf_jw_raw(&w, ",\"trouble\":"); pf_jw_string(&w, sim.trouble_text);
    pf_jw_raw(&w, ",\"wifi\":"); pf_jw_string(&w, sim.wifi);
    pf_jw_raw(&w, ",\"announced\":"); pf_jw_string(&w, sim.announced);
    pf_jw_raw(&w, ",\"kept\":"); pf_jw_int(&w, sim.kept);
    pf_jw_raw(&w, ",\"restarts\":"); pf_jw_int(&w, sim.restarts);
    UNLOCK;
    pf_jw_raw(&w, ",\"texts\":[");
    for (int i = 0, some = 0; i < n; i++) {
        if (!e[i].text[0]) continue;
        if (some++) pf_jw_raw(&w, ",");
        pf_jw_string(&w, e[i].text);
    }
    pf_jw_raw(&w, "]}");
    pf_jw_flush(&w);
    pf_answer(r, 200, "application/json", out, strlen(out));
    free(out);
}

static void tap(pf_request *r)
{
    char text[200];
    pf_ui ui;
    pf_hangs hangs;
    static pf_element e[PF_ELEMENTS_MAX];
    pf_frame_look(frame, &ui, &hangs);
    pf_view view = pf_view_of(&panel, hangs);
    pf_point p = { view.width / 2, view.height / 2 };
    if (pf_request_query(r, "text", text, sizeof text)) {
        int n = pf_ui_layout(&ui, view.width, view.height, e), i = 0;
        while (i < n && (strcmp(e[i].text, text) || !e[i].action)) i++;
        if (ui.screen == PF_UI_PHOTOS || i == n) {
            answer_text(r, 404, "no such button on the screen");
            return;
        }
        p = (pf_point){ e[i].x + e[i].w / 2, e[i].y + e[i].h / 2 };
    }
    finger(true, p, hangs, &panel);
    finger(false, p, hangs, &panel);
    answer_text(r, 200, "ok");
}

static void swipe(pf_request *r)
{
    char text[20];
    pf_ui ui;
    pf_hangs hangs;
    pf_frame_look(frame, &ui, &hangs);
    pf_view view = pf_view_of(&panel, hangs);
    int dx = pf_request_query(r, "dx", text, sizeof text) ? atoi(text) : 0;
    pf_point a = { view.width / 2 - dx / 2, view.height / 2 }, b = { view.width / 2 + dx / 2, view.height / 2 + 10 };
    finger(true, a, hangs, &panel);
    finger(true, b, hangs, &panel);
    finger(false, b, hangs, &panel);
    answer_text(r, 200, "ok");
}

static void set(pf_request *r)
{
    char v[200];
    LOCK;
    if (pf_request_query(r, "card", v, sizeof v))
        sim.card = !strcmp(v, "ok") ? PF_CARD_OK : !strcmp(v, "missing") ? PF_CARD_MISSING : !strcmp(v, "wrong") ? PF_CARD_WRONG : PF_CARD_SILENT;
    if (pf_request_query(r, "free", v, sizeof v)) sim.free_bytes = v[0] == '-' ? UINT64_MAX : strtoull(v, NULL, 10);
    if (pf_request_query(r, "clock", v, sizeof v)) sim.clock = strtoll(v, NULL, 10);
    if (pf_request_query(r, "offline", v, sizeof v)) sim.offline = atoi(v);
    if (pf_request_query(r, "drop", v, sizeof v)) sim.drop_next = atoi(v);
    if (pf_request_query(r, "lose", v, sizeof v)) sim.lose_answer = atoi(v);
    if (pf_request_query(r, "speed", v, sizeof v)) sim.bytes_per_second = atol(v);
    if (pf_request_query(r, "router", v, sizeof v)) snprintf(sim.wifi_there, sizeof sim.wifi_there, "%.32s", v);
    if (pf_request_query(r, "broken", v, sizeof v)) sim.wifi_broken = atoi(v);
    if (pf_request_query(r, "update_limit", v, sizeof v)) sim.update_limit = atol(v);
    UNLOCK;
    answer_text(r, 200, "ok");
}

static void control(void *ctx, pf_request *r)
{
    (void)ctx;
    char file[700];
    if (!strcmp(r->path, "/state")) state(r);
    else if (!strcmp(r->path, "/tap")) tap(r);
    else if (!strcmp(r->path, "/swipe")) swipe(r);
    else if (!strcmp(r->path, "/set")) set(r);
    else if (!strcmp(r->path, "/scan")) { pf_frame_scan(frame); answer_text(r, 200, "ok"); }
    else if (!strcmp(r->path, "/collect")) { pf_frame_collect(frame); answer_text(r, 200, "ok"); }
    else if (!strcmp(r->path, "/forget")) { pf_frame_forget_phones(frame); answer_text(r, 200, "ok"); }
    else if (!strcmp(r->path, "/screen") && pf_request_query(r, "file", file, sizeof file)) {
        pf_ui ui;
        pf_hangs hangs;
        pf_frame_look(frame, &ui, &hangs);
        LOCK;
        pf_canvas c = pf_canvas_of((uint16_t *)sim.visible, &panel, hangs);
        bool ok = sim.visible && save_png(file, &c);
        UNLOCK;
        answer_text(r, ok ? 200 : 500, ok ? "ok" : "no picture");
    } else answer_text(r, 404, "?");
}

int main(int argc, char **argv)
{
    static pf_http_config remote = { .handle = control };
    static const pf_http_config tricks = { .receive = receive, .may_answer = may_answer };
    static pf_port port = {
        .version = "0.9.0", .chip_revision = 103, .decode_memory = 12u * 1024 * 1024, .store = &store, .panel = { W, H, 90, 180 },
        .show = show, .light = light, .touch = touch, .card_mount = card_mount, .card_there = card_there,
        .card_unmount = card_unmount, .card_erase = card_erase, .wifi_scan = wifi_scan, .wifi_join = wifi_join,
        .wifi_status = wifi_status, .announce = announce, .web = web, .random = chance, .time = clock_now,
        .update_begin = update_begin, .update_write = update_write, .update_finish = update_finish,
        .update_keep = update_keep, .restart = restart, .alive = alive,
        .workers = 4, .only_this_computer = true, .http_test = &tricks, .test_speed = 1,
    };
    uint16_t remote_port = 0;
    for (int i = 1; i + 1 < argc; i += 2) {
        const char *k = argv[i], *v = argv[i + 1];
        if (!strcmp(k, "--port")) port.http_port = (uint16_t)atoi(v);
        else if (!strcmp(k, "--control")) remote_port = (uint16_t)atoi(v);
        else if (!strcmp(k, "--card")) snprintf(sim.card_dir, sizeof sim.card_dir, "%s", v);
        else if (!strcmp(k, "--memory")) snprintf(sim.memory, sizeof sim.memory, "%s", v);
        else if (!strcmp(k, "--code")) port.test_code = v;
        else if (!strcmp(k, "--speed")) port.test_speed = (uint32_t)atoi(v);
        else if (!strcmp(k, "--state")) sim.card = !strcmp(v, "wrong") ? PF_CARD_WRONG : !strcmp(v, "missing") ? PF_CARD_MISSING : PF_CARD_OK;
    }
    if (!sim.card_dir[0] || !sim.memory[0]) {
        fprintf(stderr, "needs --card DIR and --memory FILE\n");
        return 2;
    }
    snprintf(sim.update_file, sizeof sim.update_file, "%.690s.update", sim.memory);
    store = (pf_store){ .get = store_get, .set = store_set };
    store_load();
    for (int i = 0; i < 3; i++) port.pictures[i] = pictures[i] = calloc(W * H, 2);
    if (pf_frame_start(&port, &frame)) {
        fprintf(stderr, "the frame did not start\n");
        return 1;
    }
    if (pf_http_start(&remote, &remote_port, 2, true)) return 1;
    printf("%u %u\n", port.http_port, remote_port);
    fflush(stdout);
    pf_frame_run(frame);
}
