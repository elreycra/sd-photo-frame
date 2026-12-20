#include "memfat.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    int entry;
    bool writing;
    uint32_t start, size, pos, last;
} mf_file;

typedef struct { char path[PF_PATH_MAX]; int next; } mf_dir;

/* One write to the card. false once the power is gone. */
static bool step(memfat *m)
{
    if (m->dead) return false;
    if (m->cut_after >= 0 && m->steps >= m->cut_after) {
        m->hit = true;
        m->dead = !m->glitch;
        m->cut_after = -1;
        return false;
    }
    m->steps++;
    return true;
}
#define STEP(m) do { if (!step(m)) return PF_ERR_IO; } while (0)
#define ALIVE(m) do { if ((m)->dead) return PF_ERR_IO; } while (0)

static int find(const memfat *m, const char *path)
{
    for (int i = 0; i < MF_ENTRIES; i++)
        if (m->entries[i].used && !strcmp(m->entries[i].path, path)) return i;
    return -1;
}

static bool parent_exists(const memfat *m, const char *path)
{
    char p[PF_PATH_MAX];
    strcpy(p, path);
    char *slash = strrchr(p, '/');
    if (slash == p) return true;
    *slash = '\0';
    int i = find(m, p);
    return i >= 0 && m->entries[i].is_dir;
}

static int new_entry(memfat *m, const char *path, mf_entry e)
{
    for (int i = 0; i < MF_ENTRIES; i++) {
        if (m->entries[i].used) continue;
        if (!step(m)) return -1;
        e.used = true;
        strcpy(e.path, path);
        m->entries[i] = e;
        return i;
    }
    fprintf(stderr, "memfat: out of entries\n");
    abort();
}

static pf_err free_chain(memfat *m, uint32_t c)
{
    while (c && c != MF_END) {
        uint32_t next = m->next[c];
        if (next == 0) break;  /* already free: FatFs stops here too */
        STEP(m);
        m->next[c] = 0;
        c = next;
    }
    return PF_OK;
}

/* A long name takes several entries, which can lie in two sectors. If only the
 * first of them is gone, FatFs shows the file under its short name. */
static pf_err drop_name(memfat *m, int i)
{
    char *name = strrchr(m->entries[i].path, '/') + 1, *dot = strrchr(name, '.'), type[4] = "";
    if (dot) snprintf(type, sizeof type, "%.3s", dot + 1);
    STEP(m);
    snprintf(name, 13, "%.*s~%d.%s", dot && dot - name < 4 ? (int)(dot - name) : 4, name, i, type);
    STEP(m);
    m->entries[i].used = false;
    return PF_OK;
}

static pf_err m_open(void *ctx, const char *path, pf_open_mode mode, void **file)
{
    memfat *m = ctx;
    ALIVE(m);
    int i = find(m, path);
    if (i >= 0 && m->entries[i].is_dir) return PF_ERR_NOT_FOUND;
    if (mode == PF_OPEN_READ) {
        if (i < 0) return PF_ERR_NOT_FOUND;
    } else if (i >= 0) {
        if (mode == PF_OPEN_CREATE_NEW) return PF_ERR_EXISTS;
        uint32_t start = m->entries[i].start;
        STEP(m);
        m->entries[i].start = m->entries[i].size = 0;
        m->entries[i].mtime = ++m->clock;
        pf_err err = free_chain(m, start);
        if (err) return err;
    } else {
        if (!parent_exists(m, path)) return PF_ERR_NOT_FOUND;
        i = new_entry(m, path, (mf_entry){ .mtime = ++m->clock });
        if (i < 0) return PF_ERR_IO;
    }
    mf_file *f = calloc(1, sizeof *f);
    *f = (mf_file){ .entry = i, .writing = mode != PF_OPEN_READ,
                    .start = m->entries[i].start, .size = m->entries[i].size };
    m->open_handles++;
    *file = f;
    return PF_OK;
}

static pf_err m_read(void *ctx, void *file, void *buf, size_t n, size_t *got)
{
    memfat *m = ctx;
    mf_file *f = file;
    *got = 0;
    ALIVE(m);
    uint32_t c = f->start;
    for (uint32_t k = 0; k < f->pos / MF_CLUSTER; k++) {
        if (f->pos == f->size && f->pos % MF_CLUSTER == 0 && k + 1 == f->pos / MF_CLUSTER) break;
        c = m->next[c];
        if (c == 0 || c == MF_END) return PF_ERR_INCOMPLETE;
    }
    while (n && f->pos < f->size) {
        uint32_t in = f->pos % MF_CLUSTER, part = MF_CLUSTER - in;
        if (part > n) part = (uint32_t)n;
        if (part > f->size - f->pos) part = f->size - f->pos;
        memcpy((char *)buf + *got, m->data[c] + in, part);
        *got += part;
        f->pos += part;
        n -= part;
        if (f->pos % MF_CLUSTER == 0 && f->pos < f->size) {
            c = m->next[c];
            if (c == 0 || c == MF_END) return PF_ERR_INCOMPLETE;
        }
    }
    return PF_OK;
}

static pf_err m_write(void *ctx, void *file, const void *buf, size_t n)
{
    memfat *m = ctx;
    mf_file *f = file;
    const uint8_t *p = buf;
    ALIVE(m);
    while (n) {
        uint32_t in = f->pos % MF_CLUSTER;
        if (in == 0) {
            uint32_t c = 1;
            while (c < MF_CLUSTERS && m->next[c]) c++;
            if (c == MF_CLUSTERS) return PF_ERR_CARD_FULL;
            STEP(m);
            m->next[c] = MF_END;
            if (f->last) {
                STEP(m);
                m->next[f->last] = c;
            } else {
                f->start = c;
            }
            f->last = c;
        }
        uint32_t part = MF_CLUSTER - in;
        if (part > n) part = (uint32_t)n;
        STEP(m);
        memcpy(m->data[f->last] + in, p, part);
        p += part;
        n -= part;
        f->pos += part;
        f->size = f->pos;
    }
    return PF_OK;
}

static pf_err m_seek(void *ctx, void *file, uint32_t offset)
{
    ALIVE((memfat *)ctx);
    ((mf_file *)file)->pos = offset;
    return PF_OK;
}

static pf_err m_sync(void *ctx, void *file)
{
    memfat *m = ctx;
    mf_file *f = file;
    ALIVE(m);
    mf_entry *e = &m->entries[f->entry];
    if (f->writing && (e->size != f->size || e->start != f->start)) {
        STEP(m);
        e->size = f->size;
        e->start = f->start;
        e->mtime = ++m->clock;
    }
    return PF_OK;
}

static pf_err m_close(void *ctx, void *file)
{
    pf_err err = m_sync(ctx, file);
    ((memfat *)ctx)->open_handles--;
    free(file);
    return err;
}

static void describe(const mf_entry *e, pf_dirent *out)
{
    memset(out, 0, sizeof *out);
    const char *slash = strrchr(e->path, '/');
    snprintf(out->name, sizeof out->name, "%s", slash + 1);
    out->is_dir = e->is_dir;
    out->size = e->size;
    out->mtime = e->mtime;
}

static pf_err m_stat(void *ctx, const char *path, pf_dirent *out)
{
    memfat *m = ctx;
    ALIVE(m);
    if (!strcmp(path, "/")) {
        *out = (pf_dirent){ .is_dir = true };
        return PF_OK;
    }
    int i = find(m, path);
    if (i < 0) return PF_ERR_NOT_FOUND;
    describe(&m->entries[i], out);
    return PF_OK;
}

static pf_err m_rename(void *ctx, const char *from, const char *to)
{
    memfat *m = ctx;
    ALIVE(m);
    int i = find(m, from);
    if (i < 0 || !parent_exists(m, to)) return PF_ERR_NOT_FOUND;
    if (find(m, to) >= 0) return PF_ERR_EXISTS;
    if (new_entry(m, to, m->entries[i]) < 0) return PF_ERR_IO;
    return drop_name(m, i);  /* a cut here leaves both names */
}

static pf_err m_remove(void *ctx, const char *path)
{
    memfat *m = ctx;
    ALIVE(m);
    int i = find(m, path);
    if (i < 0) return PF_ERR_NOT_FOUND;
    pf_err err = drop_name(m, i);
    return err ? err : free_chain(m, m->entries[i].start);
}

static pf_err m_mkdir(void *ctx, const char *path)
{
    memfat *m = ctx;
    ALIVE(m);
    if (find(m, path) >= 0) return PF_OK;
    if (!parent_exists(m, path)) return PF_ERR_NOT_FOUND;
    return new_entry(m, path, (mf_entry){ .is_dir = true }) < 0 ? PF_ERR_IO : PF_OK;
}

static pf_err m_opendir(void *ctx, const char *path, void **dir)
{
    memfat *m = ctx;
    ALIVE(m);
    if (strcmp(path, "/")) {
        int i = find(m, path);
        if (i < 0 || !m->entries[i].is_dir) return PF_ERR_NOT_FOUND;
    }
    mf_dir *d = calloc(1, sizeof *d);
    strcpy(d->path, strcmp(path, "/") ? path : "");
    m->open_handles++;
    *dir = d;
    return PF_OK;
}

static pf_err m_readdir(void *ctx, void *dir, pf_dirent *out)
{
    memfat *m = ctx;
    mf_dir *d = dir;
    size_t n = strlen(d->path);
    ALIVE(m);
    while (d->next < MF_ENTRIES) {
        const mf_entry *e = &m->entries[d->next++];
        if (!e->used || strncmp(e->path, d->path, n) || e->path[n] != '/' || strchr(e->path + n + 1, '/'))
            continue;
        describe(e, out);
        return PF_OK;
    }
    return PF_ERR_NOT_FOUND;
}

static void m_closedir(void *ctx, void *dir)
{
    ((memfat *)ctx)->open_handles--;
    free(dir);
}

static pf_err m_space(void *ctx, uint64_t *total, uint64_t *left)
{
    memfat *m = ctx;
    ALIVE(m);
    *total = (uint64_t)(MF_CLUSTERS - 1) * MF_CLUSTER;
    *left = 0;
    for (int c = 1; c < MF_CLUSTERS; c++)
        if (!m->next[c]) *left += MF_CLUSTER;
    return PF_OK;
}

void memfat_init(memfat *m)
{
    memset(m, 0, sizeof *m);
    m->cut_after = -1;
}

void memfat_power_on(memfat *m, long cut_after)
{
    m->dead = m->glitch = m->hit = false;
    m->cut_after = cut_after < 0 ? -1 : m->steps + cut_after;
}

void memfat_fs(memfat *m, pf_fs *fs)
{
    *fs = (pf_fs){
        .ctx = m, .open = m_open, .read = m_read, .write = m_write, .seek = m_seek,
        .sync = m_sync, .close = m_close, .stat = m_stat, .rename = m_rename,
        .remove = m_remove, .mkdir = m_mkdir, .opendir = m_opendir, .readdir = m_readdir,
        .closedir = m_closedir, .space = m_space,
    };
}

const char *memfat_check(const memfat *m)
{
    static char message[PF_PATH_MAX + 64];
    static bool owned[MF_CLUSTERS];
    memset(owned, 0, sizeof owned);
    for (int i = 0; i < MF_ENTRIES; i++) {
        const mf_entry *e = &m->entries[i];
        if (!e->used || e->is_dir || !e->size) continue;
        uint32_t c = e->start, need = (e->size + MF_CLUSTER - 1) / MF_CLUSTER;
        for (uint32_t k = 0; k < need; k++) {
            const char *wrong = c == 0 || c == MF_END ? "is cut short"
                              : m->next[c] == 0 ? "uses free space"
                              : owned[c] ? "shares its data" : NULL;
            if (wrong) {
                snprintf(message, sizeof message, "%s %s", e->path, wrong);
                return message;
            }
            owned[c] = true;
            c = m->next[c];
        }
    }
    return NULL;
}

void memfat_overwrite_free_space(memfat *m)
{
    for (int c = 1; c < MF_CLUSTERS; c++)
        if (!m->next[c]) memset(m->data[c], 0xEE, MF_CLUSTER);
}
