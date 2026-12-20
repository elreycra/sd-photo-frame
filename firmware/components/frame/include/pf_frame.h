/* The whole frame, apart from the parts that touch the hardware. Those come in
 * as a pf_port: main/ has the one for the board, test/frame/ the one for a
 * computer. So what the computer tests run is what the frame runs. */
#pragma once

#include <stdatomic.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "pf_fs.h"
#include "pf_settings.h"
#include "pf_ui.h"
#include "pf_view.h"

typedef enum { PF_CARD_OK, PF_CARD_MISSING, PF_CARD_WRONG, PF_CARD_SILENT } pf_card_found;
typedef enum { PF_WIFI_JOINED, PF_WIFI_WRONG_PASSWORD, PF_WIFI_NO_ANSWER, PF_WIFI_BROKEN } pf_wifi_result;

/* One call to the mailbox, over HTTPS with the server's certificate checked. */
typedef struct {
    const char *method, *url, *token;
    const char *json;     /* body, or NULL */
    const char *agent;    /* for the User-Agent header */
    int timeout_ms;       /* for each step: connecting, sending, each part of the answer */
    const atomic_int *stop;  /* give up as soon as this is not 0 any more. May be NULL */
    uint8_t *out;         /* room for the answer */
    size_t cap, got;
    int status;           /* 0 if there was no answer */
} pf_web_call;

typedef struct {
    void *ctx;
    const char *version;      /* of this program */
    int chip_revision;        /* 301 is 3.1 */
    size_t decode_memory;
    const pf_store *store;    /* on the chip */

    /* screen: three pictures of panel.width * panel.height pixels, RGB565 */
    pf_panel panel;
    uint16_t *pictures[3];
    /* Returns when the picture that was shown before is free. */
    void (*show)(void *ctx, const uint16_t *picture);
    void (*light)(void *ctx, int percent);              /* 0 is off */
    bool (*touch)(void *ctx, uint16_t *x, uint16_t *y); /* on the panel, true while a finger is there */

    /* card */
    pf_card_found (*card_mount)(void *ctx, const pf_fs **fs);
    bool (*card_there)(void *ctx);    /* still, after it was mounted */
    void (*card_unmount)(void *ctx);
    pf_err (*card_erase)(void *ctx);  /* called while it is not mounted */

    /* Wi-Fi. These take their time. */
    int (*wifi_scan)(void *ctx, pf_network *out, int max);  /* -1 if the chip does not answer */
    /* Gives up after half a minute, or as soon as *stop is true. */
    pf_wifi_result (*wifi_join)(void *ctx, const char *name, const char *password, const atomic_bool *stop);
    bool (*wifi_status)(void *ctx, int *rssi);
    /* Makes the frame findable as photoframe.local. Called again when the name
     * changes. Writes the name it got, without ".local". */
    void (*announce)(void *ctx, const char *id, const char *name, char host[33]);
    void (*web)(void *ctx, pf_web_call *call);

    void (*random)(void *ctx, void *out, size_t n);
    int64_t (*time)(void *ctx);   /* seconds since 1970 in UTC, 0 as long as it is not known */

    /* software updates */
    pf_err (*update_begin)(void *ctx, uint32_t size);
    pf_err (*update_write)(void *ctx, const void *data, size_t n);
    pf_err (*update_finish)(void *ctx);  /* checks everything, and uses it from the next start on */
    void (*update_keep)(void *ctx);      /* this version works, do not go back */
    void (*restart)(void *ctx);

    void (*alive)(void *ctx);     /* often, from pf_frame_run() */

    uint16_t http_port;           /* 80, or 0 for any. Holds the real one afterwards */
    int workers;                  /* threads that answer phones */
    bool only_this_computer;
    const void *http_test;        /* pf_http_config with the functions to play tricks, for tests */
    const char *test_code;        /* always this pairing code, for tests */
    uint32_t test_speed;          /* waiting times of the screen are this many times shorter */
} pf_port;

typedef struct pf_frame pf_frame;

/* Starts everything that runs beside the screen. port has to stay valid. */
pf_err pf_frame_start(pf_port *port, pf_frame **out);
/* The screen. Never returns. */
void pf_frame_run(pf_frame *f);

/* ---- for the tests ---- */

/* A copy of what is on the screen, for a test that looks at it or wants to touch it. */
void pf_frame_look(pf_frame *f, pf_ui *out, pf_hangs *hangs);
/* Looks at the whole card again. Returns when it is done. */
void pf_frame_scan(pf_frame *f);
void pf_frame_forget_phones(pf_frame *f);
/* Asks the mailbox now. */
void pf_frame_collect(pf_frame *f);
