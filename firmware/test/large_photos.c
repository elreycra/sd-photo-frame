/* Decodes very large photos and counts every byte of memory that is asked for.
 *
 * The photos are made once and kept in build/large/. They are also the first
 * files to put on a card for a real board, see docs/first-board.md.
 *
 * This program replaces malloc() and free(), so libjpeg-turbo is counted too.
 * Over a set limit malloc() fails, as it would on the frame. */
#include <malloc/malloc.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#include "check.h"
#include "pf_decode.h"
#include "pf_fs_posix.h"
#include "pf_library.h"
#include "samples.h"

int check_count, check_failures;

/* ---- counting ---- */

static size_t in_use, peak, largest, limit = SIZE_MAX;

static void *counted(void *p)
{
    if (p) {
        size_t n = malloc_size(p);
        in_use += n;
        if (n > largest) largest = n;
        if (in_use > peak) peak = in_use;
    }
    return p;
}

void *malloc(size_t n)
{
    return in_use + n > limit ? NULL : counted(malloc_zone_malloc(malloc_default_zone(), n));
}

void *calloc(size_t a, size_t b)
{
    if (b && a > SIZE_MAX / b) return NULL;
    return in_use + a * b > limit ? NULL : counted(malloc_zone_calloc(malloc_default_zone(), a, b));
}

void free(void *p)
{
    if (!p) return;
    size_t n = malloc_size(p);
    in_use -= n < in_use ? n : in_use;
    malloc_zone_free(malloc_default_zone(), p);
}

void *realloc(void *p, size_t n)
{
    void *q = malloc(n);
    if (!q || !p) return q;
    size_t old = malloc_size(p);
    memcpy(q, p, old < n ? old : n);
    free(p);
    return q;
}

static void count_from_here(size_t max)
{
    in_use = peak = largest = 0;
    limit = max;
}

/* ---- photos ---- */

#define MB (1024u * 1024u)

typedef struct {
    const char *name;
    sample s;
    size_t limit;   /* what the decoder may use */
    pf_err expect;
} large;

static const large photos[] = {
    { "small", { .width = 640, .height = 480, .quality = 85 }, MB, PF_OK },
    { "app-filling", { .width = 2560, .height = 1600, .quality = 85 }, MB, PF_OK },
    { "app-5mp", { .width = 2560, .height = 1920, .quality = 85 }, MB, PF_OK },
    { "phone-12mp", { .width = 4032, .height = 3024, .quality = 92 }, MB, PF_OK },
    { "phone-12mp-upright", { .width = 4032, .height = 3024, .quality = 92, .orientation = 6 }, MB, PF_OK },
    { "camera-24mp", { .width = 6000, .height = 4000, .quality = 95, .h_samp = 2, .v_samp = 1 }, MB, PF_OK },
    { "phone-48mp", { .width = 8064, .height = 6048, .quality = 92 }, MB, PF_OK },
    { "camera-48mp-444", { .width = 8064, .height = 6048, .quality = 95, .h_samp = 1, .v_samp = 1 }, MB, PF_OK },
    { "progressive-5mp", { .width = 2560, .height = 1920, .quality = 85, .progressive = true }, 16 * MB, PF_OK },
    { "progressive-12mp", { .width = 4032, .height = 3024, .quality = 85, .progressive = true }, 16 * MB, PF_ERR_TOO_LARGE },
};
#define PHOTOS (sizeof photos / sizeof *photos)

static void path_of(const large *p, char out[100]) { snprintf(out, 100, "build/large/%s.jpg", p->name); }

static void make_files(void)
{
    mkdir("build/large", 0755);
    for (size_t i = 0; i < PHOTOS; i++) {
        char path[100], part[110];
        path_of(&photos[i], path);
        if (!access(path, F_OK) || fork()) continue;
        size_t n;
        uint8_t *jpeg = make_jpeg(&photos[i].s, &n);
        snprintf(part, sizeof part, "%s.part", path);
        FILE *f = fopen(part, "wb");
        bool ok = f && fwrite(jpeg, 1, n, f) == n && !fclose(f) && !rename(part, path);
        _exit(!ok);
    }
    int status;
    while (wait(&status) > 0) CHECK(status == 0);
}

static void decode_files(void)
{
    static uint16_t out[1280 * 800];
    pf_fs fs;
    pf_posix_card card;
    pf_fs_posix_init(&fs, &card, "build/large");
    printf("%-20s %11s %8s  %-14s %6s %10s %13s %7s\n",
           "photo", "size", "file", "result", "scale", "memory", "largest block", "time");
    for (size_t i = 0; i < PHOTOS; i++) {
        const large *p = &photos[i];
        char path[100];
        snprintf(path, sizeof path, "/%s.jpg", p->name);
        pf_file_source state;
        pf_source src;
        CHECK_ERR(pf_source_open_file(&state, &src, &fs, path), PF_OK);
        if (!state.file) continue;
        pf_decode_options o = { .view = { 1280, 800, 90 }, .memory_limit = 16 * MB };
        pf_decode_result r;
        struct timespec a, b;
        count_from_here(p->limit);
        clock_gettime(CLOCK_MONOTONIC, &a);
        pf_err err = pf_decode_jpeg(&src, &o, out, &r);
        clock_gettime(CLOCK_MONOTONIC, &b);
        size_t used = peak, piece = largest;
        limit = SIZE_MAX;
        CHECK_ERR(err, p->expect);
        CHECK(!r.cut_off && !r.warnings);
        /* A whole progressive picture has to show up in the count. If not, the
         * library's memory is not being seen and the numbers mean nothing. */
        if (p->s.progressive && !err) CHECK(used > (size_t)p->s.width * (size_t)p->s.height * 3);
        /* Memory on the frame is in pieces after a while, so one huge block
         * may not be there. Only multi-pass photos ask for one. */
        if (!p->s.progressive) CHECK(piece <= 64 * 1024);
        char size[24], result[24], scale[8];
        snprintf(size, sizeof size, "%dx%d", p->s.width, p->s.height);
        if (err) snprintf(result, sizeof result, "%s", pf_err_name(err));
        else snprintf(result, sizeof result, "%dx%d", r.box.width, r.box.height);
        snprintf(scale, sizeof scale, r.scale_eighths ? "%d/8" : "-", r.scale_eighths);
        printf("%-20s %11s %5.1f MB  %-14s %6s %7zu KB %10zu KB %4.0f ms\n", p->name, size, src.size / 1e6, result, scale,
               used / 1024, piece / 1024, (double)(b.tv_sec - a.tv_sec) * 1e3 + (double)(b.tv_nsec - a.tv_nsec) / 1e6);
        pf_source_close_file(&state);
    }
}

/* ---- 20,000 photos ---- */

/* A card that exists only as numbers: 20 folders with 1,000 photos each. Only
 * library.json and its copy are really stored, in memory that is not counted. */
#define FOLDERS 20
#define PER_FOLDER 1000

typedef struct { int kind; uint32_t pos; } v_file;  /* 0 a photo, 1 and 2 the two copies */
typedef struct { int folder, next; } v_dir;
static char *store[3];
static uint32_t stored[3];
static long opened;

static int v_kind(const char *path)
{
    return !strcmp(path, "/.frame/library.json") ? 1 : !strcmp(path, "/.frame/library.json.bak") ? 2 : 0;
}

static pf_err v_open(void *ctx, const char *path, pf_open_mode mode, void **file)
{
    (void)ctx;
    v_file *f = calloc(1, sizeof *f);
    f->kind = v_kind(path);
    if (!f->kind) opened++;
    else if (mode != PF_OPEN_READ) stored[f->kind] = 0;
    else if (!stored[f->kind]) { free(f); return PF_ERR_NOT_FOUND; }
    *file = f;
    return PF_OK;
}

static pf_err v_read(void *ctx, void *file, void *buf, size_t n, size_t *got)
{
    (void)ctx;
    static uint8_t photo[4096];
    if (!photo[0]) fake_jpeg(photo, sizeof photo, 4032, 3024, 1);
    v_file *f = file;
    uint32_t size = f->kind ? stored[f->kind] : sizeof photo;
    *got = n < size - f->pos ? n : size - f->pos;
    memcpy(buf, (f->kind ? store[f->kind] : (char *)photo) + f->pos, *got);
    f->pos += (uint32_t)*got;
    return PF_OK;
}

static pf_err v_write(void *ctx, void *file, const void *buf, size_t n)
{
    (void)ctx;
    v_file *f = file;
    memcpy(store[f->kind] + stored[f->kind], buf, n);
    stored[f->kind] += (uint32_t)n;
    return PF_OK;
}

static pf_err v_seek(void *ctx, void *file, uint32_t offset) { (void)ctx; ((v_file *)file)->pos = offset; return PF_OK; }
static pf_err v_nothing(void *ctx, void *file) { (void)ctx; (void)file; return PF_OK; }
static pf_err v_close(void *ctx, void *file) { (void)ctx; free(file); return PF_OK; }
static pf_err v_path_nothing(void *ctx, const char *path) { (void)ctx; (void)path; return PF_OK; }
static pf_err v_rename(void *ctx, const char *a, const char *b) { (void)ctx; (void)a; (void)b; return PF_OK; }

static pf_err v_stat(void *ctx, const char *path, pf_dirent *out)
{
    (void)ctx;
    memset(out, 0, sizeof *out);
    out->is_dir = !strcmp(path, "/");
    out->size = 4096;
    return PF_OK;
}

static pf_err v_opendir(void *ctx, const char *path, void **dir)
{
    (void)ctx;
    v_dir *d = calloc(1, sizeof *d);
    d->folder = !strcmp(path, "/") ? -1 : !strncmp(path, "/Photos ", 8) ? atoi(path + 8) : -2;
    *dir = d;
    return PF_OK;
}

static pf_err v_readdir(void *ctx, void *dir, pf_dirent *out)
{
    (void)ctx;
    v_dir *d = dir;
    int count = d->folder == -1 ? FOLDERS : d->folder == -2 ? 0 : PER_FOLDER;
    if (d->next >= count) return PF_ERR_NOT_FOUND;
    memset(out, 0, sizeof *out);
    out->is_dir = d->folder == -1;
    out->size = 4096;
    out->mtime = 1;
    if (out->is_dir) snprintf(out->name, sizeof out->name, "Photos %d", d->next++);
    else snprintf(out->name, sizeof out->name, "Summer holiday IMG_%04d.jpg", d->next++);
    return PF_OK;
}

static void v_closedir(void *ctx, void *dir) { (void)ctx; free(dir); }
static pf_err v_space(void *ctx, uint64_t *t, uint64_t *f) { (void)ctx; *t = *f = 1ull << 40; return PF_OK; }

static void many_photos(void)
{
    static const pf_fs fs = {
        .open = v_open, .read = v_read, .write = v_write, .seek = v_seek, .sync = v_nothing, .close = v_close,
        .stat = v_stat, .rename = v_rename, .remove = v_path_nothing, .mkdir = v_path_nothing,
        .opendir = v_opendir, .readdir = v_readdir, .closedir = v_closedir, .space = v_space,
    };
    pf_library_config config = { .fs = &fs, .decode_memory = 16 * MB };
    pf_library *lib;
    store[1] = malloc(16 * MB);
    store[2] = malloc(16 * MB);

    count_from_here(SIZE_MAX);
    CHECK_ERR(pf_library_open(&config, &lib), PF_OK);
    CHECK_ERR(pf_library_scan(lib), PF_OK);
    size_t resting = in_use;
    CHECK(pf_library_count(lib) == FOLDERS * PER_FOLDER && opened == FOLDERS * PER_FOLDER);
    CHECK_ERR(pf_library_save(lib), PF_OK);
    pf_library_close(lib);
    CHECK(in_use == 0);

    /* The second start reads the list and opens no photo at all. */
    opened = 0;
    count_from_here(SIZE_MAX);
    CHECK_ERR(pf_library_open(&config, &lib), PF_OK);
    CHECK(pf_library_count(lib) == FOLDERS * PER_FOLDER);
    CHECK_ERR(pf_library_scan(lib), PF_OK);
    CHECK(opened == 0);
    printf("\n20,000 photos: %.1f MB of memory, %.1f MB at most during a scan, library.json %.1f MB\n",
           (double)resting / MB, (double)peak / MB, stored[1] / 1e6);
    CHECK(peak < 8 * MB);
    pf_library_close(lib);
    free(store[1]);
    free(store[2]);
}

int main(void)
{
    make_files();
    decode_files();
    many_photos();
    if (check_failures) printf("%d of %d checks failed\n", check_failures, check_count);
    return check_failures != 0;
}
