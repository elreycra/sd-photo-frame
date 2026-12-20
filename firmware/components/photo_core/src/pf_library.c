/* See pf_library.h for what this promises.
 *
 * Power cuts
 * ----------
 * A photo is written to /.frame/tmp, closed, and then renamed into /photos.
 * On FAT a rename is two steps: the new name is written first, the old name is
 * removed second. ChaN, who wrote FatFs, marks this in f_rename() as "critical
 * section where an interruption can cause a cross-link": if the power goes
 * between the two, both names point at the same data.
 *
 * So the obvious clean-up, deleting everything left in /.frame/tmp, would free
 * the data of a photo that is safely in /photos. It would still look fine, and
 * be overwritten by the next photo that arrives.
 *
 * recover() therefore compares each leftover with the saved photos first:
 *
 *   JUNK     no saved photo has this content. Delete it. The sender was never
 *            told it was saved, so it will be sent again.
 *   LINKED   a saved photo has the same content, so the two may share data.
 *            Make a fresh copy "fix<n>-<name>" with data of its own, empty
 *            the saved photo, delete the leftovers, fill the photo again from
 *            the copy, delete the copy.
 *   RESTORE  a complete "fix<n>-<name>" whose saved photo is empty, gone or
 *            half filled: the power went during the step above. Fill it again.
 *            If the photo holds something else, the owner changed it on a
 *            computer. Then it stays as it is.
 *
 * The saved photo is emptied, never deleted. Emptying is a single write. A
 * long name is deleted in parts, and a power cut in between leaves the file
 * under a short name such as 202612~1.JPG, where nothing here would find it.
 *
 * The order matters. JUNK goes first, because a leftover may point at space
 * that is already marked free, and deleting it is only harmless until that
 * space is used again. If any of this fails, the library refuses to write to
 * the card until the next start, for the same reason.
 *
 * library.json is not renamed at all. It is written twice, to library.json and
 * library.json.bak, one after the other, so one complete copy always exists. */
#include "pf_library.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "pf_json.h"

#define DIR_FRAME "/.frame"
#define DIR_TMP "/.frame/tmp"
#define DIR_CACHE "/.frame/cache"
#define DIR_PHOTOS "/photos"
#define LIBRARY_MAIN "/.frame/library.json"
#define LIBRARY_BACKUP "/.frame/library.json.bak"
#define LIBRARY_VERSION 1

#define DEFAULT_RESERVE (8u * 1024u * 1024u)
#define IO_BUFFER 16384

/* ---- small helpers ---- */

/* Text that never moves, so photos can point into it. */
typedef struct chunk {
    struct chunk *next;
    size_t used, cap;
    char data[];
} chunk;

static const char *keep_text(chunk **arena, const char *text)
{
    size_t n = strlen(text) + 1;
    if (n == 1) return "";
    chunk *c = *arena;
    if (!c || c->cap - c->used < n) {
        size_t cap = n > 32000 ? n : 32000;
        c = malloc(sizeof *c + cap);
        if (!c) return NULL;
        *c = (chunk){ .next = *arena, .cap = cap };
        *arena = c;
    }
    char *p = c->data + c->used;
    memcpy(p, text, n);
    c->used += n;
    return p;
}

static void free_text(chunk **arena)
{
    while (*arena) {
        chunk *next = (*arena)->next;
        free(*arena);
        *arena = next;
    }
}

/* Makes room for one more item. items is a pointer to the array pointer.
 * Grows by a quarter: doubling would waste over a megabyte at 20,000 photos. */
static bool grow(void *items, size_t n, size_t *cap, size_t item_size)
{
    if (n < *cap) return true;
    size_t want = *cap + *cap / 4 + 64;
    void *p = realloc(*(void **)items, want * item_size);
    if (!p) return false;
    *(void **)items = p;
    *cap = want;
    return true;
}

static bool starts_with(const char *s, const char *prefix)
{
    return !strncmp(s, prefix, strlen(prefix));
}

/* ---- date and file names ---- */

static void civil_from_days(int64_t days, int *year, int *month, int *day)
{
    days += 719468;
    int64_t era = (days >= 0 ? days : days - 146096) / 146097;
    unsigned doe = (unsigned)(days - era * 146097);
    unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    unsigned mp = (5 * doy + 2) / 153;
    *day = (int)(doy - (153 * mp + 2) / 5 + 1);
    *month = (int)(mp < 10 ? mp + 3 : mp - 9);
    *year = (int)((int64_t)yoe + era * 400) + (*month <= 2);
}

static int64_t days_from_civil(int year, int month, int day)
{
    year -= month <= 2;
    int64_t era = (year >= 0 ? year : year - 399) / 400;
    unsigned yoe = (unsigned)(year - era * 400);
    unsigned doy = (unsigned)((153 * (month + (month > 2 ? -3 : 9)) + 2) / 5 + day - 1);
    unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + (int64_t)doe - 719468;
}

#define YEAR_2000 946684800ll
#define YEAR_2025 1735689600ll
#define YEAR_2100 4102444800ll

pf_err pf_received_name(int64_t now, uint32_t hash8, char out[PF_RECEIVED_NAME_SIZE])
{
    if (now < YEAR_2000 || now >= YEAR_2100) return PF_ERR_BAD_ARG;
    int y, m, d, s = (int)(now % 86400);
    civil_from_days(now / 86400, &y, &m, &d);
    snprintf(out, PF_RECEIVED_NAME_SIZE, "%04u%02u%02u-%02u%02u%02u-%08x.jpg",
             (unsigned)y % 10000u, (unsigned)m % 100u, (unsigned)d % 100u,
             (unsigned)s / 3600u % 100u, (unsigned)s / 60u % 60u, (unsigned)s % 60u,
             (unsigned)hash8);
    return PF_OK;
}

static bool parse_received(const char *name, int64_t *when, uint32_t *hash8)
{
    static const char shape[] = "dddddddd-dddddd-hhhhhhhh.jpg";
    if (strlen(name) != sizeof shape - 1) return false;
    uint32_t h = 0;
    for (size_t i = 0; shape[i]; i++) {
        char c = name[i];
        bool digit = c >= '0' && c <= '9';
        if (shape[i] == 'd') {
            if (!digit) return false;
        } else if (i >= 16 && i < 24) {
            if (!digit && !(c >= 'a' && c <= 'f')) return false;
            h = h << 4 | (uint32_t)(digit ? c - '0' : c - 'a' + 10);
        } else if (c != shape[i]) {
            return false;
        }
    }
#define TWO(i) ((name[i] - '0') * 10 + (name[(i) + 1] - '0'))
    int y = TWO(0) * 100 + TWO(2), m = TWO(4), d = TWO(6);
    if (m < 1 || m > 12 || d < 1 || d > 31) return false;
    if (when)
        *when = days_from_civil(y, m, d) * 86400 + TWO(9) * 3600 + TWO(11) * 60 + TWO(13);
#undef TWO
    if (hash8) *hash8 = h;
    return true;
}

bool pf_received_name_parse(const char *name, uint32_t *hash8)
{
    return parse_received(name, NULL, hash8);
}

/* "/photos/2026-12" for "20261220-153012-a1b2c3d4.jpg" */
static void received_folder(const char *name, char out[32])
{
    snprintf(out, 32, DIR_PHOTOS "/%.4s-%.2s", name, name + 4);
}

static bool is_received_path(const char *path, uint32_t *hash8)
{
    const char *slash = strrchr(path, '/');
    return starts_with(path, DIR_PHOTOS "/") && slash && pf_received_name_parse(slash + 1, hash8);
}

/* ---- the index ---- */

typedef struct {
    const char *path;
    uint32_t size, mtime;
    pf_skip why;
} skipped_file;

typedef struct {
    chunk *text;
    pf_photo *photos;
    size_t n, cap;
    skipped_file *skipped;  /* only files that had to be opened to find out */
    size_t n_skipped, cap_skipped;
    uint32_t skip_count[PF_SKIP_COUNT];
    bool cut_off;
} library_index;

struct pf_library {
    pf_library_config cfg;
    library_index ix;
    bool scanned;
    bool dirty;
    uint32_t seq;        /* counts saves, so the newer of two copies is known */
    bool backup_is_good; /* library.json.bak is the copy to keep until the other is written */
    unsigned next_tmp;
    pf_err blocked;      /* not PF_OK: clean-up is unfinished, do not write to the card */
    library_index *scan; /* what the running scan has found so far, or NULL */
    chunk *gone_text;    /* photos deleted while that scan was running */
    const char **gone;
    size_t n_gone, cap_gone;
};

static void free_index(library_index *ix)
{
    free_text(&ix->text);
    free(ix->photos);
    free(ix->skipped);
    memset(ix, 0, sizeof *ix);
}

/* By folder first, then by name, so an album stays together even when it has
 * folders inside. */
static int compare_paths(const char *a, const char *b)
{
    const char *sa = strrchr(a, '/'), *sb = strrchr(b, '/');
    size_t da = sa ? (size_t)(sa - a) : 0, db = sb ? (size_t)(sb - b) : 0;
    int c = memcmp(a, b, da < db ? da : db);
    if (c) return c;
    if (da != db) return da < db ? -1 : 1;
    return strcmp(a + da, b + db);
}

static int compare_photos(const void *a, const void *b)
{
    return compare_paths(((const pf_photo *)a)->path, ((const pf_photo *)b)->path);
}

static int compare_skipped(const void *a, const void *b)
{
    return compare_paths(((const skipped_file *)a)->path, ((const skipped_file *)b)->path);
}

static void sort_index(library_index *ix)
{
    if (ix->n) qsort(ix->photos, ix->n, sizeof *ix->photos, compare_photos);
    if (ix->n_skipped) qsort(ix->skipped, ix->n_skipped, sizeof *ix->skipped, compare_skipped);
}

static pf_photo *find_photo(const library_index *ix, const char *path)
{
    pf_photo key = { .path = path };
    return ix->n ? bsearch(&key, ix->photos, ix->n, sizeof key, compare_photos) : NULL;
}

static const skipped_file *find_skipped(const library_index *ix, const char *path)
{
    skipped_file key = { .path = path };
    return ix->n_skipped ? bsearch(&key, ix->skipped, ix->n_skipped, sizeof key, compare_skipped) : NULL;
}

/* Adds at the end. Copies the texts. */
static pf_err add_photo(library_index *ix, const pf_photo *photo)
{
    if (!grow(&ix->photos, ix->n, &ix->cap, sizeof *ix->photos)) return PF_ERR_NO_MEMORY;
    pf_photo p = *photo;
    p.path = keep_text(&ix->text, photo->path);
    p.caption = keep_text(&ix->text, photo->caption);
    /* Photos next to each other often come from the same person. */
    if (ix->n && !strcmp(ix->photos[ix->n - 1].sender, photo->sender))
        p.sender = ix->photos[ix->n - 1].sender;
    else
        p.sender = keep_text(&ix->text, photo->sender);
    if (!p.path || !p.caption || !p.sender) return PF_ERR_NO_MEMORY;
    p.received = is_received_path(p.path, &p.hash8);
    if (!p.received) p.hash8 = 0;
    p.fresh = false;
    ix->photos[ix->n++] = p;
    return PF_OK;
}

static pf_err add_skipped(library_index *ix, const char *path, uint32_t size, uint32_t mtime, pf_skip why)
{
    if (!grow(&ix->skipped, ix->n_skipped, &ix->cap_skipped, sizeof *ix->skipped)) return PF_ERR_NO_MEMORY;
    const char *kept = keep_text(&ix->text, path);
    if (!kept) return PF_ERR_NO_MEMORY;
    ix->skipped[ix->n_skipped++] = (skipped_file){ kept, size, mtime, why };
    ix->skip_count[why]++;
    return PF_OK;
}

/* library.json comes from a card that anyone may have written. A path in it
 * must not lead out of the photo folders. */
static bool is_photo_path(const char *path)
{
    if (path[0] != '/') return false;
    for (const char *p = path; *p; p++)
        if (*p == '/' && (p[1] == '/' || p[1] == '.' || p[1] == '\0')) return false;
    return true;
}

/* ---- hashing ---- */

static pf_err hash_file(const pf_fs *fs, const char *path, uint8_t out[PF_SHA256_SIZE], uint32_t *size)
{
    void *file = NULL;
    uint32_t total = 0;
    uint8_t *buf = malloc(IO_BUFFER);
    pf_sha256 *sha = pf_sha256_new();
    pf_err err = buf && sha ? fs->open(fs->ctx, path, PF_OPEN_READ, &file) : PF_ERR_NO_MEMORY;
    for (size_t got = IO_BUFFER; !err && got == IO_BUFFER;) {
        err = fs->read(fs->ctx, file, buf, IO_BUFFER, &got);
        if (!err) err = pf_sha256_update(sha, buf, got);
        total += (uint32_t)got;
    }
    if (!err) err = pf_sha256_finish(sha, out);
    if (file) fs->close(fs->ctx, file);
    pf_sha256_free(sha);
    free(buf);
    if (size) *size = total;
    return err;
}

static uint32_t hash8_of(const uint8_t sha[PF_SHA256_SIZE])
{
    return (uint32_t)sha[0] << 24 | (uint32_t)sha[1] << 16 | (uint32_t)sha[2] << 8 | sha[3];
}

static pf_err same_content(const pf_fs *fs, const char *path, const uint8_t sha[PF_SHA256_SIZE], bool *same)
{
    uint8_t other[PF_SHA256_SIZE];
    pf_err err = hash_file(fs, path, other, NULL);
    *same = !err && !memcmp(sha, other, sizeof other);
    return err;
}

/* Looks through /photos on the card itself, not in the index. */
static pf_err find_on_card(const pf_fs *fs, uint32_t hash8, uint32_t size, char out[64])
{
    void *top = NULL, *sub = NULL;
    pf_dirent d;
    pf_err err = fs->opendir(fs->ctx, DIR_PHOTOS, &top);
    if (err) return err;
    while (!(err = fs->readdir(fs->ctx, top, &d))) {
        char folder[32];
        if (!d.is_dir || strlen(d.name) != 7) continue;
        snprintf(folder, sizeof folder, DIR_PHOTOS "/%.7s", d.name);
        err = fs->opendir(fs->ctx, folder, &sub);
        if (err) break;
        while (!(err = fs->readdir(fs->ctx, sub, &d))) {
            uint32_t h;
            if (d.is_dir || d.size != size || !pf_received_name_parse(d.name, &h) || h != hash8) continue;
            snprintf(out, 64, "%s/%.28s", folder, d.name);
            break;
        }
        fs->closedir(fs->ctx, sub);
        if (err != PF_ERR_NOT_FOUND) break;  /* found it, or a card error */
    }
    fs->closedir(fs->ctx, top);
    return err;
}

/* ---- clean-up after a power cut ---- */

typedef struct {
    char name[48];
    enum { JUNK, LINKED, RESTORE, DONE } state;
    uint8_t sha[PF_SHA256_SIZE];
    uint32_t size;
    unsigned fix;         /* n of "fix<n>-", 0 for other names */
    char final_path[64];  /* LINKED and RESTORE */
} leftover;

#define MAX_LEFTOVERS 32

static void tmp_path(char out[80], const char *name) { snprintf(out, 80, DIR_TMP "/%.47s", name); }

/* "fix12-20261220-153012-a1b2c3d4.jpg" gives 12 and the name after the dash. */
static unsigned parse_fix(const char *name, const char **final_name)
{
    unsigned n = 0;
    if (!starts_with(name, "fix")) return 0;
    const char *p = name + 3;
    for (; *p >= '0' && *p <= '9' && n < 100000; p++) n = n * 10 + (unsigned)(*p - '0');
    if (*p != '-' || !pf_received_name_parse(p + 1, NULL)) return 0;
    *final_name = p + 1;
    return n;
}

/* Whether the saved photo can be filled from this copy: it is gone, empty, or
 * has nothing but the beginning of the copy. */
static pf_err may_fill(const pf_fs *fs, const char *photo, const char *copy, bool *yes)
{
    void *a = NULL, *b = NULL;
    size_t got = IO_BUFFER, got_copy;
    *yes = false;
    pf_err err = fs->open(fs->ctx, photo, PF_OPEN_READ, &a);
    if (err == PF_ERR_NOT_FOUND) { *yes = true; return PF_OK; }
    if (err) return err;
    uint8_t *buf = malloc(2 * IO_BUFFER);
    err = buf ? fs->open(fs->ctx, copy, PF_OPEN_READ, &b) : PF_ERR_NO_MEMORY;
    for (*yes = !err; *yes && got == IO_BUFFER;) {
        err = fs->read(fs->ctx, a, buf, IO_BUFFER, &got);
        if (!err) err = fs->read(fs->ctx, b, buf + IO_BUFFER, IO_BUFFER, &got_copy);
        *yes = !err && got <= got_copy && !memcmp(buf, buf + IO_BUFFER, got);
    }
    if (err == PF_ERR_INCOMPLETE) { err = PF_OK; *yes = true; }  /* the photo is broken */
    if (b) fs->close(fs->ctx, b);
    fs->close(fs->ctx, a);
    free(buf);
    return err;
}

static pf_err judge_leftover(const pf_fs *fs, leftover *l)
{
    char path[80];
    const char *final_name = NULL;
    uint32_t named_hash = 0;

    l->state = JUNK;
    l->fix = parse_fix(l->name, &final_name);
    tmp_path(path, l->name);
    pf_err err = hash_file(fs, path, l->sha, &l->size);
    /* INCOMPLETE: the file's data chain is already gone. Any other error says
     * nothing about the file, so do not decide anything on it. */
    if (err == PF_ERR_INCOMPLETE) return PF_OK;
    if (err) return err;
    if (l->size == 0) return PF_OK;

    err = find_on_card(fs, hash8_of(l->sha), l->size, l->final_path);
    if (!err) {
        bool same;
        err = same_content(fs, l->final_path, l->sha, &same);
        /* If the saved photo is broken and this copy is not, use the copy. A
         * "fix" copy was read back when it was made, so if the photo of that
         * name differs, it was not filled again correctly. */
        if (err == PF_ERR_INCOMPLETE) { err = PF_OK; same = true; }
        if (l->fix && !strcmp(strrchr(l->final_path, '/') + 1, final_name)) same = true;
        if (!err && same) l->state = LINKED;
        return err;
    }
    if (err != PF_ERR_NOT_FOUND) return err;
    if (l->fix && pf_received_name_parse(final_name, &named_hash) && named_hash == hash8_of(l->sha)) {
        char folder[32];
        received_folder(final_name, folder);
        snprintf(l->final_path, sizeof l->final_path, "%s/%.28s", folder, final_name);
        bool yes;
        err = may_fill(fs, l->final_path, path, &yes);
        if (!err && yes) l->state = RESTORE;
        return err;
    }
    return PF_OK;
}

static pf_err copy_file(const pf_fs *fs, const char *from, const char *to, pf_open_mode mode)
{
    void *in = NULL, *out = NULL;
    uint8_t *buf = malloc(IO_BUFFER);
    pf_err err = buf ? fs->open(fs->ctx, from, PF_OPEN_READ, &in) : PF_ERR_NO_MEMORY;
    if (!err) err = fs->open(fs->ctx, to, mode, &out);
    for (size_t got = IO_BUFFER; !err && got == IO_BUFFER;) {
        err = fs->read(fs->ctx, in, buf, IO_BUFFER, &got);
        if (!err && got) err = fs->write(fs->ctx, out, buf, got);
    }
    if (!err) err = fs->sync(fs->ctx, out);
    if (out) {
        pf_err e = fs->close(fs->ctx, out);
        if (!err) err = e;
    }
    if (in) fs->close(fs->ctx, in);
    free(buf);
    return err;
}

/* Copies and reads the copy back. */
static pf_err copy_checked(const pf_fs *fs, const char *from, const char *to, pf_open_mode mode,
                           const uint8_t sha[PF_SHA256_SIZE])
{
    bool same;
    pf_err err = copy_file(fs, from, to, mode);
    if (!err) err = same_content(fs, to, sha, &same);
    return err ? err : same ? PF_OK : PF_ERR_IO;
}

static pf_err empty_file(const pf_fs *fs, const char *path)
{
    void *file;
    pf_err err = fs->open(fs->ctx, path, PF_OPEN_CREATE, &file);
    return err ? err : fs->close(fs->ctx, file);
}

static pf_err finish_restore(const pf_fs *fs, const char *copy, const char *final_path,
                             const uint8_t sha[PF_SHA256_SIZE])
{
    char folder[32];
    received_folder(strrchr(final_path, '/') + 1, folder);
    pf_err err = fs->mkdir(fs->ctx, folder);
    if (!err) err = copy_checked(fs, copy, final_path, PF_OPEN_CREATE, sha);
    if (!err) return fs->remove(fs->ctx, copy);
    empty_file(fs, final_path);  /* the next start tries again */
    return err;
}

static pf_err fix_linked(const pf_fs *fs, leftover *all, size_t n, const leftover *l, unsigned fix)
{
    char from[80], copy[80], name[48];
    snprintf(name, sizeof name, "fix%u-%.28s", fix % 1000000u, strrchr(l->final_path, '/') + 1);
    tmp_path(from, l->name);
    tmp_path(copy, name);

    pf_err err = copy_checked(fs, from, copy, PF_OPEN_CREATE_NEW, l->sha);
    if (err) {
        fs->remove(fs->ctx, copy);  /* has data of its own, so this is safe */
        return err;
    }
    /* From here until the last remove nothing may use new space. */
    err = empty_file(fs, l->final_path);
    for (size_t i = 0; !err && i < n; i++) {
        if (all[i].state != LINKED || memcmp(all[i].sha, l->sha, sizeof l->sha)) continue;
        char path[80];
        tmp_path(path, all[i].name);
        err = fs->remove(fs->ctx, path);
        all[i].state = DONE;
    }
    return err ? err : finish_restore(fs, copy, l->final_path, l->sha);
}

static pf_err recover(const pf_fs *fs)
{
    void *dir = NULL;
    pf_dirent d;
    size_t n = 0;
    bool more = false;
    unsigned highest = 0;
    leftover *all = NULL;

    pf_err err = fs->opendir(fs->ctx, DIR_TMP, &dir);
    if (err == PF_ERR_NOT_FOUND) return PF_OK;
    if (err) return err;
    while (!(err = fs->readdir(fs->ctx, dir, &d))) {
        if (d.is_dir || strlen(d.name) >= sizeof all->name) continue;  /* not made by us */
        if (!all && !(all = calloc(MAX_LEFTOVERS, sizeof *all))) { err = PF_ERR_NO_MEMORY; break; }
        if (n == MAX_LEFTOVERS) { more = true; break; }
        strcpy(all[n++].name, d.name);
    }
    fs->closedir(fs->ctx, dir);
    if (err == PF_ERR_NOT_FOUND) err = PF_OK;

    for (size_t i = 0; !err && i < n; i++) {
        err = judge_leftover(fs, &all[i]);
        if (all[i].fix > highest) highest = all[i].fix;
    }
    /* Of several copies of one photo only the newest surely has its own data. */
    for (size_t i = 0; !err && i < n; i++)
        for (size_t k = 0; k < n && all[i].state == RESTORE; k++)
            if (all[k].state == RESTORE && all[k].fix > all[i].fix &&
                !strcmp(all[k].final_path, all[i].final_path))
                all[i].state = JUNK;

    for (size_t i = 0; !err && i < n; i++) {
        if (all[i].state != JUNK) continue;
        char path[80];
        tmp_path(path, all[i].name);
        err = fs->remove(fs->ctx, path);
    }
    for (size_t i = 0; !err && i < n; i++) {
        if (all[i].state != RESTORE) continue;
        char path[80];
        tmp_path(path, all[i].name);
        err = finish_restore(fs, path, all[i].final_path, all[i].sha);
    }
    for (size_t i = 0; !err && i < n; i++)
        if (all[i].state == LINKED) err = fix_linked(fs, all, n, &all[i], ++highest);

    free(all);
    /* More than one round is only needed if someone filled the folder by hand. */
    return err ? err : more ? PF_ERR_IO : PF_OK;
}

/* ---- library.json ---- */

typedef struct {
    const pf_fs *fs;
    void *file;
} open_file;

static int read_json(void *ctx, void *buf, size_t n)
{
    open_file *f = ctx;
    size_t got = 0;
    return f->fs->read(f->fs->ctx, f->file, buf, n, &got) ? -1 : (int)got;
}

static pf_err write_json(void *ctx, const void *buf, size_t n)
{
    open_file *f = ctx;
    return f->fs->write(f->fs->ctx, f->file, buf, n);
}

static bool read_u32(pf_json *j, uint32_t max, uint32_t *out)
{
    int64_t v;
    if (!pf_json_int(j, &v)) return false;
    *out = v >= 0 && v <= (int64_t)max ? (uint32_t)v : 0;
    return true;
}

/* One entry of "photos" or "skipped". Room for texts comes from the caller. */
typedef struct {
    char path[PF_PATH_MAX];
    char caption[PF_CAPTION_MAX + 1];
    char sender[PF_SENDER_MAX + 1];
    char why[32];
    char key[16];
} entry_text;

static bool parse_entry(pf_json *j, entry_text *t, pf_photo *p, bool *usable)
{
    bool cut = false;
    uint32_t v;
    memset(p, 0, sizeof *p);
    t->path[0] = t->caption[0] = t->sender[0] = t->why[0] = '\0';
    if (!pf_json_object_begin(j)) return false;
    while (pf_json_object_next(j, t->key, sizeof t->key)) {
        const char *k = t->key;
        bool ok = true;
        if (!strcmp(k, "path")) ok = pf_json_string(j, t->path, sizeof t->path, &cut);
        else if (!strcmp(k, "caption")) ok = pf_json_string(j, t->caption, sizeof t->caption, NULL);
        else if (!strcmp(k, "sender")) ok = pf_json_string(j, t->sender, sizeof t->sender, NULL);
        else if (!strcmp(k, "why")) ok = pf_json_string(j, t->why, sizeof t->why, NULL);
        else if (!strcmp(k, "taken")) ok = pf_json_string(j, p->taken, sizeof p->taken, NULL);
        else if (!strcmp(k, "size")) ok = read_u32(j, UINT32_MAX, &p->size);
        else if (!strcmp(k, "mtime")) ok = read_u32(j, UINT32_MAX, &p->mtime);
        else if (!strcmp(k, "width")) { ok = read_u32(j, 65535, &v); if (ok) p->width = (uint16_t)v; }
        else if (!strcmp(k, "height")) { ok = read_u32(j, 65535, &v); if (ok) p->height = (uint16_t)v; }
        else if (!strcmp(k, "orientation")) { ok = read_u32(j, 8, &v); if (ok) p->orientation = (uint8_t)v; }
        else ok = pf_json_skip(j);
        if (!ok) return false;
    }
    if (!pf_taken_valid(p->taken)) p->taken[0] = '\0';
    p->path = t->path;
    p->caption = t->caption;
    p->sender = t->sender;
    *usable = !cut && is_photo_path(t->path);
    return !j->failed;
}

/* Reads one copy. With ix NULL only the save counter is read. An entry that
 * makes no sense is left out, and the scan will look at that file again. */
static pf_err read_library(const pf_library *lib, const char *path, uint32_t *seq, library_index *ix)
{
    const pf_fs *fs = lib->cfg.fs;
    open_file f = { .fs = fs };
    bool complete = false;
    uint32_t version = 0, memory = 0;

    *seq = 0;
    pf_err err = fs->open(fs->ctx, path, PF_OPEN_READ, &f.file);
    if (err) return err;
    entry_text *t = malloc(sizeof *t);
    pf_json *j = malloc(sizeof *j);
    if (!t || !j) { err = PF_ERR_NO_MEMORY; goto out; }
    pf_json_init(j, read_json, &f);

    err = PF_ERR_BAD_FORMAT;
    if (!pf_json_object_begin(j)) goto out;
    while (pf_json_object_next(j, t->key, sizeof t->key)) {
        bool photos = !strcmp(t->key, "photos");
        if (!strcmp(t->key, "version")) {
            if (!read_u32(j, UINT32_MAX, &version) || version != LIBRARY_VERSION) goto out;
        } else if (!strcmp(t->key, "seq")) {
            if (!read_u32(j, UINT32_MAX, seq)) goto out;
        } else if (!strcmp(t->key, "decodeMemory")) {
            if (!read_u32(j, UINT32_MAX, &memory)) goto out;
        } else if (!strcmp(t->key, "end")) {
            if (!pf_json_bool(j, &complete)) goto out;
        } else if (photos || !strcmp(t->key, "skipped")) {
            if (!version) goto out;
            if (!ix) { err = PF_OK; goto out; }
            if (!pf_json_array_begin(j)) goto out;
            while (pf_json_array_next(j)) {
                pf_photo p;
                bool usable;
                pf_err e = PF_OK;
                if (!parse_entry(j, t, &p, &usable)) goto out;
                if (!usable || ix->n + ix->n_skipped >= PF_LIBRARY_MAX_FILES) continue;
                if (photos) {
                    if (p.width && p.height && p.orientation) e = add_photo(ix, &p);
                } else if (memory == (uint32_t)lib->cfg.decode_memory) {
                    /* Reasons found with other limits may not hold any more. */
                    pf_skip why = pf_skip_from_name(t->why);
                    if (why != PF_SKIP_NONE && why != PF_SKIP_COUNT)
                        e = add_skipped(ix, p.path, p.size, p.mtime, why);
                }
                if (e) { err = e; goto out; }
            }
        } else if (!pf_json_skip(j)) {
            goto out;
        }
    }
    if (pf_json_end(j) && complete) err = PF_OK;
out:
    fs->close(fs->ctx, f.file);
    free(j);
    free(t);
    if (!err && ix) {
        sort_index(ix);
        /* The same path twice would break the search. */
        size_t kept = 0;
        for (size_t i = 0; i < ix->n; i++)
            if (!kept || strcmp(ix->photos[kept - 1].path, ix->photos[i].path))
                ix->photos[kept++] = ix->photos[i];
        ix->n = kept;
    }
    return err;
}

static pf_err load_library(pf_library *lib)
{
    static const char *const paths[2] = { LIBRARY_MAIN, LIBRARY_BACKUP };
    uint32_t seq[2] = { 0, 0 };
    bool there[2];
    for (int i = 0; i < 2; i++)
        there[i] = read_library(lib, paths[i], &seq[i], NULL) == PF_OK;
    int first = there[1] && (!there[0] || seq[1] > seq[0]);
    for (int k = 0; k < 2; k++) {
        int i = k ? !first : first;
        if (!there[i]) continue;
        pf_err err = read_library(lib, paths[i], &lib->seq, &lib->ix);
        if (!err) {
            lib->backup_is_good = i == 1;
            return PF_OK;
        }
        free_index(&lib->ix);
        if (err == PF_ERR_NO_MEMORY) return err;
    }
    lib->seq = 0;
    lib->dirty = true;  /* nothing usable, write it after the scan */
    return PF_OK;
}

static void write_common(pf_json_writer *w, const char *path, uint32_t size, uint32_t mtime)
{
    pf_jw_raw(w, "{\"path\":");
    pf_jw_string(w, path);
    pf_jw_raw(w, ",\"size\":");
    pf_jw_int(w, size);
    pf_jw_raw(w, ",\"mtime\":");
    pf_jw_int(w, mtime);
}

static pf_err write_library(const pf_library *lib, const char *path, uint32_t seq)
{
    const pf_fs *fs = lib->cfg.fs;
    const library_index *ix = &lib->ix;
    open_file f = { .fs = fs };
    pf_err err = fs->open(fs->ctx, path, PF_OPEN_CREATE, &f.file);
    if (err) return err;
    pf_json_writer *w = malloc(sizeof *w);
    if (!w) {
        fs->close(fs->ctx, f.file);
        return PF_ERR_NO_MEMORY;
    }
    pf_jw_init(w, write_json, &f);

    pf_jw_raw(w, "{\"version\":1,\"seq\":");
    pf_jw_int(w, seq);
    pf_jw_raw(w, ",\"decodeMemory\":");
    pf_jw_int(w, (int64_t)lib->cfg.decode_memory);
    pf_jw_raw(w, ",\"photos\":[");
    for (size_t i = 0; i < ix->n && !w->err; i++) {
        const pf_photo *p = &ix->photos[i];
        pf_jw_raw(w, i ? ",\n" : "\n");
        write_common(w, p->path, p->size, p->mtime);
        pf_jw_raw(w, ",\"width\":");
        pf_jw_int(w, p->width);
        pf_jw_raw(w, ",\"height\":");
        pf_jw_int(w, p->height);
        pf_jw_raw(w, ",\"orientation\":");
        pf_jw_int(w, p->orientation);
        const char *const texts[][2] = {
            { ",\"taken\":", p->taken }, { ",\"caption\":", p->caption }, { ",\"sender\":", p->sender },
        };
        for (size_t t = 0; t < 3; t++) {
            if (!texts[t][1][0]) continue;
            pf_jw_raw(w, texts[t][0]);
            pf_jw_string(w, texts[t][1]);
        }
        pf_jw_raw(w, "}");
    }
    pf_jw_raw(w, "],\"skipped\":[");
    for (size_t i = 0; i < ix->n_skipped && !w->err; i++) {
        const skipped_file *s = &ix->skipped[i];
        pf_jw_raw(w, i ? ",\n" : "\n");
        write_common(w, s->path, s->size, s->mtime);
        pf_jw_raw(w, ",\"why\":");
        pf_jw_string(w, pf_skip_name(s->why));
        pf_jw_raw(w, "}");
    }
    pf_jw_raw(w, "],\"end\":true}\n");

    err = pf_jw_flush(w);
    free(w);
    if (!err) err = fs->sync(fs->ctx, f.file);
    pf_err e = fs->close(fs->ctx, f.file);
    return err ? err : e;
}

pf_err pf_library_save(pf_library *lib)
{
    if (lib->blocked) return lib->blocked;
    if (!lib->dirty) return PF_OK;
    /* Overwrite the copy we do not depend on first. If that fails or the power
     * goes, the other one is still whole. */
    pf_err err = write_library(lib, lib->backup_is_good ? LIBRARY_MAIN : LIBRARY_BACKUP, lib->seq + 1);
    if (err) return err;
    lib->backup_is_good = !lib->backup_is_good;
    lib->seq++;
    err = write_library(lib, lib->backup_is_good ? LIBRARY_MAIN : LIBRARY_BACKUP, lib->seq);
    if (!err) lib->dirty = false;
    return err;
}

/* ---- open and scan ---- */

pf_err pf_library_open(const pf_library_config *config, pf_library **out)
{
    const pf_fs *fs = config->fs;
    pf_library *lib = calloc(1, sizeof *lib);
    *out = NULL;
    if (!lib) return PF_ERR_NO_MEMORY;
    lib->cfg = *config;
    if (!lib->cfg.reserve_bytes) lib->cfg.reserve_bytes = DEFAULT_RESERVE;

    lib->blocked = recover(fs);
    static const char *const folders[] = { DIR_FRAME, DIR_TMP, DIR_CACHE, DIR_PHOTOS };
    for (size_t i = 0; i < 4 && !lib->blocked; i++) lib->blocked = fs->mkdir(fs->ctx, folders[i]);
    /* Problems up to here only stop us from saving. What is on the card can
     * still be shown, unless the card does not answer at all. */
    pf_dirent root;
    pf_err err = fs->stat(fs->ctx, "/", &root);
    if (!err) err = load_library(lib);
    if (err) {
        pf_library_close(lib);
        return err;
    }
    *out = lib;
    return PF_OK;
}

void pf_library_close(pf_library *lib)
{
    if (!lib) return;
    free_index(&lib->ix);
    free(lib);
}

/* Hidden files, and what computers leave on every card. On a Mac each photo
 * gets a "._" twin that also ends in .jpg. */
static bool is_ignored(const char *name)
{
    static const char *const names[] = {
        "System Volume Information", "$RECYCLE.BIN", "LOST.DIR", "Thumbs.db", "desktop.ini",
    };
    if (name[0] == '.') return true;
    for (size_t i = 0; i < sizeof names / sizeof *names; i++)
        if (!strcasecmp(name, names[i])) return true;
    return false;
}

static pf_err look_at_file(pf_library *lib, library_index *ix, const char *path,
                           const pf_dirent *d, size_t *looked)
{
    const pf_photo *known = find_photo(&lib->ix, path);
    if (known && known->size == d->size && known->mtime == d->mtime) return add_photo(ix, known);
    const skipped_file *s = find_skipped(&lib->ix, path);
    if (s && s->size == d->size && s->mtime == d->mtime)
        return add_skipped(ix, path, s->size, s->mtime, s->why);

    pf_file_source state;
    pf_source src;
    pf_image_info info;
    pf_skip why = PF_SKIP_UNREADABLE;
    ++*looked;
    pf_err err = pf_source_open_file(&state, &src, lib->cfg.fs, path);
    if (!err) {
        err = pf_image_probe(&src, lib->cfg.decode_memory, &info, &why);
        pf_source_close_file(&state);
    }
    if (err) {
        /* Not remembered, so the next scan tries again. */
        ix->skip_count[PF_SKIP_UNREADABLE]++;
        return PF_OK;
    }
    if (why) return add_skipped(ix, path, d->size, d->mtime, why);

    pf_photo p = {
        .path = path, .caption = "", .sender = "", .size = d->size, .mtime = d->mtime,
        .width = info.width, .height = info.height, .orientation = info.orientation,
    };
    if (pf_taken_valid(info.taken)) strcpy(p.taken, info.taken);
    if (known) {
        /* Same name, changed file: the caption still belongs to it. */
        p.caption = known->caption;
        p.sender = known->sender;
    }
    return add_photo(ix, &p);
}

static pf_err scan_folder(pf_library *lib, library_index *ix, const char *folder, size_t *looked,
                          chunk **text, const char ***folders, size_t *n_folders, size_t *cap_folders,
                          size_t *files)
{
    const pf_fs *fs = lib->cfg.fs;
    void *dir = NULL;
    pf_dirent d;
    char path[PF_PATH_MAX];
    int depth = 0;
    for (const char *p = folder; *p; p++) depth += *p == '/';

    pf_err err = fs->opendir(fs->ctx, *folder ? folder : "/", &dir);
    if (err) return err;
    while (!(err = fs->readdir(fs->ctx, dir, &d))) {
        if (is_ignored(d.name)) continue;
        if (lib->cfg.breathe) lib->cfg.breathe(lib->cfg.breathe_ctx);
        int len = snprintf(path, sizeof path, "%s/%s", folder, d.name);
        bool too_long = len < 0 || (size_t)len >= sizeof path;
        if (d.is_dir) {
            if (too_long || depth >= PF_LIBRARY_MAX_DEPTH || *n_folders >= PF_LIBRARY_MAX_FOLDERS) {
                ix->cut_off = true;
                continue;
            }
            const char *kept = keep_text(text, path);
            if (!kept || !grow(folders, *n_folders, cap_folders, sizeof **folders)) {
                err = PF_ERR_NO_MEMORY;
                break;
            }
            (*folders)[(*n_folders)++] = kept;
            continue;
        }
        if (*files >= PF_LIBRARY_MAX_FILES) {
            ix->cut_off = true;
            err = PF_ERR_NOT_FOUND;
            break;
        }
        ++*files;
        pf_skip why = too_long ? PF_SKIP_NAME_TOO_LONG : pf_image_skip_by_name(d.name);
        if (why) {
            ix->skip_count[why]++;
            continue;
        }
        err = look_at_file(lib, ix, path, &d, looked);
        if (err) break;
    }
    fs->closedir(fs->ctx, dir);
    return err == PF_ERR_NOT_FOUND ? PF_OK : err;
}

static void take_out(library_index *ix, const pf_photo *p)
{
    size_t at = (size_t)(p - ix->photos);
    memmove(&ix->photos[at], &ix->photos[at + 1], (--ix->n - at) * sizeof *p);
}

static void forget_gone(pf_library *lib)
{
    free_text(&lib->gone_text);
    free(lib->gone);
    lib->gone = NULL;
    lib->n_gone = lib->cap_gone = 0;
}

/* Brings what happened to the old index during the scan into the new one. */
static pf_err catch_up(pf_library *lib, library_index *ix)
{
    for (size_t i = 0; i < lib->n_gone; i++) {
        const pf_photo *p = find_photo(ix, lib->gone[i]);
        if (p) take_out(ix, p);
    }
    size_t sorted = ix->n;
    for (size_t i = 0; i < lib->ix.n; i++) {
        const pf_photo *p = &lib->ix.photos[i];
        if (!p->fresh) continue;
        size_t all = ix->n;
        ix->n = sorted;  /* only this part can be searched */
        pf_photo *seen = find_photo(ix, p->path);
        ix->n = all;
        if (seen) {
            const char *caption = keep_text(&ix->text, p->caption), *sender = keep_text(&ix->text, p->sender);
            if (!caption || !sender) return PF_ERR_NO_MEMORY;
            seen->caption = caption;
            seen->sender = sender;
            memcpy(seen->taken, p->taken, sizeof seen->taken);
        } else {
            pf_err err = add_photo(ix, p);
            if (err) return err;
        }
    }
    if (ix->n != sorted) sort_index(ix);
    return PF_OK;
}

pf_err pf_library_scan(pf_library *lib)
{
    const pf_fs *fs = lib->cfg.fs;
    library_index ix = { 0 };
    chunk *text = NULL;
    const char **folders = NULL;
    size_t n_folders = 0, cap_folders = 0, files = 0, looked = 0;

    lib->scan = &ix;
    /* One folder at a time, so only one is ever open. */
    pf_err err = grow(&folders, 0, &cap_folders, sizeof *folders) ? PF_OK : PF_ERR_NO_MEMORY;
    if (!err) folders[n_folders++] = "";
    for (size_t i = 0; !err && i < n_folders; i++)
        err = scan_folder(lib, &ix, folders[i], &looked, &text, &folders, &n_folders, &cap_folders, &files);
    free(folders);
    free_text(&text);

    /* Many unreadable files usually mean the card was pulled out. */
    pf_dirent d;
    if (!err && ix.skip_count[PF_SKIP_UNREADABLE]) err = fs->stat(fs->ctx, "/", &d);
    lib->scan = NULL;
    if (!err) {
        sort_index(&ix);
        err = catch_up(lib, &ix);
    }
    forget_gone(lib);
    if (err) {
        free_index(&ix);
        return err;
    }
    if (looked || ix.n != lib->ix.n || ix.n_skipped != lib->ix.n_skipped) lib->dirty = true;
    free_index(&lib->ix);
    lib->ix = ix;
    lib->scanned = true;
    return PF_OK;
}

size_t pf_library_count(const pf_library *lib) { return lib->ix.n; }

const pf_photo *pf_library_at(const pf_library *lib, size_t i)
{
    return i < lib->ix.n ? &lib->ix.photos[i] : NULL;
}

static const library_index *found_index(const pf_library *lib)
{
    return lib->scan && !lib->ix.n ? lib->scan : &lib->ix;
}

size_t pf_library_found(const pf_library *lib) { return found_index(lib)->n; }

const char *pf_library_found_path(const pf_library *lib, size_t i)
{
    const library_index *ix = found_index(lib);
    return i < ix->n ? ix->photos[i].path : NULL;
}

pf_err pf_library_delete(pf_library *lib, size_t i)
{
    if (i >= lib->ix.n) return PF_ERR_NOT_FOUND;
    /* Until the clean-up is done two names may share data, and deleting one
     * would free the data of the other. */
    if (lib->blocked) return lib->blocked;
    const char *path = lib->ix.photos[i].path;
    if (lib->scan) {
        const char *kept = keep_text(&lib->gone_text, path);
        if (!kept || !grow(&lib->gone, lib->n_gone, &lib->cap_gone, sizeof *lib->gone)) return PF_ERR_NO_MEMORY;
        lib->gone[lib->n_gone++] = kept;
    }
    pf_err err = lib->cfg.fs->remove(lib->cfg.fs->ctx, path);
    if (err && err != PF_ERR_NOT_FOUND) {
        if (lib->scan) lib->n_gone--;
        return err;
    }
    take_out(&lib->ix, &lib->ix.photos[i]);
    lib->dirty = true;
    return PF_OK;
}

size_t pf_library_after(const pf_library *lib, const char *path)
{
    size_t low = 0, high = lib->ix.n;
    while (low < high) {
        size_t mid = (low + high) / 2;
        if (compare_paths(lib->ix.photos[mid].path, path) <= 0) low = mid + 1;
        else high = mid;
    }
    return low;
}

uint32_t pf_library_skipped(const pf_library *lib, pf_skip why)
{
    return (unsigned)why < PF_SKIP_COUNT ? lib->ix.skip_count[why] : 0;
}

bool pf_library_is_cut_off(const pf_library *lib) { return lib->ix.cut_off; }

pf_err pf_library_space(const pf_library *lib, uint64_t *total, uint64_t *free_bytes)
{
    pf_err err = lib->cfg.fs->space(lib->cfg.fs->ctx, total, free_bytes);
    if (!err) *free_bytes -= *free_bytes < lib->cfg.reserve_bytes ? *free_bytes : lib->cfg.reserve_bytes;
    return err;
}

/* ---- receiving a photo ---- */

struct pf_incoming {
    pf_library *lib;
    void *file;
    pf_sha256 *sha;
    uint32_t size, written;
    uint32_t end_at;  /* behind the last FF D9, the mark at the end of a JPEG */
    uint8_t last;     /* byte that was written */
    pf_err err;
    char path[80];
};

/* Deletes copies from the cache until need bytes are free. FatFs and POSIX both
 * allow removing files while going through their folder. */
static pf_err make_room(const pf_fs *fs, uint64_t need)
{
    void *dir;
    pf_dirent d;
    uint64_t total, left;
    char path[PF_NAME_MAX + sizeof DIR_CACHE + 2];
    pf_err err = fs->opendir(fs->ctx, DIR_CACHE, &dir);
    if (err) return err == PF_ERR_NOT_FOUND ? PF_ERR_CARD_FULL : err;
    bool enough = false;
    while (!enough && !(err = fs->readdir(fs->ctx, dir, &d))) {
        if (d.is_dir) continue;
        snprintf(path, sizeof path, DIR_CACHE "/%s", d.name);
        err = fs->remove(fs->ctx, path);
        if (!err) err = fs->space(fs->ctx, &total, &left);
        if (err) break;
        enough = left >= need;
    }
    fs->closedir(fs->ctx, dir);
    return err == PF_ERR_NOT_FOUND ? PF_ERR_CARD_FULL : err;
}

static pf_err check_space(pf_library *lib, uint32_t size)
{
    const pf_fs *fs = lib->cfg.fs;
    uint64_t total, left, need = (uint64_t)size + lib->cfg.reserve_bytes;
    pf_err err = fs->space(fs->ctx, &total, &left);
    return err || left >= need ? err : make_room(fs, need);
}

void pf_incoming_abort(pf_incoming *in)
{
    if (!in) return;
    const pf_fs *fs = in->lib->cfg.fs;
    if (in->file) fs->close(fs->ctx, in->file);
    fs->remove(fs->ctx, in->path);
    pf_sha256_free(in->sha);
    free(in);
}

pf_err pf_library_begin(pf_library *lib, uint32_t size, pf_incoming **out)
{
    const pf_fs *fs = lib->cfg.fs;
    *out = NULL;
    if (lib->blocked) return lib->blocked;
    pf_err err = check_space(lib, size);
    if (err) return err;
    pf_incoming *in = calloc(1, sizeof *in);
    if (!in) return PF_ERR_NO_MEMORY;
    in->lib = lib;
    in->size = size;
    in->sha = pf_sha256_new();
    err = in->sha ? PF_ERR_EXISTS : PF_ERR_NO_MEMORY;
    for (int i = 0; i < 1000 && err == PF_ERR_EXISTS; i++) {
        snprintf(in->path, sizeof in->path, DIR_TMP "/in-%u.part", lib->next_tmp++);
        err = fs->open(fs->ctx, in->path, PF_OPEN_CREATE_NEW, &in->file);
    }
    if (err) {
        pf_sha256_free(in->sha);
        free(in);
        return err;
    }
    *out = in;
    return PF_OK;
}

pf_err pf_incoming_write(pf_incoming *in, const void *data, size_t n)
{
    const pf_fs *fs = in->lib->cfg.fs;
    if (in->err) return in->err;
    if (n > UINT32_MAX - in->written || (in->size && n > in->size - in->written))
        return in->err = PF_ERR_TOO_LARGE;
    in->err = pf_sha256_update(in->sha, data, n);
    if (!in->err) in->err = fs->write(fs->ctx, in->file, data, n);
    const uint8_t *b = data;
    if (n && in->last == 0xFF && b[0] == 0xD9) in->end_at = in->written + 1;
    for (size_t i = n; i-- > 1;)
        if (b[i] == 0xD9 && b[i - 1] == 0xFF) {
            in->end_at = in->written + (uint32_t)i + 1;
            break;
        }
    if (n) in->last = b[n - 1];
    if (!in->err) in->written += (uint32_t)n;
    return in->err;
}

/* Without a set clock, sort the photo after the newest one we have. */
static int64_t usable_time(const library_index *ix, int64_t now)
{
    if (now >= YEAR_2025 && now < YEAR_2100) return now;
    int64_t newest = YEAR_2025 - 1, t;
    for (size_t i = 0; i < ix->n; i++)
        if (ix->photos[i].received &&
            parse_received(strrchr(ix->photos[i].path, '/') + 1, &t, NULL) &&
            t > newest && t < YEAR_2100 - 86400)
            newest = t;
    return newest + 1;
}

/* Fills path with the saved photo that has this content, if there is one. */
static pf_err find_duplicate(pf_library *lib, const uint8_t sha[PF_SHA256_SIZE], uint32_t size,
                             char path[64], bool *found)
{
    const pf_fs *fs = lib->cfg.fs;
    uint32_t h = hash8_of(sha);
    *found = false;
    for (size_t i = 0; i < lib->ix.n && !*found; i++) {
        const pf_photo *p = &lib->ix.photos[i];
        if (!p->received || p->hash8 != h || p->size != size || strlen(p->path) >= 64) continue;
        pf_err err = same_content(fs, p->path, sha, found);
        if (err == PF_ERR_IO) return err;
        if (*found) strcpy(path, p->path);
    }
    /* A photo saved just before a power cut is on the card but not in
     * library.json, and the sender will send it again. */
    if (!*found && !lib->scanned) {
        pf_err err = find_on_card(fs, h, size, path);
        if (!err) err = same_content(fs, path, sha, found);
        if (err && err != PF_ERR_NOT_FOUND) return err;
    }
    return PF_OK;
}

/* Puts the photo where it belongs, or updates it if it is already there.
 * Never loses a caption that was known. */
static pf_err put_in_index(pf_library *lib, const pf_photo *photo, size_t *index)
{
    library_index *ix = &lib->ix;
    pf_photo *p = find_photo(ix, photo->path);
    if (!p) {
        pf_err err = add_photo(ix, photo);
        if (err) return err;
        pf_photo added = ix->photos[ix->n - 1];
        size_t at = ix->n - 1;
        while (at > 0 && compare_paths(ix->photos[at - 1].path, added.path) > 0) at--;
        memmove(&ix->photos[at + 1], &ix->photos[at], (ix->n - 1 - at) * sizeof added);
        ix->photos[at] = added;
        *index = at;
    } else {
        const char *caption = p->caption[0] ? p->caption : keep_text(&ix->text, photo->caption);
        const char *sender = p->sender[0] ? p->sender : keep_text(&ix->text, photo->sender);
        if (!caption || !sender) return PF_ERR_NO_MEMORY;
        p->caption = caption;
        p->sender = sender;
        if (!p->taken[0]) memcpy(p->taken, photo->taken, sizeof p->taken);
        *index = (size_t)(p - ix->photos);
    }
    if (lib->scan) ix->photos[*index].fresh = true;
    lib->dirty = true;
    return PF_OK;
}

pf_err pf_incoming_finish(pf_incoming *in, const pf_photo_meta *meta, int64_t now, pf_saved *out)
{
    pf_library *lib = in->lib;
    const pf_fs *fs = lib->cfg.fs;
    uint8_t sha[PF_SHA256_SIZE];
    pf_image_info info;
    char path[64];
    bool duplicate = false;

    memset(out, 0, sizeof *out);
    pf_err err = in->err;
    if (!err && (in->written == 0 || (in->size && in->written != in->size))) err = PF_ERR_INCOMPLETE;
    if (!err) err = fs->sync(fs->ctx, in->file);
    if (!err) {
        err = fs->close(fs->ctx, in->file);
        in->file = NULL;
    }
    if (!err) err = pf_sha256_finish(in->sha, sha);
    if (!err) {
        pf_file_source state;
        pf_source src;
        err = pf_source_open_file(&state, &src, fs, in->path);
        if (!err) {
            err = pf_image_probe(&src, lib->cfg.decode_memory, &info, &out->why);
            /* A photo that was cut off would be saved and never shown, so it is
             * better to tell the sender. Phones hide short films behind some
             * photos, so the mark can be far from the end of the file. A small
             * preview in the headers has one too, which does not count. */
            if (!err && !out->why && in->end_at <= info.data_at) out->why = PF_SKIP_DAMAGED;
            pf_source_close_file(&state);
        }
        if (!err && out->why) err = PF_ERR_NOT_SHOWABLE;
    }
    if (!err) err = find_duplicate(lib, sha, in->written, path, &duplicate);
    if (!err && !duplicate) {
        char name[PF_RECEIVED_NAME_SIZE], folder[32];
        pf_dirent d;
        now = usable_time(&lib->ix, now);
        /* The same name would need the same second and the same first 8 digits
         * of the hash with different content. Move on by a second. */
        do {
            err = pf_received_name(now++, hash8_of(sha), name);
            if (err) break;
            received_folder(name, folder);
            snprintf(path, sizeof path, "%s/%.28s", folder, name);
            err = fs->stat(fs->ctx, path, &d);
        } while (!err);
        if (err == PF_ERR_NOT_FOUND) err = fs->mkdir(fs->ctx, folder);
        /* Make sure there is memory for the entry before the photo moves. */
        if (!err && !grow(&lib->ix.photos, lib->ix.n, &lib->ix.cap, sizeof *lib->ix.photos))
            err = PF_ERR_NO_MEMORY;
        if (!err) {
            err = fs->rename(fs->ctx, in->path, path);
            if (err) {
                /* It may have got half way, so the temporary name must not be
                 * deleted now. The next start sorts it out. */
                lib->blocked = err;
                pf_sha256_free(in->sha);
                free(in);
                return err;
            }
        }
    }
    if (err) {
        pf_incoming_abort(in);
        return err;
    }

    /* From here on the photo is safe, whatever happens. */
    if (duplicate) fs->remove(fs->ctx, in->path);
    pf_photo p = {
        .path = path, .caption = meta ? meta->caption : "", .sender = meta ? meta->sender : "",
        .size = in->written, .width = info.width, .height = info.height, .orientation = info.orientation,
    };
    if (meta && pf_taken_valid(meta->taken)) strcpy(p.taken, meta->taken);
    else if (pf_taken_valid(info.taken)) strcpy(p.taken, info.taken);
    pf_dirent d;
    if (!fs->stat(fs->ctx, path, &d)) p.mtime = d.mtime;
    pf_sha256_free(in->sha);
    free(in);
    out->duplicate = duplicate;
    /* Only memory can run out here. The photo is saved, but not in the list
     * until the next scan. */
    if (put_in_index(lib, &p, &out->index)) out->index = SIZE_MAX;
    return PF_OK;
}
