/* The few file operations the photo core needs. Versions exist for the frame
 * (port_esp), for a computer (port_host) and for tests that cut the power
 * (test/memfat.c).
 *
 * Paths start with "/" and are relative to the card, in UTF-8.
 *
 * rename() must refuse to replace an existing file, because FAT does. Code that
 * relies on replacing would work on a Mac and fail on the frame. */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "pf_err.h"

#define PF_NAME_MAX 255
#define PF_PATH_MAX 512

typedef struct {
    char name[PF_NAME_MAX + 1];
    bool is_dir;
    uint32_t size;   /* FAT32 files are smaller than 4 GB. Larger ones report UINT32_MAX */
    uint32_t mtime;  /* only compared with itself, to notice changed files */
} pf_dirent;

typedef enum {
    PF_OPEN_READ,
    PF_OPEN_CREATE,      /* empties an existing file */
    PF_OPEN_CREATE_NEW,  /* PF_ERR_EXISTS if the file is there */
} pf_open_mode;

typedef struct pf_fs {
    void *ctx;

    pf_err (*open)(void *ctx, const char *path, pf_open_mode mode, void **file);
    /* *got is less than n only at the end of the file. PF_ERR_INCOMPLETE means
     * the card works but the file's data is cut off before its stated size
     * (a broken cluster chain), PF_ERR_IO that the card itself failed. */
    pf_err (*read)(void *ctx, void *file, void *buf, size_t n, size_t *got);
    /* Writes everything or returns an error. PF_ERR_CARD_FULL when out of space. */
    pf_err (*write)(void *ctx, void *file, const void *buf, size_t n);
    pf_err (*seek)(void *ctx, void *file, uint32_t offset);
    pf_err (*sync)(void *ctx, void *file);
    pf_err (*close)(void *ctx, void *file);

    /* stat("/") has to ask the card itself, so that a missing card is noticed. */
    pf_err (*stat)(void *ctx, const char *path, pf_dirent *out);
    pf_err (*rename)(void *ctx, const char *from, const char *to);
    pf_err (*remove)(void *ctx, const char *path);
    pf_err (*mkdir)(void *ctx, const char *path);  /* PF_OK if it already exists */

    /* readdir gives size and time with each name. Asking for them one file at a
     * time would walk the folder again for every file, which on FAT makes a
     * folder of 20,000 photos take many minutes. */
    pf_err (*opendir)(void *ctx, const char *path, void **dir);
    pf_err (*readdir)(void *ctx, void *dir, pf_dirent *out);  /* PF_ERR_NOT_FOUND at the end */
    void (*closedir)(void *ctx, void *dir);

    pf_err (*space)(void *ctx, uint64_t *total, uint64_t *free);
} pf_fs;

/* Random access to some bytes, used to look at a photo without loading it. */
typedef struct pf_source {
    void *ctx;
    uint32_t size;
    /* Reads exactly n bytes. The caller never asks for bytes past size. */
    pf_err (*read_at)(void *ctx, uint32_t offset, void *buf, size_t n);
} pf_source;

typedef struct {
    const pf_fs *fs;
    void *file;
    uint32_t pos;
    uint32_t size;
} pf_file_source;

pf_err pf_source_open_file(pf_file_source *state, pf_source *out, const pf_fs *fs, const char *path);
void pf_source_close_file(pf_file_source *state);
