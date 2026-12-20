#include "pf_fs_posix.h"

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <unistd.h>

typedef struct { int fd; } file_handle;
typedef struct { DIR *dir; char path[1600]; } dir_handle;

static pf_err from_errno(void)
{
    switch (errno) {
    case ENOENT: case ENOTDIR: return PF_ERR_NOT_FOUND;
    case EEXIST: return PF_ERR_EXISTS;
    case ENOSPC: case EDQUOT: return PF_ERR_CARD_FULL;
    case ENOMEM: return PF_ERR_NO_MEMORY;
    default: return PF_ERR_IO;
    }
}

static void full_path(void *ctx, const char *path, char out[1600])
{
    snprintf(out, 1600, "%s%s", ((pf_posix_card *)ctx)->root, path);
}

static pf_err p_open(void *ctx, const char *path, pf_open_mode mode, void **file)
{
    char p[1600];
    full_path(ctx, path, p);
    int flags = mode == PF_OPEN_READ ? O_RDONLY
                                     : O_RDWR | O_CREAT | (mode == PF_OPEN_CREATE ? O_TRUNC : O_EXCL);
    file_handle *h = malloc(sizeof *h);
    if (!h) return PF_ERR_NO_MEMORY;
    h->fd = open(p, flags, 0644);
    if (h->fd < 0) {
        pf_err err = from_errno();
        free(h);
        return err;
    }
    *file = h;
    return PF_OK;
}

static pf_err p_read(void *ctx, void *file, void *buf, size_t n, size_t *got)
{
    (void)ctx;
    *got = 0;
    while (*got < n) {
        ssize_t r = read(((file_handle *)file)->fd, (char *)buf + *got, n - *got);
        if (r < 0 && errno == EINTR) continue;
        if (r < 0) return PF_ERR_IO;
        if (r == 0) break;
        *got += (size_t)r;
    }
    return PF_OK;
}

static pf_err p_space(void *ctx, uint64_t *total, uint64_t *free_bytes);

static pf_err p_write(void *ctx, void *file, const void *buf, size_t n)
{
    if (((pf_posix_card *)ctx)->fake_total) {
        uint64_t total, left;
        p_space(ctx, &total, &left);
        if (left < n) return PF_ERR_CARD_FULL;
    }
    for (size_t done = 0; done < n;) {
        ssize_t r = write(((file_handle *)file)->fd, (const char *)buf + done, n - done);
        if (r < 0 && errno == EINTR) continue;
        if (r < 0) return from_errno();
        done += (size_t)r;
    }
    return PF_OK;
}

static pf_err p_seek(void *ctx, void *file, uint32_t offset)
{
    (void)ctx;
    return lseek(((file_handle *)file)->fd, offset, SEEK_SET) < 0 ? PF_ERR_IO : PF_OK;
}

static pf_err p_sync(void *ctx, void *file)
{
    (void)ctx;
    return fsync(((file_handle *)file)->fd) ? from_errno() : PF_OK;
}

static pf_err p_close(void *ctx, void *file)
{
    (void)ctx;
    int r = close(((file_handle *)file)->fd);
    free(file);
    return r ? from_errno() : PF_OK;
}

static pf_err fill(const char *full, const char *name, pf_dirent *out)
{
    struct stat st;
    if (stat(full, &st)) return from_errno();
    memset(out, 0, sizeof *out);
    snprintf(out->name, sizeof out->name, "%s", name);
    out->is_dir = S_ISDIR(st.st_mode);
    out->size = st.st_size > (off_t)UINT32_MAX ? UINT32_MAX : (uint32_t)st.st_size;
    out->mtime = (uint32_t)st.st_mtime;
    return PF_OK;
}

static pf_err p_stat(void *ctx, const char *path, pf_dirent *out)
{
    char p[1600];
    full_path(ctx, path, p);
    const char *slash = strrchr(path, '/');
    return fill(p, slash ? slash + 1 : path, out);
}

static pf_err p_rename(void *ctx, const char *from, const char *to)
{
    char a[1600], b[1600];
    struct stat st;
    full_path(ctx, from, a);
    full_path(ctx, to, b);
    if (!lstat(b, &st)) return PF_ERR_EXISTS;  /* as FAT does */
    return rename(a, b) ? from_errno() : PF_OK;
}

static pf_err p_remove(void *ctx, const char *path)
{
    char p[1600];
    full_path(ctx, path, p);
    return remove(p) ? from_errno() : PF_OK;
}

static pf_err p_mkdir(void *ctx, const char *path)
{
    char p[1600];
    full_path(ctx, path, p);
    return mkdir(p, 0755) && errno != EEXIST ? from_errno() : PF_OK;
}

static pf_err p_opendir(void *ctx, const char *path, void **dir)
{
    dir_handle *h = malloc(sizeof *h);
    if (!h) return PF_ERR_NO_MEMORY;
    full_path(ctx, path, h->path);
    h->dir = opendir(h->path);
    if (!h->dir) {
        pf_err err = from_errno();
        free(h);
        return err;
    }
    *dir = h;
    return PF_OK;
}

static pf_err p_readdir(void *ctx, void *dir, pf_dirent *out)
{
    (void)ctx;
    dir_handle *h = dir;
    for (struct dirent *e; (e = readdir(h->dir));) {
        char p[2048];
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
        if (snprintf(p, sizeof p, "%s/%s", h->path, e->d_name) >= (int)sizeof p) continue;
        if (fill(p, e->d_name, out) == PF_OK) return PF_OK;
    }
    return PF_ERR_NOT_FOUND;
}

static void p_closedir(void *ctx, void *dir)
{
    (void)ctx;
    closedir(((dir_handle *)dir)->dir);
    free(dir);
}

static uint64_t used_bytes(const char *path)
{
    uint64_t sum = 0;
    DIR *d = opendir(path);
    for (struct dirent *e; d && (e = readdir(d));) {
        char p[2048];
        struct stat st;
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
        snprintf(p, sizeof p, "%s/%s", path, e->d_name);
        if (lstat(p, &st)) continue;
        sum += S_ISDIR(st.st_mode) ? used_bytes(p) : (uint64_t)st.st_size;
    }
    if (d) closedir(d);
    return sum;
}

static pf_err p_space(void *ctx, uint64_t *total, uint64_t *free_bytes)
{
    pf_posix_card *card = ctx;
    if (card->fake_total) {
        uint64_t used = used_bytes(card->root);
        *total = card->fake_total;
        *free_bytes = used < card->fake_total ? card->fake_total - used : 0;
        return PF_OK;
    }
    struct statvfs v;
    if (statvfs(card->root, &v)) return from_errno();
    *total = (uint64_t)v.f_blocks * v.f_frsize;
    *free_bytes = (uint64_t)v.f_bavail * v.f_frsize;
    return PF_OK;
}

void pf_fs_posix_init(pf_fs *fs, pf_posix_card *card, const char *root)
{
    memset(card, 0, sizeof *card);
    snprintf(card->root, sizeof card->root, "%s", root);
    *fs = (pf_fs){
        .ctx = card, .open = p_open, .read = p_read, .write = p_write, .seek = p_seek,
        .sync = p_sync, .close = p_close, .stat = p_stat, .rename = p_rename,
        .remove = p_remove, .mkdir = p_mkdir, .opendir = p_opendir, .readdir = p_readdir,
        .closedir = p_closedir, .space = p_space,
    };
}
