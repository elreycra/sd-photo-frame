#include "pf_clock.h"

#include <stdio.h>
#include <string.h>

void pf_date_of(int64_t days, int *year, int *month, int *day)
{
    days += 719468;
    int64_t era = (days >= 0 ? days : days - 146096) / 146097;
    int64_t doe = days - era * 146097;
    int64_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    int64_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    int64_t mp = (5 * doy + 2) / 153;
    *day = (int)(doy - (153 * mp + 2) / 5 + 1);
    *month = (int)(mp < 10 ? mp + 3 : mp - 9);
    *year = (int)(yoe + era * 400) + (*month <= 2);
}

int64_t pf_days_of(int year, int month, int day)
{
    year -= month <= 2;
    int64_t era = (year >= 0 ? year : year - 399) / 400;
    int64_t yoe = year - era * 400;
    int64_t doy = (153 * (month + (month > 2 ? -3 : 9)) + 2) / 5 + day - 1;
    return era * 146097 + yoe * 365 + yoe / 4 - yoe / 100 + doy - 719468;
}

const char *pf_zone_rule(const char *name)
{
    size_t low = 0, high = pf_zone_count;
    while (low < high) {
        size_t mid = (low + high) / 2;
        int c = strcmp(pf_zones[mid].name, name);
        if (!c) return pf_zone_rules[pf_zones[mid].rule];
        if (c < 0) low = mid + 1;
        else high = mid;
    }
    return NULL;
}

/* ---- rules ---- */

static bool skip_name(const char **p)
{
    const char *s = *p;
    if (*s == '<') {
        s = strchr(s, '>');
        if (!s) return false;
        s++;
    } else {
        while ((*s >= 'A' && *s <= 'Z') || (*s >= 'a' && *s <= 'z')) s++;
    }
    if (s == *p) return false;
    *p = s;
    return true;
}

static bool number(const char **p, int *out)
{
    const char *s = *p;
    int v = 0;
    while (*s >= '0' && *s <= '9' && v < 100000) v = v * 10 + (*s++ - '0');
    if (s == *p) return false;
    *p = s;
    *out = v;
    return true;
}

/* [+-]hh[:mm[:ss]] in seconds */
static bool hours(const char **p, int *out)
{
    int sign = 1, h, m = 0, s = 0;
    if (**p == '+' || **p == '-') sign = *(*p)++ == '-' ? -1 : 1;
    if (!number(p, &h) || h > 167) return false;
    if (**p == ':') { ++*p; if (!number(p, &m)) return false; }
    if (**p == ':') { ++*p; if (!number(p, &s)) return false; }
    *out = sign * (h * 3600 + m * 60 + s);
    return true;
}

typedef struct { char kind; int month, week, day, time; } change;

static bool read_change(const char **p, change *c)
{
    c->kind = **p;
    c->month = c->week = 0;
    if (c->kind == 'M') {
        ++*p;
        if (!number(p, &c->month) || *(*p)++ != '.' || !number(p, &c->week) || *(*p)++ != '.' || !number(p, &c->day)) return false;
        if (c->month < 1 || c->month > 12 || c->week < 1 || c->week > 5 || c->day > 6) return false;
    } else {
        if (c->kind == 'J') ++*p;
        else c->kind = 'n';
        if (!number(p, &c->day) || c->day > 366) return false;
    }
    c->time = 2 * 3600;
    if (**p == '/') { ++*p; return hours(p, &c->time); }
    return true;
}

static bool leap(int y) { return (y % 4 == 0 && y % 100) || y % 400 == 0; }

/* When this change happens in a year, in the local time before it. */
static int64_t moment(const change *c, int year)
{
    int64_t day;
    if (c->kind == 'M') {
        int64_t first = pf_days_of(year, c->month, 1);
        int weekday = (int)((first + 4) % 7);  /* 1970 began on a Thursday */
        if (weekday < 0) weekday += 7;
        day = first + (c->day - weekday + 7) % 7 + (c->week - 1) * 7;
        int64_t next = c->month == 12 ? pf_days_of(year + 1, 1, 1) : pf_days_of(year, c->month + 1, 1);
        if (day >= next) day -= 7;
    } else {
        day = pf_days_of(year, 1, 1) + c->day;
        /* J counts from 1 and never counts 29 February. */
        if (c->kind == 'J') day += leap(year) && c->day >= 60 ? 0 : -1;
    }
    return day * 86400 + c->time;
}

int64_t pf_local_time(const char *rule, int64_t utc)
{
    int west, west_summer;
    change begin, end;
    const char *p = rule;
    if (!p || !skip_name(&p) || !hours(&p, &west)) return utc;
    if (!*p) return utc - west;
    if (!skip_name(&p)) return utc;
    west_summer = west - 3600;
    if (*p != ',' && !hours(&p, &west_summer)) return utc;
    if (*p++ != ',' || !read_change(&p, &begin) || *p++ != ',' || !read_change(&p, &end)) return utc;

    int64_t local = utc - west, days = local / 86400 - (local % 86400 < 0);
    int year, month, day;
    pf_date_of(days, &year, &month, &day);
    int64_t from = moment(&begin, year) + west, to = moment(&end, year) + west_summer;
    bool summer = from < to ? utc >= from && utc < to : utc >= from || utc < to;
    return utc - (summer ? west_summer : west);
}

void pf_time_text(int64_t utc, char out[PF_TIME_TEXT])
{
    int y, m, d;
    if (utc < 0) utc = 0;
    int s = (int)(utc % 86400);
    pf_date_of(utc / 86400, &y, &m, &d);
    if (y > 9999) y = 9999;
    char text[64];
    snprintf(text, sizeof text, "%04d-%02d-%02dT%02d:%02d:%02dZ", y, m, d, s / 3600, s / 60 % 60, s % 60);
    memcpy(out, text, PF_TIME_TEXT - 1);
    out[PF_TIME_TEXT - 1] = '\0';
}

int pf_minutes(const char *t)
{
    if (strlen(t) != 5 || t[2] != ':') return -1;
    for (int i = 0; i < 5; i++)
        if (i != 2 && (t[i] < '0' || t[i] > '9')) return -1;
    int h = (t[0] - '0') * 10 + t[1] - '0', m = (t[3] - '0') * 10 + t[4] - '0';
    return h < 24 && m < 60 ? h * 60 + m : -1;
}

bool pf_hours_cover(int on, int off, int now)
{
    if (on == off) return true;
    return on < off ? now >= on && now < off : now >= on || now < off;
}
