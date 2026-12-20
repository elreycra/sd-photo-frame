#include "ram_card.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ff.h"
#include "diskio.h"
#include "pf_fs_fatfs.h"
#include "sdmmc_cmd.h"

#define SECTOR 512u
#define CLUSTERS 65600u  /* FAT32 starts at 65,525 */

/* ---- the card ---- */

static uint8_t *now, *kept;       /* kept is the state to go back to */
static uint32_t *changed, *list;  /* sectors that differ from kept */
static uint32_t sectors, changes, turn = 1;
static long left;                 /* writes until the failing one, -1 for never */
static bool glitch, dead, was_hit;
static ram_options opt;
static long most_lost;

PARTITION VolToPart[FF_VOLUMES] = { { 0, 0 }, { 1, 0 } };

static void put(uint32_t sector, const uint8_t *data, size_t n)
{
    if (changed[sector] != turn) {
        changed[sector] = turn;
        list[changes++] = sector;
    }
    memcpy(now + (size_t)sector * SECTOR, data, n);
}

DSTATUS disk_initialize(BYTE drive) { return drive || dead ? STA_NOINIT : 0; }
DSTATUS disk_status(BYTE drive) { return drive || dead ? STA_NOINIT : 0; }

DRESULT disk_read(BYTE drive, BYTE *buf, LBA_t sector, UINT count)
{
    if (drive || dead) return RES_ERROR;
    if (sector + count > sectors) return RES_PARERR;
    memcpy(buf, now + (size_t)sector * SECTOR, (size_t)count * SECTOR);
    return RES_OK;
}

DRESULT disk_write(BYTE drive, const BYTE *buf, LBA_t sector, UINT count)
{
    if (drive || dead) return RES_ERROR;
    if (sector + count > sectors) return RES_PARERR;
    for (UINT i = 0; i < count; i++, buf += SECTOR) {
        if (left == 0) {
            was_hit = true;
            left = -1;
            dead = !glitch;
            if (opt.cut == SECTOR_HALF_NEW) put((uint32_t)sector + i, buf, SECTOR / 2);
            return RES_ERROR;
        }
        if (left > 0) left--;
        put((uint32_t)sector + i, buf, SECTOR);
    }
    return RES_OK;
}

DRESULT disk_ioctl(BYTE drive, BYTE what, void *buf)
{
    if (drive || dead) return RES_ERROR;
    switch (what) {
    case CTRL_SYNC: return RES_OK;
    case GET_SECTOR_COUNT: *(LBA_t *)buf = sectors; return RES_OK;
    case GET_SECTOR_SIZE: *(WORD *)buf = SECTOR; return RES_OK;
    case GET_BLOCK_SIZE: *(DWORD *)buf = 1; return RES_OK;
    default: return RES_PARERR;
    }
}

DWORD get_fattime(void) { return (DWORD)(2026 - 1980) << 25 | 12u << 21 | 20u << 16 | 15u << 11; }

BYTE ff_diskio_get_pdrv_card(const sdmmc_card_t *card) { (void)card; return 0; }
esp_err_t sdmmc_get_status(sdmmc_card_t *card) { (void)card; return dead ? ESP_FAIL : ESP_OK; }

/* ---- the files on it, read without FatFs ---- */

static uint32_t u16(const uint8_t *p) { return p[0] | (uint32_t)p[1] << 8; }
static uint32_t u32(const uint8_t *p) { return u16(p) | u16(p + 2) << 16; }

static uint32_t fat_start, data_start, per_cluster, clusters, root;

static void read_layout(void)
{
    per_cluster = now[13];
    fat_start = u16(now + 14);
    root = u32(now + 44);
    data_start = fat_start + now[16] * u32(now + 36);
    clusters = (u32(now + 32) - data_start) / per_cluster;
}

static uint32_t next_of(uint32_t cluster) { return u32(now + (size_t)fat_start * SECTOR + cluster * 4) & 0x0FFFFFFF; }
static uint8_t *cluster_at(uint32_t cluster) { return now + ((size_t)data_start + (size_t)(cluster - 2) * per_cluster) * SECTOR; }

static uint8_t owned[CLUSTERS + 2050];

/* Follows one file or folder and everything in it. */
static const char *follow(uint32_t start, bool folder, uint32_t size, int depth)
{
    uint32_t bytes = per_cluster * SECTOR, held = 0;
    if (depth > 6) return "folders go round in circles";
    if (!start) return size || folder ? "a file has no data" : NULL;
    for (uint32_t c = start; c < 0x0FFFFFF8; c = next_of(c)) {
        if (c < 2 || c >= clusters + 2) return "a file points outside the card or at free space";
        if (owned[c]) return "a file shares its data";
        if (!next_of(c)) return "a file uses space that is marked free";
        owned[c] = 1;
        held += bytes;
        if (!folder) continue;
        for (uint32_t at = 0; at < bytes; at += 32) {
            const uint8_t *e = cluster_at(c) + at;
            if (!e[0]) break;
            if (e[0] == 0xE5 || e[0] == '.' || e[11] == 0x0F || e[11] & 0x08) continue;
            const char *wrong = follow(u16(e + 20) << 16 | u16(e + 26), e[11] & 0x10, u32(e + 28), depth + 1);
            if (wrong) return wrong;
        }
    }
    return !folder && held < size ? "a file is shorter than it says" : NULL;
}

static const char *check(void)
{
    memset(owned, 0, sizeof owned);
    const char *wrong = follow(root, true, 0, 0);
    if (wrong) return wrong;
    long lost = 0;
    for (uint32_t c = 2; c < clusters + 2; c++) lost += next_of(c) && !owned[c];
    if (lost > most_lost) most_lost = lost;
    return NULL;
}

/* Every sector that has held something and is free now gets new contents. */
static void spoil(uint32_t sector)
{
    static uint8_t rubbish[SECTOR];
    if (sector < data_start || next_of((sector - data_start) / per_cluster + 2)) return;
    memset(rubbish, 0xA5, sizeof rubbish);
    put(sector, rubbish, SECTOR);
}

static uint32_t kept_used;  /* clusters in use in the kept state, all at the front */

static void overwrite_free_space(void)
{
    for (uint32_t i = 0, n = changes; i < n; i++) spoil(list[i]);
    for (uint32_t s = data_start; s < data_start + kept_used * per_cluster; s++) spoil(s);
}

/* ---- what the test needs ---- */

static pf_fs fs, inner;
static pf_fat_card state;
static int handles;

static pf_err counted_open(void *ctx, const char *path, pf_open_mode mode, void **file)
{
    pf_err err = inner.open(ctx, path, mode, file);
    handles += !err;
    return err;
}

static pf_err counted_close(void *ctx, void *file)
{
    handles--;
    return inner.close(ctx, file);
}

static void add_file(const char *path, uint32_t size_in_clusters)
{
    static FIL file;  /* has to start as zeros */
    if (f_open(&file, path, FA_WRITE | FA_CREATE_NEW) != FR_OK
        || f_lseek(&file, (FSIZE_t)size_in_clusters * per_cluster * SECTOR) != FR_OK || f_close(&file) != FR_OK) abort();
}

static void fill_up(void)
{
    FATFS *f;
    DWORD unused;
    add_file("0:/LAST.BIN", 100);
    if (f_getfree("0:", &unused, &f) != FR_OK) abort();
    add_file("0:/FULL.BIN", unused - (uint32_t)opt.room);
    if (f_getfree("0:", &unused, &f) != FR_OK || unused != (DWORD)opt.room) abort();
}

static void make_room(void) { if (f_unlink("0:/LAST.BIN") != FR_OK) abort(); }

static void keep(void)
{
    if (opt.room) fill_up();
    kept_used = 0;
    for (uint32_t c = 2; c < clusters + 2; c++) if (next_of(c)) kept_used = c - 1;
    /* Both start out empty, so the rest is the same already. */
    for (uint32_t i = 0; i < changes; i++)
        memcpy(kept + (size_t)list[i] * SECTOR, now + (size_t)list[i] * SECTOR, SECTOR);
    changes = 0;
    turn++;
}

static void restore(void)
{
    for (uint32_t i = 0; i < changes; i++)
        memcpy(now + (size_t)list[i] * SECTOR, kept + (size_t)list[i] * SECTOR, SECTOR);
    changes = 0;
    turn++;
}

static const pf_fs *power_on(void)
{
    static FATFS fat;
    static sdmmc_card_t card = { .csd.sector_size = SECTOR };
    f_mount(NULL, "0:", 0);
    dead = glitch = was_hit = false;
    left = -1;
    handles = 0;
    memset(&fat, 0, sizeof fat);
    if (f_mount(&fat, "0:", 1) != FR_OK) return NULL;
    pf_fs_fatfs_init(&inner, &state, &card);
    fs = inner;
    fs.open = counted_open;
    fs.close = counted_close;
    return &fs;
}

static void arm(long writes, bool only_one)
{
    dead = was_hit = false;
    left = writes;
    glitch = only_one;
}

static bool hit(void) { return was_hit; }
static int open_handles(void) { return handles; }

test_card ram_card_new(const ram_options *options, int cuts)
{
    static uint8_t work[4096];
    char path[48];
    void *file;
    opt = *options;
    sectors = CLUSTERS * (uint32_t)opt.sectors_per_cluster + 2048;
    now = calloc(sectors, SECTOR);
    kept = calloc(sectors, SECTOR);
    changed = calloc(sectors, sizeof *changed);
    list = calloc(sectors, sizeof *list);
    if (!now || !kept || !changed || !list) abort();

    arm(-1, false);
    const MKFS_PARM how = { .fmt = FM_FAT32 | FM_SFD, .n_fat = 2, .align = 1,
                            .au_size = (DWORD)opt.sectors_per_cluster * SECTOR };
    if (f_mkfs("0:", &how, work, sizeof work) != FR_OK) abort();
    read_layout();

    const pf_fs *f = power_on();
    static const char *const folders[] = { "/photos", "/photos/2026-12", "/.frame", "/.frame/tmp" };
    for (int i = 0; i < 4; i++) if (!f || f->mkdir(f->ctx, folders[i])) abort();
    for (int i = 0; i < opt.photos_shift; i++) {
        snprintf(path, sizeof path, "/photos/2026-12/F%d.TXT", i);
        if (f->open(f->ctx, path, PF_OPEN_CREATE, &file) || f->close(f->ctx, file)) abort();
    }
    for (int i = 0; i < opt.tmp_shift; i++) {
        snprintf(path, sizeof path, "/.frame/tmp/D%d", i);
        if (f->mkdir(f->ctx, path)) abort();
    }
    return (test_card){ (size_t)opt.sectors_per_cluster * SECTOR / 64, cuts, keep, restore, power_on, arm, hit,
                        open_handles, check, overwrite_free_space, opt.room ? make_room : NULL };
}

long ram_card_most_lost(void) { return most_lost; }
