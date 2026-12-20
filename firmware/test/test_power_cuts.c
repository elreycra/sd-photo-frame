/* Cuts the power after every single write to the card while a photo is being
 * saved, then again after every write of the clean-up that follows, and checks
 * that no photo was harmed. Uses the pretend card in memfat.c. */
#include <stdlib.h>

#include "check.h"
#include "memfat.h"
#include "pf_library.h"
#include "samples.h"

#define NOW 1797780612ll
#define OLD_PHOTOS 3

/* One photo fits in a single piece of the card, the others need several. The
 * two cases fail in different ways. */
static const size_t sizes[OLD_PHOTOS + 3] = { 60, 300, 64, 200, 60, 130 };
static uint8_t content[OLD_PHOTOS + 3][300];

static pf_library_config config_for(pf_fs *fs)
{
    return (pf_library_config){ .fs = fs, .decode_memory = 16u << 20, .reserve_bytes = 64 };
}

static pf_err send(pf_library *lib, int which, pf_saved *saved)
{
    pf_incoming *in;
    pf_photo_meta meta = { .sender = "Ana" };
    snprintf(meta.caption, sizeof meta.caption, "photo %d", which);
    pf_err err = pf_library_begin(lib, (uint32_t)sizes[which], &in);
    if (err) return err;
    for (size_t at = 0; at < sizes[which]; at += 50)
        if (pf_incoming_write(in, content[which] + at, sizes[which] - at < 50 ? sizes[which] - at : 50)) break;
    return pf_incoming_finish(in, &meta, NOW + which, saved);
}

/* How many files under /photos hold exactly this content, and whether any
 * file there holds something else. */
static int copies_of(memfat *m, const pf_fs *fs, int which, bool *strange)
{
    int n = 0;
    for (int i = 0; i < MF_ENTRIES; i++) {
        const mf_entry *e = &m->entries[i];
        if (!e->used || e->is_dir || strncmp(e->path, "/photos/", 8)) continue;
        uint8_t b[400];
        size_t got = 0;
        void *f;
        bool known = false;
        if (!fs->open(fs->ctx, e->path, PF_OPEN_READ, &f)) {
            if (fs->read(fs->ctx, f, b, sizeof b, &got)) got = 0;
            fs->close(fs->ctx, f);
        }
        for (int k = 0; k < OLD_PHOTOS + 3; k++)
            if (got == sizes[k] && !memcmp(b, content[k], got)) {
                known = true;
                n += k == which;
            }
        if (!known) *strange = true;
    }
    return n;
}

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
    bool glitch;           /* the first is one failed write, and the card goes on working */
} plan;

typedef struct { long scenarios, cross_links, saved, not_saved; } totals;

/* hit[i] tells whether cut i came at all, or the work was done before it. */
static const char *scenario(const memfat *start, int which, const plan *p, bool hit[MAX_CUTS], totals *t)
{
    static memfat m;
    pf_fs fs;
    m = *start;
    memfat_fs(&m, &fs);
    pf_library_config config = config_for(&fs);
    pf_library *lib;
    pf_saved saved;

    /* Save one photo, until the power goes. */
    memfat_power_on(&m, -1);
    if (pf_library_open(&config, &lib)) return "could not open";
    memfat_power_on(&m, p->after[0]);
    m.glitch = p->glitch;
    bool told_saved = send(lib, which, &saved) == PF_OK;
    if (p->glitch) {
        /* The next photo arrives as if nothing happened. */
        pf_saved other;
        if (!send(lib, OLD_PHOTOS + 2, &other) && memfat_check(&m)) return "wrote on after a failed rename";
    }
    pf_library_save(lib);
    pf_library_close(lib);
    hit[0] = m.hit;
    if (m.open_handles) return "a file was left open";
    const char *state = memfat_check(&m);
    t->cross_links += state && strstr(state, "shares its data");

    /* The clean-up can lose power too. */
    for (int i = 1; i < MAX_CUTS; i++) {
        memfat_power_on(&m, p->after[i]);
        if (!pf_library_open(&config, &lib)) pf_library_close(lib);
        hit[i] = m.hit;
        if (m.open_handles) return "a file was left open by the clean-up";
    }

    /* Now the power stays. */
    memfat_power_on(&m, -1);
    if (pf_library_open(&config, &lib)) return "could not open after the cut";
    if (pf_library_scan(lib)) return "could not scan after the cut";
    memfat_overwrite_free_space(&m);

    const char *wrong = memfat_check(&m);
    bool strange = false;
    for (int i = 0; i < OLD_PHOTOS && !wrong; i++)
        if (copies_of(&m, &fs, i, &strange) != 1) wrong = "an old photo was lost";
    int copies = copies_of(&m, &fs, which, &strange);
    if (!wrong && strange) wrong = "there is a damaged photo";
    if (!wrong && copies > 1) wrong = "the new photo is there twice";
    if (!wrong && told_saved && copies != 1) wrong = "a photo reported as saved is gone";
    int others = copies_of(&m, &fs, OLD_PHOTOS + 2, &strange);
    if (!wrong && pf_library_count(lib) != (size_t)(OLD_PHOTOS + copies + others)) wrong = "the list is wrong";
    for (size_t i = 0; i < pf_library_count(lib) && !wrong; i++)
        if (!pf_library_at(lib, i)->caption[0] && is_old(pf_library_at(lib, i)->path))
            wrong = "an old caption was lost";
    t->scenarios++;
    if (copies) t->saved++; else t->not_saved++;

    /* The sender tries again, and another photo comes after that. */
    if (!wrong && (send(lib, which, &saved) || copies_of(&m, &fs, which, &strange) != 1))
        wrong = "sending again did not end with exactly one photo";
    if (!wrong && strcmp(pf_library_at(lib, saved.index)->sender, "Ana")) wrong = "the sender's name is missing";
    if (!wrong && (send(lib, OLD_PHOTOS + (which == OLD_PHOTOS), &saved) || pf_library_save(lib)))
        wrong = "cannot save any more";
    if (!wrong) wrong = memfat_check(&m);
    pf_library_close(lib);
    return wrong;
}

void test_power_cuts(void)
{
    static memfat start;
    pf_fs fs;
    pf_library *lib;
    pf_saved saved;
    totals t = { 0 };

    for (int i = 0; i < OLD_PHOTOS + 3; i++) fake_jpeg(content[i], sizes[i], 100, 100, (unsigned)i + 10);
    memfat_init(&start);
    memfat_fs(&start, &fs);
    pf_library_config config = config_for(&fs);
    CHECK_ERR(pf_library_open(&config, &lib), PF_OK);
    for (int i = 0; i < OLD_PHOTOS; i++) {
        CHECK_ERR(send(lib, i, &saved), PF_OK);
        strcpy(old_paths[i], pf_library_at(lib, saved.index)->path);
    }
    CHECK_ERR(pf_library_save(lib), PF_OK);
    pf_library_close(lib);
    CHECK(memfat_check(&start) == NULL && start.open_handles == 0);

    for (int which = OLD_PHOTOS; which < OLD_PHOTOS + 2; which++)
        for (int glitch = 0; glitch < 2; glitch++) {
            plan p = { .glitch = glitch };
            bool hit[MAX_CUTS];
            /* Every combination. Once a cut comes after the work is done, later
             * ones would be the same, so go on with the cut before it. */
            for (int level = MAX_CUTS - 1; level >= 0;) {
                const char *wrong = scenario(&start, which, &p, hit, &t);
                check_count++;
                if (wrong) {
                    check_failures++;
                    fprintf(stderr, "FAILED %s after write %ld, then power cuts after %ld and %ld, photo of %zu bytes: %s\n",
                            glitch ? "one failed write" : "power cut", p.after[0], p.after[1], p.after[2], sizes[which], wrong);
                    if (check_failures > 5) return;
                }
                level = MAX_CUTS - 1;
                while (level >= 0 && !hit[level]) p.after[level--] = 0;
                if (level >= 0) p.after[level]++;
            }
        }
    /* If this never happens the test is not testing what it should. */
    CHECK(t.cross_links > 0 && t.saved > 0 && t.not_saved > 0);
    printf("  %ld ways to fail tried, %ld left two names on the same data\n", t.scenarios, t.cross_links);
}
