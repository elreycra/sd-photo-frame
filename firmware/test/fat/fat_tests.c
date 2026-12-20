/* The power cut test on the FAT code the frame really uses: ff.c from ESP-IDF
 * and port_esp/pf_fs_fatfs.c, on FAT32 cards in memory.
 *
 *   fat_tests          a few seconds
 *   fat_tests all      every position of the names in both folders, and more
 *                      cuts in a row. A minute or more. */
#include <stdlib.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>

#include "check.h"
#include "ram_card.h"

int check_count, check_failures;

typedef struct { ram_options card; int cuts; } job;
typedef struct { cut_totals t; long lost; int checks, failures; } result;

static job jobs[2000];
static int count;

static void add(int spc, int photos, int tmp, int room, int cuts)
{
    for (int cut = 0; cut < 2; cut++)
        jobs[count++] = (job){ { spc, photos, tmp, room, cut ? SECTOR_HALF_NEW : SECTOR_KEEPS_OLD }, cuts };
}

static void run(const job *j, result *r)
{
    test_card card = ram_card_new(&j->card, j->cuts);
    power_cuts_prepare(&card);
    for (int i = 0; i < 2 * GLITCH_KINDS && check_failures <= 5; i++) power_cuts_run(&card, i % 2, i / 2, &r->t);
    r->lost = ram_card_most_lost();
    r->checks = check_count;
    r->failures = check_failures;
    if (check_failures)
        fprintf(stderr, "  with %d sectors per cluster, names moved by %d and %d, %d clusters free, %s\n",
                j->card.sectors_per_cluster, j->card.photos_shift, j->card.tmp_shift, j->card.room,
                j->card.cut == SECTOR_HALF_NEW ? "half written sectors" : "whole sectors");
}

int main(int argc, char **argv)
{
    bool all = argc > 1 && !strcmp(argv[1], "all");
    for (int i = 0; i < 16; i++) add(1, i, (i * 7 + 3) % 16, 0, 2);
    for (int room = 4; room <= 24; room += all ? 1 : 5) add(1, 15, 14, room, 2);
    add(8, 15, 14, 0, all ? 2 : 1);
    if (all) {
        for (int i = 0; i < 16; i++) for (int k = 0; k < 16; k++) add(1, i, k, 0, 2);
        for (int i = 13; i < 18; i++) add(1, i % 16, (i + 1) % 16, 0, 3);
    }

    result *r = mmap(NULL, sizeof *r * (size_t)count, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANON, -1, 0);
    if (r == MAP_FAILED) return 1;
    long cpus = sysconf(_SC_NPROCESSORS_ONLN), limit = cpus > 2 ? cpus - 1 : 1, running = 0;
    int failed = 0, status;
    for (int i = 0; i < count || running;) {
        if (i < count && running < limit) {
            pid_t pid = fork();
            if (pid < 0) { perror("fork"); return 1; }
            if (pid == 0) { run(&jobs[i], &r[i]); exit(check_failures != 0); }
            i++;
            running++;
        } else {
            wait(&status);
            failed += status != 0;
            running--;
        }
    }
    result sum = { 0 };
    for (int i = 0; i < count; i++) {
        sum.t.scenarios += r[i].t.scenarios;
        sum.t.cross_links += r[i].t.cross_links;
        sum.t.saved += r[i].t.saved;
        sum.t.not_saved += r[i].t.not_saved;
        sum.checks += r[i].checks;
        if (r[i].lost > sum.lost) sum.lost = r[i].lost;
        failed += !r[i].checks;
    }
    /* If this never happens the test is not testing what it should. */
    if (!sum.t.cross_links || !sum.t.saved || !sum.t.not_saved) failed++;
    printf("  %ld ways to fail tried on %d cards, %ld left two names on the same data\n", sum.t.scenarios, count, sum.t.cross_links);
    printf("  up to %ld clusters lost to a file that is gone\n", sum.lost);
    printf("%-34s %s (%d checks)\n", "power cuts, the frame's FAT code", failed ? "FAILED" : "ok", sum.checks);
    return failed != 0;
}
