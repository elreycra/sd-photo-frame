#include "pf_http.h"

#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

#include "pf_time.h"

#ifndef MSG_NOSIGNAL
#define MSG_NOSIGNAL 0
#endif

#define HEAD_MS 5000          /* for the request line and headers */
#define QUIET_SECONDS 20      /* a phone that has joined may say nothing for this long */
/* Everything from somebody who has not joined has to be here after this time.
 * Otherwise four connections that send a byte now and then would keep all the
 * workers busy for ever. */
#define STRANGER_MS 10000
#define CLOSING_MS 1000
#define DRAIN_MAX 64000000u   /* what is read and thrown away so that the answer arrives */
#define WAITING 8             /* connections that wait for a worker */
/* As much as the mailbox thread has: PUT /api/v1/mailbox makes an encrypted call from here. */
#define WORKER_STACK 16384

/* ---- sockets ---- */

static void set_timeout(int fd, int seconds)
{
    struct timeval t = { .tv_sec = seconds };
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &t, sizeof t);
    setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &t, sizeof t);
}

static bool too_slow(const pf_request *r) { return !r->trusted && pf_ms() - r->begun > STRANGER_MS; }

static long receive(pf_request *r, void *buf, size_t n)
{
    if (too_slow(r)) return -1;
    if (r->cfg->receive) return r->cfg->receive(r->cfg->ctx, r, buf, n);
    ssize_t got;
    do got = recv(r->fd, buf, n, 0);
    while (got < 0 && errno == EINTR);
    return (long)got;
}

static bool send_all(pf_request *r, const void *data, size_t n)
{
    const char *p = data;
    while (n && !r->broken) {
        ssize_t sent = send(r->fd, p, n, MSG_NOSIGNAL);
        if (sent < 0 && errno == EINTR) continue;
        if (sent <= 0) r->broken = true;
        else { p += sent; n -= (size_t)sent; }
    }
    return !r->broken;
}

/* ---- reading a request ---- */

static int hex(char c)
{
    return c >= '0' && c <= '9' ? c - '0' : (c | 32) >= 'a' && (c | 32) <= 'f' ? (c | 32) - 'a' + 10 : -1;
}

static bool decode(const char *in, size_t n, char *out, size_t cap)
{
    size_t len = 0;
    for (size_t i = 0; i < n; i++) {
        int c = (unsigned char)in[i];
        if (c == '%') {
            int a = i + 2 < n ? hex(in[i + 1]) : -1, b = a < 0 ? -1 : hex(in[i + 2]);
            if (b < 0) return false;
            c = a << 4 | b;
            i += 2;
        }
        if (c < 32 || len + 1 >= cap) return false;
        out[len++] = (char)c;
    }
    out[len] = '\0';
    return true;
}

static bool copy(const char *in, size_t n, char *out, size_t cap)
{
    if (n >= cap) return false;
    memcpy(out, in, n);
    out[n] = '\0';
    return true;
}

/* Takes one header. Returns 0, or the status to refuse the request with. */
static int take_header(pf_request *r, const char *name, size_t len, const char *value, size_t n, bool *has_length)
{
    static const char bearer[] = "Bearer ";
#define IS(text) (len == sizeof text - 1 && !strncasecmp(name, text, len))
    if (IS("Content-Length")) {
        uint64_t v = 0;
        if (!n || n > 10) return 400;
        for (size_t i = 0; i < n; i++) {
            if (value[i] < '0' || value[i] > '9') return 400;
            v = v * 10 + (uint64_t)(value[i] - '0');
        }
        if (v > UINT32_MAX) return 413;
        if (*has_length && v != r->length) return 400;
        *has_length = true;
        r->length = (uint32_t)v;
    } else if (IS("Transfer-Encoding")) {
        return 411;  /* the size has to be known before a photo is accepted */
    } else if (IS("Authorization")) {
        if (n > sizeof bearer - 1 && !strncasecmp(value, bearer, sizeof bearer - 1))
            if (!copy(value + sizeof bearer - 1, n - (sizeof bearer - 1), r->token, sizeof r->token)) r->token[0] = '\0';
    } else if (IS("X-Photo-Meta")) {
        r->meta_too_long = !copy(value, n, r->meta, sizeof r->meta);
    } else if (IS("Expect")) {
        r->wants_continue = n == 12 && !strncasecmp(value, "100-continue", 12);
    }
#undef IS
    return 0;
}

/* Returns 0, the status to refuse the request with, or -1 if there was none. */
static int read_head(pf_request *r)
{
    uint32_t start = pf_ms();
    size_t n = 0, end = 0;
    while (!end) {
        if (n == PF_HTTP_HEAD) return 431;
        long got = receive(r, r->head + n, PF_HTTP_HEAD - n);
        if (got <= 0 || pf_ms() - start > HEAD_MS) return -1;
        size_t from = n > 3 ? n - 3 : 0;
        n += (size_t)got;
        for (size_t i = from; i + 3 < n && !end; i++)
            if (!memcmp(r->head + i, "\r\n\r\n", 4)) end = i + 4;
    }
    r->spare = end;
    r->spare_end = n;

    /* "GET /path?query HTTP/1.1" */
    const char *p = r->head, *stop = memchr(p, '\r', end);
    const char *a = memchr(p, ' ', (size_t)(stop - p));
    const char *b = a ? memchr(a + 1, ' ', (size_t)(stop - a - 1)) : NULL;
    if (!b || stop - b < 9 || strncmp(b + 1, "HTTP/1.", 7)) return 400;
    if (!copy(p, (size_t)(a - p), r->method, sizeof r->method)) return 400;
    const char *q = memchr(a + 1, '?', (size_t)(b - a - 1));
    const char *path_end = q ? q : b;
    if (a[1] != '/' || !decode(a + 1, (size_t)(path_end - a - 1), r->path, sizeof r->path)) return 400;
    if (q && !copy(q + 1, (size_t)(b - q - 1), r->query, sizeof r->query)) return 400;

    bool has_length = false;
    for (p = stop + 2; p < r->head + end - 2;) {
        stop = memchr(p, '\r', (size_t)(r->head + end - p));
        const char *colon = memchr(p, ':', (size_t)(stop - p));
        if (!colon || colon == p || stop[1] != '\n') return 400;
        const char *value = colon + 1, *last = stop;
        while (value < last && (*value == ' ' || *value == '\t')) value++;
        while (last > value && (last[-1] == ' ' || last[-1] == '\t')) last--;
        int status = take_header(r, p, (size_t)(colon - p), value, (size_t)(last - value), &has_length);
        if (status) return status;
        p = stop + 2;
    }
    r->left = r->length;
    if (r->spare_end - r->spare > r->left) r->spare_end = r->spare + r->left;
    return 0;
}

long pf_request_read(pf_request *r, void *buf, size_t n)
{
    if (r->broken) return -1;
    if (!r->left || !n) return 0;
    if (n > r->left) n = r->left;
    long got;
    if (r->spare < r->spare_end) {
        if (n > r->spare_end - r->spare) n = r->spare_end - r->spare;
        memcpy(buf, r->head + r->spare, n);
        r->spare += n;
        got = (long)n;
    } else {
        if (r->wants_continue) {
            r->wants_continue = false;
            if (!send_all(r, "HTTP/1.1 100 Continue\r\n\r\n", 25)) return -1;
        }
        got = receive(r, buf, n);
    }
    if (got <= 0) {
        r->broken = true;
        return -1;
    }
    r->left -= (uint32_t)got;
    return got;
}

bool pf_request_query(const pf_request *r, const char *name, char *out, size_t cap)
{
    size_t len = strlen(name);
    for (const char *p = r->query; *p;) {
        const char *end = strchr(p, '&');
        if (!end) end = p + strlen(p);
        if ((size_t)(end - p) > len && !strncmp(p, name, len) && p[len] == '=')
            return decode(p + len + 1, (size_t)(end - p) - len - 1, out, cap);
        p = *end ? end + 1 : end;
    }
    return false;
}

/* ---- answering ---- */

static const char *reason(int status)
{
    switch (status) {
    case 200: return "OK";
    case 201: return "Created";
    case 202: return "Accepted";
    case 204: return "No Content";
    case 400: return "Bad Request";
    case 401: return "Unauthorized";
    case 403: return "Forbidden";
    case 404: return "Not Found";
    case 411: return "Length Required";
    case 413: return "Content Too Large";
    case 422: return "Unprocessable Content";
    case 431: return "Request Header Fields Too Large";
    case 502: return "Bad Gateway";
    case 503: return "Service Unavailable";
    case 507: return "Insufficient Storage";
    default: return "Error";
    }
}

/* The rest of the body is read first. Otherwise the phone is still sending when
 * the connection closes, and never sees the answer. */
static void drain(pf_request *r)
{
    char bin[1024];
    if (r->left > DRAIN_MAX) r->broken = true;
    if (r->wants_continue) return;  /* it waits for our word and will not send */
    while (r->left && !too_slow(r) && pf_request_read(r, bin, sizeof bin) > 0) { }
}

void pf_request_trust(pf_request *r)
{
    r->trusted = true;
    set_timeout(r->fd, QUIET_SECONDS);
}

bool pf_answer_begin(pf_request *r, int status, const char *type, uint32_t n)
{
    char head[256];
    if (r->answered) return false;
    r->answered = true;
    drain(r);
    if (r->broken) return false;
    if (r->cfg->may_answer && !r->cfg->may_answer(r->cfg->ctx, r)) {
        pf_hang_up(r);
        return false;
    }
    r->to_send = n;
    int len = snprintf(head, sizeof head, "HTTP/1.1 %d %s\r\n", status, reason(status));
    if (type) len += snprintf(head + len, sizeof head - (size_t)len, "Content-Type: %s\r\n", type);
    if (status != 204) len += snprintf(head + len, sizeof head - (size_t)len, "Content-Length: %lu\r\n", (unsigned long)n);
    len += snprintf(head + len, sizeof head - (size_t)len,
                    "Cache-Control: no-store\r\nX-Content-Type-Options: nosniff\r\nConnection: close\r\n\r\n");
    return send_all(r, head, (size_t)len);
}

bool pf_answer_more(pf_request *r, const void *data, size_t n)
{
    if (n > r->to_send) n = r->to_send;
    r->to_send -= (uint32_t)n;
    return send_all(r, data, n);
}

void pf_answer(pf_request *r, int status, const char *type, const void *body, size_t n)
{
    if (pf_answer_begin(r, status, type, (uint32_t)n)) pf_answer_more(r, body, n);
}

void pf_hang_up(pf_request *r)
{
    /* Closing with zero wait sends a reset, like a frame that lost power. */
    struct linger now = { .l_onoff = 1, .l_linger = 0 };
    setsockopt(r->fd, SOL_SOCKET, SO_LINGER, &now, sizeof now);
    r->answered = r->broken = true;
}

/* ---- connections ---- */

void pf_http_one(const pf_http_config *cfg, int fd, pf_request *r)
{
    memset(r, 0, offsetof(pf_request, head));
    r->cfg = cfg;
    r->fd = fd;
    r->begun = pf_ms();
    set_timeout(fd, HEAD_MS / 1000);
    int status = read_head(r);
    if (status > 0) {
        static const char text[] = "{\"error\":{\"code\":\"bad_request\",\"message\":\"the request cannot be read\"}}";
        r->left = 0;
        r->spare = r->spare_end = 0;
        pf_answer(r, status, "application/json; charset=utf-8", text, sizeof text - 1);
    } else if (!status) {
        cfg->handle(cfg->ctx, r);
    }
    if (!r->broken) {
        /* Let the other side close first, so that nothing on its way is lost. */
        char bin[256];
        shutdown(fd, SHUT_WR);
        set_timeout(fd, CLOSING_MS / 1000);
        uint32_t start = pf_ms();
        while (pf_ms() - start < CLOSING_MS && recv(fd, bin, sizeof bin, 0) > 0) { }
    }
    close(fd);
}

typedef struct {
    const pf_http_config *cfg;
    int listener;
    pthread_mutex_t lock;
    pthread_cond_t more;
    int waiting[WAITING];
    int count;
} server;

static void *worker(void *arg)
{
    server *s = arg;
    pf_request *r = malloc(sizeof *r);
    if (!r) return NULL;
    for (;;) {
        pthread_mutex_lock(&s->lock);
        while (!s->count) pthread_cond_wait(&s->more, &s->lock);
        int fd = s->waiting[0];
        memmove(s->waiting, s->waiting + 1, (size_t)--s->count * sizeof *s->waiting);
        pthread_mutex_unlock(&s->lock);
        pf_http_one(s->cfg, fd, r);
    }
}

static void *listener(void *arg)
{
    server *s = arg;
    for (;;) {
        int fd = accept(s->listener, NULL, NULL);
        if (fd < 0) {
            pf_sleep_ms(100);
            continue;
        }
        pthread_mutex_lock(&s->lock);
        bool room = s->count < WAITING;
        if (room) {
            s->waiting[s->count++] = fd;
            pthread_cond_signal(&s->more);
        }
        pthread_mutex_unlock(&s->lock);
        if (!room) close(fd);
    }
    return NULL;
}

pf_err pf_http_start(const pf_http_config *cfg, uint16_t *port, int workers, bool only_this_computer)
{
    server *s = calloc(1, sizeof *s);
    if (!s) return PF_ERR_NO_MEMORY;
    s->cfg = cfg;
    s->listener = socket(AF_INET, SOCK_STREAM, 0);
    int yes = 1;
    struct sockaddr_in a = { .sin_family = AF_INET, .sin_port = htons(*port) };
    a.sin_addr.s_addr = htonl(only_this_computer ? INADDR_LOOPBACK : INADDR_ANY);
    socklen_t len = sizeof a;
    if (s->listener < 0 || setsockopt(s->listener, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof yes) ||
        bind(s->listener, (struct sockaddr *)&a, sizeof a) || listen(s->listener, WAITING) ||
        getsockname(s->listener, (struct sockaddr *)&a, &len)) {
        if (s->listener >= 0) close(s->listener);
        free(s);
        return PF_ERR_IO;
    }
    *port = ntohs(a.sin_port);
    pthread_mutex_init(&s->lock, NULL);
    pthread_cond_init(&s->more, NULL);
    int started = 0;
    for (int i = 0; i < workers; i++) started += pf_start_thread("web", WORKER_STACK, worker, s);
    if (started) started = pf_start_thread("listen", 4096, listener, s);
    return started ? PF_OK : PF_ERR_NO_MEMORY;
}
