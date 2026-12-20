/* NOT COMPILED YET: ESP-IDF was not installed when this was written. Names were
 * checked against the headers of ESP-IDF v6.0.2. */
#include "pf_fs_fatfs.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ff.h"
#include "diskio_sdmmc.h"  /* needs the types of ff.h, so it comes after it */
#include "sdkconfig.h"
#include "sdmmc_cmd.h"

#if !CONFIG_FATFS_API_ENCODING_UTF_8 || CONFIG_FATFS_LFN_NONE
#error "The photo library needs long file names in UTF-8, see sdkconfig.defaults"
#endif

#define FULL_PATH (PF_PATH_MAX + 4)

static pf_err from_fresult(FRESULT r)
{
    switch (r) {
    case FR_OK: return PF_OK;
    case FR_NO_FILE: case FR_NO_PATH: case FR_INVALID_NAME: return PF_ERR_NOT_FOUND;
    case FR_EXIST: return PF_ERR_EXISTS;
    case FR_NOT_ENOUGH_CORE: return PF_ERR_NO_MEMORY;
    default: return PF_ERR_IO;
    }
}

/* FatFs answers "denied" when there is no room for a new folder entry. */
static pf_err from_create(FRESULT r) { return r == FR_DENIED ? PF_ERR_CARD_FULL : from_fresult(r); }

/* While reading, an "internal error" means the cluster chain ends too early. */
static pf_err from_read(FRESULT r) { return r == FR_INT_ERR ? PF_ERR_INCOMPLETE : from_fresult(r); }

static const char *full(void *ctx, const char *path, char out[FULL_PATH])
{
    snprintf(out, FULL_PATH, "%s%s", ((pf_fat_card *)ctx)->drive, path);
    return out;
}

static pf_err f_fs_open(void *ctx, const char *path, pf_open_mode mode, void **file)
{
    char p[FULL_PATH];
    BYTE flags = mode == PF_OPEN_READ ? FA_READ
               : FA_READ | FA_WRITE | (mode == PF_OPEN_CREATE ? FA_CREATE_ALWAYS : FA_CREATE_NEW);
    FIL *f = calloc(1, sizeof *f);
    if (!f) return PF_ERR_NO_MEMORY;
    FRESULT r = f_open(f, full(ctx, path, p), flags);
    if (r != FR_OK) {
        free(f);
        return mode == PF_OPEN_READ ? from_fresult(r) : from_create(r);
    }
    *file = f;
    return PF_OK;
}

static pf_err f_fs_read(void *ctx, void *file, void *buf, size_t n, size_t *got)
{
    (void)ctx;
    UINT r = 0;
    pf_err err = from_read(f_read(file, buf, n, &r));
    *got = r;
    return err;
}

static pf_err f_fs_write(void *ctx, void *file, const void *buf, size_t n)
{
    (void)ctx;
    UINT w = 0;
    FRESULT r = f_write(file, buf, n, &w);
    if (r != FR_OK) return from_fresult(r);
    return w == n ? PF_OK : PF_ERR_CARD_FULL;
}

static pf_err f_fs_seek(void *ctx, void *file, uint32_t offset)
{
    (void)ctx;
    return from_read(f_lseek(file, offset));
}

static pf_err f_fs_sync(void *ctx, void *file)
{
    (void)ctx;
    return from_fresult(f_sync(file));
}

static pf_err f_fs_close(void *ctx, void *file)
{
    (void)ctx;
    FRESULT r = f_close(file);
    free(file);
    return from_fresult(r);
}

static void describe(const FILINFO *i, pf_dirent *out)
{
    memset(out, 0, sizeof *out);
    strlcpy(out->name, i->fname, sizeof out->name);
    out->is_dir = (i->fattrib & AM_DIR) != 0;
    out->size = (uint32_t)i->fsize;
    out->mtime = (uint32_t)i->fdate << 16 | i->ftime;
}

static pf_err f_fs_stat(void *ctx, const char *path, pf_dirent *out)
{
    char p[FULL_PATH];
    if (!strcmp(path, "/")) {
        /* FatFs could answer from memory with the card already gone. */
        memset(out, 0, sizeof *out);
        out->is_dir = true;
        return sdmmc_get_status(((pf_fat_card *)ctx)->card) == ESP_OK ? PF_OK : PF_ERR_IO;
    }
    FILINFO i;
    FRESULT r = f_stat(full(ctx, path, p), &i);
    if (r == FR_OK) describe(&i, out);
    return from_fresult(r);
}

static pf_err f_fs_rename(void *ctx, const char *from, const char *to)
{
    char a[FULL_PATH], b[FULL_PATH];
    return from_create(f_rename(full(ctx, from, a), full(ctx, to, b)));
}

static pf_err f_fs_remove(void *ctx, const char *path)
{
    char p[FULL_PATH];
    return from_fresult(f_unlink(full(ctx, path, p)));
}

static pf_err f_fs_mkdir(void *ctx, const char *path)
{
    char p[FULL_PATH];
    FRESULT r = f_mkdir(full(ctx, path, p));
    return r == FR_EXIST ? PF_OK : from_create(r);
}

static pf_err f_fs_opendir(void *ctx, const char *path, void **dir)
{
    char p[FULL_PATH];
    FF_DIR *d = calloc(1, sizeof *d);
    if (!d) return PF_ERR_NO_MEMORY;
    FRESULT r = f_opendir(d, full(ctx, path, p));
    if (r != FR_OK) {
        free(d);
        return from_fresult(r);
    }
    *dir = d;
    return PF_OK;
}

static pf_err f_fs_readdir(void *ctx, void *dir, pf_dirent *out)
{
    (void)ctx;
    FILINFO i;
    do {
        FRESULT r = f_readdir(dir, &i);
        /* "No file" would be read as the end of the folder. */
        if (r != FR_OK) return r == FR_NOT_ENOUGH_CORE ? PF_ERR_NO_MEMORY : PF_ERR_IO;
        if (!i.fname[0]) return PF_ERR_NOT_FOUND;
    } while (!strcmp(i.fname, "?"));  /* a name FatFs cannot express at all */
    describe(&i, out);
    return PF_OK;
}

static void f_fs_closedir(void *ctx, void *dir)
{
    (void)ctx;
    f_closedir(dir);
    free(dir);
}

static pf_err f_fs_space(void *ctx, uint64_t *total, uint64_t *free_bytes)
{
    pf_fat_card *c = ctx;
    FATFS *fs;
    DWORD clusters;
    FRESULT r = f_getfree(c->drive, &clusters, &fs);
    if (r != FR_OK) return from_fresult(r);
    uint64_t cluster = (uint64_t)fs->csize * (uint64_t)c->card->csd.sector_size;
    *total = (fs->n_fatent - 2) * cluster;
    *free_bytes = clusters * cluster;
    return PF_OK;
}

void pf_fs_fatfs_init(pf_fs *fs, pf_fat_card *state, sdmmc_card_t *card)
{
    state->card = card;
    snprintf(state->drive, sizeof state->drive, "%u:", (unsigned)ff_diskio_get_pdrv_card(card) % 10u);
    *fs = (pf_fs){
        .ctx = state, .open = f_fs_open, .read = f_fs_read, .write = f_fs_write, .seek = f_fs_seek,
        .sync = f_fs_sync, .close = f_fs_close, .stat = f_fs_stat, .rename = f_fs_rename,
        .remove = f_fs_remove, .mkdir = f_fs_mkdir, .opendir = f_fs_opendir, .readdir = f_fs_readdir,
        .closedir = f_fs_closedir, .space = f_fs_space,
    };
}
