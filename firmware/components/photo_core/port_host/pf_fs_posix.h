/* pf_fs.h on a computer: a normal folder plays the card. */
#pragma once

#include "pf_fs.h"

typedef struct {
    char root[1024];
    /* Not 0: pretend the card has this size, and count what is used. */
    uint64_t fake_total;
} pf_posix_card;

void pf_fs_posix_init(pf_fs *fs, pf_posix_card *card, const char *root);
