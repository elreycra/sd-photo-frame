/* The slideshow on a small panel, with real photos from a real folder. The
 * frame is turned at every possible moment, also in the middle of decoding. */
#include <pthread.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>

#include "check.h"
#include "pf_decode.h"
#include "pf_fs_posix.h"
#include "pf_slideshow.h"
#include "samples.h"

#define MB (1024u * 1024u)
#define PHOTOS 4
#define PIXELS (80 * 128)
#define SECONDS 10

static const char root[] = "build/show";
static const pf_panel panel = { 80, 128, 270, 0 };
static pf_fs files, fs;
static pf_posix_card card;
static uint16_t right[PHOTOS][2][PIXELS];  /* each photo as it should look, both ways */

/* ---- the same photos, made without the slideshow ---- */

static void path_of(int photo, char *out, size_t n) { snprintf(out, n, "%s/%d.jpg", root, photo); }

static void put(const char *name, const uint8_t *data, size_t n)
{
    char p[100];
    snprintf(p, sizeof p, "%s/%s", root, name);
    FILE *f = fopen(p, "wb");
    if (!f || fwrite(data, 1, n, f) != n || fclose(f)) { perror(p); exit(1); }
}

static void make_photos(void)
{
    static const int shape[PHOTOS][3] = { { 240, 150, 0 }, { 150, 220, 0 }, { 200, 200, 6 }, { 300, 110, 3 } };
    mkdir(root, 0755);
    pf_fs_posix_init(&files, &card, root);
    for (int i = 0; i < PHOTOS; i++) {
        sample s = { .width = shape[i][0], .height = shape[i][1], .orientation = shape[i][2],
                     .quality = 100, .h_samp = 1, .v_samp = 1, .progressive = i == 2 };
        size_t n;
        uint8_t *jpeg = make_jpeg(&s, &n);
        char name[20];
        snprintf(name, sizeof name, "%d.jpg", i);
        put(name, jpeg, n);
        for (int hangs = 0; hangs < 2; hangs++) {
            pf_source src = memory_source(jpeg, n);
            pf_decode_options o = { .view = pf_view_of(&panel, (pf_hangs)hangs), .memory_limit = 16 * MB };
            pf_decode_result r;
            CHECK_ERR(pf_decode_jpeg(&src, &o, right[i][hangs], &r), PF_OK);
        }
        free(jpeg);
    }
}

/* ---- storage ---- */

static char saved[20];
static pf_err saving_fails;

static pf_err get(void *ctx, const char *key, char *out, size_t cap)
{
    (void)ctx;
    CHECK_TEXT(key, "hangs");
    if (!saved[0]) return PF_ERR_NOT_FOUND;
    snprintf(out, cap, "%s", saved);
    return PF_OK;
}

static pf_err set(void *ctx, const char *key, const char *text)
{
    (void)ctx;
    CHECK_TEXT(key, "hangs");
    if (!saving_fails) snprintf(saved, sizeof saved, "%s", text);
    return saving_fails;
}

static const pf_store store = { .get = get, .set = set };

/* ---- one run ---- */

static pf_slideshow show;
static uint16_t pictures[2][PIXELS];
static struct {
    int moment, turn_at[2];   /* moments are counted from 0 */
    int wanted;
    int photo, hangs;         /* on the screen, -1 for nothing */
    const uint16_t *front;
    int listed;               /* photos given out so far */
    const char *const *list;  /* names, or NULL for 0.jpg to 3.jpg */
    int shown, remade;        /* pictures put on the screen, and how many of those after a turn */
    int file_hangs, late_reads, most_late_reads;  /* reads of a photo after it became useless */
} run;

static bool wrong_way(void) { return run.photo >= 0 && run.hangs != run.wanted; }

static void turn(void)
{
    run.wanted = !run.wanted;
    CHECK_ERR(pf_slideshow_hang(&show, &store, run.wanted ? "portrait" : "landscape"), PF_OK);
}

/* Everything that has to be true all the time. */
static void moment(void)
{
    if (run.photo >= 0) {
        CHECK(!memcmp(run.front, right[run.photo][run.hangs], sizeof right[0][0]));
        /* A touch belongs to what the viewer sees now, not to what comes. */
        pf_view v = pf_view_of(&panel, (pf_hangs)run.hangs);
        pf_point at = pf_view_to_panel(&v, (pf_point){ 7, 70 % v.height });
        pf_point p = pf_slideshow_touch(&show, (uint16_t)at.x, (uint16_t)at.y);
        CHECK(p.x == 7 && p.y == 70 % v.height);
    }
    for (int i = 0; i < 2; i++) if (run.moment == run.turn_at[i]) turn();
    run.moment++;
}

static pf_err watched_open(void *ctx, const char *path, pf_open_mode mode, void **file)
{
    moment();
    run.file_hangs = run.wanted;
    run.late_reads = 0;
    return files.open(ctx, path, mode, file);
}

static pf_err watched_read(void *ctx, void *file, void *buf, size_t n, size_t *got)
{
    if (run.file_hangs != run.wanted && n > 4096 && ++run.late_reads > run.most_late_reads)
        run.most_late_reads = run.late_reads;
    moment();
    return files.read(ctx, file, buf, n, got);
}

static bool next(void *ctx, char path[PF_PATH_MAX])
{
    (void)ctx;
    moment();
    if (run.list) {
        const char *name = run.list[run.listed];
        if (!name) return false;
        snprintf(path, PF_PATH_MAX, "/%s", name);
    } else {
        snprintf(path, PF_PATH_MAX, "/%d.jpg", run.listed % PHOTOS);
    }
    run.listed++;
    return true;
}

static void shows(void *ctx, const uint16_t *picture)
{
    (void)ctx;
    int photo = -1, hangs = -1, wanted = run.wanted;
    moment();
    for (int i = 0; i < PHOTOS; i++)
        for (int k = 0; k < 2; k++)
            if (!memcmp(picture, right[i][k], sizeof right[0][0])) { photo = i; hangs = k; }
    /* Never a half made picture, and never one for the other way. Only a turn at
     * this very moment comes too late, and is put right by the next call. */
    CHECK(photo >= 0 && picture != run.front && hangs == wanted);
    bool same = photo == run.photo;
    run.remade += same;
    if (!run.list) {
        /* No photo is left out, and none comes twice except turned. */
        CHECK(same ? hangs != run.hangs : photo == (run.photo + 1) % PHOTOS);
    }
    run.photo = photo;
    run.hangs = hangs;
    run.front = picture;
    run.shown++;
}

static void start(int first, int second, uint32_t seconds, pf_hangs hangs)
{
    memset(&run, 0, sizeof run);
    memset(pictures, 0xAB, sizeof pictures);
    run.turn_at[0] = first;
    run.turn_at[1] = second;
    run.photo = -1;
    run.wanted = hangs;
    saving_fails = PF_OK;
    const pf_slideshow_config config = {
        .fs = &fs, .panel = panel, .decode_memory = 16 * MB, .seconds = seconds,
        .pictures = { pictures[0], pictures[1] }, .next = next, .show = shows,
    };
    pf_slideshow_init(&show, &config, hangs);
}

/* Runs until that many pictures without counting turned ones were shown. */
static uint32_t run_until(int photos, uint32_t now)
{
    uint32_t shown_at = now;
    for (int calls = 0; run.shown - run.remade < photos; calls++) {
        int before = run.shown;
        uint32_t wait = pf_slideshow_step(&show, now);
        if (calls > 1000) { FAIL("the slideshow hangs"); return now; }
        if (run.shown > before) {
            if (!run.list && run.shown > 1 && !run.remade) CHECK(now - shown_at == SECONDS * 1000);
            shown_at = now;
        }
        /* Before it sleeps, everything has to be as the owner wants it. */
        if (wait) CHECK(!wrong_way());
        moment();  /* a turn here wakes it up */
        if (!wrong_way()) now += wait;
    }
    return now;
}

static void turning_at_every_moment(void)
{
    /* Over the place where the clock starts again at 0. */
    const uint32_t begin = UINT32_MAX - 15000;
    int remade = 0, two = 0, moments;
    start(-1, -1, SECONDS, PF_LANDSCAPE);
    run_until(PHOTOS + 1, begin);
    moments = run.moment;
    CHECK(moments > 30 && run.remade == 0);

    for (int i = 0; i < 2 * moments; i++) {
        start(i / 2, -1, SECONDS, (pf_hangs)(i % 2));
        run_until(PHOTOS + 1, begin);
        remade += run.remade;
        /* Gives up at once. The header may have to be read first. */
        CHECK(run.most_late_reads <= 1);
        CHECK_TEXT(saved, i % 2 ? "landscape" : "portrait");
    }
    /* Once the first photo is there, every turn makes one picture again. */
    CHECK(remade > moments && remade < 2 * moments);

    /* Turned, and turned back or on soon after. */
    for (int i = 0; i < moments; i++)
        for (int k = 1; k <= 9; k++) {
            start(i, i + k, SECONDS, PF_LANDSCAPE);
            run_until(PHOTOS, begin);
            two += run.remade == 2;
        }
    CHECK(two > 0);
    printf("  turned at %d moments, %d times twice in a row\n", 2 * moments, 9 * moments);
}

static void broken_photos(void)
{
    char p[100];
    static uint8_t whole[200000];
    path_of(1, p, sizeof p);
    FILE *f = fopen(p, "rb");
    if (!f) exit(1);
    size_t n = fread(whole, 1, sizeof whole, f);
    fclose(f);
    CHECK(n < sizeof whole);
    put("cut.jpg", whole, n / 2);
    put("text.jpg", (const uint8_t *)"no photo", 8);
    put("gone.jpg", whole, n);

    /* Broken ones are left out, and an empty list is not asked all the time. */
    static const char *const list[] = { "text.jpg", "0.jpg", "missing.jpg", "cut.jpg", "2.jpg", NULL };
    start(-1, -1, SECONDS, PF_PORTRAIT);
    run.list = list;
    run_until(1, 0);
    CHECK(run.photo == 0 && run.hangs == PF_PORTRAIT);
    run_until(2, 0);
    CHECK(run.photo == 2 && run.hangs == PF_PORTRAIT);
    uint32_t wait = 0;
    for (int i = 0; i < 5 && !wait; i++) wait = pf_slideshow_step(&show, 0);
    CHECK(wait >= 1000 && run.photo == 2);
    /* The photo on the screen can still be turned. */
    turn();
    run_until(2, 0);
    for (int i = 0; i < 5 && run.hangs != PF_LANDSCAPE; i++) pf_slideshow_step(&show, 0);
    CHECK(run.photo == 2 && run.hangs == PF_LANDSCAPE);

    /* Deleted while it is on the screen, then turned: the next one comes at once. */
    static const char *const deleted[] = { "gone.jpg", "3.jpg", "0.jpg", NULL };
    start(-1, -1, SECONDS, PF_LANDSCAPE);
    run.list = deleted;
    uint32_t now = run_until(1, 0);
    CHECK(run.photo == 1);
    snprintf(p, sizeof p, "%s/gone.jpg", root);
    CHECK(remove(p) == 0);
    pf_slideshow_step(&show, now);
    turn();
    CHECK(run_until(2, now) == now);
    CHECK(run.photo == 3 && run.hangs == PF_PORTRAIT);
}

static void setting(void)
{
    pf_hangs h = PF_PORTRAIT;
    saved[0] = '\0';
    CHECK_ERR(pf_settings_load_hangs(&store, &h), PF_ERR_NOT_FOUND);
    CHECK(h == PF_LANDSCAPE);

    start(-1, -1, SECONDS, h);
    run_until(1, 0);
    static const char *const wrong[] = { "", "Portrait", "portrait ", "landscap", "90" };
    for (size_t i = 0; i < sizeof wrong / sizeof *wrong; i++)
        CHECK_ERR(pf_slideshow_hang(&show, &store, wrong[i]), PF_ERR_BAD_ARG);
    CHECK(!saved[0]);
    /* Not saved, so not turned. Otherwise it would turn back at the next start. */
    saving_fails = PF_ERR_IO;
    CHECK_ERR(pf_slideshow_hang(&show, &store, "portrait"), PF_ERR_IO);
    run_until(2, 0);
    CHECK(run.hangs == PF_LANDSCAPE && run.remade == 0);
    saving_fails = PF_OK;
    turn();

    /* Switched off and on again. */
    CHECK_ERR(pf_settings_load_hangs(&store, &h), PF_OK);
    CHECK(h == PF_PORTRAIT);
    start(-1, -1, SECONDS, h);
    run_until(1, 0);
    CHECK(run.hangs == PF_PORTRAIT && run.remade == 0);

    strcpy(saved, "sideways");
    CHECK_ERR(pf_settings_load_hangs(&store, &h), PF_ERR_BAD_FORMAT);
    CHECK(h == PF_LANDSCAPE);
}

/* ---- from another task ---- */

static atomic_bool stop;

/* CHECK() only works in one task. */
static pf_err set_quietly(void *ctx, const char *key, const char *text)
{
    (void)ctx; (void)key; (void)text;
    return PF_OK;
}

static void *turns_all_the_time(void *arg)
{
    const pf_store quiet = { .set = set_quietly };
    uint32_t r = 5;
    (void)arg;
    for (int i = 0; i < 400; i++) {
        pf_slideshow_hang(&show, &quiet, next_random(&r) % 2 ? "portrait" : "landscape");
        pf_slideshow_touch(&show, 80, 128);
        usleep(next_random(&r) % 3000);
    }
    pf_slideshow_hang(&show, &quiet, "portrait");
    atomic_store(&stop, true);
    return NULL;
}

static bool any_next(void *ctx, char path[PF_PATH_MAX])
{
    int *n = ctx;
    snprintf(path, PF_PATH_MAX, "/%d.jpg", (*n)++ % PHOTOS);
    return true;
}

static const uint16_t *last_picture;
static void any_show(void *ctx, const uint16_t *picture)
{
    (void)ctx;
    int found = 0;
    for (int i = 0; i < PHOTOS * 2; i++) found += !memcmp(picture, right[i / 2][i % 2], sizeof right[0][0]);
    CHECK(found == 1);
    last_picture = picture;
}

static void two_tasks(void)
{
    int n = 0;
    const pf_slideshow_config config = {
        .fs = &files, .panel = panel, .decode_memory = 16 * MB, .seconds = 1, .ctx = &n,
        .pictures = { pictures[0], pictures[1] }, .next = any_next, .show = any_show,
    };
    pf_slideshow_init(&show, &config, PF_LANDSCAPE);
    pthread_t other;
    if (pthread_create(&other, NULL, turns_all_the_time, NULL)) exit(1);
    uint32_t now = 0;
    while (!atomic_load(&stop)) now += pf_slideshow_step(&show, now);
    pthread_join(other, NULL);
    while (!pf_slideshow_step(&show, now)) { }
    int found = -1;
    for (int i = 0; i < PHOTOS; i++) if (!memcmp(last_picture, right[i][PF_PORTRAIT], sizeof right[0][0])) found = i;
    CHECK(found >= 0);
}

void test_slideshow(void)
{
    make_photos();
    fs = files;
    fs.open = watched_open;
    fs.read = watched_read;
    turning_at_every_moment();
    broken_photos();
    setting();
    two_tasks();
}
