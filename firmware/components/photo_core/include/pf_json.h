/* Small JSON reader and writer.
 *
 * The reader pulls values one at a time and never builds a tree, so a
 * library.json with 20,000 photos needs no more memory than a short one. It is
 * strict: broken UTF-8, trailing commas and text after the end are errors.
 *
 * After any call the caller may keep going: once something is wrong every
 * later call returns false, and pf_json_end() reports it. */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "pf_err.h"

#define PF_JSON_DEPTH 16

/* Returns how many bytes were read, 0 at the end, or -1 on a read error. */
typedef int (*pf_json_read_fn)(void *ctx, void *buf, size_t n);

typedef enum {
    PF_JSON_NONE, PF_JSON_OBJECT, PF_JSON_ARRAY, PF_JSON_STRING,
    PF_JSON_NUMBER, PF_JSON_BOOL, PF_JSON_NULL,
} pf_json_type;

typedef struct {
    pf_json_read_fn read;
    void *ctx;
    const uint8_t *mem;      /* used instead of read when parsing from memory */
    size_t mem_left;
    uint8_t buf[256];
    size_t pos, len;
    uint32_t not_first;      /* one bit per level: a comma is due */
    uint8_t depth;
    bool failed;
    bool io_failed;
} pf_json;

void pf_json_init(pf_json *j, pf_json_read_fn read, void *ctx);
void pf_json_init_mem(pf_json *j, const void *data, size_t n);

pf_json_type pf_json_peek(pf_json *j);

bool pf_json_object_begin(pf_json *j);
/* Reads the next member's name. false at the closing bracket or on an error. */
bool pf_json_object_next(pf_json *j, char *key, size_t cap);
bool pf_json_array_begin(pf_json *j);
bool pf_json_array_next(pf_json *j);

/* Text longer than cap - 1 bytes is cut at a whole character, and *cut is set.
 * cut may be NULL. A zero character becomes U+FFFD, so C strings stay whole. */
bool pf_json_string(pf_json *j, char *out, size_t cap, bool *cut);
/* Whole numbers only. A fraction, an exponent or a value that does not fit is an error. */
bool pf_json_int(pf_json *j, int64_t *out);
bool pf_json_bool(pf_json *j, bool *out);
bool pf_json_skip(pf_json *j);

/* true if the document was complete and nothing but white space follows. */
bool pf_json_end(pf_json *j);

/* Writer. Errors are kept in w->err, so the caller checks once, at the flush. */
typedef struct {
    pf_err (*write)(void *ctx, const void *buf, size_t n);
    void *ctx;
    char buf[512];
    size_t len;
    pf_err err;
} pf_json_writer;

void pf_jw_init(pf_json_writer *w, pf_err (*write)(void *, const void *, size_t), void *ctx);
void pf_jw_raw(pf_json_writer *w, const char *text);
void pf_jw_string(pf_json_writer *w, const char *text);  /* adds the quotes */
void pf_jw_int(pf_json_writer *w, int64_t value);
pf_err pf_jw_flush(pf_json_writer *w);

/* Length of the valid UTF-8 character at p, or 0 if it is not valid. */
size_t pf_utf8_length(const uint8_t *p, size_t n);
