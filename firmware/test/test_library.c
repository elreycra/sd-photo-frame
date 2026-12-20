/* The library on a real folder, with the computer's own file system. */
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>

#include "check.h"
#include "pf_fs_posix.h"
#include "pf_library.h"
#include "samples.h"

#define MB (1024u * 1024u)
#define NOW 1797780612ll  /* 2026-12-20 15:30:12 UTC */

static char root[] = "build/card";
static pf_fs fs;
static pf_posix_card card;
static pf_library_config config = { .fs = &fs, .decode_memory = 16 * MB, .reserve_bytes = 1000 };

static void put(const char *path, const void *data, size_t n)
{
    char p[900];
    snprintf(p, sizeof p, "%s%s", root, path);
    for (char *s = p + strlen(root) + 1; (s = strchr(s, '/')); s++) {
        *s = '\0';
        mkdir(p, 0755);
        *s = '/';
    }
    FILE *f = fopen(p, "wb");
    if (!f) { perror(p); exit(1); }
    fwrite(data, 1, n, f);
    fclose(f);
}

static void put_photo(const char *path, unsigned seed)
{
    uint8_t b[400];
    put(path, b, fake_jpeg(b, sizeof b, 4000, 3000, seed));
}

static bool exists(const char *path)
{
    char p[900];
    snprintf(p, sizeof p, "%s%s", root, path);
    return access(p, F_OK) == 0;
}

static char *read_all(const char *path)
{
    char p[900];
    snprintf(p, sizeof p, "%s%s", root, path);
    FILE *f = fopen(p, "rb");
    if (!f) return calloc(1, 1);
    char *b = calloc(1, 100000);
    fread(b, 1, 99999, f);
    fclose(f);
    return b;
}

static void new_card(void)
{
    char command[100];
    snprintf(command, sizeof command, "rm -rf %s && mkdir -p %s", root, root);
    if (system(command)) exit(1);
    pf_fs_posix_init(&fs, &card, root);
}

static pf_library *open_library(void)
{
    pf_library *lib = NULL;
    CHECK_ERR(pf_library_open(&config, &lib), PF_OK);
    if (!lib) exit(1);
    return lib;
}

static pf_err receive(pf_library *lib, const uint8_t *data, size_t n, const pf_photo_meta *meta,
                      int64_t now, pf_saved *saved)
{
    pf_incoming *in;
    memset(saved, 0, sizeof *saved);
    pf_err err = pf_library_begin(lib, (uint32_t)n, &in);
    if (err) return err;
    for (size_t at = 0; at < n; at += 150)
        if (pf_incoming_write(in, data + at, n - at < 150 ? n - at : 150)) break;
    return pf_incoming_finish(in, meta, now, saved);
}

static void scanning(void)
{
    new_card();
    put_photo("/Holiday/b.jpg", 1);
    put_photo("/Holiday/A.JPEG", 2);
    put_photo("/Holiday/beach/c.jpg", 3);
    put_photo("/Holiday/z.jpg", 4);
    put_photo("/top.jpg", 5);
    put_photo("/A\xc3\xb1o nuevo \xf0\x9f\x8e\x86/\xd7\xa2\xd7\x91.jpg", 6);
    put_photo("/photos/2026-12/20261220-153012-a1b2c3d4.jpg", 7);
    put("/Holiday/d.heic", "x", 1);
    put("/Holiday/e.HEIC", "x", 1);
    put("/Holiday/f.png", "x", 1);
    put("/Holiday/notes.txt", "x", 1);
    put("/Holiday/really-heic.jpg", "\0\0\0\x18" "ftypheic....", 16);
    put("/Holiday/empty.jpg", "", 0);
    put("/Holiday/text.jpg", "this is not a photo at all", 26);
    /* None of these are the owner's photos. */
    put("/Holiday/._b.jpg", "x", 1);
    put("/.Trashes/old.jpg", "x", 1);
    put("/System Volume Information/WPSettings.dat", "x", 1);
    put("/Holiday/Thumbs.db", "x", 1);
    put("/1/2/3/4/5/6/7/8/ok.jpg", "x", 1);
    put("/1/2/3/4/5/6/7/8/9/too-deep.jpg", "x", 1);

    pf_library *lib = open_library();
    CHECK(pf_library_count(lib) == 0);
    CHECK_ERR(pf_library_scan(lib), PF_OK);
    static const char *const order[] = {
        "/top.jpg", "/A\xc3\xb1o nuevo \xf0\x9f\x8e\x86/\xd7\xa2\xd7\x91.jpg", "/Holiday/A.JPEG",
        "/Holiday/b.jpg", "/Holiday/z.jpg", "/Holiday/beach/c.jpg",
        "/photos/2026-12/20261220-153012-a1b2c3d4.jpg",
    };
    CHECK(pf_library_count(lib) == 7);
    for (size_t i = 0; i < pf_library_count(lib) && i < 7; i++)
        CHECK_TEXT(pf_library_at(lib, i)->path, order[i]);
    const pf_photo *p = pf_library_at(lib, 6);
    CHECK(p->received && p->hash8 == 0xa1b2c3d4 && p->width == 4000 && p->height == 3000 && p->size == 400);
    CHECK(!pf_library_at(lib, 0)->received && pf_library_at(lib, 7) == NULL);
    CHECK(pf_library_skipped(lib, PF_SKIP_HEIC) == 3);
    CHECK(pf_library_skipped(lib, PF_SKIP_PNG) == 1);
    CHECK(pf_library_skipped(lib, PF_SKIP_OTHER_TYPE) == 1);
    CHECK(pf_library_skipped(lib, PF_SKIP_DAMAGED) == 3);
    CHECK(pf_library_is_cut_off(lib));  /* the folder that was too deep */
    CHECK_ERR(pf_library_save(lib), PF_OK);
    pf_library_close(lib);

    /* After a restart everything is there before the card is scanned. */
    lib = open_library();
    CHECK(pf_library_count(lib) == 7);
    CHECK(pf_library_skipped(lib, PF_SKIP_DAMAGED) == 3);
    CHECK_ERR(pf_library_scan(lib), PF_OK);
    CHECK(pf_library_count(lib) == 7 && pf_library_skipped(lib, PF_SKIP_HEIC) == 3);

    /* A changed, a removed and a new file. */
    put("/Holiday/b.jpg", "now it is broken, sorry about that", 34);
    unlink("build/card/Holiday/z.jpg");
    put_photo("/Holiday/new.jpg", 8);
    CHECK_ERR(pf_library_scan(lib), PF_OK);
    CHECK(pf_library_count(lib) == 6 && pf_library_skipped(lib, PF_SKIP_DAMAGED) == 4);
    pf_library_close(lib);

    /* Files found too large under one limit are judged again under another. */
    uint8_t b[400];
    new_card();
    fake_jpeg(b, sizeof b, 4000, 3000, 1);
    b[3] = 0xC2;
    put("/progressive.jpg", b, sizeof b);
    lib = open_library();
    pf_library_scan(lib);
    CHECK(pf_library_count(lib) == 0 && pf_library_skipped(lib, PF_SKIP_TOO_LARGE) == 1);
    pf_library_save(lib);
    pf_library_close(lib);
    config.decode_memory = 64 * MB;
    lib = open_library();
    pf_library_scan(lib);
    CHECK(pf_library_count(lib) == 1 && pf_library_skipped(lib, PF_SKIP_TOO_LARGE) == 0);
    pf_library_close(lib);
    config.decode_memory = 16 * MB;
}

static void receiving(void)
{
    uint8_t a[700], b[700];
    pf_saved s;
    pf_photo_meta meta = { .taken = "2026-12-19T08:00:00Z", .caption = "Hi \"you\"\n\xf0\x9f\x8e\x86", .sender = "Ana" };
    fake_jpeg(a, sizeof a, 2560, 1707, 1);
    fake_jpeg(b, sizeof b, 2560, 1707, 2);

    new_card();
    pf_library *lib = open_library();
    CHECK_ERR(receive(lib, a, sizeof a, &meta, NOW, &s), PF_OK);
    const pf_photo *p = pf_library_at(lib, s.index);
    CHECK(p && !s.duplicate && p->received && p->width == 2560);
    uint8_t sha[32];
    pf_sha256 *h = pf_sha256_new();
    pf_sha256_update(h, a, sizeof a);
    pf_sha256_finish(h, sha);
    pf_sha256_free(h);
    char want[100];
    snprintf(want, sizeof want, "/photos/2026-12/20261220-153012-%02x%02x%02x%02x.jpg", sha[0], sha[1], sha[2], sha[3]);
    CHECK_TEXT(p->path, want);
    char *on_card = read_all(want);
    CHECK(!memcmp(on_card, a, sizeof a));
    free(on_card);
    CHECK_TEXT(p->caption, meta.caption);
    CHECK_TEXT(p->taken, "2026-12-19T08:00:00Z");

    /* Sent twice, kept once, and the caption stays. */
    CHECK_ERR(receive(lib, a, sizeof a, NULL, NOW + 60, &s), PF_OK);
    CHECK(s.duplicate && pf_library_count(lib) == 1);
    CHECK_TEXT(pf_library_at(lib, 0)->caption, meta.caption);
    CHECK_ERR(receive(lib, b, sizeof b, NULL, NOW - 60, &s), PF_OK);
    CHECK(!s.duplicate && pf_library_count(lib) == 2 && s.index == 0);

    /* The power went before library.json was written. The sender tries again,
     * before the scan is done: still one photo, and the caption arrives. */
    pf_library_close(lib);
    lib = open_library();
    CHECK(pf_library_count(lib) == 0);
    CHECK_ERR(receive(lib, a, sizeof a, &meta, NOW + 600, &s), PF_OK);
    CHECK(s.duplicate && pf_library_count(lib) == 1);
    CHECK_TEXT(pf_library_at(lib, s.index)->caption, meta.caption);
    CHECK_ERR(pf_library_scan(lib), PF_OK);
    CHECK(pf_library_count(lib) == 2);
    CHECK_ERR(pf_library_save(lib), PF_OK);

    /* Things that must be refused, and leave nothing behind. */
    CHECK_ERR(receive(lib, (const uint8_t *)"\x89PNG\r\n\x1a\n........", 16, NULL, NOW, &s), PF_ERR_NOT_SHOWABLE);
    CHECK(s.why == PF_SKIP_PNG);
    pf_incoming *in;
    CHECK_ERR(pf_library_begin(lib, 1000, &in), PF_OK);
    pf_incoming_write(in, a, sizeof a);
    CHECK_ERR(pf_incoming_finish(in, NULL, NOW, &s), PF_ERR_INCOMPLETE);
    CHECK_ERR(pf_library_begin(lib, 100, &in), PF_OK);
    CHECK_ERR(pf_incoming_write(in, a, sizeof a), PF_ERR_TOO_LARGE);
    CHECK_ERR(pf_incoming_finish(in, NULL, NOW, &s), PF_ERR_TOO_LARGE);
    CHECK_ERR(pf_library_begin(lib, 0, &in), PF_OK);
    CHECK_ERR(pf_incoming_finish(in, NULL, NOW, &s), PF_ERR_INCOMPLETE);
    CHECK_ERR(pf_library_begin(lib, 0, &in), PF_OK);
    pf_incoming_abort(in);
    CHECK(rmdir("build/card/.frame/tmp") == 0);  /* works only if it is empty */
    mkdir("build/card/.frame/tmp", 0755);

    /* Without a clock the photo still sorts last. */
    fake_jpeg(b, sizeof b, 2560, 1707, 3);
    CHECK_ERR(receive(lib, b, sizeof b, NULL, 12, &s), PF_OK);
    CHECK(s.index == pf_library_count(lib) - 1);
    CHECK(!strncmp(pf_library_at(lib, s.index)->path, "/photos/2026-12/20261220-153013-", 32));
    pf_library_close(lib);

    char name[PF_RECEIVED_NAME_SIZE];
    CHECK_ERR(pf_received_name(951827696, 0x0a, name), PF_OK);
    CHECK_TEXT(name, "20000229-123456-0000000a.jpg");
    CHECK(pf_received_name_parse(name, NULL));
    CHECK(!pf_received_name_parse("20000229-123456-0000000A.jpg", NULL));
    CHECK(!pf_received_name_parse("20001329-123456-0000000a.jpg", NULL));
}

static void full_card(void)
{
    uint8_t a[3000];
    pf_saved s;
    pf_incoming *in;
    fake_jpeg(a, sizeof a, 2560, 1707, 1);
    new_card();
    put_photo("/mine/keep.jpg", 1);
    card.fake_total = 6000;  /* 400 used, 1000 kept free */
    pf_library *lib = open_library();
    pf_library_scan(lib);
    CHECK_ERR(receive(lib, a, sizeof a, NULL, NOW, &s), PF_OK);
    fake_jpeg(a, sizeof a, 2560, 1707, 2);
    CHECK_ERR(pf_library_begin(lib, sizeof a, &in), PF_ERR_CARD_FULL);
    CHECK(exists("/mine/keep.jpg") && pf_library_count(lib) == 2);

    /* Small copies for the screen may go, photos may not. */
    put("/.frame/cache/one", a, 1000);
    card.fake_total = 7900;
    CHECK_ERR(receive(lib, a, sizeof a, NULL, NOW, &s), PF_OK);
    CHECK(!exists("/.frame/cache/one") && exists("/mine/keep.jpg") && pf_library_count(lib) == 3);

    /* The sender did not say how large it is, and the card fills up half way. */
    card.fake_total = 8500;
    fake_jpeg(a, sizeof a, 2560, 1707, 3);
    CHECK_ERR(pf_library_begin(lib, 0, &in), PF_OK);
    pf_err err = PF_OK;
    for (int i = 0; i < 30 && !err; i++) err = pf_incoming_write(in, a + i * 100, 100);
    CHECK_ERR(err, PF_ERR_CARD_FULL);
    CHECK_ERR(pf_incoming_finish(in, NULL, NOW, &s), PF_ERR_CARD_FULL);
    CHECK(pf_library_count(lib) == 3);
    CHECK(rmdir("build/card/.frame/tmp") == 0);
    pf_library_close(lib);
}

static void library_file(void)
{
    uint8_t a[700];
    pf_saved s;
    pf_photo_meta meta = { .caption = "keep me", .sender = "Ana" };
    fake_jpeg(a, sizeof a, 2560, 1707, 1);
    new_card();
    put_photo("/mine/x.jpg", 5);
    pf_library *lib = open_library();
    pf_library_scan(lib);
    receive(lib, a, sizeof a, &meta, NOW, &s);
    CHECK_ERR(pf_library_save(lib), PF_OK);
    pf_library_close(lib);
    char *good = read_all("/.frame/library.json"), *copy = read_all("/.frame/library.json.bak");
    CHECK_TEXT(good, copy);
    size_t n = strlen(good);

    /* One broken copy, in either place, cut at any point. */
    for (int which = 0; which < 2; which++) {
        const char *broken = which ? "/.frame/library.json.bak" : "/.frame/library.json";
        const char *whole = which ? "/.frame/library.json" : "/.frame/library.json.bak";
        for (size_t cut = 0; cut < n - 1; cut += 7) {
            put(broken, good, cut);
            put(whole, good, n);
            lib = open_library();
            if (pf_library_count(lib) != 2) { FAIL("the whole copy is used"); break; }
            pf_library_close(lib);
        }
    }
    /* Saving after that repairs the broken one first. */
    put("/.frame/library.json", good, 20);
    put("/.frame/library.json.bak", good, n);
    lib = open_library();
    put_photo("/mine/y.jpg", 6);
    pf_library_scan(lib);
    CHECK_ERR(pf_library_save(lib), PF_OK);
    pf_library_close(lib);
    unlink("build/card/.frame/library.json.bak");
    lib = open_library();
    CHECK(pf_library_count(lib) == 3);
    pf_library_close(lib);

    /* Both gone: every photo comes back, only captions are lost. */
    unlink("build/card/.frame/library.json");
    lib = open_library();
    CHECK(pf_library_count(lib) == 0);
    CHECK_ERR(pf_library_scan(lib), PF_OK);
    CHECK(pf_library_count(lib) == 3);
    CHECK_ERR(pf_library_save(lib), PF_OK);
    CHECK(exists("/.frame/library.json"));
    pf_library_close(lib);

    /* Paths that try to leave the photo folders are dropped. */
    static const char *const paths[] = {
        "/../../etc/passwd.jpg", "/a/../b.jpg", "/.frame/library.json", "relative.jpg", "", "/a//b.jpg", "/a/", "/fine/ok.jpg",
    };
    char json[4000] = "{\"version\":1,\"seq\":9,\"photos\":[";
    for (size_t i = 0; i < 8; i++) {
        char entry[200];
        snprintf(entry, sizeof entry, "%s{\"path\":\"%s\",\"size\":1,\"mtime\":1,\"width\":9,\"height\":9,\"orientation\":1}",
                 i ? "," : "", paths[i]);
        strcat(json, entry);
    }
    strcat(json, "],\"end\":true}");
    put("/.frame/library.json", json, strlen(json));
    lib = open_library();
    CHECK(pf_library_count(lib) == 1);
    if (pf_library_count(lib) == 1) CHECK_TEXT(pf_library_at(lib, 0)->path, "/fine/ok.jpg");
    pf_library_close(lib);
    free(good);
    free(copy);

    /* The card is pulled out: the list stays, and nothing crashes. */
    new_card();
    put_photo("/mine/x.jpg", 5);
    lib = open_library();
    pf_library_scan(lib);
    if (system("rm -rf build/card")) exit(1);
    CHECK(pf_library_scan(lib) != PF_OK);
    CHECK(pf_library_count(lib) == 1);
    CHECK(pf_library_save(lib) != PF_OK);
    pf_incoming *in;
    CHECK(pf_library_begin(lib, 100, &in) != PF_OK);
    pf_library_close(lib);
}

/* The power went during a clean-up, just before the safe copy was deleted. */
static void unfinished_clean_up(void)
{
    static const struct { size_t size; uint8_t change; bool keep; } found[] = {
        { 400, 1, false },  /* the card stored the photo wrongly */
        { 0, 0, false }, { 150, 0, false },  /* not filled yet, or half */
        { 390, 1, true }, { 430, 0, true },  /* the owner changed it on a computer */
    };
    for (size_t i = 0; i < sizeof found / sizeof *found; i++) {
        uint8_t photo[500] = { 0 }, other[500];
        char path[64], copy[90];
        size_t n = fake_jpeg(photo, 400, 4000, 3000, 8);
        pf_saved saved;
        new_card();
        pf_library *lib = open_library();
        CHECK_ERR(receive(lib, photo, n, NULL, NOW, &saved), PF_OK);
        strcpy(path, pf_library_at(lib, saved.index)->path);
        pf_library_close(lib);

        memcpy(other, photo, sizeof other);
        other[100] ^= found[i].change;
        put(path, other, found[i].size);
        snprintf(copy, sizeof copy, "/.frame/tmp/fix3-%s", strrchr(path, '/') + 1);
        put(copy, photo, n);
        lib = open_library();
        CHECK_ERR(pf_library_scan(lib), PF_OK);
        CHECK(pf_library_count(lib) == 1 && pf_library_at(lib, 0)->size == (found[i].keep ? found[i].size : n));
        pf_library_close(lib);
        char *now = read_all(path);
        CHECK(!memcmp(now, found[i].keep ? other : photo, found[i].keep ? found[i].size : n) && !exists(copy));
        free(now);
    }
}

static void deleting(void)
{
    uint8_t a[700];
    pf_saved s;
    new_card();
    put_photo("/mine/a.jpg", 1);
    put_photo("/mine/b.jpg", 2);
    pf_library *lib = open_library();
    pf_library_scan(lib);
    CHECK_ERR(pf_library_delete(lib, 2), PF_ERR_NOT_FOUND);
    CHECK_ERR(pf_library_delete(lib, 0), PF_OK);
    CHECK(!exists("/mine/a.jpg") && exists("/mine/b.jpg") && pf_library_count(lib) == 1);
    CHECK_TEXT(pf_library_at(lib, 0)->path, "/mine/b.jpg");
    pf_library_save(lib);
    pf_library_close(lib);
    lib = open_library();
    CHECK(pf_library_count(lib) == 1);

    /* A photo whose end is missing is not saved. Data after the end is fine. */
    fake_jpeg(a, sizeof a, 2560, 1707, 5);
    a[sizeof a - 1] = 0;
    CHECK_ERR(receive(lib, a, sizeof a, NULL, NOW, &s), PF_ERR_NOT_SHOWABLE);
    CHECK(s.why == PF_SKIP_DAMAGED);
    pf_image_info info;
    pf_skip why;
    pf_source src = memory_source(a, sizeof a);
    CHECK_ERR(pf_image_probe(&src, config.decode_memory, &info, &why), PF_OK);
    CHECK(info.data_at > 30 && info.data_at < sizeof a - 2);
    a[info.data_at - 2] = 0xFF;  /* in the headers it does not count */
    a[info.data_at - 1] = 0xD9;
    CHECK_ERR(receive(lib, a, sizeof a, NULL, NOW, &s), PF_ERR_NOT_SHOWABLE);
    a[info.data_at] = 0xFF;
    a[info.data_at + 1] = 0xD9;
    CHECK_ERR(receive(lib, a, sizeof a, NULL, NOW, &s), PF_OK);
    pf_library_close(lib);
}

typedef struct {
    pf_library *lib;
    int calls, act_at;
    uint8_t photo[700];
} meanwhile;

/* One photo arrives, one gets deleted and one gets a caption, at every moment a
 * scan allows it. */
static void do_meanwhile(void *ctx)
{
    meanwhile *m = ctx;
    pf_saved s;
    if (m->calls++ != m->act_at) return;
    const pf_photo_meta meta = { .caption = "new" };
    CHECK_ERR(receive(m->lib, m->photo, sizeof m->photo, &meta, NOW + 5, &s), PF_OK);
    for (size_t i = 0; i < pf_library_count(m->lib); i++)
        if (!strcmp(pf_library_at(m->lib, i)->path, "/mine/b.jpg")) {
            CHECK_ERR(pf_library_delete(m->lib, i), PF_OK);
            break;
        }
    if (pf_library_found(m->lib)) CHECK(pf_library_found_path(m->lib, 0)[0] == '/');
}

static void changes_during_a_scan(void)
{
    int moments = 1;
    for (int known = 0; known < 2; known++)
        for (int at = 0; at < moments; at++) {
            meanwhile m = { .act_at = at };
            new_card();
            put_photo("/mine/a.jpg", 1);
            put_photo("/mine/b.jpg", 2);
            put_photo("/zoo/c.jpg", 3);
            fake_jpeg(m.photo, sizeof m.photo, 2560, 1707, 9);
            m.lib = open_library();
            if (known) {
                CHECK_ERR(pf_library_scan(m.lib), PF_OK);
                CHECK_ERR(pf_library_save(m.lib), PF_OK);
                pf_library_close(m.lib);
            } else {
                pf_library_close(m.lib);
            }
            config.breathe = do_meanwhile;
            config.breathe_ctx = &m;
            m.lib = open_library();
            CHECK_ERR(pf_library_scan(m.lib), PF_OK);
            if (m.calls > moments) moments = m.calls;
            config.breathe = NULL;
            if (m.calls <= at) {  /* this scan was shorter, because nothing arrived */
                pf_library_close(m.lib);
                continue;
            }
            size_t n = pf_library_count(m.lib);
            /* b can only be deleted if it was known by then. */
            CHECK(n == (exists("/mine/b.jpg") ? 4 : 3) && (!known || n == 3));
            bool found = false;
            for (size_t i = 0; i < n; i++) {
                const pf_photo *p = pf_library_at(m.lib, i);
                CHECK(exists(p->path));
                if (p->received) found = !strcmp(p->caption, "new");
            }
            CHECK(found);
            CHECK_ERR(pf_library_save(m.lib), PF_OK);
            pf_library_close(m.lib);
            m.lib = open_library();
            CHECK_ERR(pf_library_scan(m.lib), PF_OK);
            CHECK(pf_library_count(m.lib) == n);
            pf_library_close(m.lib);
        }
    CHECK(moments >= 5);
}

void test_library(void)
{
    deleting();
    changes_during_a_scan();
    scanning();
    receiving();
    full_card();
    library_file();
    unfinished_clean_up();
}
