/* What is on the screen, what comes next, and which way up.
 *
 * The owner can turn the frame at any moment. A picture is made for one way of
 * hanging, so every picture here remembers which one, and one that was made for
 * the other way is never shown. After a turn the photo on the screen is made
 * again first, then the next one. Until that is done, the old picture stays.
 *
 * One task calls pf_slideshow_step(). The functions marked "any task" may be
 * called by others at the same time, everything else may not. */
#pragma once

#include <stdatomic.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "pf_err.h"
#include "pf_fs.h"
#include "pf_settings.h"
#include "pf_view.h"

typedef struct {
    const pf_fs *fs;
    pf_panel panel;
    size_t decode_memory;   /* the same number the library was given */
    uint32_t seconds;       /* for each photo, 5 to 86,400 */
    uint16_t *pictures[2];  /* panel.width * panel.height pixels each */
    void *ctx;
    /* Writes the path of the photo that follows. false if there is none. */
    bool (*next)(void *ctx, char path[PF_PATH_MAX]);
    /* Puts a picture on the panel. Returns when the one before it is free. */
    void (*show)(void *ctx, const uint16_t *picture);
    /* Asked many times while a picture is being made. true if there is something
     * more urgent, such as a finger on the screen. May be NULL. */
    bool (*busy)(void *ctx);
} pf_slideshow_config;

typedef struct {
    pf_slideshow_config cfg;
    atomic_int wanted;          /* pf_hangs, as the owner set it */
    atomic_int shown;           /* pf_hangs of the picture on the screen */
    pf_hangs made;              /* of the picture being made or ready */
    bool showing, ready, just_shown;
    bool hurry;                 /* show the next picture as soon as it is ready */
    int front;                  /* which picture is on the screen */
    uint32_t since;             /* when it got there */
    char current[PF_PATH_MAX];  /* its photo, or "" if that cannot be made again */
    char following[PF_PATH_MAX];
} pf_slideshow;

/* Large, so keep it in static memory or on the heap. */
void pf_slideshow_init(pf_slideshow *s, const pf_slideshow_config *config, pf_hangs hangs);

/* Does the most urgent job and returns how many milliseconds the caller may
 * sleep. 0 means call again now. now is any clock in milliseconds that may
 * start over at 0. */
uint32_t pf_slideshow_step(pf_slideshow *s, uint32_t now);

/* Goes on to the next photo without waiting. With a path, that photo comes next. */
void pf_slideshow_skip(pf_slideshow *s, const char *path);

/* A photo was deleted. Moves on at once if it is on the screen. */
void pf_slideshow_forget(pf_slideshow *s, const char *path);

/* To put something else on the screen for a while: gives the picture that is
 * not on it. Do not call pf_slideshow_step() until it is finished. */
uint16_t *pf_slideshow_lend(pf_slideshow *s);
/* Afterwards: puts the last photo back, and its time starts again. false if
 * there is none for the way the frame hangs now. Then the next step makes one. */
bool pf_slideshow_resume(pf_slideshow *s);

/* Any task. What PUT /api/v1/settings does with "hangs". It is saved first, so
 * after an error nothing has changed. PF_ERR_BAD_ARG for an unknown word. Wake
 * up the task that calls pf_slideshow_step() afterwards. */
pf_err pf_slideshow_hang(pf_slideshow *s, const pf_store *store, const char *hangs);

/* Any task. Where the viewer touched, from where the panel was touched. Follows
 * the picture on the screen, so it turns at the same moment as the picture. */
pf_point pf_slideshow_touch(pf_slideshow *s, uint16_t panel_x, uint16_t panel_y);
