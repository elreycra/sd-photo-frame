/* A very small test helper. A failed CHECK prints and counts, and goes on. */
#pragma once

#include <stdio.h>
#include <string.h>

extern int check_count, check_failures;

#define CHECK(cond) do { \
    check_count++; \
    if (!(cond)) { check_failures++; fprintf(stderr, "FAILED %s:%d: %s\n", __FILE__, __LINE__, #cond); } \
} while (0)

#define FAIL(what) do { \
    check_count++; check_failures++; fprintf(stderr, "FAILED %s:%d: %s\n", __FILE__, __LINE__, what); \
} while (0)

#define CHECK_TEXT(got, want) do { \
    const char *g_ = (got), *w_ = (want); \
    check_count++; \
    if (strcmp(g_, w_)) { check_failures++; \
        fprintf(stderr, "FAILED %s:%d: got \"%s\", want \"%s\"\n", __FILE__, __LINE__, g_, w_); } \
} while (0)

#define CHECK_ERR(got, want) CHECK_TEXT(pf_err_name(got), pf_err_name(want))

void test_json(void);
void test_image(void);
void test_envelope(void);
void test_library(void);
void test_power_cuts(void);
void test_placing(void);
void test_turning(void);
void test_decode(void);
void test_view(void);
void test_slideshow(void);
void test_damaged_photo(void);
void test_damaged_progressive(void);
void test_damaged_passes(void);
void test_rubbish(void);
