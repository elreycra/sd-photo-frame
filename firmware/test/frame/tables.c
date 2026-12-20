/* Answers questions from test_setup.py about the time zones and the code to scan:
 *   t Europe/Madrid 1782939600   seconds between local time and UTC
 *   q http://photoframe.local/   the 29 rows of the code */
#include <stdio.h>
#include <string.h>

#include "pf_clock.h"
#include "pf_draw.h"

int main(void)
{
    char line[200], zone[100];
    long long utc;
    while (fgets(line, sizeof line, stdin)) {
        line[strcspn(line, "\n")] = '\0';
        if (line[0] == 't' && sscanf(line, "t %99s %lld", zone, &utc) == 2) {
            const char *rule = pf_zone_rule(zone);
            if (rule) printf("%lld\n", (long long)pf_local_time(rule, utc) - utc);
            else puts("none");
        } else if (line[0] == 'q') {
            bool squares[29][29];
            if (!pf_qr_squares(line + 2, squares)) {
                puts("too long");
                continue;
            }
            for (int y = 0; y < 29; y++)
                for (int x = 0; x < 29; x++) putchar(squares[y][x] ? '#' : '.');
            putchar('\n');
        }
    }
}
