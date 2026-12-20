/* Local time from the name of a time zone, such as Europe/Madrid. */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
    const char *name;
    uint8_t rule;
} pf_zone;

/* Sorted by name. */
extern const pf_zone pf_zones[];
extern const size_t pf_zone_count;
extern const char *const pf_zone_rules[];

/* The rule for a name, or NULL if there is no such zone. */
const char *pf_zone_rule(const char *name);

/* Local time in seconds, counted like utc. rule is a POSIX rule such as
 * CET-1CEST,M3.5.0,M10.5.0/3. A rule that makes no sense counts as UTC. */
int64_t pf_local_time(const char *rule, int64_t utc);

/* "2026-12-20T15:30:12Z" */
#define PF_TIME_TEXT 21
void pf_time_text(int64_t utc, char out[PF_TIME_TEXT]);

/* "07:30" as minutes after midnight, -1 if it is not a time of day. */
int pf_minutes(const char *text);

/* Whether a moment of the day is inside the hours the screen is on. on may be
 * later than off, then the screen is on over midnight. The same time twice
 * means always. */
bool pf_hours_cover(int on, int off, int now);

/* Days since 1970 to a date and back. */
int64_t pf_days_of(int year, int month, int day);
void pf_date_of(int64_t days, int *year, int *month, int *day);
