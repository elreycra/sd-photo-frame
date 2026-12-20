/* The power cut test on the model card in memfat.c. Runs without ESP-IDF. */
#include "check.h"
#include "memfat.h"
#include "power_cuts.h"

static memfat now, kept;
static pf_fs fs;

static void keep(void) { kept = now; }
static void restore(void) { now = kept; }
static const pf_fs *power_on(void) { memfat_power_on(&now, -1); return &fs; }
static void arm(long writes, bool glitch) { memfat_power_on(&now, writes); now.glitch = glitch; }
static bool hit(void) { return now.hit; }
static int open_handles(void) { return now.open_handles; }
static const char *check(void) { return memfat_check(&now); }
static void overwrite_free_space(void) { memfat_overwrite_free_space(&now); }

void test_power_cuts(void)
{
    const test_card card = { 1, 3, keep, restore, power_on, arm, hit, open_handles, check, overwrite_free_space, NULL };
    cut_totals t = { 0 };
    memfat_init(&now);
    memfat_fs(&now, &fs);
    power_cuts_prepare(&card);
    for (int i = 0; i < 2 * GLITCH_KINDS && check_failures <= 5; i++) power_cuts_run(&card, i % 2, i / 2, &t);
    /* If this never happens the test is not testing what it should. */
    CHECK(t.cross_links > 0 && t.saved > 0 && t.not_saved > 0);
    printf("  %ld ways to fail tried, %ld left two names on the same data\n", t.scenarios, t.cross_links);
}
