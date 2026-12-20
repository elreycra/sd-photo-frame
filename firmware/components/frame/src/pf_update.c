/* New software from the card.
 *
 * Anyone who can put a card into the frame can also plug in a cable, so a file
 * on the card is not signed. It has to be a whole program for exactly this kind
 * of chip, and the owner has to say yes on the screen.
 *
 * The new program goes to the second place in memory. After the restart it has
 * to run well for a while before it says so. If it crashes or the power goes
 * before that, the chip starts the old one again. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "pf_inner.h"

#define CHIP_ESP32P4 18
#define DESCRIPTION 32  /* behind the header of the file and of its first part */
#define PIECE 16384
#define TRIES 2

static unsigned le16(const uint8_t *p) { return (unsigned)(p[0] | p[1] << 8); }

static bool clean_text(const uint8_t *p, char out[32])
{
    if (!memchr(p, 0, 32)) return false;
    for (int i = 0; p[i]; i++)
        if (p[i] <= ' ' || p[i] > '~') return false;
    memcpy(out, p, 32);
    return out[0] != '\0';
}

bool pf_update_read(const uint8_t *head, size_t n, int chip_revision, char version[32])
{
    char name[32];
    if (n < PF_UPDATE_HEAD || head[0] != 0xE9 || le16(head + 12) != CHIP_ESP32P4) return false;
    if (chip_revision < (int)le16(head + 15) || chip_revision > (int)le16(head + 17)) return false;
    const uint8_t *d = head + DESCRIPTION;
    if (memcmp(d, "\x32\x54\xCD\xAB", 4)) return false;
    return clean_text(d + 48, name) && !strcmp(name, "photoframe") && clean_text(d + 16, version);
}

bool pf_update_newer(const char *version, const char *than)
{
    unsigned a[3] = { 0 }, b[3] = { 0 };
    if (sscanf(version, "%5u.%5u.%5u", &a[0], &a[1], &a[2]) != 3 || sscanf(than, "%5u.%5u.%5u", &b[0], &b[1], &b[2]) != 3) return false;
    for (int i = 0; i < 3; i++)
        if (a[i] != b[i]) return a[i] > b[i];
    return false;
}

/* "1.1.0 2": the version that was installed last, and twice how often it was
 * tried. One more than that once the owner was told that it did not work. */
static int read_note(pf_frame *f, char version[32])
{
    char text[64];
    int tries = 0;
    version[0] = '\0';
    if (f->port->store->get(f->port->store->ctx, "update", text, sizeof text)) return 0;
    return sscanf(text, "%31s %d", version, &tries) == 2 ? tries : 0;
}

static void write_note(pf_frame *f, const char *version, int tries)
{
    char text[64] = "";
    if (tries) snprintf(text, sizeof text, "%.31s %d", version, tries);
    f->port->store->set(f->port->store->ctx, "update", text);
}

void pf_update_look(pf_frame *f, const pf_fs *fs)
{
    void *dir;
    pf_dirent d;
    char tried[32], best[32] = "", best_path[PF_PATH_MAX] = "";
    uint32_t best_size = 0;
    int tries = read_note(f, tried);
    if (fs->opendir(fs->ctx, "/", &dir)) return;
    while (!fs->readdir(fs->ctx, dir, &d)) {
        size_t n = strlen(d.name), got = 0;
        uint8_t head[PF_UPDATE_HEAD];
        char path[PF_NAME_MAX + 2], version[32];
        void *file;
        if (d.is_dir || n < 5 || strncasecmp(d.name, "photoframe", 10) || strcasecmp(d.name + n - 4, ".bin")) continue;
        snprintf(path, sizeof path, "/%s", d.name);
        if (fs->open(fs->ctx, path, PF_OPEN_READ, &file)) continue;
        pf_err err = fs->read(fs->ctx, file, head, sizeof head, &got);
        fs->close(fs->ctx, file);
        if (err || !pf_update_read(head, got, f->port->chip_revision, version)) continue;
        if (!pf_update_newer(version, best[0] ? best : f->port->version)) continue;
        if (tries / 2 >= TRIES && !strcmp(version, tried)) continue;  /* it did not work here */
        strcpy(best, version);
        strcpy(best_path, path);
        best_size = d.size;
    }
    fs->closedir(fs->ctx, dir);
    if (!best[0]) return;
    pthread_mutex_lock(&f->lock);
    strcpy(f->new_version, best);
    strcpy(f->update_path, best_path);
    f->update_size = best_size;
    pthread_mutex_unlock(&f->lock);
    pf_tell(f, NEWS_UPDATE);
}

void pf_update_install(pf_frame *f, const pf_fs *fs)
{
    const pf_port *port = f->port;
    char path[PF_PATH_MAX], version[32], tried[32];
    uint32_t size, done = 0;
    void *file = NULL;
    uint8_t *buf = malloc(PIECE);
    pthread_mutex_lock(&f->lock);
    strcpy(path, f->update_path);
    strcpy(version, f->new_version);
    size = f->update_size;
    pthread_mutex_unlock(&f->lock);

    pf_err err = buf ? fs->open(fs->ctx, path, PF_OPEN_READ, &file) : PF_ERR_NO_MEMORY;
    if (!err) err = port->update_begin(port->ctx, size);
    while (!err && done < size) {
        size_t got = 0, want = size - done < PIECE ? size - done : PIECE;
        err = fs->read(fs->ctx, file, buf, want, &got);
        if (!err && got != want) err = PF_ERR_INCOMPLETE;
        if (!err) err = port->update_write(port->ctx, buf, got);
        done += (uint32_t)got;
        pthread_mutex_lock(&f->lock);
        f->update_percent = (int)((uint64_t)done * 100 / (size ? size : 1));
        pthread_mutex_unlock(&f->lock);
        pf_sign_give(&f->wake);
    }
    if (file) fs->close(fs->ctx, file);
    free(buf);
    int tries = read_note(f, tried);
    if (strcmp(tried, version)) tries = 0;
    /* The note comes first. If the power goes now, the old version starts and
     * says that it did not work, which is true. */
    if (!err) write_note(f, version, (tries / 2 + 1) * 2);
    if (!err) err = port->update_finish(port->ctx);
    if (!err) port->restart(port->ctx);
    pf_tell(f, NEWS_UPDATE_FAILED);
}

void pf_update_check_in(pf_frame *f)
{
    char version[32];
    int tries = read_note(f, version);
    if (!tries) return;
    if (!strcmp(version, f->port->version)) {
        pf_tell(f, NEWS_UPDATED);
    } else if (tries % 2 == 0) {
        pf_tell(f, NEWS_UPDATE_FAILED);
        write_note(f, version, tries + 1);
    }
}

void pf_update_settle(pf_frame *f)
{
    char version[32];
    f->port->update_keep(f->port->ctx);
    if (read_note(f, version) && !strcmp(version, f->port->version)) write_note(f, "", 0);
}
