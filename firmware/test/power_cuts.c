/* Cuts the power after every single write to the card while a photo is being
 * saved, then again after every write of the clean-up that follows, and checks
 * that no photo was harmed. */
#include "power_cuts.h"

#include <stdlib.h>

#include "check.h"
#include "pf_library.h"
#include "samples.h"

#define NOW 1797780612ll
#define OLD_PHOTOS 3
#define MAX_SCALE 64

/* One photo fits in a single piece of the card, the others need several. The
 * two cases fail in different ways. */
static const size_t base_sizes[OLD_PHOTOS + 3] = { 60, 300, 64, 200, 60, 130 };
static size_t sizes[OLD_PHOTOS + 3];
static uint8_t content[OLD_PHOTOS + 3][300 * MAX_SCALE];

static pf_library_config config_for(const pf_fs *fs)
{
    return (pf_library_config){ .fs = fs, .decode_memory = 16u << 20, .reserve_bytes = 64 };
}

static pf_err send(pf_library *lib, int which, pf_saved *saved)
{
    pf_incoming *in;
    pf_photo_meta meta = { .sender = "Ana" };
    snprintf(meta.caption, sizeof meta.caption, "photo %d", which);
    size_t step = 50 * (sizes[0] / base_sizes[0]);
    pf_err err = pf_library_begin(lib, (uint32_t)sizes[which], &in);
    if (err) return err;
    for (size_t at = 0; at < sizes[which]; at += step)
        if (pf_incoming_write(in, content[which] + at, sizes[which] - at < step ? sizes[which] - at : step)) break;
    return pf_incoming_finish(in, &meta, NOW + which, saved);
}

enum { EMPTY_FILE = 1, DAMAGED_FILE = 2 };

/* How many files under /photos hold exactly this content, and whether any
 * file there holds something else. */
static int copies_in(const pf_fs *fs, const char *folder, int which, int *strange)
{
    void *dir, *f;
    pf_dirent e;
    int n = 0;
    if (fs->opendir(fs->ctx, folder, &dir)) { *strange |= DAMAGED_FILE; return 0; }
    while (!fs->readdir(fs->ctx, dir, &e)) {
        char path[PF_PATH_MAX];
        snprintf(path, sizeof path, "%s/%s", folder, e.name);
        if (e.is_dir) { n += copies_in(fs, path, which, strange); continue; }
        if (strstr(e.name, ".TXT")) continue;  /* put there to move the other names along */
        static uint8_t b[sizeof content[0] + 100];
        size_t got = 0;
        bool known = false;
        if (!fs->open(fs->ctx, path, PF_OPEN_READ, &f)) {
            if (fs->read(fs->ctx, f, b, sizeof b, &got)) got = 0;
            fs->close(fs->ctx, f);
        }
        for (int k = 0; k < OLD_PHOTOS + 3; k++)
            if (got == sizes[k] && !memcmp(b, content[k], got)) {
                known = true;
                n += k == which;
            }
        if (!known) *strange |= e.size ? DAMAGED_FILE : EMPTY_FILE;
    }
    fs->closedir(fs->ctx, dir);
    return n;
}

static int copies_of(const pf_fs *fs, int which, int *strange) { return copies_in(fs, "/photos", which, strange); }

static char old_paths[OLD_PHOTOS][64];

static bool is_old(const char *path)
{
    for (int i = 0; i < OLD_PHOTOS; i++)
        if (!strcmp(path, old_paths[i])) return true;
    return false;
}

#define MAX_CUTS 3
typedef struct {
    long after[MAX_CUTS];  /* the first while saving, the others in the clean-ups after it */
    int glitch;            /* GLITCH_...: one failed write, and the card goes on working */
} plan;

/* hit[i] tells whether cut i came at all, or the work was done before it. */
static const char *scenario(const test_card *card, int which, const plan *p, bool hit[MAX_CUTS], cut_totals *t)
{
    card->restore();
    const pf_fs *fs = card->power_on();
    if (!fs) return "could not be read at all";
    pf_library_config config = config_for(fs);
    pf_library *lib;
    pf_saved saved;

    /* Save one photo, until the power goes. */
    card->arm(-1, false);
    if (pf_library_open(&config, &lib)) return "could not open";
    card->arm(p->after[0], p->glitch & GLITCH_SAVING);
    bool told_saved = send(lib, which, &saved) == PF_OK;
    if (p->glitch & GLITCH_SAVING) {
        /* The next photo arrives as if nothing happened. */
        pf_saved other;
        if (!send(lib, OLD_PHOTOS + 2, &other) && card->check()) return "wrote on after a failed rename";
    }
    pf_library_save(lib);
    pf_library_close(lib);
    hit[0] = card->hit();
    if (card->open_handles()) return "a file was left open";
    const char *state = card->check();
    t->cross_links += state && strstr(state, "shares its data");

    /* The clean-up can lose power too. */
    for (int i = 1; i < card->cuts; i++) {
        config.fs = card->power_on();
        if (!config.fs) return "could not be read after the cut";
        card->arm(p->after[i], p->glitch & GLITCH_CLEANING);
        if (!pf_library_open(&config, &lib)) {
            /* If the clean-up failed, this has to be refused. */
            if (p->glitch & GLITCH_CLEANING && card->hit()) send(lib, OLD_PHOTOS + 2, &saved);
            pf_library_close(lib);
        }
        hit[i] = card->hit();
        if (card->open_handles()) return "a file was left open by the clean-up";
    }

    /* Now the power stays. */
    config.fs = fs = card->power_on();
    if (!fs) return "could not be read after the cut";
    card->arm(-1, false);
    int strange = 0;
    if (card->make_room) {
        /* Without room the clean-up may have to wait, but shows nothing wrong. */
        if (pf_library_open(&config, &lib)) return "could not open the full card";
        pf_library_close(lib);
        copies_of(fs, which, &strange);
        if (strange & DAMAGED_FILE) return "there is a damaged photo on the full card";
        card->make_room();
    }
    if (pf_library_open(&config, &lib)) return "could not open after the cut";
    if (pf_library_scan(lib)) return "could not scan after the cut";
    card->overwrite_free_space();

    const char *wrong = card->check();
    strange = 0;
    for (int i = 0; i < OLD_PHOTOS && !wrong; i++)
        if (copies_of(fs, i, &strange) != 1) wrong = "an old photo was lost";
    int copies = copies_of(fs, which, &strange);
    if (!wrong && strange) wrong = "there is a damaged photo";
    if (!wrong && copies > 1) wrong = "the new photo is there twice";
    if (!wrong && told_saved && copies != 1) wrong = "a photo reported as saved is gone";
    int others = copies_of(fs, OLD_PHOTOS + 2, &strange);
    if (!wrong && pf_library_count(lib) != (size_t)(OLD_PHOTOS + copies + others)) wrong = "the list is wrong";
    for (size_t i = 0; i < pf_library_count(lib) && !wrong; i++)
        if (!pf_library_at(lib, i)->caption[0] && is_old(pf_library_at(lib, i)->path))
            wrong = "an old caption was lost";
    t->scenarios++;
    if (copies) t->saved++; else t->not_saved++;

    /* The sender tries again, and another photo comes after that. */
    if (!wrong && (send(lib, which, &saved) || copies_of(fs, which, &strange) != 1))
        wrong = "sending again did not end with exactly one photo";
    if (!wrong && strcmp(pf_library_at(lib, saved.index)->sender, "Ana")) wrong = "the sender's name is missing";
    if (!wrong && (send(lib, OLD_PHOTOS + (which == OLD_PHOTOS), &saved) || pf_library_save(lib)))
        wrong = "cannot save any more";
    if (!wrong) wrong = card->check();
    pf_library_close(lib);
    return wrong;
}

void power_cuts_prepare(const test_card *card)
{
    pf_library *lib;
    pf_saved saved;
    for (int i = 0; i < OLD_PHOTOS + 3; i++) {
        sizes[i] = base_sizes[i] * card->scale;
        fake_jpeg(content[i], sizes[i], 100, 100, (unsigned)i + 10);
    }
    const pf_fs *fs = card->power_on();
    CHECK(fs != NULL);
    if (!fs) return;
    card->arm(-1, false);
    pf_library_config config = config_for(fs);
    CHECK_ERR(pf_library_open(&config, &lib), PF_OK);
    for (int i = 0; i < OLD_PHOTOS; i++) {
        CHECK_ERR(send(lib, i, &saved), PF_OK);
        strcpy(old_paths[i], pf_library_at(lib, saved.index)->path);
    }
    CHECK_ERR(pf_library_save(lib), PF_OK);
    pf_library_close(lib);
    CHECK(card->check() == NULL && card->open_handles() == 0);
    card->keep();
}

void power_cuts_run(const test_card *card, bool larger, int glitch, cut_totals *t)
{
    int which = OLD_PHOTOS + !larger, last = card->cuts - 1;
    plan p = { .glitch = glitch };
    bool hit[MAX_CUTS] = { false };
    /* Every combination. Once a cut comes after the work is done, later ones
     * would be the same, so go on with the cut before it. */
    for (int level = last; level >= 0;) {
        const char *wrong = scenario(card, which, &p, hit, t);
        check_count++;
        if (wrong) {
            check_failures++;
            fprintf(stderr, "FAILED %s after write %ld, then %s after %ld and %ld, photo of %zu bytes: %s\n",
                    glitch & GLITCH_SAVING ? "one failed write" : "power cut", p.after[0],
                    glitch & GLITCH_CLEANING ? "failed writes" : "power cuts", p.after[1], p.after[2], sizes[which], wrong);
            if (check_failures > 5) return;
        }
        level = last;
        while (level >= 0 && !hit[level]) p.after[level--] = 0;
        if (level >= 0) p.after[level]++;
    }
}
