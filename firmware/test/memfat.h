/* A pretend FAT card in memory, for tests that cut the power.
 *
 * It copies the parts of FatFs that decide what survives a power cut, read in
 * ESP-IDF v6.0.2, components/fatfs/src/ff.c. These parts are the same in v6.0.3:
 *  - f_rename: the new name is written before the old one is removed, and for
 *    a moment both point at the same data
 *  - f_unlink: the name goes first, then the space is marked free piece by
 *    piece, stopping early if a piece is already free
 *  - a long name is removed in parts, and in between the file has a short one
 *  - emptying a file happens in one write, before its space is marked free
 *  - a file's size and start are only written by sync and close
 *  - the first piece of a file is read without checking that it is in use
 * Free space is always taken from the lowest number, so space that was freed
 * by mistake is overwritten as soon as possible.
 *
 * It is a model, not FatFs itself. It knows nothing about sectors, caches or
 * what a real card does with a half finished write. */
#pragma once

#include "pf_fs.h"

#define MF_CLUSTER 64
#define MF_CLUSTERS 4096
#define MF_ENTRIES 128

typedef struct {
    bool used, is_dir;
    char path[PF_PATH_MAX];
    uint32_t start, size, mtime;
} mf_entry;

typedef struct {
    uint32_t next[MF_CLUSTERS];  /* 0 free, MF_END last, else the next one */
    uint8_t data[MF_CLUSTERS][MF_CLUSTER];
    mf_entry entries[MF_ENTRIES];
    uint32_t clock;
    long steps;       /* writes to the card so far */
    long cut_after;   /* the power goes after this many steps, -1 for never */
    bool glitch;      /* instead of a power cut, only that one write fails */
    bool hit;         /* it happened */
    bool dead;
    int open_handles;
} memfat;
#define MF_END 0xFFFFFFFFu

void memfat_init(memfat *m);
void memfat_fs(memfat *m, pf_fs *fs);
/* Power on again. cut_after counts from now. */
void memfat_power_on(memfat *m, long cut_after);
/* NULL if every file's data belongs to it alone, otherwise what is wrong. */
const char *memfat_check(const memfat *m);
/* Fills all free space with rubbish, as later photos would. */
void memfat_overwrite_free_space(memfat *m);
