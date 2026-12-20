#include <stdlib.h>
#include <sys/wait.h>
#include <unistd.h>

#include "check.h"

int check_count, check_failures;

static const struct { const char *name; void (*run)(void); } tests[] = {
    { "JSON", test_json },
    { "photo headers", test_image },
    { "encryption, shared test vectors", test_envelope },
    { "library", test_library },
    { "power cuts", test_power_cuts },
    { "where photos go on the screen", test_placing },
    { "turning photos", test_turning },
    { "decoder", test_decode },
    { "landscape, portrait and touch", test_view },
    { "turning during the slideshow", test_slideshow },
    { "damaged photos, normal", test_damaged_photo },
    { "damaged photos, progressive", test_damaged_progressive },
    { "damaged photos, pass per colour", test_damaged_passes },
    { "other damaged and hostile input", test_rubbish },
};
#define TESTS (sizeof tests / sizeof *tests)

/* Each group runs in its own process, all at the same time. A crash in one
 * does not hide the results of the others. */
int main(void)
{
    static char buffer[65536];
    pid_t pids[TESTS];
    int failed = 0;
    fflush(stdout);
    for (size_t i = 0; i < TESTS; i++) {
        pids[i] = fork();
        if (pids[i] < 0) { perror("fork"); return 1; }
        if (pids[i] == 0) {
            setvbuf(stdout, buffer, _IOFBF, sizeof buffer);  /* so lines do not mix */
            tests[i].run();
            printf("%-34s %s (%d checks)\n", tests[i].name, check_failures ? "FAILED" : "ok", check_count);
            exit(check_failures != 0);
        }
    }
    for (size_t i = 0; i < TESTS; i++) {
        int status = 0;
        waitpid(pids[i], &status, 0);
        if (WIFSIGNALED(status)) printf("%-34s CRASHED, signal %d\n", tests[i].name, WTERMSIG(status));
        failed += status != 0;
    }
    if (failed) printf("%d of %d groups failed\n", failed, (int)TESTS);
    return failed != 0;
}
