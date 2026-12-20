/* The photo library: which photos are on the card, and how new ones get there.
 *
 * Promises
 *  - Photos the owner put on the card are only ever read.
 *  - A photo is either completely saved or not there at all, also when the
 *    power goes away in the middle. See "Power cuts" in pf_library.c.
 *  - Nothing is deleted to make room, except copies in /.frame/cache.
 *
 * Not safe to call from two tasks at once. The caller holds one lock around it.
 *
 * Order at start-up: pf_library_open() cleans up after a power cut and loads
 * library.json, so the slideshow can begin. pf_library_scan() then looks at
 * the whole card, which can take a while the first time. */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "pf_envelope.h"
#include "pf_err.h"
#include "pf_fs.h"
#include "pf_image.h"

typedef struct {
    const char *path;     /* "/photos/2026-12/20261220-153012-a1b2c3d4.jpg" */
    const char *caption;  /* never NULL, may be "" */
    const char *sender;
    uint32_t size, mtime;
    uint16_t width, height;
    uint8_t orientation;
    bool received;        /* saved by the frame, so the name carries its hash */
    uint32_t hash8;       /* first 4 bytes of the SHA-256, only if received */
    char taken[21];       /* see pf_photo_meta */
    bool fresh;           /* arrived while a scan was running, only used there */
} pf_photo;

typedef struct pf_library pf_library;
typedef struct pf_incoming pf_incoming;

typedef struct {
    const pf_fs *fs;
    size_t decode_memory;    /* bytes the photo decoder may use, decides what is too large */
    uint32_t reserve_bytes;  /* always kept free on the card, 0 for the default of 8 MB */
    /* A scan calls this between two files, and here other tasks may take their
     * turn: let go of the lock and take it again. May be NULL. */
    void (*breathe)(void *ctx);
    void *breathe_ctx;
} pf_library_config;

/* The card has to be mounted. fs must stay valid until pf_library_close(). */
pf_err pf_library_open(const pf_library_config *config, pf_library **out);
void pf_library_close(pf_library *lib);

/* Compares the card with what is known and opens only new or changed files.
 * On an error the old contents stay. Photos that arrive or are deleted while it
 * breathes are kept in order. */
pf_err pf_library_scan(pf_library *lib);

/* For the first scan of a card, which can take minutes: how many photos are
 * known so far, and the path of one of them. NULL if there is none. Like
 * pf_library_at(), the text stays valid until the next change. */
size_t pf_library_found(const pf_library *lib);
const char *pf_library_found_path(const pf_library *lib, size_t i);

/* Writes library.json if something changed. Costs two full writes of the file,
 * so call it once after a group of photos, not after each one. For mailbox
 * items: finish all, save, and only then delete them from the mailbox. */
pf_err pf_library_save(pf_library *lib);

/* Photos in the order they are shown: by path, so by folder, and received
 * photos from old to new. Pointers stay valid until the next call that changes
 * the library. */
size_t pf_library_count(const pf_library *lib);
const pf_photo *pf_library_at(const pf_library *lib, size_t i);
/* The first photo that comes after this path, also if that photo is gone by now.
 * pf_library_count() if it was the last. */
size_t pf_library_after(const pf_library *lib, const char *path);

/* How many files are skipped for one reason. Hidden files and the folders that
 * computers add to every card are not counted at all. */
uint32_t pf_library_skipped(const pf_library *lib, pf_skip why);

/* true if the card has more files or folders than PF_LIBRARY_MAX_*, so some
 * are missing from the library. */
bool pf_library_is_cut_off(const pf_library *lib);

/* Deletes a photo from the card, because the owner asked for it. */
pf_err pf_library_delete(pf_library *lib, size_t i);
#define PF_LIBRARY_MAX_FILES 100000u
#define PF_LIBRARY_MAX_FOLDERS 10000u
#define PF_LIBRARY_MAX_DEPTH 8

/* free_bytes is what photos may still use, without the part that is always kept free. */
pf_err pf_library_space(const pf_library *lib, uint64_t *total, uint64_t *free_bytes);

/* ---- receiving a photo ---- */

/* size is what the sender announced, 0 if unknown. PF_ERR_CARD_FULL if it does
 * not fit. After PF_OK, end with finish or abort. */
pf_err pf_library_begin(pf_library *lib, uint32_t size, pf_incoming **out);

/* After an error the only useful call is abort. */
pf_err pf_incoming_write(pf_incoming *in, const void *data, size_t n);

typedef struct {
    size_t index;       /* where the photo is in the library now */
    bool duplicate;     /* it was already there, and was kept once */
    pf_skip why;        /* with PF_ERR_NOT_SHOWABLE: the reason */
} pf_saved;

/* PF_OK means the photo is safely on the card under its final name. now is the
 * time received, in seconds since 1970, UTC. meta may be NULL.
 * Frees in, whatever the result. */
pf_err pf_incoming_finish(pf_incoming *in, const pf_photo_meta *meta, int64_t now, pf_saved *out);
void pf_incoming_abort(pf_incoming *in);

/* "20261220-153012-a1b2c3d4.jpg" */
#define PF_RECEIVED_NAME_SIZE 29
pf_err pf_received_name(int64_t now, uint32_t hash8, char out[PF_RECEIVED_NAME_SIZE]);
bool pf_received_name_parse(const char *name, uint32_t *hash8);
