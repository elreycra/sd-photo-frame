/* A small web server for the home network. One request per connection, with a
 * few workers, so that a long upload does not keep the others waiting. The same
 * code runs on the frame and on a computer, on normal sockets and threads.
 *
 * Whatever comes in is treated as hostile: every length has a limit, and a
 * connection that says nothing is closed. */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "pf_err.h"

#define PF_HTTP_HEAD 8192   /* the request line and all headers together */
#define PF_META_MAX 2048    /* X-Photo-Meta, from docs/home-api.md */

typedef struct pf_request pf_request;

typedef struct {
    void *ctx;
    /* Has to answer exactly once, or call pf_hang_up(). */
    void (*handle)(void *ctx, pf_request *r);
    /* Only the tests change these, to play a bad Wi-Fi. NULL for normal sockets. */
    long (*receive)(void *ctx, pf_request *r, void *buf, size_t n);
    bool (*may_answer)(void *ctx, pf_request *r);
} pf_http_config;

struct pf_request {
    const pf_http_config *cfg;
    int fd;
    char method[8];
    char path[256];             /* without %-codes */
    char query[256];            /* as it came */
    char token[160];            /* from Authorization: Bearer, or "" */
    char meta[PF_META_MAX + 1]; /* X-Photo-Meta, or "" */
    bool meta_too_long;
    uint32_t length;            /* of the body */
    uint32_t left;              /* of it, not read yet */
    uint32_t begun;             /* when the connection came in */
    bool wants_continue, answered, broken, trusted;
    uint32_t to_send;
    size_t spare, spare_end;    /* part of the body that came with the headers, in head */
    char head[PF_HTTP_HEAD + 1];
};

/* The caller has joined the frame, so it may take its time. Anybody else has ten
 * seconds for everything. */
void pf_request_trust(pf_request *r);
/* Reads a part of the body. 0 at its end, -1 if the connection was lost. */
long pf_request_read(pf_request *r, void *buf, size_t n);
/* The value of ?name=, without %-codes. false if it is not there or too long. */
bool pf_request_query(const pf_request *r, const char *name, char *out, size_t cap);

/* A whole answer, or the start of one whose n bytes follow with pf_answer_more(). */
void pf_answer(pf_request *r, int status, const char *type, const void *body, size_t n);
bool pf_answer_begin(pf_request *r, int status, const char *type, uint32_t n);
bool pf_answer_more(pf_request *r, const void *data, size_t n);
/* Closes the connection without an answer. */
void pf_hang_up(pf_request *r);

/* Answers what comes in on one connection and closes it. r is only memory to use. */
void pf_http_one(const pf_http_config *cfg, int fd, pf_request *r);

/* Starts the server and returns. *port may be 0 for any free one. cfg has to
 * stay valid. */
pf_err pf_http_start(const pf_http_config *cfg, uint16_t *port, int workers, bool only_this_computer);
