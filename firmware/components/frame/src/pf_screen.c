/* The screen: which of our screens or photos is on it, and what a finger does. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pf_clock.h"
#include "pf_inner.h"

#define BEAT_MS 600
#define TOO_EARLY_MS 350     /* a touch that was meant for the screen before */
#define NIGHT_LIGHT_MS 300000
#define HELLO_MS 120000
#define SETTLE_MS 30000      /* a new version that runs this long is good */
#define SWIPE 120            /* pixels */
#define HURRY_MS 20000

/* The tests do not want to wait for minutes. */
static uint32_t patient(const pf_frame *f, uint32_t ms) { return f->port->test_speed ? ms / f->port->test_speed : ms; }

/* ---- which photo comes next ---- */

static uint32_t mix(uint32_t seed, const char *path)
{
    uint64_t h = (pf_hash_path(path) ^ seed) * 0x9E3779B97F4A7C15u;
    return (uint32_t)(h >> 32);
}

/* Shuffled, but every photo comes once before the first one comes again. Each
 * photo has a number that depends on the seed, and they are shown from the
 * smallest number to the largest. So photos can come and go at any time. */
static size_t pick_shuffled(pf_frame *f, const pf_library *lib, size_t n)
{
    for (int round = 0; round < 2; round++) {
        size_t best = n;
        uint32_t best_key = UINT32_MAX;
        for (size_t i = 0; i < n; i++) {
            const char *path = pf_library_at(lib, i)->path;
            uint32_t key = mix(f->seed, path);
            if (key > f->last_key && key <= best_key && (n == 1 || strcmp(path, f->last_pick))) {
                best = i;
                best_key = key;
            }
        }
        if (best < n) {
            f->last_key = best_key;
            return best;
        }
        f->port->random(f->port->ctx, &f->seed, sizeof f->seed);
        f->last_key = 0;
    }
    return 0;
}

static bool next_photo(void *ctx, char path[PF_PATH_MAX])
{
    pf_frame *f = ctx;
    path[0] = '\0';
    pthread_mutex_lock(&f->lock);
    if (f->arrived_count) {
        strcpy(path, f->arrived[0]);
        memmove(f->arrived, f->arrived + 1, (size_t)--f->arrived_count * sizeof *f->arrived);
    }
    bool in_order = f->options.in_order;
    pthread_mutex_unlock(&f->lock);
    if (path[0]) return true;

    /* pf_slideshow_step() runs while the library is taken. */
    const pf_library *lib = f->library;
    pf_lock_library(f);
    size_t n = pf_library_count(lib), found = n ? 0 : pf_library_found(lib);
    const char *chosen = NULL;
    if (n) {
        size_t i = in_order ? pf_library_after(lib, f->last_pick) : pick_shuffled(f, lib, n);
        chosen = pf_library_at(lib, i < n ? i : 0)->path;
    } else if (found) {
        uint32_t r;
        f->port->random(f->port->ctx, &r, sizeof r);
        chosen = pf_library_found_path(lib, r % found);
    }
    if (chosen) snprintf(path, PF_PATH_MAX, "%s", chosen);
    pf_unlock_library(f);
    if (path[0]) strcpy(f->last_pick, path);
    return path[0] != '\0';
}

static bool is_urgent(void *ctx)
{
    pf_frame *f = ctx;
    f->port->alive(f->port->ctx);
    return atomic_load(&f->urgent);
}

static void show_picture(void *ctx, const uint16_t *picture)
{
    pf_frame *f = ctx;
    f->port->show(f->port->ctx, picture);
    f->on_ours = f->on_lent = false;
}

/* For a new card, or after it was erased. */
static void start_slideshow(pf_frame *f)
{
    pthread_mutex_lock(&f->lock);
    const pf_slideshow_config config = {
        .fs = f->fs, .panel = f->port->panel, .decode_memory = f->port->decode_memory, .seconds = f->options.seconds,
        .pictures = { f->port->pictures[0], f->port->pictures[1] }, .ctx = f,
        .next = next_photo, .show = show_picture, .busy = is_urgent,
    };
    pf_slideshow_init(&f->show, &config, f->options.hangs);
    pthread_mutex_unlock(&f->lock);
    f->last_pick[0] = f->last_shown[0] = '\0';
    f->history_count = 0;
    f->last_key = 0;
}

static void remember_shown(pf_frame *f)
{
    const char *now = f->show.current;
    if (!now[0] || !strcmp(now, f->last_shown)) return;
    int max = (int)(sizeof f->history / sizeof *f->history);
    if (f->last_shown[0] && !f->going_back) {
        if (f->history_count == max) {
            memmove(f->history, f->history + 1, sizeof f->history - sizeof *f->history);
            f->history_count--;
        }
        strcpy(f->history[f->history_count++], f->last_shown);
    }
    f->going_back = false;
    strcpy(f->last_shown, now);
}

/* ---- our own screens ---- */

static void set_light(pf_frame *f, int percent)
{
    if (f->light == percent) return;
    f->light = percent;
    f->port->light(f->port->ctx, percent);
}

static void publish(pf_frame *f)
{
    pthread_mutex_lock(&f->lock);
    f->seen = f->ui;
    f->seen_hangs = f->ui.screen == PF_UI_PHOTOS ? (pf_hangs)atomic_load(&f->show.shown) : f->drawn;
    f->code_on_screen = f->ui.screen == PF_UI_PAIR;
    if (f->code_on_screen) f->code_seen = pf_ms() | 1;
    pthread_mutex_unlock(&f->lock);
}

static void draw(pf_frame *f)
{
    pthread_mutex_lock(&f->lock);
    pf_hangs hangs = f->options.hangs;
    memcpy(f->ui.code, f->code, sizeof f->ui.code);
    snprintf(f->ui.link, sizeof f->ui.link, "http://%.30s.local/#c=%.6s", f->host, f->code);
    memcpy(f->ui.phone, f->phone, sizeof f->ui.phone);
    memcpy(f->ui.new_version, f->new_version, sizeof f->ui.new_version);
    f->ui.found = f->found;
    f->ui.percent = f->update_percent;
    f->ui.wifi_on = f->wifi_on;
    if (f->ui.screen == PF_UI_MENU) memcpy(f->ui.wifi, f->wifi.name, sizeof f->ui.wifi);
    pthread_mutex_unlock(&f->lock);
    /* Never draw into the picture that can be seen. There is one of our own, and
     * the slideshow has one to spare. */
    uint16_t *picture = f->on_lent || !f->on_ours ? f->port->pictures[2] : pf_slideshow_lend(&f->show);
    pf_canvas c = pf_canvas_of(picture, &f->port->panel, hangs);
    pf_ui_draw(&f->ui, &c);
    f->port->show(f->port->ctx, picture);
    f->on_lent = picture != f->port->pictures[2];
    f->on_ours = true;
    f->drawn = hangs;
    f->dirty = false;
    publish(f);
}

/* flow: someone asked for it, so it stays until they are done. */
static void open_screen(pf_frame *f, pf_screen screen, bool flow)
{
    f->flow = flow;
    if (f->ui.screen == screen) return;
    pf_ui_show(&f->ui, screen);
    f->opened = pf_ms();
    if (screen == PF_UI_PAIR) {
        pthread_mutex_lock(&f->lock);
        if (!f->code_seen || pf_ms() - f->code_seen > 120000) pf_new_code(f);
        if (flow) {
            f->wrong_rounds = 0;
            f->pair_shut = false;
        }
        pthread_mutex_unlock(&f->lock);
    }
    f->dirty = true;
}

static void back_to_photos(pf_frame *f)
{
    f->ui.screen = PF_UI_PHOTOS;
    f->ui.pressed = -1;
    f->flow = f->dirty = false;
    if (f->on_ours) {
        if (!pf_slideshow_resume(&f->show) && f->on_lent) {
            /* The slideshow will need its picture before it has one to show. */
            memcpy(f->port->pictures[2], pf_slideshow_lend(&f->show),
                   (size_t)f->port->panel.width * f->port->panel.height * sizeof(uint16_t));
            f->port->show(f->port->ctx, f->port->pictures[2]);
            f->on_lent = false;
        }
    }
    publish(f);
}

/* What belongs on the screen when nobody has asked for anything. */
static pf_screen usual_screen(pf_frame *f)
{
    size_t photos = 0;
    pf_library *lib = pf_take_library(f);
    if (lib) {
        pf_lock_library(f);
        photos = pf_library_count(lib);
        if (!photos) photos = pf_library_found(lib);
        pf_unlock_library(f);
        pf_give_library(f);
    }
    pthread_mutex_lock(&f->lock);
    card_state card = f->card;
    bool known = f->wifi.name[0], on = f->wifi_on, phones = f->phones.count > 0, scanning = f->scanning;
    if (f->arrived_count) photos++;
    pthread_mutex_unlock(&f->lock);

    if (!known && !f->greeted) {
        /* A frame that only ever gets a card works as well. */
        if (!photos || pf_ms() - f->last_touch < patient(f, HELLO_MS)) return PF_UI_HELLO;
    }
    switch (card) {
    case CARD_LOOKING: return PF_UI_LOOKING;
    case CARD_MISSING: return PF_UI_NO_CARD;
    case CARD_WRONG: return PF_UI_WRONG_CARD;
    case CARD_SILENT: return PF_UI_CARD_TROUBLE;
    case CARD_ERASING: return PF_UI_ERASING;
    case CARD_OK: break;
    }
    if (photos) return PF_UI_PHOTOS;
    if (scanning) return PF_UI_LOOKING;
    return on && !phones && !f->pair_put_off ? PF_UI_PAIR : PF_UI_NO_PHOTOS;
}

/* How long a screen stays when nobody touches it, 0 for ever. */
static uint32_t patience(pf_screen screen)
{
    switch (screen) {
    case PF_UI_ERASING: case PF_UI_UPDATING: return 0;
    case PF_UI_PAIRED: case PF_UI_ERASED: return 20000;
    case PF_UI_MENU: case PF_UI_ERASE: case PF_UI_UPDATED: return 30000;
    case PF_UI_PAIR: case PF_UI_UPDATE_FAILED: return 300000;
    case PF_UI_UPDATE: return 600000;
    default: return 180000;
    }
}

static void do_not_erase(pf_frame *f)
{
    pthread_mutex_lock(&f->lock);
    f->erase_asked = 0;
    pthread_mutex_unlock(&f->lock);
}

/* ---- what buttons do ---- */

static void look_for_wifi(pf_frame *f)
{
    pthread_mutex_lock(&f->lock);
    f->scan_networks = true;
    pthread_mutex_unlock(&f->lock);
    atomic_store(&f->net_stop, true);
    pf_sign_give(&f->net_sign);
    open_screen(f, PF_UI_WIFI_SEARCH, true);
}

static void join_wifi(pf_frame *f)
{
    pthread_mutex_lock(&f->lock);
    strcpy(f->join.name, f->ui.wifi);
    strcpy(f->join.password, f->ui.typed);
    f->join_wanted = true;
    f->news &= ~(unsigned)NEWS_WIFI;
    pthread_mutex_unlock(&f->lock);
    f->todo &= ~(unsigned)NEWS_WIFI;
    atomic_store(&f->net_stop, true);
    pf_sign_give(&f->net_sign);
    open_screen(f, PF_UI_WIFI_JOINING, true);
}

static void turn(pf_frame *f)
{
    const pf_store *store = f->port->store;
    pthread_mutex_lock(&f->lock);
    pf_options new = f->options;
    new.hangs = new.hangs == PF_LANDSCAPE ? PF_PORTRAIT : PF_LANDSCAPE;
    if (!pf_slideshow_hang(&f->show, store, pf_hangs_name(new.hangs))) f->options = new;
    pthread_mutex_unlock(&f->lock);
    f->dirty = true;
}

static void leave(pf_frame *f)
{
    if (f->ui.screen == PF_UI_HELLO) {
        f->greeted = true;
        f->port->store->set(f->port->store->ctx, "greeted", "yes");
    }
    if (f->ui.screen == PF_UI_PAIR || f->ui.screen == PF_UI_PAIRED) f->pair_put_off = true;
    f->flow = false;
}

static void press(pf_frame *f, const pf_element *e, const pf_view *view)
{
    pf_ui *ui = &f->ui;
    f->dirty = true;
    if (pf_ui_act(ui, e, view->width, view->height)) return;
    switch (e->action) {
    case PF_ACT_WIFI: look_for_wifi(f); break;
    case PF_ACT_LATER: leave(f); break;
    case PF_ACT_PICK:
        strcpy(ui->wifi, ui->networks[e->value].name);
        ui->typed[0] = '\0';
        ui->shift = ui->signs = false;
        if (ui->networks[e->value].locked) open_screen(f, PF_UI_WIFI_PASSWORD, true);
        else join_wifi(f);
        break;
    case PF_ACT_UNLISTED:
        ui->typed[0] = '\0';
        ui->shift = ui->signs = false;
        open_screen(f, PF_UI_WIFI_NAME, true);
        break;
    case PF_ACT_LIST: open_screen(f, PF_UI_WIFI_LIST, true); break;
    case PF_ACT_PASSWORD: open_screen(f, PF_UI_WIFI_PASSWORD, true); break;
    case PF_ACT_ENTER:
        if (ui->screen == PF_UI_WIFI_NAME) {
            snprintf(ui->wifi, sizeof ui->wifi, "%.32s", ui->typed);
            ui->typed[0] = '\0';
            open_screen(f, PF_UI_WIFI_PASSWORD, true);
        } else {
            join_wifi(f);
        }
        break;
    case PF_ACT_PAIR:
        if (ui->wifi_on) open_screen(f, PF_UI_PAIR, true);
        else look_for_wifi(f);
        break;
    case PF_ACT_TURN: turn(f); break;
    case PF_ACT_ASK_ERASE: open_screen(f, PF_UI_ERASE, true); break;
    case PF_ACT_ERASE:
        pthread_mutex_lock(&f->lock);
        f->erase_wanted = true;
        f->erase_asked = 0;
        pthread_mutex_unlock(&f->lock);
        pf_sign_give(&f->card_sign);
        open_screen(f, PF_UI_ERASING, true);
        break;
    case PF_ACT_KEEP:
        do_not_erase(f);
        f->flow = false;
        break;
    case PF_ACT_INSTALL:
        pthread_mutex_lock(&f->lock);
        f->update_wanted = true;
        f->update_percent = 0;
        pthread_mutex_unlock(&f->lock);
        pf_sign_give(&f->card_sign);
        open_screen(f, PF_UI_UPDATING, true);
        break;
    default: break;
    }
}

static void touch_photos(pf_frame *f, const touch_event *t)
{
    if (t->down) return;
    pf_point a = pf_slideshow_touch(&f->show, f->down.x, f->down.y), b = pf_slideshow_touch(&f->show, t->x, t->y);
    int dx = b.x - a.x, dy = b.y - a.y;
    if (abs(dx) > SWIPE && abs(dx) > 2 * abs(dy)) {
        if (dx < 0) {
            pf_slideshow_skip(&f->show, NULL);
        } else if (f->history_count) {
            f->going_back = true;
            pf_slideshow_skip(&f->show, f->history[--f->history_count]);
        }
    } else if (abs(dx) < SWIPE / 2 && abs(dy) < SWIPE / 2) {
        open_screen(f, PF_UI_MENU, true);
    }
}

static void touch_screen(pf_frame *f, const touch_event *t)
{
    pf_view view = pf_view_of(&f->port->panel, f->drawn);
    pf_point p = pf_panel_to_view(&view, (pf_point){ t->x, t->y });
    pf_element e;
    int hit = pf_ui_hit(&f->ui, view.width, view.height, p.x, p.y, &e);
    if (t->down) {
        if (t->when - f->opened < TOO_EARLY_MS) hit = -1;
        f->dirty |= f->ui.pressed != hit;
        f->ui.pressed = hit;
        return;
    }
    int pressed = f->ui.pressed;
    f->ui.pressed = -1;
    if (pressed < 0) return;
    f->dirty = true;
    if (pressed == hit) press(f, &e, &view);
}

static void handle_touches(pf_frame *f)
{
    touch_event list[TOUCHES_MAX];
    pthread_mutex_lock(&f->lock);
    int n = f->touch_count;
    memcpy(list, f->touches, (size_t)n * sizeof *list);
    f->touch_count = 0;
    pthread_mutex_unlock(&f->lock);
    for (int i = 0; i < n; i++) {
        f->last_touch = pf_ms();
        if (list[i].down) {
            f->down = list[i];
            f->swallow = f->dark;  /* the first touch only wakes the frame */
        }
        f->finger = list[i].down;
        if (f->swallow) continue;
        if (f->ui.screen == PF_UI_PHOTOS) touch_photos(f, &list[i]);
        else touch_screen(f, &list[i]);
        if (f->dirty && i + 1 < n && f->ui.screen != PF_UI_PHOTOS) draw(f);
    }
}

/* ---- news from the other threads ---- */

static void handle_news(pf_frame *f)
{
    char gone[PF_PATH_MAX];
    pthread_mutex_lock(&f->lock);
    f->todo |= f->news;
    f->news = 0;
    uint32_t cards = f->mounts;
    pf_wifi_result joined = f->join_result;
    bool hurry = f->arrived_count > 0;
    f->show.cfg.seconds = f->options.seconds;
    pthread_mutex_unlock(&f->lock);

    if (cards != f->cards) {
        /* Perhaps another card with other photos. */
        bool ours = f->on_ours;
        uint16_t *lent = f->on_lent ? pf_slideshow_lend(&f->show) : NULL;
        if (lent || (!ours && f->show.showing)) {
            const uint16_t *now = lent ? lent : f->port->pictures[f->show.front];
            memcpy(f->port->pictures[2], now, (size_t)f->port->panel.width * f->port->panel.height * sizeof *now);
            f->port->show(f->port->ctx, f->port->pictures[2]);
            f->on_lent = false;
            f->on_ours = true;
        }
        f->cards = cards;
        start_slideshow(f);
    }
    for (bool more = true; more;) {
        pthread_mutex_lock(&f->lock);
        more = f->deleted_count > 0;
        if (more) strcpy(gone, f->deleted[--f->deleted_count]);
        pthread_mutex_unlock(&f->lock);
        if (more) pf_slideshow_forget(&f->show, gone);
    }
    /* A photo that just came in is shown at once. If there are many, the others
     * follow in the usual time. */
    if (hurry && (!f->last_hurry || pf_ms() - f->last_hurry > patient(f, HURRY_MS))) {
        char path[PF_PATH_MAX];
        if (next_photo(f, path)) pf_slideshow_skip(&f->show, path);
        f->last_hurry = pf_ms() | 1;
    }

    pf_ui *ui = &f->ui;
    unsigned todo = f->todo;
    bool calm = !f->flow && (ui->screen == PF_UI_PHOTOS || ui->screen == PF_UI_NO_PHOTOS || ui->screen == PF_UI_PAIR);
    bool busy = ui->screen == PF_UI_ERASING || ui->screen == PF_UI_UPDATING;
    if (todo & NEWS_OPTIONS) f->dirty = true;
    if (todo & NEWS_NETWORKS && ui->screen == PF_UI_WIFI_SEARCH) {
        pthread_mutex_lock(&f->lock);
        int n = f->network_count;
        if (n > 0) memcpy(ui->networks, f->networks, (size_t)n * sizeof *ui->networks);
        pthread_mutex_unlock(&f->lock);
        ui->network_count = n > 0 ? n : 0;
        open_screen(f, n < 0 ? PF_UI_WIFI_BROKEN : PF_UI_WIFI_LIST, true);
    }
    if (todo & NEWS_WIFI && ui->screen == PF_UI_WIFI_JOINING) {
        open_screen(f, joined == PF_WIFI_JOINED ? PF_UI_WIFI_JOINED : joined == PF_WIFI_WRONG_PASSWORD ? PF_UI_WIFI_WRONG :
                       joined == PF_WIFI_BROKEN ? PF_UI_WIFI_BROKEN : PF_UI_WIFI_SILENT, true);
        if (joined == PF_WIFI_JOINED) pf_wipe(ui->typed, sizeof ui->typed);
    }
    if (todo & NEWS_PHONE && (calm || ui->screen == PF_UI_PAIR || ui->screen == PF_UI_PAIRED)) {
        open_screen(f, PF_UI_PAIRED, true);
        f->opened = pf_ms();
        f->dirty = true;
    }
    if (todo & NEWS_PAIR_SHUT) {
        if (ui->screen == PF_UI_PAIR) leave(f);
        f->pair_put_off = true;
    }
    if (todo & NEWS_ERASED) {
        open_screen(f, PF_UI_ERASED, true);
        calm = false;
    }
    if (todo & NEWS_ERASE_FAILED) open_screen(f, PF_UI_ERASE_FAILED, true);
    if (todo & NEWS_ASK_ERASE && !busy) {
        /* Also in the night: whoever asked stands in front of the frame. */
        f->last_touch = pf_ms();
        open_screen(f, PF_UI_ERASE, true);
    }
    /* These can wait until nobody is using the screen. */
    unsigned later = todo & (NEWS_UPDATE | NEWS_UPDATED | NEWS_UPDATE_FAILED | NEWS_CARD_FULL);
    if (later & NEWS_UPDATE_FAILED && (calm || ui->screen == PF_UI_UPDATING)) {
        open_screen(f, PF_UI_UPDATE_FAILED, true);
        later &= ~(unsigned)NEWS_UPDATE_FAILED;
    } else if (later & NEWS_UPDATED && calm) {
        open_screen(f, PF_UI_UPDATED, true);
        later &= ~(unsigned)NEWS_UPDATED;
    } else if (later & NEWS_UPDATE && calm) {
        open_screen(f, PF_UI_UPDATE, true);
        later &= ~(unsigned)NEWS_UPDATE;
    } else if (later & NEWS_CARD_FULL && calm) {
        /* Every photo that does not fit says so. Once an hour is enough. */
        if (!f->told_full || pf_ms() - f->full_since > 3600000) open_screen(f, PF_UI_CARD_FULL, true);
        f->told_full = true;
        f->full_since = pf_ms();
        later &= ~(unsigned)NEWS_CARD_FULL;
    }
    f->todo = later;
}

/* ---- the loop ---- */

static bool is_night(pf_frame *f)
{
    pthread_mutex_lock(&f->lock);
    pf_options o = f->options;
    pthread_mutex_unlock(&f->lock);
    int64_t now = pf_now(f);
    if (!o.schedule || !now) return false;  /* better on than wrongly off */
    int64_t local = pf_local_time(pf_zone_rule(o.zone), now);
    return !pf_hours_cover(o.on, o.off, (int)(local / 60 % 1440));
}

static void choose_screen(pf_frame *f)
{
    uint32_t now = pf_ms(), stays = patient(f, patience(f->ui.screen));
    if (f->flow && stays && now - f->opened >= stays && now - f->last_touch >= stays) {
        if (f->ui.screen == PF_UI_ERASE) do_not_erase(f);
        leave(f);
    }
    if (f->flow) return;
    pf_screen usual = usual_screen(f);
    if (usual == f->ui.screen) return;
    if (usual == PF_UI_PHOTOS) back_to_photos(f);
    else open_screen(f, usual, false);
}

static uint32_t run_photos(pf_frame *f)
{
    uint32_t wait = 200;
    if (!pf_take_library(f)) return wait;
    pthread_mutex_lock(&f->decode_lock);
    if (f->show.cfg.fs) wait = pf_slideshow_step(&f->show, pf_ms());
    pthread_mutex_unlock(&f->decode_lock);
    pf_give_library(f);
    remember_shown(f);
    return wait;
}

bool pf_screen_init(pf_frame *f)
{
    f->light = -1;
    f->started = f->last_touch = pf_ms();
    snprintf(f->ui.version, sizeof f->ui.version, "%s", f->port->version);
    start_slideshow(f);
    pf_ui_show(&f->ui, PF_UI_LOOKING);
    f->drawn = f->options.hangs;
    f->dirty = true;
    publish(f);
    return true;
}

static uint32_t turn_once(pf_frame *f)
{
    uint32_t now = pf_ms(), wait = 1000;
    atomic_store(&f->urgent, false);
    handle_touches(f);
    handle_news(f);
    choose_screen(f);
    bool photos = f->ui.screen == PF_UI_PHOTOS;
    if (!photos) {
        pf_screen s = f->ui.screen;
        bool waits = s == PF_UI_WIFI_SEARCH || s == PF_UI_WIFI_JOINING || s == PF_UI_LOOKING || s == PF_UI_ERASING || s == PF_UI_UPDATING;
        if (waits && pf_ms() - f->last_beat >= BEAT_MS) {
            f->last_beat = pf_ms();
            f->ui.beat++;
            f->dirty = true;
        }
        if (waits) wait = BEAT_MS / 2;
        pthread_mutex_lock(&f->lock);
        if (s == PF_UI_PAIR && strcmp(f->code, f->ui.code)) f->dirty = true;
        pthread_mutex_unlock(&f->lock);
        if (f->dirty) draw(f);
    }
    f->dark = !f->flow && pf_ms() - f->last_touch > patient(f, NIGHT_LIGHT_MS) && is_night(f);
    if (f->dark) {
        set_light(f, 0);
    } else {
        if (photos) wait = run_photos(f);
        pthread_mutex_lock(&f->lock);
        int percent = f->options.brightness;
        pthread_mutex_unlock(&f->lock);
        /* Dark until there is something to see, so that it does not flash. */
        if (f->on_ours || f->show.showing) set_light(f, percent);
    }
    publish(f);
    if (!f->settled && now - f->started > patient(f, SETTLE_MS)) {
        f->settled = true;
        pf_update_settle(f);
    }
    return wait;
}

void pf_frame_run(pf_frame *f)
{
    for (;;) {
        f->port->alive(f->port->ctx);
        uint32_t wait = turn_once(f);
        if (wait) pf_sign_wait(&f->wake, wait < 1000 ? wait : 1000);
    }
}
