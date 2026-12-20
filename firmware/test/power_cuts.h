/* The power cut test, for any kind of card. test_power_cuts.c runs it on the
 * model in memfat.c, fat/fat_tests.c on the FAT code the frame really uses. */
#pragma once

#include "pf_fs.h"

typedef struct {
    size_t scale;  /* sizes are for pieces of 64 bytes, times this */
    int cuts;      /* power cuts in a row, up to 3 */
    void (*keep)(void);     /* remembers the card as it is now */
    void (*restore)(void);  /* and goes back to that */
    const pf_fs *(*power_on)(void);
    /* Lets this many writes through, -1 for all. The next one fails, and after
     * it everything, or with glitch only that one. */
    void (*arm)(long writes, bool glitch);
    bool (*hit)(void);      /* the write that fails has come */
    int (*open_handles)(void);
    /* NULL if every file is complete and its data belongs to it alone,
     * otherwise what is wrong. "shares its data" for two files on the same. */
    const char *(*check)(void);
    void (*overwrite_free_space)(void);  /* as later photos would */
    void (*make_room)(void);  /* what the owner does when the card is full, or NULL */
} test_card;

typedef struct { long scenarios, cross_links, saved, not_saved; } cut_totals;

/* Puts a few photos on an empty card, keeps that state and checks it. */
void power_cuts_prepare(const test_card *card);
/* What goes wrong: the power, or with these only one write. */
enum { GLITCH_SAVING = 1, GLITCH_CLEANING = 2, GLITCH_KINDS = 4 };
/* Every way to fail while saving the one-piece photo or the larger one. */
void power_cuts_run(const test_card *card, bool larger, int glitch, cut_totals *t);
