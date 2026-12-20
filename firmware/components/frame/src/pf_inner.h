/* What the parts of the frame share. Not for others. */
#pragma once

#include <pthread.h>
#include <stdatomic.h>

#include "pf_frame.h"
#include "pf_http.h"
#include "pf_json.h"
#include "pf_library.h"
#include "pf_options.h"
#include "pf_slideshow.h"
#include "pf_time.h"

#define PF_PHOTO_BYTES_MAX 30000000u  /* section 2 of docs/interfaces.md */

typedef enum { CARD_LOOKING, CARD_OK, CARD_MISSING, CARD_WRONG, CARD_SILENT, CARD_ERASING } card_state;
typedef enum { MAILBOX_OFF, MAILBOX_OK, MAILBOX_UNREACHABLE, MAILBOX_WRONG_PASSWORD } mailbox_state;

/* Things the screen has to hear about. */
enum {
    NEWS_PHONE = 1, NEWS_CARD_FULL = 2, NEWS_ASK_ERASE = 4, NEWS_ERASED = 8, NEWS_ERASE_FAILED = 16,
    NEWS_NETWORKS = 32, NEWS_WIFI = 64, NEWS_UPDATE = 128, NEWS_UPDATE_FAILED = 256, NEWS_OPTIONS = 512,
    NEWS_UPDATED = 1024, NEWS_PAIR_SHUT = 2048,
};

#define ARRIVED_MAX 16
#define TOUCHES_MAX 32

typedef struct { bool down; uint16_t x, y; uint32_t when; } touch_event;

struct pf_frame {
    pf_port *port;
    pf_sign wake;          /* for the screen */
    pf_sign card_sign, net_sign, mail_sign;

    /* ---- everything below is guarded by lock ---- */
    pthread_mutex_t lock;
    unsigned news;
    char id[7];
    pf_options options;
    pf_phones phones;

    char code[7];
    int wrong_codes;       /* with this code */
    int wrong_rounds;      /* codes in a row that were changed because of wrong tries */
    bool pair_shut;        /* too many of them: somebody has to touch the frame first */
    bool code_on_screen;
    uint32_t code_seen;    /* when it was last on the screen */
    char phone[65];        /* the last one that joined */

    card_state card;
    int card_users;        /* threads that work with the library right now */
    bool scanning, erase_wanted, scan_wanted;
    uint32_t erase_asked;  /* when the app asked, 0 if it did not */
    uint32_t found;
    uint32_t scans;        /* how many are done */
    uint32_t mounts;       /* how many cards there were */

    char arrived[ARRIVED_MAX][PF_PATH_MAX];  /* new photos to show next */
    int arrived_count;
    char deleted[ARRIVED_MAX][PF_PATH_MAX];  /* to take off the screen */
    int deleted_count;

    pf_wifi_login wifi;    /* saved, name "" if there is none */
    bool wifi_on;
    int rssi;
    bool scan_networks, join_wanted;
    atomic_bool net_stop;  /* the owner asked for something, stop trying the old Wi-Fi */
    pf_wifi_login join;    /* what to try */
    pf_wifi_result join_result;
    pf_network networks[PF_NETWORKS_MAX];
    int network_count;     /* -1 if the chip does not answer */
    char host[33];

    mailbox_state mailbox;
    int64_t mailbox_checked;
    char mailbox_url[PF_URL_MAX + 1];
    char invite[400];      /* without the shape of the screen at the end */

    char new_version[32], update_path[PF_PATH_MAX];
    uint32_t update_size;
    bool update_wanted;
    int update_percent;

    touch_event touches[TOUCHES_MAX];
    int touch_count;

    /* ---- the library ---- */
    pthread_mutex_t library_lock;
    atomic_int library_waiting;
    const pf_fs *fs;
    pf_library *library;   /* only while card is CARD_OK */
    atomic_uint unsaved;   /* pf_ms() of the last change that is not in library.json yet, 0 for none */

    pthread_mutex_t decode_lock;   /* one photo at a time, they can need a lot of memory */
    pthread_mutex_t mailbox_lock;  /* guards login, and held during every talk with the mailbox */
    atomic_int mailbox_waiting;
    int old_failures;
    pf_mailbox_login login;
    pf_mailbox_login old;          /* the mailbox before it, until it is empty */
    uint32_t unreadable[16];       /* items that could not be opened once, as hashes */

    /* ---- only used by the screen ---- */
    pf_slideshow show;
    pf_ui ui, seen;        /* seen is the copy for the tests, guarded by lock */
    pf_hangs seen_hangs;
    bool flow;             /* ui.screen was opened by someone and stays until it is done */
    bool dirty;            /* ui has changed since it was drawn */
    bool on_ours;          /* our screen can be seen, not a photo */
    bool on_lent;          /* and it is in a picture that belongs to the slideshow */
    bool dark, greeted, pair_put_off, settled, told_full;
    int light;             /* as it was last set, -1 at the start */
    unsigned todo;         /* news that wait for a good moment */
    uint32_t opened, last_touch, last_beat, started, last_hurry, full_since, cards;
    pf_hangs drawn;        /* of our screen */
    touch_event down;
    bool finger, swallow;
    char last_pick[PF_PATH_MAX], last_shown[PF_PATH_MAX], history[12][PF_PATH_MAX];
    int history_count;
    bool going_back;
    uint32_t seed, last_key;
    atomic_bool urgent;

    pf_http_config http;
};

/* ---- pf_frame.c ---- */

void pf_tell(pf_frame *f, unsigned news);
/* The library, if there is a usable card. Between take and give it stays open. */
pf_library *pf_take_library(pf_frame *f);
void pf_give_library(pf_frame *f);
/* false if whoever took it should hurry up and give it back. */
bool pf_card_ok(pf_frame *f);
void pf_lock_library(pf_frame *f);
void pf_unlock_library(pf_frame *f);
/* After a photo was saved. path is NULL if it was there already. */
void pf_photo_arrived(pf_frame *f, const char *path);
void pf_photo_deleted(pf_frame *f, const char *path);
/* Seconds since 1970, or 0. */
int64_t pf_now(pf_frame *f);
void pf_new_code(pf_frame *f);  /* lock is held */
uint64_t pf_hash_path(const char *path);
void pf_new_token(pf_frame *f, char out[PF_TOKEN_TEXT]);

/* ---- pf_api.c ---- */

void pf_api_handle(void *ctx, pf_request *r);

/* JSON that grows as needed. */
typedef struct {
    char *data;
    size_t n, cap;
} pf_buffer;
pf_err pf_buffer_write(void *ctx, const void *data, size_t n);

/* ---- pf_mailbox.c ---- */

void pf_mailbox_start(pf_frame *f);
void *pf_mailbox_thread(void *frame);
/* PF_ERR_BAD_ARG: the address is no good. PF_ERR_IO: nothing answered.
 * PF_ERR_AUTH: wrong password. After an error nothing has changed. */
pf_err pf_mailbox_set_up(pf_frame *f, const char *url, const char *password);
void pf_mailbox_remove(pf_frame *f);
/* New key and tokens. PF_OK if there is no mailbox. */
pf_err pf_mailbox_reset(pf_frame *f);
bool pf_mailbox_collect(pf_frame *f);
const char *pf_mailbox_word(mailbox_state state);

/* ---- pf_thumb.c ---- */

/* A small JPEG, 320 pixels on its longest side. width and height are the photo
 * as it is seen. The caller frees *out. */
pf_err pf_thumb_make(const pf_source *src, uint16_t width, uint16_t height, size_t memory_limit,
                     uint8_t **out, size_t *n);

/* ---- pf_update.c ---- */

/* Looks at the start of a program file. False if it is not one for this chip. */
#define PF_UPDATE_HEAD 288
bool pf_update_read(const uint8_t *head, size_t n, int chip_revision, char version[32]);
bool pf_update_newer(const char *version, const char *than);
/* Looks for a newer program on the card and tells the screen. */
void pf_update_look(pf_frame *f, const pf_fs *fs);
void pf_update_install(pf_frame *f, const pf_fs *fs);
/* At the start: did the last update work? */
void pf_update_check_in(pf_frame *f);
/* The frame has been running well for a while. */
void pf_update_settle(pf_frame *f);
