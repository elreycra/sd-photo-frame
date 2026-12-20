#include "pf_slideshow.h"

#include <string.h>

#include "pf_decode.h"

#define NOTHING_TO_SHOW_MS 1000
#define BROKEN_PHOTO_MS 10  /* lets other tasks run between many broken photos */

void pf_slideshow_init(pf_slideshow *s, const pf_slideshow_config *config, pf_hangs hangs)
{
    memset(s, 0, sizeof *s);
    s->cfg = *config;
    atomic_init(&s->wanted, hangs);
    atomic_init(&s->shown, hangs);
}

static bool give_up(void *ctx)
{
    pf_slideshow *s = ctx;
    return atomic_load(&s->wanted) != (int)s->made || (s->cfg.busy && s->cfg.busy(s->cfg.ctx));
}

/* Makes a picture in the buffer that is not on the screen. PF_ERR_STOPPED if
 * the frame was turned before it was done, or something else is more urgent. */
static pf_err make(pf_slideshow *s, const char *path, pf_hangs hangs)
{
    s->ready = false;
    s->made = hangs;
    const pf_decode_options options = {
        .view = pf_view_of(&s->cfg.panel, hangs), .memory_limit = s->cfg.decode_memory,
        .stop = give_up, .stop_ctx = s,
    };
    pf_decode_result result;
    pf_file_source state;
    pf_source src;
    pf_err err = pf_source_open_file(&state, &src, s->cfg.fs, path);
    if (err) return err;
    err = pf_decode_jpeg(&src, &options, s->cfg.pictures[!s->front], &result);
    pf_source_close_file(&state);
    return err ? err : result.cut_off ? PF_ERR_INCOMPLETE : PF_OK;
}

static void put_on_screen(pf_slideshow *s)
{
    s->front = !s->front;
    s->cfg.show(s->cfg.ctx, s->cfg.pictures[s->front]);
    atomic_store(&s->shown, s->made);
    s->showing = s->just_shown = true;
    s->ready = false;
}

uint32_t pf_slideshow_step(pf_slideshow *s, uint32_t now)
{
    if (s->just_shown) {
        s->since = now;
        s->just_shown = false;
    }
    pf_hangs wanted = (pf_hangs)atomic_load(&s->wanted);
    if (!s->showing) atomic_store(&s->shown, wanted);
    bool wrong_way = atomic_load(&s->shown) != (int)wanted;

    if (wrong_way && s->current[0]) {
        pf_err err = make(s, s->current, wanted);
        if (!err) put_on_screen(s);
        /* Deleted or unreadable by now. The next photo takes its place at once. */
        else if (err != PF_ERR_STOPPED) s->current[0] = '\0';
        return 0;
    }

    if (!s->ready || s->made != wanted) {
        if (!s->following[0] && !s->cfg.next(s->cfg.ctx, s->following)) {
            s->following[0] = '\0';
            return NOTHING_TO_SHOW_MS;
        }
        pf_err err = make(s, s->following, wanted);
        if (err == PF_ERR_STOPPED) return 0;
        if (err) {
            s->following[0] = '\0';
            return err == PF_ERR_IO ? NOTHING_TO_SHOW_MS : BROKEN_PHOTO_MS;
        }
        s->ready = true;
        return 0;
    }

    uint32_t shown_for = now - s->since, time = s->cfg.seconds * 1000;
    if (s->showing && !wrong_way && !s->hurry && shown_for < time) return time - shown_for;
    put_on_screen(s);
    s->hurry = false;
    memcpy(s->current, s->following, sizeof s->current);
    s->following[0] = '\0';
    return 0;
}

void pf_slideshow_skip(pf_slideshow *s, const char *path)
{
    s->hurry = true;
    if (!path || strlen(path) >= sizeof s->following) return;
    strcpy(s->following, path);
    s->ready = false;
}

void pf_slideshow_forget(pf_slideshow *s, const char *path)
{
    if (!strcmp(s->following, path)) {
        s->following[0] = '\0';
        s->ready = false;
    }
    if (!strcmp(s->current, path)) {
        s->current[0] = '\0';
        s->hurry = true;
    }
}

uint16_t *pf_slideshow_lend(pf_slideshow *s)
{
    s->ready = false;
    return s->cfg.pictures[!s->front];
}

bool pf_slideshow_resume(pf_slideshow *s)
{
    if (!s->showing || !s->current[0] || atomic_load(&s->shown) != atomic_load(&s->wanted)) return false;
    s->cfg.show(s->cfg.ctx, s->cfg.pictures[s->front]);
    s->just_shown = true;
    return true;
}

pf_err pf_slideshow_hang(pf_slideshow *s, const pf_store *store, const char *name)
{
    pf_hangs hangs;
    if (!pf_hangs_parse(name, &hangs)) return PF_ERR_BAD_ARG;
    pf_err err = pf_settings_save_hangs(store, hangs);
    if (!err) atomic_store(&s->wanted, hangs);
    return err;
}

pf_point pf_slideshow_touch(pf_slideshow *s, uint16_t panel_x, uint16_t panel_y)
{
    const pf_panel *panel = &s->cfg.panel;
    pf_view view = pf_view_of(panel, (pf_hangs)atomic_load(&s->shown));
    /* A touch chip can report one past the edge. */
    pf_point p = { panel_x < panel->width ? panel_x : panel->width - 1,
                   panel_y < panel->height ? panel_y : panel->height - 1 };
    return pf_panel_to_view(&view, p);
}
